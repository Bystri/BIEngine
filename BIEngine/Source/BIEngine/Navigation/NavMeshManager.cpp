#include "NavMeshManager.h"

#include <cstring>
#include <imgui.h>
#include "../ResourceCache/ResCache.h"

#include "NavMeshInputGeom.h"
#include "NavSoloMeshGenerator.h"
#include "../Actors/TransformComponent.h"
#include "../Actors/RenderComponent.h"
#include "../Actors/Physics3DComponent.h"
#include "../Graphics/Model.h"
#include "../Renderer/MeshGeometryGenerator.h"
#include "../EngineCore/GameApp.h"
#include "../Utilities/DebugDraw.h"

namespace BIEngine {

NavMeshManager::NavMeshManager()
   : m_pNavMesh(nullptr), m_pNavQuery(nullptr), m_bRenderNavmesh(false)
{
   m_pNavMeshGenerator = MakeShared<NavSoloMeshGenerator>();

   m_pNavQuery = dtAllocNavMeshQuery();

   m_handleActorAddedDelegateHandler = EventManager::Get()->AddListener(MAKE_EVENT_DELEGATE_FROM_MEMBER_FUNC(NavMeshManager::HandleActorAdded), EvtData_Actor_Created::sk_EventType);
   m_handleActorDestroyedDelegateHandler = EventManager::Get()->AddListener(MAKE_EVENT_DELEGATE_FROM_MEMBER_FUNC(NavMeshManager::HandleActorDestroyed), EvtData_Destroy_Actor::sk_EventType);
}

NavMeshManager::~NavMeshManager()
{
   dtFreeNavMeshQuery(m_pNavQuery);
   EventManager::Get()->RemoveListener(m_handleActorAddedDelegateHandler);
   EventManager::Get()->RemoveListener(m_handleActorDestroyedDelegateHandler);
}

static bool SaveGeom(const String& filepath, SharedPtr<NavMeshInputGeometry> pGeom)
{
   FILE* fp = fopen(filepath.CStr(), "w");
   if (!fp) {
      return false;
   }

   const float* verts = pGeom->GetMesh()->GetVerts();
   for (int i = 0; i < pGeom->GetMesh()->GetVertCount(); ++i) {
      fprintf(fp, "v %f %f %f\n", verts[i * 3], verts[i * 3 + 1], verts[i * 3 + 2]);
   }

   const int* inds = pGeom->GetMesh()->GetTris();
   for (int i = 0; i < pGeom->GetMesh()->GetTriCount(); ++i) {
      fprintf(fp, "f %d %d %d\n", inds[i * 3] + 1, inds[i * 3 + 1] + 1, inds[i * 3 + 2] + 1);
   }

   fclose(fp);
}

struct NavMeshSetHeader {
   int magic;
   int version;
   int numTiles;
   dtNavMeshParams params;
};

struct NavMeshTileHeader {
   dtTileRef tileRef;
   int dataSize;
};

static const int NAVMESHSET_MAGIC = 'M' << 24 | 'S' << 16 | 'E' << 8 | 'T'; //'MSET';
static const int NAVMESHSET_VERSION = 1;
static constexpr int32_t NavQueryMaxNodes = 2048;

void NavMeshManager::SaveNavMesh(const String& path)
{
   if (!m_pNavMesh) {
      return;
   }

   FILE* fp = fopen(path.CStr(), "wb");
   if (!fp) {
      return;
   }

   const dtNavMesh* pConstMesh = m_pNavMesh;

   // Store header.
   NavMeshSetHeader header;
   header.magic = NAVMESHSET_MAGIC;
   header.version = NAVMESHSET_VERSION;
   header.numTiles = 0;
   for (int i = 0; i < pConstMesh->getMaxTiles(); ++i) {
      const dtMeshTile* tile = pConstMesh->getTile(i);
      if (!tile || !tile->header || !tile->dataSize) {
         continue;
      }
      header.numTiles++;
   }
   memcpy(&header.params, pConstMesh->getParams(), sizeof(dtNavMeshParams));
   fwrite(&header, sizeof(NavMeshSetHeader), 1, fp);

   // Store tiles.
   for (int i = 0; i < pConstMesh->getMaxTiles(); ++i) {
      const dtMeshTile* tile = pConstMesh->getTile(i);
      if (!tile || !tile->header || !tile->dataSize) {
         continue;
      }

      NavMeshTileHeader tileHeader;
      tileHeader.tileRef = pConstMesh->getTileRef(tile);
      tileHeader.dataSize = tile->dataSize;
      fwrite(&tileHeader, sizeof(tileHeader), 1, fp);

      fwrite(tile->data, tile->dataSize, 1, fp);
   }

   fclose(fp);
}

void NavMeshManager::LoadNavMesh(const String& path)
{
   auto* cache = ResCache::Get();
   if (!cache->HasResource(path)) {
      return;
   }
   auto handle = cache->GetHandle(path);
   if (!handle || handle->Size() < sizeof(NavMeshSetHeader)) {
      return;
   }

   const char* cursor = handle->Buffer();
   const char* end = cursor + handle->Size();
   NavMeshSetHeader header;
   std::memcpy(&header, cursor, sizeof(header));
   cursor += sizeof(header);
   if (header.magic != NAVMESHSET_MAGIC || header.version != NAVMESHSET_VERSION ||
       header.numTiles < 0 || header.numTiles > header.params.maxTiles) {
      return;
   }

   SharedPtr<dtNavMesh> mesh(dtAllocNavMesh(), dtFreeNavMesh);
   if (!mesh || dtStatusFailed(mesh->init(&header.params))) {
      return;
   }

   for (int32_t i = 0; i < header.numTiles; ++i) {
      NavMeshTileHeader tile;
      if (end - cursor < sizeof(tile)) {
         return;
      }
      std::memcpy(&tile, cursor, sizeof(tile));
      cursor += sizeof(tile);
      if (!tile.tileRef || tile.dataSize < static_cast<int32_t>(sizeof(dtMeshHeader)) || tile.dataSize > end - cursor) {
         return;
      }

      // Detour owns and modifies the tile, so it cannot share the cached buffer.
      auto* data = static_cast<uint8_t*>(dtAlloc(tile.dataSize, DT_ALLOC_PERM));
      if (!data) {
         return;
      }
      std::memcpy(data, cursor, tile.dataSize);
      cursor += tile.dataSize;
      if (dtStatusFailed(mesh->addTile(data, tile.dataSize, DT_TILE_FREE_DATA, tile.tileRef, nullptr))) {
         dtFree(data);
         return;
      }
   }

   auto* query = dtAllocNavMeshQuery();
   if (!query || dtStatusFailed(query->init(mesh.Get(), NavQueryMaxNodes))) {
      dtFreeNavMeshQuery(query);
      return;
   }
   dtFreeNavMeshQuery(m_pNavQuery);
   m_pNavQuery = query;
   m_loadedMesh = mesh;
   m_pNavMesh = mesh.Get();
}

bool NavMeshManager::BuildNavmesh()
{
   return generateNavmesh(m_buildSettings);
}

static void duDebugDrawNavMeshPoly(const dtNavMesh& mesh, dtPolyRef ref, const ColorRgba& color)
{
   const dtMeshTile* tile = 0;
   const dtPoly* poly = 0;
   if (dtStatusFailed(mesh.getTileAndPolyByRef(ref, &tile, &poly)))
      return;

   const unsigned int ip = (unsigned int)(poly - tile->polys);

   const dtPolyDetail* pd = &tile->detailMeshes[ip];

   DynamicArray<glm::vec3> polyVerts;

   constexpr float Y_LIFT = 0.5;

   for (int i = 0; i < pd->triCount; ++i) {
      const unsigned char* t = &tile->detailTris[(pd->triBase + i) * 4];
      for (int j = 0; j < 3; ++j) {
         if (t[j] < poly->vertCount)
            polyVerts.PushBack(glm::vec3(tile->verts[poly->verts[t[j]] * 3], tile->verts[poly->verts[t[j]] * 3 + 1] + Y_LIFT, tile->verts[poly->verts[t[j]] * 3 + 2]));
         else
            polyVerts.PushBack(glm::vec3(tile->detailVerts[(pd->vertBase + t[j] - poly->vertCount) * 3], tile->detailVerts[(pd->vertBase + t[j] - poly->vertCount) * 3 + 1] + Y_LIFT, tile->detailVerts[(pd->vertBase + t[j] - poly->vertCount) * 3 + 2]));
      }
   }

   DebugDraw::Poly(polyVerts, color);

   for (int i = 0, j = polyVerts.Size() - 1; i < polyVerts.Size(); j = i++) {
      DebugDraw::Line(polyVerts[i], polyVerts[j], COLOR_BLUE);
   }
}

static void RenderNavMesh(const dtNavMesh& mesh)
{
   for (int i = 0; i < mesh.getMaxTiles(); ++i) {
      const dtMeshTile* const tile = mesh.getTile(i);
      if (!tile->header) {
         continue;
      }
      dtPolyRef base = mesh.getPolyRefBase(tile);

      for (int j = 0; j < tile->header->polyCount; ++j) {
         const dtPoly* p = &tile->polys[j];
         duDebugDrawNavMeshPoly(mesh, base | (dtPolyRef)j, ColorRgba(0.0f, 1.0f, 0.0f, 0.15f));
      }
   }
}

void NavMeshManager::renderNavMeshWindow()
{
   ImGui::SetNextWindowSize(ImVec2(550, 650), ImGuiCond_Always);

   if (!ImGui::Begin("Navmesh settings")) {
      ImGui::End();
      return;
   }

   ImGui::Text("Debug");
   ImGui::Checkbox("Render Navmesh", &m_bRenderNavmesh);

   ImGui::Separator();
   ImGui::SliderFloat("Cell Size", &m_buildSettings.CellSize, 0.1f, 1.0f);
   ImGui::SliderFloat("Cell Height", &m_buildSettings.CellHeight, 0.1f, 1.0f);

   ImGui::Separator();
   ImGui::Text("Agent");
   ImGui::SliderFloat("Radius", &m_buildSettings.AgentRadius, 0.0f, 5.0f);
   ImGui::SliderFloat("Max Climb", &m_buildSettings.AgentMaxClimb, 0.1f, 5.0f);
   ImGui::SliderFloat("Max Slope", &m_buildSettings.AgentMaxSlope, 0.0f, 90.0f);

   ImGui::Separator();
   ImGui::Text("Region");
   ImGui::SliderFloat("Min Region Size", &m_buildSettings.RegionMinSize, 0.0f, 150.0f);
   ImGui::SliderFloat("Merged Region Size", &m_buildSettings.RegionMergeSize, 0.0f, 150.0f);

   ImGui::Separator();
   ImGui::Text("Partitioning");
   int partitionRadioOption = static_cast<int>(m_buildSettings.PartitionType);
   ImGui::RadioButton("Watershed", &partitionRadioOption, 0);
   ImGui::RadioButton("Monotone", &partitionRadioOption, 1);
   ImGui::RadioButton("Layers", &partitionRadioOption, 2);
   m_buildSettings.PartitionType = static_cast<NavMeshBuildSettings::SamplePartitionType>(partitionRadioOption);

   ImGui::Separator();
   ImGui::Text("Filtering");
   if (ImGui::Checkbox("Low Hanging Obstacles", &m_buildSettings.FilterLowHangingObstacles))
      m_buildSettings.FilterLowHangingObstacles = !m_buildSettings.FilterLowHangingObstacles;
   if (ImGui::Checkbox("Ledge Spans", &m_buildSettings.FilterLedgeSpans))
      m_buildSettings.FilterLedgeSpans = !m_buildSettings.FilterLedgeSpans;
   if (ImGui::Checkbox("Walkable Low Height Spans", &m_buildSettings.FilterWalkableLowHeightSpans))
      m_buildSettings.FilterWalkableLowHeightSpans = !m_buildSettings.FilterWalkableLowHeightSpans;

   ImGui::Separator();
   ImGui::Text("Polygonization");
   ImGui::SliderFloat("Max Edge Length", &m_buildSettings.EdgeMaxLen, 0.0f, 50.0f);
   ImGui::SliderFloat("Max Edge Error", &m_buildSettings.EdgeMaxError, 0.1f, 3.0f);
   ImGui::SliderFloat("Verts Per Poly", &m_buildSettings.VertsPerPoly, 3.0f, 12.0f);

   ImGui::Separator();
   ImGui::Text("Detail Mesh");
   ImGui::SliderFloat("Sample Distance", &m_buildSettings.DetailSampleDist, 0.0f, 16.0f);
   ImGui::SliderFloat("Max Sample Error", &m_buildSettings.DetailSampleMaxError, 0.0f, 16.0f);

   ImGui::Separator();
   if (ImGui::Button("Generate")) {
      generateNavmesh(m_buildSettings);
   }

   ImGui::End();
}

void NavMeshManager::DrawRenderDiagnostics()
{
   renderNavMeshWindow();

   if (m_bRenderNavmesh) {
      RenderNavMesh(*m_pNavMesh);
   }
}

dtNavMesh* NavMeshManager::GetNavMesh()
{
   return m_pNavMesh;
}

dtNavMeshQuery* NavMeshManager::GetNavMeshQuery()
{
   return m_pNavQuery;
}

bool NavMeshManager::generateNavmesh(const NavMeshBuildSettings& settings)
{
   SharedPtr<NavMeshInputGeometry> pGeom = prepareNavGeom();
   SaveGeom("geom.obj", pGeom);
   m_pNavMeshGenerator->SetInputGeom(pGeom);

   if (m_pNavMeshGenerator->BuildNavmesh(settings)) {
      m_pNavMesh = m_pNavMeshGenerator->GetNavMesh();
      m_pNavQuery->init(m_pNavMesh, NavQueryMaxNodes);
      m_loadedMesh.Reset();

      return true;
   }

   return false;
}

void NavMeshManager::HandleActorAdded(IEventDataPtr pEventData)
{
   SharedPtr<EvtData_Actor_Created> pCastEventData = StaticPointerCast<EvtData_Actor_Created>(pEventData);

   SharedPtr<Actor> pActor = g_pApp->m_pGameLogic->GetActor(pCastEventData->GetId());

   if (!pActor) {
      return;
   }

   TryAddActor(pActor);
}

void NavMeshManager::HandleActorDestroyed(IEventDataPtr pEventData)
{
   SharedPtr<EvtData_Destroy_Actor> pCastEventData = StaticPointerCast<EvtData_Destroy_Actor>(pEventData);
   TryRemoveActor(pCastEventData->GetId());
}

void NavMeshManager::TryAddActor(SharedPtr<Actor> pActor)
{
   SharedPtr<BoxRenderComponent> pBoxRenderComponent = pActor->GetComponent<BoxRenderComponent>(BoxRenderComponent::g_CompId).Lock();

   if (pBoxRenderComponent) {
      m_actors.PushBack(pActor);
   }
}

void NavMeshManager::TryRemoveActor(ActorId id)
{
   for (auto itr = m_actors.Begin(); itr != m_actors.End(); ++itr) {
      if (itr->Get()->GetId() == id) {
         m_actors.Erase(itr);
         return;
      }
   }
}

static void navMeshInputGeomPrepareFakeMesh(SharedPtr<NavInputMeshesManager> mesh)
{
   SharedPtr<Mesh> pMesh = MakeShared<Mesh>(MeshGeometryGenerator::CreateGrid(2.0f, 2.0f, 2, 2));
   mesh->AddMesh(glm::mat4(1.0f), pMesh);
}

SharedPtr<NavMeshInputGeometry> NavMeshManager::prepareNavGeom()
{
   SharedPtr<NavMeshInputGeometry> pGeom = MakeShared<NavMeshInputGeometry>();

   SharedPtr<NavInputMeshesManager> pMeshesManager = MakeShared<NavInputMeshesManager>();

   for (int i = 0; i < m_actors.Size(); ++i) {
      SharedPtr<TransformComponent> pTransformComponent = m_actors[i]->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();
      SharedPtr<BoxRenderComponent> pBoxRenderComponent = m_actors[i]->GetComponent<BoxRenderComponent>(BoxRenderComponent::g_CompId).Lock();
      SharedPtr<Physics3DComponent> pPhysicsComponent = m_actors[i]->GetComponent<Physics3DComponent>(Physics3DComponent::g_CompId).Lock();

      if (pTransformComponent && pBoxRenderComponent && pPhysicsComponent && pPhysicsComponent->GetBodyType() == IGamePhysics3D::BodyType::STATIC) {
         const DynamicArray<SharedPtr<ModelMesh>>& modelMeshes = pBoxRenderComponent->GetModel()->GetMeshes();
         const glm::mat4 transformMatrix = pTransformComponent->GetWorldTransformMatrix();

         for (int j = 0; j < modelMeshes.Size(); ++j) {
            pMeshesManager->AddMesh(transformMatrix, modelMeshes[j]->GetMesh());
         }
      }
   }

   if (pMeshesManager->GetVertCount() == 0) {
      navMeshInputGeomPrepareFakeMesh(pMeshesManager);
   }

   if (!pGeom->SetPreparedMesh(pMeshesManager)) {
      return nullptr;
   }

   return pGeom;
}

} // namespace BIEngine

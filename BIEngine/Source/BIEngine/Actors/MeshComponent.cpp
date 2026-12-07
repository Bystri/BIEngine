#include "MeshComponent.h"

#include "Actor.h"
#include "TransformComponent.h"
#include "../Renderer/MeshLoader.h"
#include "../Graphics/MaterialLoader.h"
#include "../Utilities/Logger.h"
#include "../EngineCore/GameApp.h"

namespace BIEngine {

const ComponentId MeshComponent::g_CompId = "MeshComponent";

MeshComponent::MeshComponent()
   : ActorComponent(), m_meshPath(), m_matPath(),
     m_pMesh(nullptr), m_pMaterial(nullptr)
{
}

bool MeshComponent::Init(tinyxml2::XMLElement* pData)
{
   tinyxml2::XMLElement* pMeshElement = pData->FirstChildElement("Mesh");
   if (pMeshElement) {
      const char* meshPath = nullptr;
      pMeshElement->QueryStringAttribute("path", &meshPath);
      m_meshPath = meshPath;
      auto meshData = StaticPointerCast<MeshExtraData>(ResCache::Get()->GetHandle(m_meshPath)->GetExtra());

      if (meshData == nullptr) {
         Logger::WriteLog(Logger::LogType::ERROR, "Error while loading mesh for Actor with id: " + ToString(GetOwner()->GetId()));
         return false;
      }

      m_pMesh = meshData->GetMesh();
   }

   tinyxml2::XMLElement* pMatElement = pData->FirstChildElement("Material");
   if (pMatElement) {
      const char* matPath = nullptr;
      pMatElement->QueryStringAttribute("path", &matPath);
      m_matPath = matPath;
      auto matData = StaticPointerCast<MaterialData>(ResCache::Get()->GetHandle(m_matPath)->GetExtra());

      if (matData == nullptr) {
         Logger::WriteLog(Logger::LogType::ERROR, "Error while loading mesh material for Actor with id: " + ToString(GetOwner()->GetId()));
         return false;
      }

      m_pMaterial = matData->GetMaterial();
   }

   return true;
}

void MeshComponent::OnRenderObject(const GameTimer& gt)
{
   SharedPtr<HumanView> pHumanView = g_pApp->TryGetHumanView(0);

   if (pHumanView == nullptr) {
      return;
   }

   Submit(*pHumanView->GetScene()->GetRenderItemsStorage());
}

void MeshComponent::Submit(RenderItemsStorage& items)
{
   RenderItemsStorage::OpaqueRenderItem opaqueRitem;
   opaqueRitem.actorId = GetOwner()->GetId();
   opaqueRitem.VAO = m_pMesh->GetVao();
   opaqueRitem.IndicesSize = m_pMesh->GetIndices().Size();
   opaqueRitem.LocalBounds = m_pMesh->GetLocalBounds();
   opaqueRitem.pMaterial = m_pMaterial;

   SharedPtr<TransformComponent> pTransformComponent = GetOwner()->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();
   opaqueRitem.ModelTransform = pTransformComponent->GetWorldTransformMatrix();

   items.InsertOpaqueRenderItem(opaqueRitem);
}

tinyxml2::XMLElement* MeshComponent::GenerateXml(tinyxml2::XMLDocument* pDoc)
{
   tinyxml2::XMLElement* pBaseElement = pDoc->NewElement(GetComponentId().CStr());

   tinyxml2::XMLElement* pMeshElement = pDoc->NewElement("Mesh");
   pMeshElement->SetAttribute("path", m_meshPath.CStr());
   pBaseElement->LinkEndChild(pMeshElement);

   tinyxml2::XMLElement* pMaterialElement = pDoc->NewElement("Material");
   pMaterialElement->SetAttribute("path", m_matPath.CStr());
   pBaseElement->LinkEndChild(pMaterialElement);

   return pBaseElement;
}

} // namespace BIEngine

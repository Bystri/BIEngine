#include "OpaqueGraphicsTechnique.h"

#include "../StdLib/Algorithm.h"

namespace BIEngine {

namespace {

bool IsVisible(const RenderItemsStorage::OpaqueRenderItem& item, const glm::vec4 (&planes)[6])
{
   const auto& bounds = item.LocalBounds;
   if (bounds.halfExtents.x < 0.0f) {
      return true;
   }

   const auto& model = item.ModelTransform;
   const glm::vec4 center = model * glm::vec4(bounds.center, 1.0f);
   const glm::vec3 extents = glm::abs(glm::vec3(model[0])) * bounds.halfExtents.x
                           + glm::abs(glm::vec3(model[1])) * bounds.halfExtents.y
                           + glm::abs(glm::vec3(model[2])) * bounds.halfExtents.z;

   for (const auto& plane : planes) {
      const float radius = glm::dot(glm::abs(glm::vec3(plane)), extents);
      if (glm::dot(plane, center) + radius < 0.0f) {
         return false;
      }
   }
   return true;
}

} // namespace

void OpaqueGraphicsTechnique::OnRender(Scene* const pScene, RenderItemsStorage* const pStorage)
{
   auto& opaqueItems = pStorage->GetOpaqueRenderItems();
   const auto& dirLights = pStorage->GetDirectionalLightItems();
   const auto& pointLights = pStorage->GetPointLightItems();

   auto visibleEnd = opaqueItems.End();
   if (pScene->GetCamera()) {
      // OpenGL clip coordinates satisfy -w <= x,y,z <= w.
      const glm::mat4 rows = glm::transpose(pScene->GetCamera()->GetProjMatrix() * pScene->GetCamera()->GetViewMatrix());
      const glm::vec4 planes[] = {
         rows[3] + rows[0], rows[3] - rows[0],
         rows[3] + rows[1], rows[3] - rows[1],
         rows[3] + rows[2], rows[3] - rows[2]
      };

      visibleEnd = opaqueItems.Begin();
      for (auto it = opaqueItems.Begin(); it != opaqueItems.End(); ++it) {
         if (IsVisible(*it, planes)) {
            if (it != visibleEnd) {
               std::swap(*it, *visibleEnd);
            }
            ++visibleEnd;
         }
      }
   }

   Sort(opaqueItems.Begin(), visibleEnd, [](const RenderItemsStorage::OpaqueRenderItem& l, const RenderItemsStorage::OpaqueRenderItem& r) { return l.pMaterial->GetShaderProgramPtr()->GetId() < r.pMaterial->GetShaderProgramPtr()->GetId(); });

   int lastShaderId = -1;

   for (auto it = opaqueItems.Begin(); it != visibleEnd; ++it) {
      const auto& ritem = *it;

      auto currentShader = ritem.pMaterial->GetShaderProgramPtr();

      if (lastShaderId != currentShader->GetId()) {

         currentShader->Use();

         for (int i = 0; i < dirLights.Size(); ++i) {
            currentShader->SetMatrix4("dirLightShadowInfos[" + ToString(i) + "].dirLightSpaceMatrix", dirLights[i].LightMatr);
            currentShader->SetInteger("dirLightShadowInfos[" + ToString(i) + "].shadowMap", 10 + i);
            dirLights[i].pShadowMap->Bind(10 + i);
         }

         for (int i = 0; i < pointLights.Size(); ++i) {
            currentShader->SetVector3f("pointLightShadowInfos[" + ToString(i) + "].lightPos", pointLights[i].position);
            currentShader->SetInteger("pointLightShadowInfos[" + ToString(i) + "].shadowMap", 10 + i + dirLights.Size());
            pointLights[i].pShadowMap->Bind(10 + i + dirLights.Size());
         }

         lastShaderId = currentShader->GetId();
      }

      RenderCommand renderCommand(ritem.VAO, ritem.IndicesSize, currentShader);

      renderCommand.RenderState = ritem.pMaterial->GetRenderState();
      renderCommand.RenderState.Cull = !ritem.pMaterial->IsDoubleSided();
      renderCommand.Transform = ritem.ModelTransform;

      renderCommand.GetShaderProgramState() = ritem.pMaterial->ConstructShaderProgramState();

      pScene->GetRenderer()->DrawRenderCommand(renderCommand);
   }
}

} // namespace BIEngine

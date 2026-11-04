#include "TransformManipulator.h"

#include <cmath>
#include <imgui.h>
#include <glm/gtc/type_ptr.hpp>

#include "../3rdParty/ImGuizmo/ImGuizmo.h"
#include "../../BIEngine/Actors/TransformComponent.h"

void TransformManipulator::BeginFrame()
{
   m_over = false;
   m_drawn = false;
   if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
      m_waitForRelease = false;
   }
   ImGuizmo::BeginFrame();
}

void TransformManipulator::ShowToolbar()
{
   ImGui::BeginDisabled(m_using || m_waitForRelease);
   if (ImGui::RadioButton("Move", m_operation == Operation::Move)) m_operation = Operation::Move;
   ImGui::SameLine();
   if (ImGui::RadioButton("Rotate", m_operation == Operation::Rotate)) m_operation = Operation::Rotate;
   ImGui::SameLine();
   if (ImGui::RadioButton("Scale", m_operation == Operation::Scale)) m_operation = Operation::Scale;
   ImGui::SameLine();
   if (m_operation != Operation::Scale) {
      ImGui::Checkbox("World axes", &m_worldSpace);
   } else {
      ImGui::TextUnformatted("Local axes");
   }
   ImGui::EndDisabled();
}

void TransformManipulator::Cancel()
{
   if (m_using) {
      if (auto actor = m_dragActor.Lock()) {
         if (auto transform = actor->GetComponent<BIEngine::TransformComponent>(BIEngine::TransformComponent::g_CompId).Lock()) {
            transform->SetLocalTransformMatrix(m_startLocal);
         }
      }
      m_waitForRelease = ImGui::IsMouseDown(ImGuiMouseButton_Left);
   }
   m_using = false;
   m_over = false;
   m_dragActor.Reset();
   ImGuizmo::Enable(false);
}

void TransformManipulator::Draw(const BIEngine::SharedPtr<BIEngine::Actor>& actor, const glm::mat4& view,
                          const glm::mat4& projection, const BIEngine::Rect& viewport, bool allowInteraction)
{
   m_drawn = true;
   allowInteraction = allowInteraction && !ImGui::GetIO().AppFocusLost;
   if (m_using && (m_dragActor.Lock().Get() != actor.Get() || !allowInteraction ||
                   ImGui::IsKeyPressed(ImGuiKey_Escape, false))) {
      Cancel();
      return;
   }

   const float viewportWidth = viewport.GetWidth();
   const float viewportHeight = viewport.GetHeight();

   auto transform = actor ? actor->GetComponent<BIEngine::TransformComponent>(BIEngine::TransformComponent::g_CompId).Lock() : nullptr;
   if (!transform || viewportWidth <= 0.0f || viewportHeight <= 0.0f) {
      Cancel();
      return;
   }
   // Singular transforms cannot be manipulated or converted through a parent inverse.
   const float determinant = glm::determinant(transform->GetWorldTransformMatrix());
   if (!std::isfinite(determinant) || std::abs(determinant) < 1e-8f) {
      Cancel();
      return;
   }

   ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
   ImGuizmo::SetRect(viewport.GetMin().x, viewport.GetMin().y, viewportWidth, viewportHeight);
   ImGuizmo::SetOrthographic(std::abs(projection[3][3]) > 0.5f);
   ImGuizmo::Enable(allowInteraction && !m_waitForRelease && (m_using || !ImGui::IsMouseDown(ImGuiMouseButton_Right)));

   const auto operation = m_operation == Operation::Move ? ImGuizmo::TRANSLATE :
                          m_operation == Operation::Rotate ? ImGuizmo::ROTATE : ImGuizmo::SCALE;
   const auto mode = m_worldSpace && m_operation != Operation::Scale ? ImGuizmo::WORLD : ImGuizmo::LOCAL;
   const glm::mat4 startLocal = transform->GetLocalTransformMatrix();
   const glm::mat4 startWorld = transform->GetWorldTransformMatrix();
   glm::mat4 world = startWorld;
   const bool wasUsing = m_using;
   ImGui::GetWindowDrawList()->PushClipRect(ImVec2(viewport.GetMin().x, viewport.GetMin().y),
      ImVec2(viewport.GetMax().x, viewport.GetMax().y), true);
   ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(projection), operation, mode, glm::value_ptr(world));
   ImGui::GetWindowDrawList()->PopClipRect();
   m_using = ImGuizmo::IsUsing();
   m_over = allowInteraction && !m_waitForRelease && ImGuizmo::IsOver();

   if (m_using && !wasUsing) {
      m_startLocal = startLocal;
      m_dragActor = actor;
   }
   // ImGuizmo 1.83 may return false for identical mouse deltas on consecutive
   // drags even though it wrote a new matrix. Compare the actual result instead.
   if (world != startWorld && (m_using || wasUsing)) {
      transform->SetWorldTransformMatrix(world);
   }
   if (wasUsing && !m_using) {
      m_dragActor.Reset();
   }
}

void TransformManipulator::EndFrame()
{
   // A collapsed/hidden viewport ends the drag just like losing focus.
   if (!m_drawn) {
      Cancel();
   }
}

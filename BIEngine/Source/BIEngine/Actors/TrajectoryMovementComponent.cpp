#include "TrajectoryMovementComponent.h"

#include <glm/gtx/matrix_decompose.hpp>

#include "Actor.h"
#include "Physics3DComponent.h"
#include "TransformComponent.h"

namespace BIEngine {

const ComponentId TrajectoryMovementComponent::g_CompId = "TrajectoryMovementComponent";

bool TrajectoryMovementComponent::Init(tinyxml2::XMLElement* data)
{
   return data != nullptr;
}

tinyxml2::XMLElement* TrajectoryMovementComponent::GenerateXml(tinyxml2::XMLDocument* document)
{
   return document->NewElement(g_CompId.CStr());
}

bool TrajectoryMovementComponent::Play(SharedPtr<const Trajectory> trajectory, float rate, bool looped)
{
   TrajectoryPlayer player;
   player.SetTrajectory(trajectory);
   TrajectoryPlaybackState state;
   state.rate = rate;
   state.looped = looped;
   state.playing = true;
   if (!player.SetState(state)) {
      return false;
   }
   EndPlayback(TrajectoryEndReason::Replaced);
   m_player = player;
   m_playbackActive = true;
   EventManager::Get()->TriggerEvent(MakeShared<EvtData_Trajectory_Started>(GetOwner()->GetId(), trajectory));
   return true;
}

void TrajectoryMovementComponent::EndPlayback(TrajectoryEndReason reason)
{
   if (!m_playbackActive) {
      return;
   }
   m_playbackActive = false;
   EventManager::Get()->TriggerEvent(MakeShared<EvtData_Trajectory_Ended>(GetOwner()->GetId(), m_player.GetTrajectory(), reason));
}

bool TrajectoryMovementComponent::SetPlaybackState(const TrajectoryPlaybackState& state)
{
   if (!m_player.SetState(state)) {
      return false;
   }
   m_playbackActive = state.looped || state.time < m_player.GetTrajectory()->GetDuration();
   return true;
}

bool TrajectoryMovementComponent::Resume()
{
   if (!m_playbackActive) {
      return false;
   }
   auto state = m_player.GetState();
   state.playing = true;
   return m_player.SetState(state);
}

void TrajectoryMovementComponent::Pause()
{
   auto state = m_player.GetState();
   state.playing = false;
   m_player.SetState(state);
}

void TrajectoryMovementComponent::Stop()
{
   EndPlayback(TrajectoryEndReason::Stopped);
   m_player.SetTrajectory(nullptr);
}

void TrajectoryMovementComponent::OnFixedUpdate(float dt)
{
   if (!m_playbackActive || !m_player.GetState().playing) {
      return;
   }
   auto transform = GetOwner()->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();
   auto physics = GetOwner()->GetComponent<Physics3DComponent>(Physics3DComponent::g_CompId).Lock();
   if (!transform || (physics && physics->GetBodyType() != IGamePhysics3D::BodyType::KINEMATIC)) {
      return;
   }
   glm::vec3 scale;
   glm::quat orientation;
   glm::vec3 position;
   glm::vec3 skew;
   glm::vec4 perspective;
   if (!glm::decompose(transform->GetWorldTransformMatrix(), scale, orientation, position, skew, perspective)) {
      return;
   }
   orientation = glm::normalize(orientation);
   const auto previousState = m_player.GetState();
   TrajectoryTransform delta;
   if (!m_player.Advance(dt, delta)) {
      return;
   }
   const auto displacement = orientation * delta.position;
   const auto nextOrientation = glm::normalize(orientation * delta.rotation);
   if (physics) {
      const auto rotation = glm::degrees(glm::eulerAngles(nextOrientation));
      if (!physics->Translate(displacement, rotation)) {
         m_player.SetState(previousState);
         return;
      }
   } else {
      // Rotate the existing basis to preserve scale and shear inherited from parents.
      auto world = glm::mat4_cast(nextOrientation * glm::conjugate(orientation)) * transform->GetWorldTransformMatrix();
      world[3] = glm::vec4(position + displacement, 1.0f);
      transform->SetWorldTransformMatrix(world);
   }
   if (!m_player.GetState().playing) {
      EndPlayback(TrajectoryEndReason::Completed);
   }
}

} // namespace BIEngine

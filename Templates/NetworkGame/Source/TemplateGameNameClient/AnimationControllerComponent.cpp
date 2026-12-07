#include "AnimationControllerComponent.h"

#include <cmath>

#include "BIEngine/Actors/Actor.h"
#include "BIEngine/Actors/AnimationComponent.h"
#include "BIEngine/ProcessManager/ProcessManager.h"
#include "../TemplateGameName/Locomotion/LocomotionInfoComponent.h"

const BIEngine::ComponentId AnimationControllerComponent::g_CompId = "AnimationControllerComponent";

namespace {
class MovementAnimationProcess : public BIEngine::Process {
public:
   explicit MovementAnimationProcess(BIEngine::Actor* actor)
      : m_animation(actor->GetComponent<BIEngine::AnimationComponent>(BIEngine::AnimationComponent::g_CompId)),
        m_locomotion(actor->GetComponent<LocomotionInfoComponent>(LocomotionInfoComponent::g_CompId))
   {
   }

   void OnUpdate(float) override
   {
      auto animation = m_animation.Lock();
      auto locomotion = m_locomotion.Lock();
      if (!animation || !locomotion) {
         Succeed();
         return;
      }

      const auto& velocity = locomotion->GetCurrentVel();
      const glm::vec2 planarVelocity(velocity.x, velocity.z);
      const float speed = glm::length(planarVelocity);
      const float yaw = glm::radians(locomotion->GetCurrentOrientation());
      const glm::vec2 forward(std::cos(yaw), -std::sin(yaw));
      const glm::vec2 right(-forward.y, forward.x);
      const float angle = speed > 0.0f ? glm::degrees(std::atan2(glm::dot(planarVelocity, right), glm::dot(planarVelocity, forward))) : 0.0f;
      static const BIEngine::String Speed = "Speed";
      static const BIEngine::String MoveAngle = "MoveAngle";
      animation->SetGraphFloat(Speed, speed);
      animation->SetGraphFloat(MoveAngle, angle);
   }

private:
   BIEngine::WeakPtr<BIEngine::AnimationComponent> m_animation;
   BIEngine::WeakPtr<LocomotionInfoComponent> m_locomotion;
};
}

bool AnimationControllerComponent::Init(tinyxml2::XMLElement* data)
{
   return data != nullptr;
}

tinyxml2::XMLElement* AnimationControllerComponent::GenerateXml(tinyxml2::XMLDocument* doc)
{
   return doc->NewElement(g_CompId.CStr());
}

void AnimationControllerComponent::Activate()
{
   auto process = BIEngine::MakeShared<MovementAnimationProcess>(GetOwner());
   m_pUpdateAnimProcess = BIEngine::ProcessManager::Get()->AttachProcess(process);
}

void AnimationControllerComponent::Deactivate()
{
   if (auto process = m_pUpdateAnimProcess.Lock()) {
      process->Succeed();
   }
}

#pragma once

#include "BIEngine/Actors/Actor.h"
#include "BIEngine/Actors/AnimationComponent.h"
#include "../TemplateGameName/Combat/CombatStateComponent.h"
#include "../TemplateGameName/Combat/HealthStateComponent.h"

class CombatAnimationComponent : public BIEngine::ActorComponent {
public:
   inline static const BIEngine::ComponentId g_CompId = "CombatAnimationComponent";

   BIEngine::ComponentId GetComponentId() const override { return g_CompId; }
   bool Init(tinyxml2::XMLElement* data) override { return data != nullptr; }
   tinyxml2::XMLElement* GenerateXml(tinyxml2::XMLDocument* doc) override { return doc->NewElement(g_CompId.CStr()); }

   void Activate() override
   {
      m_animation = GetOwner()->GetComponent<BIEngine::AnimationComponent>(BIEngine::AnimationComponent::g_CompId);
      m_combat = GetOwner()->GetComponent<CombatStateComponent>(CombatStateComponent::g_CompId);
      m_health = GetOwner()->GetComponent<HealthStateComponent>(HealthStateComponent::g_CompId);
   }

   void OnUpdate(const BIEngine::GameTimer&) override
   {
      auto animation = m_animation.Lock();
      if (!animation) {
         return;
      }
      if (auto combat = m_combat.Lock()) {
         static const BIEngine::String Attacking = "Attacking";
         animation->SetGraphFloat(Attacking, combat->IsAttackInProgress() ? 1.0f : 0.0f);
      }
      if (auto health = m_health.Lock()) {
         static const BIEngine::String Dead = "Dead";
         animation->SetGraphFloat(Dead, health->IsDead() ? 1.0f : 0.0f);
      }
   }

private:
   BIEngine::WeakPtr<BIEngine::AnimationComponent> m_animation;
   BIEngine::WeakPtr<CombatStateComponent> m_combat;
   BIEngine::WeakPtr<HealthStateComponent> m_health;
};

static BIEngine::UniquePtr<BIEngine::ActorComponent> CreateCombatAnimationComponent()
{
   return BIEngine::MakeUnique<CombatAnimationComponent>();
}

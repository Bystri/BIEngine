#include "Animator.h"

#include "AnimationPose.h"
#include "AnimationBlender.h"
#include "AnimationSampler.h"
#include "../Actors/TransformComponent.h"

namespace BIEngine {

Animator::Animator(Actor* pRoot)
   : m_pRoot(pRoot)
{
}

float Animator::GetMainTime() const
{
   return m_pMainSampler ? m_pMainSampler->GetTimeSeconds() : 0.0f;
}

float Animator::GetSourceTime() const
{
   return m_pSecondarySampler ? m_pSecondarySampler->GetTimeSeconds() : -1.0f;
}

void Animator::Update(float dt)
{
   if (!m_pMainSampler) {
      return;
   }
   AnimationPose mainPose;
   m_pMainSampler->CalculatePoseForActor(m_pRoot, mainPose, dt);
   if (!m_blendedPose) {
      CalculateActorTransform(mainPose, m_pRoot);
      return;
   }
   m_blendTime += dt;
   if (m_blendTime >= m_blendDuration) {
      m_pSecondarySampler.Reset();
      m_interruptedPose.Reset();
      m_blendedPose.Reset();
      CalculateActorTransform(mainPose, m_pRoot);
      return;
   }
   AnimationPose secondaryPose;
   if (m_pSecondarySampler) {
      m_pSecondarySampler->CalculatePoseForActor(m_pRoot, secondaryPose, dt);
   }
   AnimationBlender blender;
   m_blendedPose->Clear();
   blender.BlendPoses(m_pRoot, mainPose, m_interruptedPose ? *m_interruptedPose : secondaryPose,
      m_blendTime / m_blendDuration, *m_blendedPose);
   CalculateActorTransform(*m_blendedPose, m_pRoot);
}

void Animator::PlayAnimation(SharedPtr<Animation> pAnimation)
{
   constexpr float DefaultBlendSeconds = 0.5f;
   PlayAnimation(pAnimation, DefaultBlendSeconds);
}

void Animator::PlayAnimation(SharedPtr<Animation> pAnimation, float blendSeconds)
{
   if (pAnimation && m_pMainSampler && blendSeconds > 0.0f) {
      // When interrupted, start from the pose actually displayed on the previous update.
      if (m_blendedPose && m_blendTime > 0.0f) {
         m_interruptedPose = m_blendedPose;
         m_pSecondarySampler = nullptr;
      } else if (!m_blendedPose) {
         m_pSecondarySampler = m_pMainSampler;
      }
      m_blendedPose = MakeShared<AnimationPose>();
   } else {
      m_pSecondarySampler = nullptr;
      m_interruptedPose = nullptr;
      m_blendedPose = nullptr;
   }
   m_blendTime = 0.0f;
   m_blendDuration = blendSeconds;
   m_pMainSampler = pAnimation ? MakeShared<AnimationSampler>(pAnimation) : nullptr;
}

void Animator::CalculateActorTransform(const AnimationPose& pose, Actor* pActor)
{
   const AnimationPoseBoneTranformInfo* const boneTransformInfo = pose.GetBoneTranfromInfo(pActor->GetName());

   if (boneTransformInfo) {
      SharedPtr<TransformComponent> pTransformComponent = pActor->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();

      glm::mat4 blendedTransform = glm::translate(glm::mat4(1.0f), boneTransformInfo->GetPos());
      blendedTransform *= glm::mat4(glm::normalize(boneTransformInfo->GetOrientation()));
      blendedTransform *= glm::scale(glm::mat4(1.0f), boneTransformInfo->GetScale());

      pTransformComponent->SetLocalTransformMatrix(blendedTransform);
   }

   for (const auto& child : pActor->GetChildren()) {
      CalculateActorTransform(pose, child.Get());
   }
}

} // namespace BIEngine

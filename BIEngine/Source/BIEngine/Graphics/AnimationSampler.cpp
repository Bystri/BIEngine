#include "AnimationSampler.h"

#include <cmath>

namespace BIEngine {

void AnimationSampler::CalculatePoseForActor(Actor* pRoot, AnimationPose& pose, float dt)
{
   const float duration = m_pCurrentAnimation ? m_pCurrentAnimation->GetDurationSeconds() : 0.0f;
   m_currentTimeSeconds += dt;
   if (duration > 0.0f && m_pCurrentAnimation->IsLooped() && (m_currentTimeSeconds >= duration || m_currentTimeSeconds < 0.0f)) {
      m_currentTimeSeconds = std::fmod(m_currentTimeSeconds, duration);
      if (m_currentTimeSeconds < 0.0f) {
         m_currentTimeSeconds += duration;
      }
   } else {
      m_currentTimeSeconds = glm::clamp(m_currentTimeSeconds, 0.0f, duration);
   }

   SamplePoseAtTime(pRoot, pose, m_currentTimeSeconds);
}

void AnimationSampler::SamplePoseAtTime(const Actor* pRoot, AnimationPose& pose, float timeSeconds) const
{
   pose.Clear();
   if (!m_pCurrentAnimation || !pRoot) {
      return;
   }

   const float duration = m_pCurrentAnimation->GetDurationSeconds();
   float timeTicks = 0.0f;
   if (duration > 0.0f && timeSeconds > 0.0f) {
      timeTicks = timeSeconds >= duration ? m_pCurrentAnimation->GetDuration() : timeSeconds * m_pCurrentAnimation->GetTicksPerSecond();
   }
   CalculateAnimationPose(pose, pRoot, timeTicks);
}

void AnimationSampler::CalculateAnimationPose(AnimationPose& pose, const Actor* pActor, float timeTicks) const
{
   BoneAnimChannel* const boneChannel = m_pCurrentAnimation->FindBoneChannel(pActor->GetName());

   if (boneChannel) {
      const BoneAnimTranformInfo boneTransformInfo = boneChannel->GetTransformAtTime(timeTicks);

      pose.SetBonePosition(pActor->GetName(), boneTransformInfo.GetPos());
      pose.SetBoneOrientation(pActor->GetName(), boneTransformInfo.GetOrientation());
      pose.SetBoneScale(pActor->GetName(), boneTransformInfo.GetScale());
   }

   for (const auto& child : pActor->GetChildren()) {
      CalculateAnimationPose(pose, child.Get(), timeTicks);
   }
}

} // namespace BIEngine

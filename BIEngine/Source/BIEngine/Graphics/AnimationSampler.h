#pragma once

#include "Animation.h"
#include "AnimationPose.h"
#include "../Actors/Actor.h"
#include "../StdLib/SharedPtr.h"

namespace BIEngine {

class AnimationSampler {
public:
   AnimationSampler(SharedPtr<Animation> pCurrentAnimation)
      : m_pCurrentAnimation(pCurrentAnimation)
   {
   }

   void CalculatePoseForActor(Actor* pRoot, AnimationPose& pose, float dt);

   float GetTimeSeconds() const { return m_currentTimeSeconds; }

   // Replaces pose at a clip-local time, clamped to include both endpoints.
   // Sampling does not change the playback clock, even for looping clips.
   void SamplePoseAtTime(const Actor* pRoot, AnimationPose& pose, float timeSeconds) const;

private:
   void CalculateAnimationPose(AnimationPose& pose, const Actor* pActor, float timeTicks) const;

private:
   SharedPtr<Animation> m_pCurrentAnimation;
   float m_currentTimeSeconds = 0.0f;
};

} // namespace BIEngine

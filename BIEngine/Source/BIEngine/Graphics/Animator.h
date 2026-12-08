#pragma once

#include "Animation.h"
#include "../Actors/Actor.h"
#include "../Utilities/GameTimer.h"

namespace BIEngine {

class SkeletalModel;
class AnimationPose;
class AnimationSampler;

class Animator {
public:
   Animator(Actor* pRoot);

   void Update(float dt);
   void PlayAnimation(SharedPtr<Animation> pAnimation);
   void PlayAnimation(SharedPtr<Animation> pAnimation, float blendSeconds);

   // A negative source time denotes a frozen composite pose or no source sampler.
   float GetMainTime() const;
   float GetSourceTime() const;
   bool IsBlending() const { return static_cast<bool>(m_blendedPose); }
   bool HasFrozenSource() const { return static_cast<bool>(m_interruptedPose); }
   float GetMainWeight() const { return IsBlending() ? m_blendTime / m_blendDuration : 1.0f; }

   static void CalculateActorTransform(const AnimationPose& pose, Actor* pActor);

private:
   Actor* m_pRoot = nullptr;

   SharedPtr<AnimationSampler> m_pMainSampler = nullptr;
   SharedPtr<AnimationSampler> m_pSecondarySampler = nullptr;

   SharedPtr<AnimationPose> m_interruptedPose;
   SharedPtr<AnimationPose> m_blendedPose;
   float m_blendTime = 0.0f;
   float m_blendDuration = 0.0f;
};

} // namespace BIEngine

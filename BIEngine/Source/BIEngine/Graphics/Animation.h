#pragma once

#include <glm/glm.hpp>

#include "../StdLib/String.h"
#include "../StdLib/DynamicArray.h"
#include "BoneAnimChannel.h"

namespace BIEngine {

class Animation {
public:
   Animation(float duration, int ticksPerSecond, DynamicArray<BoneAnimChannel> boneChannels, bool isLooped = false)
      : m_duration(duration), m_ticksPerSecond(ticksPerSecond), m_boneChannels(std::move(boneChannels)), m_isLooped(isLooped)
   {
   }

   BoneAnimChannel* FindBoneChannel(const String& boneName);
   const DynamicArray<BoneAnimChannel>& GetBoneChannels() const { return m_boneChannels; }

   float GetTicksPerSecond() const { return m_ticksPerSecond; }

   float GetDuration() const { return m_duration; }

   float GetDurationSeconds() const { return m_ticksPerSecond > 0 && m_duration > 0.0f ? m_duration / m_ticksPerSecond : 0.0f; }

   bool IsLooped() const { return m_isLooped; }

private:
   float m_duration;
   int m_ticksPerSecond;
   DynamicArray<BoneAnimChannel> m_boneChannels;
   bool m_isLooped;
};

} // namespace BIEngine

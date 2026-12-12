#pragma once

#include <cstdint>
#include <glm/gtc/quaternion.hpp>

#include "../ResourceCache/ResCache.h"

namespace BIEngine {

struct TrajectoryTransform {
   glm::vec3 position = glm::vec3(0.0f);
   glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
};

struct TrajectoryKey {
   double time = 0.0;
   TrajectoryTransform transform;
};

// Immutable local-space rigid motion. Times are seconds, positions are metres.
class Trajectory : public IResourceExtraData {
public:
   static SharedPtr<Trajectory> Create(const DynamicArray<TrajectoryKey>& keys);
   String ToString() override { return "Trajectory"; }
   double GetDuration() const { return m_keys.Back().time; }
   TrajectoryTransform Sample(double time) const;
   // Returns motion in the frame at fromTime. Loop boundaries accumulate full rigid transforms.
   bool GetDelta(double fromTime, double toTime, bool looped, TrajectoryTransform& delta) const;

private:
   explicit Trajectory(const DynamicArray<TrajectoryKey>& keys) : m_keys(keys) {}
   TrajectoryTransform SampleUnwrapped(double time, bool looped) const;
   DynamicArray<TrajectoryKey> m_keys;
};

} // namespace BIEngine

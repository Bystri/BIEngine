#include "Trajectory.h"

#include <cmath>
#include <limits>

namespace BIEngine {
namespace {

bool IsFinite(const TrajectoryTransform& transform)
{
   return std::isfinite(transform.position.x) && std::isfinite(transform.position.y) && std::isfinite(transform.position.z)
       && std::isfinite(transform.rotation.w) && std::isfinite(transform.rotation.x)
       && std::isfinite(transform.rotation.y) && std::isfinite(transform.rotation.z);
}

TrajectoryTransform Compose(const TrajectoryTransform& a, const TrajectoryTransform& b)
{
   return {a.position + a.rotation * b.position, glm::normalize(a.rotation * b.rotation)};
}

TrajectoryTransform Inverse(const TrajectoryTransform& value)
{
   const auto rotation = glm::conjugate(value.rotation);
   return {rotation * -value.position, rotation};
}

TrajectoryTransform Power(TrajectoryTransform value, uint32_t count)
{
   TrajectoryTransform result;
   while (count > 0) {
      if ((count & 1) != 0) {
         result = Compose(result, value);
      }
      count >>= 1;
      if (count > 0) {
         value = Compose(value, value);
      }
   }
   return result;
}

} // namespace

SharedPtr<Trajectory> Trajectory::Create(const DynamicArray<TrajectoryKey>& keys)
{
   constexpr uint32_t minimumKeyCount = 2;
   if (keys.Size() < minimumKeyCount || keys.Front().time != 0.0) {
      return nullptr;
   }
   double previousTime = -1.0;
   for (const auto& key : keys) {
      const float rotationLengthSquared = glm::dot(key.transform.rotation, key.transform.rotation);
      if (!std::isfinite(key.time) || key.time <= previousTime || !IsFinite(key.transform)
          || !std::isfinite(rotationLengthSquared) || rotationLengthSquared <= 0.0f) {
         return nullptr;
      }
      previousTime = key.time;
   }
   SharedPtr<Trajectory> result(new Trajectory(keys));
   for (auto& key : result->m_keys) {
      key.transform.rotation = glm::normalize(key.transform.rotation);
   }
   return result;
}

TrajectoryTransform Trajectory::Sample(double time) const
{
   if (!std::isfinite(time) || time <= 0.0) {
      return m_keys.Front().transform;
   }
   if (time >= GetDuration()) {
      return m_keys.Back().transform;
   }
   uint64_t begin = 0;
   uint64_t end = m_keys.Size() - 1;
   while (end - begin > 1) {
      const uint64_t middle = begin + (end - begin) / 2;
      if (m_keys[middle].time <= time) {
         begin = middle;
      } else {
         end = middle;
      }
   }
   const auto& a = m_keys[begin];
   const auto& b = m_keys[end];
   const float alpha = static_cast<float>((time - a.time) / (b.time - a.time));
   return {glm::mix(a.transform.position, b.transform.position, alpha),
           glm::normalize(glm::slerp(a.transform.rotation, b.transform.rotation, alpha))};
}

TrajectoryTransform Trajectory::SampleUnwrapped(double time, bool looped) const
{
   const auto originInverse = Inverse(m_keys.Front().transform);
   if (!looped) {
      return Compose(originInverse, Sample(time));
   }
   const double cycles = std::floor(time / GetDuration());
   const auto cycle = Compose(originInverse, m_keys.Back().transform);
   const auto partial = Compose(originInverse, Sample(std::fmod(time, GetDuration())));
   return Compose(Power(cycle, static_cast<uint32_t>(cycles)), partial);
}

bool Trajectory::GetDelta(double fromTime, double toTime, bool looped, TrajectoryTransform& delta) const
{
   constexpr double maximumCycles = static_cast<double>(std::numeric_limits<uint32_t>::max());
   if (!std::isfinite(fromTime) || !std::isfinite(toTime) || fromTime < 0.0 || toTime < fromTime
       || (looped && std::floor(toTime / GetDuration()) > maximumCycles)) {
      return false;
   }
   const auto result = Compose(Inverse(SampleUnwrapped(fromTime, looped)), SampleUnwrapped(toTime, looped));
   if (!IsFinite(result)) {
      return false;
   }
   delta = result;
   return true;
}

} // namespace BIEngine

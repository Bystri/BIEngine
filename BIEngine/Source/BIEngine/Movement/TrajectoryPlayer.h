#pragma once

#include "Trajectory.h"

namespace BIEngine {

struct TrajectoryPlaybackState {
   double time = 0.0;
   float rate = 1.0f;
   bool looped = false;
   bool playing = false;
};

// No actor, rendering or network dependencies. The caller owns the simulation clock.
class TrajectoryPlayer {
public:
   void SetTrajectory(SharedPtr<const Trajectory> trajectory);
   SharedPtr<const Trajectory> GetTrajectory() const { return m_trajectory; }
   const TrajectoryPlaybackState& GetState() const { return m_state; }
   // Restoring time does not move the actor. Restore its transform separately in a snapshot.
   bool SetState(const TrajectoryPlaybackState& state);
   bool Advance(float dt, TrajectoryTransform& delta);

private:
   SharedPtr<const Trajectory> m_trajectory;
   TrajectoryPlaybackState m_state;
};

} // namespace BIEngine

#include "TrajectoryPlayer.h"

#include <cmath>

namespace BIEngine {

void TrajectoryPlayer::SetTrajectory(SharedPtr<const Trajectory> trajectory)
{
   m_trajectory = trajectory;
   m_state = TrajectoryPlaybackState{};
}

bool TrajectoryPlayer::SetState(const TrajectoryPlaybackState& state)
{
   TrajectoryTransform unused;
   if (!m_trajectory || !std::isfinite(state.rate) || state.rate <= 0.0f
       || (!state.looped && state.time > m_trajectory->GetDuration())
       || !m_trajectory->GetDelta(state.time, state.time, state.looped, unused)) {
      return false;
   }
   m_state = state;
   if (!m_state.looped && m_state.time == m_trajectory->GetDuration()) {
      m_state.playing = false;
   }
   return true;
}

bool TrajectoryPlayer::Advance(float dt, TrajectoryTransform& delta)
{
   if (!m_trajectory || !m_state.playing || !std::isfinite(dt) || dt <= 0.0f) {
      return false;
   }
   double nextTime = m_state.time + static_cast<double>(dt) * m_state.rate;
   if (!std::isfinite(nextTime)) {
      return false;
   }
   if (!m_state.looped && nextTime > m_trajectory->GetDuration()) {
      nextTime = m_trajectory->GetDuration();
   }
   if (!m_trajectory->GetDelta(m_state.time, nextTime, m_state.looped, delta)) {
      return false;
   }
   m_state.time = nextTime;
   if (!m_state.looped && nextTime == m_trajectory->GetDuration()) {
      m_state.playing = false;
   }
   return true;
}

} // namespace BIEngine

#pragma once

#include "Trajectory.h"
#include "../Actors/Actor.h"
#include "../EventManager/EventManager.h"

namespace BIEngine {

enum class TrajectoryEndReason {
   Completed,
   Stopped,
   Replaced
};
class EvtData_Trajectory_Started : public BaseEventData {
public:
   static constexpr EventType sk_EventType = 0xe7d2c681;
   EvtData_Trajectory_Started(ActorId actorId, SharedPtr<const Trajectory> trajectory)
      : m_actorId(actorId), m_trajectory(trajectory) {}
   const EventType& GetEventType() const override { return sk_EventType; }
   const char* GetName() const override { return "EvtData_Trajectory_Started"; }
   ActorId GetActorId() const { return m_actorId; }
   SharedPtr<const Trajectory> GetTrajectory() const { return m_trajectory; }

private:
   ActorId m_actorId;
   SharedPtr<const Trajectory> m_trajectory;
};

class EvtData_Trajectory_Ended : public BaseEventData {
public:
   static constexpr EventType sk_EventType = 0xa184fd32;
   EvtData_Trajectory_Ended(ActorId actorId, SharedPtr<const Trajectory> trajectory, TrajectoryEndReason reason)
      : m_actorId(actorId), m_trajectory(trajectory), m_reason(reason) {}
   const EventType& GetEventType() const override { return sk_EventType; }
   const char* GetName() const override { return "EvtData_Trajectory_Ended"; }
   ActorId GetActorId() const { return m_actorId; }
   SharedPtr<const Trajectory> GetTrajectory() const { return m_trajectory; }
   TrajectoryEndReason GetReason() const { return m_reason; }

private:
   ActorId m_actorId;
   SharedPtr<const Trajectory> m_trajectory;
   TrajectoryEndReason m_reason;
};

} // namespace BIEngine

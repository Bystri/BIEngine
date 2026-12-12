#pragma once

#include "ActorComponent.h"
#include "../Movement/TrajectoryPlayer.h"
#include "../Movement/TrajectoryEvents.h"
#include "../StdLib/UniquePtr.h"

namespace BIEngine {

class TrajectoryMovementComponent : public ActorComponent {
public:
   static const ComponentId g_CompId;
   ComponentId GetComponentId() const override { return g_CompId; }
   bool Init(tinyxml2::XMLElement* data) override;
   tinyxml2::XMLElement* GenerateXml(tinyxml2::XMLDocument* document) override;
   void Deactivate() override { Stop(); }
   void OnFixedUpdate(float dt) override;

   // Accepts resource-backed or programmatically constructed trajectories and starts at time zero.
   bool Play(SharedPtr<const Trajectory> trajectory, float rate = 1.0f, bool looped = false);
   void Pause();
   bool Resume();
   void Stop();
   const TrajectoryPlaybackState& GetPlaybackState() const { return m_player.GetState(); }
   // Adjusts the current playback clock without starting or stopping a playback.
   bool SetPlaybackState(const TrajectoryPlaybackState& state);
   SharedPtr<const Trajectory> GetTrajectory() const { return m_player.GetTrajectory(); }

private:
   void EndPlayback(TrajectoryEndReason reason);
   TrajectoryPlayer m_player;
   bool m_playbackActive = false;
};

inline UniquePtr<ActorComponent> CreateTrajectoryMovementComponent()
{
   return MakeUnique<TrajectoryMovementComponent>();
}

} // namespace BIEngine

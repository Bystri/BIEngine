#pragma once

#include <cstdint>

#include "BIEngine/Actors/ActorComponent.h"
#include "BIEngine/StdLib/UniquePtr.h"

class PlayerComponent : public BIEngine::ActorComponent {
public:
   static const BIEngine::ComponentId g_CompId;

   BIEngine::ComponentId GetComponentId() const override { return g_CompId; }
   bool Init(tinyxml2::XMLElement* pData) override;
   tinyxml2::XMLElement* GenerateXml(tinyxml2::XMLDocument* pDoc) override;

   void SetPlayerId(uint32_t playerId) { m_playerId = playerId; }
   uint32_t GetPlayerId() const { return m_playerId; }

private:
   static constexpr uint32_t UnassignedPlayerId = 0xffff;
   uint32_t m_playerId = UnassignedPlayerId;
};

inline BIEngine::UniquePtr<BIEngine::ActorComponent> CreatePlayerComponent()
{
   return BIEngine::MakeUnique<PlayerComponent>();
}

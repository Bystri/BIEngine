#pragma once

#include "Actor.h"

namespace BIEngine {

class TagComponent final : public ActorComponent {
public:
   static const ComponentId g_CompId;

   ~TagComponent() override;

   ComponentId GetComponentId() const override { return g_CompId; }
   void Activate() override;
   void Deactivate() override;
   tinyxml2::XMLElement* GenerateXml(tinyxml2::XMLDocument* doc) override;

protected:
   bool Init(tinyxml2::XMLElement* data) override;

private:
   ActorId m_actorId = Actor::INVALID_ACTOR_ID;
   DynamicArray<String> m_tags;
};

} // namespace BIEngine

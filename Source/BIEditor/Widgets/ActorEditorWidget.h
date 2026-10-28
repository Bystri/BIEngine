#pragma once

#include <tinyxml2.h>
#include <imgui.h>

#include "../../BIEngine/StdLib/String.h"
#include "../../BIEngine/StdLib/HashMap.h"
#include "../../BIEngine/Actors/Actor.h"
#include "../../BIEngine/EngineCore/GameApp.h"

class ActorComponentEdit;

class ActorEditorWidget {
public:
   ActorEditorWidget();

   BIEngine::ActorId GetCurrentSelectedActorId() const { return m_selectedActorId; }
   BIEngine::ActorId GetHoveredActorId() const { return m_hoveredActorId; }

   void SetCurrentEditableActorId(BIEngine::ActorId actorId);
   void SetHoveredActorId(BIEngine::ActorId actorId) { m_hoveredActorId = actorId; }
   void Show();

private:
   BIEngine::ActorId m_selectedActorId = BIEngine::Actor::INVALID_ACTOR_ID;
   BIEngine::ActorId m_hoveredActorId = BIEngine::Actor::INVALID_ACTOR_ID;
   BIEngine::DynamicArray<ActorComponentEdit*> m_actorComponentEdits;

   BIEngine::HashMap<BIEngine::String, tinyxml2::XMLElement*> m_componentsSettings;
};

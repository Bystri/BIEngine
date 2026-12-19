#include "TagComponent.h"

#include "../EngineCore/GameLogic.h"

namespace BIEngine {

const ComponentId TagComponent::g_CompId = "TagComponent";

TagComponent::~TagComponent()
{
   Deactivate();
}

bool TagComponent::Init(tinyxml2::XMLElement* data)
{
   DynamicArray<String> tags;
   for (auto node = data->FirstChildElement("Tag"); node; node = node->NextSiblingElement("Tag")) {
      const char* name = node->Attribute("name");
      if (!name || !*name) {
         return false;
      }
      tags.PushBack(name);
   }
   if (tags.Empty()) {
      return false;
   }

   // ModifyActor can replace the XML while the actor is active.
   const bool active = m_actorId != Actor::INVALID_ACTOR_ID;
   Deactivate();
   m_tags = std::move(tags);
   if (active) {
      Activate();
   }
   return true;
}

void TagComponent::Activate()
{
   if (!g_pGameLogic || m_actorId != Actor::INVALID_ACTOR_ID) {
      return;
   }
   auto actor = GetOwner()->SharedFromThis();
   m_actorId = actor->GetId();
   for (const auto& tag : m_tags) {
      g_pGameLogic->GetTagManager().AddTag(actor, tag);
   }
}

void TagComponent::Deactivate()
{
   if (g_pGameLogic && m_actorId != Actor::INVALID_ACTOR_ID) {
      for (const auto& tag : m_tags) {
         g_pGameLogic->GetTagManager().RemoveTag(m_actorId, tag);
      }
   }
   m_actorId = Actor::INVALID_ACTOR_ID;
}

tinyxml2::XMLElement* TagComponent::GenerateXml(tinyxml2::XMLDocument* doc)
{
   auto root = doc->NewElement(g_CompId.CStr());
   for (const auto& tag : m_tags) {
      auto node = doc->NewElement("Tag");
      node->SetAttribute("name", tag.CStr());
      root->InsertEndChild(node);
   }
   return root;
}

} // namespace BIEngine

#include "TagManager.h"

namespace BIEngine {

void TagManager::AddTag(const SharedPtr<Actor>& actor, const String& tag)
{
   if (actor && !tag.Empty()) {
      m_groups[tag].Insert(actor->GetId(), WeakPtr<Actor>(actor));
   }
}

void TagManager::RemoveTag(ActorId actorId, const String& tag)
{
   auto group = m_groups.Find(tag);
   if (group == m_groups.End()) {
      return;
   }

   group->second.Erase(actorId);
   if (group->second.Empty()) {
      m_groups.Erase(tag);
   }
}

const TagManager::TaggedActors& TagManager::GetTagged(const String& tag) const
{
   static const TaggedActors empty;
   auto group = m_groups.Find(tag);
   return group == m_groups.CEnd() ? empty : group->second;
}

} // namespace BIEngine

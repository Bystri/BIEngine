#pragma once

#include "Actor.h"

namespace BIEngine {

class TagManager {
public:
   using TaggedActors = HashMap<ActorId, WeakPtr<Actor>>;

   void AddTag(const SharedPtr<Actor>& actor, const String& tag);
   void RemoveTag(ActorId actorId, const String& tag);

   // The view is valid until the next change to the registry.
   const TaggedActors& GetTagged(const String& tag) const;

private:
   HashMap<String, TaggedActors> m_groups;
};

} // namespace BIEngine

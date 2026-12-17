#pragma once

#include <lua.h>
#include "../../Actors/Actor.h"

namespace BIEngine::ActorExports {

void Register(lua_State* state);
void PushActor(lua_State* state, const SharedPtr<Actor>& actor);

} // namespace BIEngine::ActorExports

#pragma once

#include <lua.h>
#include "../../Actors/Actor.h"

namespace BIEngine::ActorExports {

void Register(lua_State* state);
ActorId CheckActorId(lua_State* state, int32_t index);
void PushActor(lua_State* state, const SharedPtr<Actor>& actor);

} // namespace BIEngine::ActorExports

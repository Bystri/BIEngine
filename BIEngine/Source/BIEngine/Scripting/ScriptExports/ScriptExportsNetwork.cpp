#include "ScriptExportsNetwork.h"

#include <cmath>
#include <lualib.h>

#include "ScriptExportsActors.h"
#include "../../Actors/TransformComponent.h"
#include "../../Network/Replication/ReplicationObjectActor/ReplicationObjectActor.h"

namespace BIEngine::NetworkExports {
namespace {

constexpr int32_t DefinitionPathArgument = 1;
constexpr int32_t PositionArgument = 2;

int SpawnReplicatedActor(lua_State* state)
{
   size_t length = 0;
   const auto* path = luaL_checklstring(state, DefinitionPathArgument, &length);
   const auto* coordinates = luaL_checkvector(state, PositionArgument);
   const glm::vec3 position(coordinates[0], coordinates[1], coordinates[2]);
   if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z)) {
      lua_pushnil(state);
      return 1;
   }

   const auto actor = XmlReplicationObjectActor::Spawn(String(path, length));
   if (actor) {
      actor->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock()->SetPosition(position);
   }
   ActorExports::PushActor(state, actor);
   return 1;
}

} // namespace

void RegisterServer(lua_State* state)
{
   lua_pushcfunction(state, SpawnReplicatedActor, "spawnReplicatedActor");
   lua_setglobal(state, "spawnReplicatedActor");
}

} // namespace BIEngine::NetworkExports

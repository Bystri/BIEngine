#include "ScriptExportsActors.h"

#include <cmath>
#include <lualib.h>

#include "../../Actors/Physics3DComponent.h"
#include "../../Actors/TransformComponent.h"
#include "../../EngineCore/GameApp.h"
#include "../../EngineCore/GameLogic.h"

namespace BIEngine::ActorExports {
namespace {

constexpr char ActorType[] = "Actor";
constexpr char TransformType[] = "TransformComponent";
constexpr int32_t Self = 1;
constexpr int32_t PositionArgument = 2;

// Resolve the owner on every call so a script cannot keep a destroyed actor alive.
void PushHandle(lua_State* state, const char* type, ActorId id)
{
   auto* handle = static_cast<ActorId*>(lua_newuserdata(state, sizeof(ActorId)));
   *handle = id;
   luaL_getmetatable(state, type);
   lua_setmetatable(state, -2);
}

ActorId CheckHandle(lua_State* state, const char* type)
{
   return *static_cast<const ActorId*>(luaL_checkudata(state, Self, type));
}

SharedPtr<Actor> FindActor(ActorId id)
{
   return g_pApp && g_pApp->m_pGameLogic ? g_pApp->m_pGameLogic->GetActor(id) : nullptr;
}

SharedPtr<TransformComponent> GetTransform(const SharedPtr<Actor>& actor)
{
   return actor ? actor->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock() : nullptr;
}

int SetPosition(lua_State* state)
{
   const auto id = CheckHandle(state, TransformType);
   const auto* coordinates = luaL_checkvector(state, PositionArgument);
   const glm::vec3 position(coordinates[0], coordinates[1], coordinates[2]);
   const auto actor = FindActor(id);
   const auto transform = GetTransform(actor);
   if (!transform || !std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z)) {
      lua_pushboolean(state, false);
      return 1;
   }

   transform->SetPosition(position);
   if (actor->IsActivated() && actor->GetComponent<Physics3DComponent>(Physics3DComponent::g_CompId).Lock()) {
      g_pApp->m_pGameLogic->GetGamePhysics3D()->SetPosition(id, position);
   }
   lua_pushboolean(state, true);
   return 1;
}

void RegisterType(lua_State* state, const char* name, const luaL_Reg* methods)
{
   luaL_newmetatable(state, name);
   luaL_register(state, nullptr, methods);
   lua_pushvalue(state, -1);
   lua_setfield(state, -2, "__index");
   lua_pushstring(state, name);
   lua_setfield(state, -2, "__metatable");
   lua_setreadonly(state, -1, true);
   lua_pop(state, 1);
}

} // namespace

ActorId CheckActorId(lua_State* state, int32_t index)
{
   return *static_cast<const ActorId*>(luaL_checkudata(state, index, ActorType));
}

void PushActor(lua_State* state, const SharedPtr<Actor>& actor)
{
   if (actor) {
      PushHandle(state, ActorType, actor->GetId());
   } else {
      lua_pushnil(state);
   }
}

void Register(lua_State* state)
{
   static const luaL_Reg actorMethods[] = {
      {"getId", [](lua_State* state) {
         lua_pushunsigned(state, CheckHandle(state, ActorType));
         return 1;
      }},
      {"getTransform", [](lua_State* state) {
         const auto id = CheckHandle(state, ActorType);
         if (GetTransform(FindActor(id))) {
            PushHandle(state, TransformType, id);
         } else {
            lua_pushnil(state);
         }
         return 1;
      }},
      {nullptr, nullptr}
   };
   static const luaL_Reg transformMethods[] = {
      {"getPosition", [](lua_State* state) {
         const auto transform = GetTransform(FindActor(CheckHandle(state, TransformType)));
         if (transform) {
            const auto& position = transform->GetPosition();
            lua_pushvector(state, position.x, position.y, position.z);
         } else {
            lua_pushnil(state);
         }
         return 1;
      }},
      {"setPosition", SetPosition},
      {nullptr, nullptr}
   };
   RegisterType(state, ActorType, actorMethods);
   RegisterType(state, TransformType, transformMethods);
   lua_pushcfunction(state, [](lua_State* state) {
      PushActor(state, FindActor(luaL_checkunsigned(state, 1)));
      return 1;
   }, "getActor");
   lua_setglobal(state, "getActor");
}

} // namespace BIEngine::ActorExports

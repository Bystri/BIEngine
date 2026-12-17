#include "ScriptRuntime.h"
#include "ScriptExports/ScriptExportsActors.h"

#include <Luau/Compiler.h>
#include <lualib.h>
#include <string>

#include "../EventManager/Events.h"
#include "../EventManager/EventManager.h"
#include "../Actors/Actor.h"
#include "../Actors/NavAgentComponent.h"
#include "../Actors/TransformComponent.h"
#include "../EngineCore/GameApp.h"
#include "../EngineCore/GameLogic.h"
#include "../ResourceCache/ResCache.h"
#include "../Utilities/Logger.h"

namespace BIEngine {
namespace {

template <typename T>
SharedPtr<T> GetComponent(lua_State* state)
{
   const auto actor = g_pApp->m_pGameLogic->GetActor(luaL_checkunsigned(state, 1));
   if (!actor) {
      return {};
   }
   return actor->GetComponent<T>(T::g_CompId).Lock();
}

int PushVector(lua_State* state, const glm::vec3& value)
{
   lua_pushvector(state, value.x, value.y, value.z);
   return 1;
}

} // namespace

ScriptRuntime& ScriptRuntime::Get()
{
   static ScriptRuntime runtime;
   return runtime;
}

ScriptRuntime::ScriptRuntime()
   : m_state(luaL_newstate())
{
   luaL_openlibs(m_state);
   ActorExports::Register(m_state);
   Register("loadModule", [](lua_State* state) {
      auto& runtime = ScriptRuntime::Get();
      if (!runtime.PushModule(luaL_checkstring(state, 1), state)) {
         luaL_error(state, "failed to load module %s", lua_tostring(state, 1));
      }
      return 1;
   });
   Register("getPosition", [](lua_State* state) {
      const auto transform = GetComponent<TransformComponent>(state);
      return transform ? PushVector(state, transform->GetPosition()) : 0;
   });
   Register("getNavVelocity", [](lua_State* state) {
      const auto agent = GetComponent<NavAgentComponent>(state);
      return agent ? PushVector(state, agent->GetVelocity()) : 0;
   });
   Register("setDestination", [](lua_State* state) {
      const auto* pos = luaL_checkvector(state, 2);
      const auto agent = GetComponent<NavAgentComponent>(state);
      lua_pushboolean(state, agent && agent->SetDestination({pos[0], pos[1], pos[2]}));
      return 1;
   });
   Register("destroyActor", [](lua_State* state) {
      EventManager::Get()->QueueEvent(MakeShared<EvtData_Request_Destroy_Actor>(luaL_checkunsigned(state, 1)));
      return 0;
   });
}

ScriptRuntime::~ScriptRuntime()
{
   lua_close(m_state);
}

void ScriptRuntime::Register(const char* name, lua_CFunction function)
{
   lua_pushcfunction(m_state, function, name);
   lua_setglobal(m_state, name);
}

void ScriptRuntime::Update(float deltaTime)
{
   lua_getglobal(m_state, "updateTasks");
   lua_pushnumber(m_state, deltaTime);
   if (lua_pcall(m_state, 1, 0, 0) != LUA_OK) {
      const char* error = lua_tostring(m_state, -1);
      Logger::WriteLog(Logger::LogType::ERROR, "Luau scheduler: %s", error ? error : "unknown error");
      lua_pop(m_state, 1);
   }
}

bool ScriptRuntime::Execute(const String& path)
{
   return Run(m_state, path, 0);
}

bool ScriptRuntime::PushModule(const String& module, lua_State* thread)
{
   auto* state = thread ? thread : m_state;
   String path = "Scripts/";
   for (const char ch : module) {
      path += ch == '.' ? '/' : ch;
   }
   path += ".luau";
   return Run(state, path, 1) && CheckTable(state, path);
}

bool ScriptRuntime::PushComponentSource(const String& name, std::string_view source)
{
   return RunSource(m_state, name, source, 1) && CheckTable(m_state, name);
}

bool ScriptRuntime::CheckTable(lua_State* state, const String& path)
{
   if (!lua_istable(state, -1) || lua_getreadonly(state, -1)) {
      Logger::WriteLog(Logger::LogType::ERROR, "%s must return a writable table", path.CStr());
      lua_pop(state, 1);
      return false;
   }
   return true;
}

bool ScriptRuntime::Run(lua_State* state, const String& path, int32_t results)
{
   auto* cache = ResCache::Get();
   const auto resource = cache->HasResource(path) ? cache->GetHandle(path) : nullptr;
   if (!resource) {
      Logger::WriteLog(Logger::LogType::ERROR, "Missing Luau script %s", path.CStr());
      return false;
   }

   return RunSource(state, path, {resource->Buffer(), resource->Size()}, results);
}

bool ScriptRuntime::RunSource(lua_State* state, const String& path, std::string_view source, int32_t results)
{
   const auto bytecode = Luau::compile(std::string(source));
   if (luau_load(state, path.CStr(), bytecode.data(), bytecode.size(), 0) != LUA_OK ||
       lua_pcall(state, 0, results, 0) != LUA_OK) {
      const char* error = lua_tostring(state, -1);
      Logger::WriteLog(Logger::LogType::ERROR, "%s: %s", path.CStr(), error ? error : "Luau error");
      lua_pop(state, 1);
      return false;
   }
   return true;
}

} // namespace BIEngine

#pragma once

#include <lua.h>
#include <string_view>
#include "../StdLib/String.h"

namespace BIEngine {

class ScriptRuntime {
public:
   static ScriptRuntime& Get();
   ScriptRuntime(const ScriptRuntime&) = delete;
   ScriptRuntime& operator=(const ScriptRuntime&) = delete;

   void Register(const char* name, lua_CFunction function);
   void Update(float deltaTime);
   bool Execute(const String& path);
   bool PushModule(const String& module, lua_State* thread = nullptr);
   bool PushComponentSource(const String& name, std::string_view source);
   lua_State* State() const { return m_state; }

private:
   ScriptRuntime();
   ~ScriptRuntime();
   bool Run(lua_State* state, const String& path, int32_t results);

   bool RunSource(lua_State* state, const String& name, std::string_view source, int32_t results);
   bool CheckTable(lua_State* state, const String& name);

   lua_State* m_state;
};

} // namespace BIEngine

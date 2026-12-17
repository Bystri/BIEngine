#pragma once

#include <lua.h>
#include <string_view>

#include "../StdLib/UniquePtr.h"
#include "ActorComponent.h"
#include "../StdLib/DynamicArray.h"

namespace BIEngine {
class ScriptComponent : public ActorComponent {
public:
   static const ComponentId g_CompId;

   virtual ComponentId GetComponentId() const { return m_className; };

public:
   ScriptComponent() = default;
   virtual ~ScriptComponent();

   virtual bool Init(tinyxml2::XMLElement* pData) override;
   virtual void Activate() override;
   virtual void Deactivate() override;
   virtual void Terminate() override;

   virtual void OnUpdate(const GameTimer& gt) override;

   virtual tinyxml2::XMLElement* GenerateXml(tinyxml2::XMLDocument* pDoc) override;

   bool Reload(std::string_view source);
   void Call(const char* method, const GameTimer* timer = nullptr);

private:
   bool BindInstance();
   bool m_active = false;
   bool m_isScriptInited = false;

   String m_componentScriptPath;
   String m_className;

   bool m_isExternalScriptUsed = false;
   String m_externalScriptObjVarName;
   String m_externalScriptObjPath;
   String m_externalScriptObjClass;

   DynamicArray<Pair<String, float>> m_numVars;
   DynamicArray<Pair<String, String>> m_strVars;

   int32_t m_reference = LUA_NOREF;
};

static UniquePtr<ActorComponent> CreateScriptComponent()
{
   return MakeUnique<ScriptComponent>();
}
} // namespace BIEngine

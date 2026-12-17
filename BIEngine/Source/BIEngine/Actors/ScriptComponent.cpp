
#include "ScriptComponent.h"

#include "../EngineCore/GameApp.h"
#include "../Scripting/ScriptRuntime.h"
#include "../Utilities/Logger.h"
#include "Actor.h"

namespace BIEngine {

const ComponentId ScriptComponent::g_CompId = "ScriptComponent";

ScriptComponent::~ScriptComponent()
{
   if (m_reference != LUA_NOREF) {
      lua_unref(ScriptRuntime::Get().State(), m_reference);
   }
}

bool ScriptComponent::Init(tinyxml2::XMLElement* pData)
{
   tinyxml2::XMLElement* pScriptObjectElement = pData->FirstChildElement("ScriptObject");
   if (!pScriptObjectElement) {
      Logger::WriteLog(Logger::LogType::ERROR, "No <ScriptObject> tag in XML");
      return false;
   }

   const char* temp = nullptr;

   temp = pScriptObjectElement->Attribute("modulePath");
   if (!temp || strlen(temp) == 0) {
      Logger::WriteLog(Logger::LogType::ERROR, "No module path in <ScriptObject> tag");
      return false;
   }
   m_componentScriptPath = temp;

   temp = pScriptObjectElement->Attribute("className");
   if (!temp || strlen(temp) == 0) {
      Logger::WriteLog(Logger::LogType::ERROR, "No class name in <ScriptObject> tag");
      return false;
   }
   m_className = temp;

   // читаем данные из <StringData>
   tinyxml2::XMLElement* pStringDataElement = pData->FirstChildElement("StringData");
   if (pStringDataElement) {
      for (const tinyxml2::XMLAttribute* pAttribute = pStringDataElement->FirstAttribute(); pAttribute != nullptr; pAttribute = pAttribute->Next()) {
         m_strVars.PushBack(Pair<String, String>(pAttribute->Name(), pAttribute->Value()));
      }
   }

   // читаем данные из <NumberData>
   tinyxml2::XMLElement* pNumberDataElement = pData->FirstChildElement("NumberData");
   if (pNumberDataElement) {
      for (const tinyxml2::XMLAttribute* pAttribute = pNumberDataElement->FirstAttribute(); pAttribute != nullptr; pAttribute = pAttribute->Next()) {
         const float val = Stof(pAttribute->Value());
         m_numVars.PushBack(Pair<String, float>(pAttribute->Name(), val));
      }
   }

   // читаем данные из <ExternalScriptObj>
   tinyxml2::XMLElement* pExternalScriptObject = pData->FirstChildElement("ExternalScriptObj");
   if (pExternalScriptObject) {
      temp = pExternalScriptObject->Attribute("varName");
      if (!temp || strlen(temp) == 0) {
         Logger::WriteLog(Logger::LogType::ERROR, "No variable name in <ExternalScriptObj> tag");
         return false;
      }
      m_externalScriptObjVarName = temp;


      temp = pExternalScriptObject->Attribute("modulePath");
      if (!temp || strlen(temp) == 0) {
         Logger::WriteLog(Logger::LogType::ERROR, "No module path in <ExternalScriptObj> tag");
         return false;
      }
      m_externalScriptObjPath = temp;

      temp = pExternalScriptObject->Attribute("className");
      if (!temp || strlen(temp) == 0) {
         Logger::WriteLog(Logger::LogType::ERROR, "No class name in <ExternalScriptObj> tag");
         return false;
      }
      m_externalScriptObjClass = temp;

      m_isExternalScriptUsed = true;
   }

   if (g_pApp->m_options.isEditorMode) {
      return true;
   }

   return ScriptRuntime::Get().PushModule(m_componentScriptPath) && BindInstance();
}

bool ScriptComponent::Reload(std::string_view source)
{
   if (m_reference == LUA_NOREF || !ScriptRuntime::Get().PushComponentSource(m_componentScriptPath, source)) {
      return false;
   }
   return BindInstance();
}

bool ScriptComponent::BindInstance()
{
   auto& runtime = ScriptRuntime::Get();
   auto* state = runtime.State();
   for (const auto& data : m_strVars) {
      lua_pushstring(state, data.second.CStr());
      lua_rawsetfield(state, -2, data.first.CStr());
   }
   for (const auto& data : m_numVars) {
      lua_pushnumber(state, data.second);
      lua_rawsetfield(state, -2, data.first.CStr());
   }
   if (m_isExternalScriptUsed) {
      if (!runtime.PushModule(m_externalScriptObjPath)) {
         lua_pop(state, 1);
         return false;
      }
      lua_rawsetfield(state, -2, m_externalScriptObjVarName.CStr());
   }
   lua_pushunsigned(state, GetOwner()->GetId());
   lua_rawsetfield(state, -2, "owner");
   const int32_t next = lua_ref(state, -1);
   lua_pop(state, 1);
   const bool reactivate = m_active;
   if (m_reference != LUA_NOREF) {
      if (reactivate) {
         Deactivate();
      }
      Terminate();
      lua_unref(state, m_reference);
   }
   m_reference = next;
   m_isScriptInited = false;
   if (reactivate) {
      Activate();
   }
   return true;
}

void ScriptComponent::Call(const char* method, const GameTimer* timer)
{
   if (m_reference == LUA_NOREF || g_pApp->m_options.isEditorMode) {
      return;
   }
   auto* state = ScriptRuntime::Get().State();
   const int32_t base = lua_gettop(state);
   lua_getref(state, m_reference);
   lua_rawgetfield(state, -1, method);
   if (!lua_isnil(state, -1)) {
      lua_pushvalue(state, -2);
      if (timer) {
         lua_pushnumber(state, timer->DeltaTime());
      }
      if (lua_pcall(state, timer ? 2 : 1, 0, 0) != LUA_OK) {
         const char* error = lua_tostring(state, -1);
         Logger::WriteLog(Logger::LogType::ERROR, "%s.%s: %s", m_className.CStr(), method, error ? error : "Luau error");
      }
   }
   lua_settop(state, base);
}

void ScriptComponent::Activate()
{
   if (!m_isScriptInited) {
      Call("OnInit");
      m_isScriptInited = true;
   }
   m_active = true;
   Call("OnActivate");
}

void ScriptComponent::Deactivate()
{
   m_active = false;
   Call("OnDeactivate");
}

void ScriptComponent::Terminate()
{
   Call("OnTerminate");
}

void ScriptComponent::OnUpdate(const GameTimer& gt)
{
   Call("OnUpdate", &gt);
}

tinyxml2::XMLElement* ScriptComponent::GenerateXml(tinyxml2::XMLDocument* pDoc)
{
   tinyxml2::XMLElement* pBaseElement = pDoc->NewElement(ScriptComponent::g_CompId.CStr());

   // ScriptObject
   tinyxml2::XMLElement* pScriptObjectElement = pDoc->NewElement("ScriptObject");

   pScriptObjectElement->SetAttribute("modulePath", m_componentScriptPath.CStr());
   pScriptObjectElement->SetAttribute("className", m_className.CStr());
   pBaseElement->LinkEndChild(pScriptObjectElement);

   // StringData
   tinyxml2::XMLElement* pStringData = pDoc->NewElement("StringData");

   for (const auto& data : m_strVars) {
      pStringData->SetAttribute(data.first.CStr(), data.second.CStr());
   }
   pBaseElement->LinkEndChild(pStringData);

   // NumberData
   tinyxml2::XMLElement* pNumberData = pDoc->NewElement("NumberData");

   for (const auto& data : m_numVars) {
      pNumberData->SetAttribute(data.first.CStr(), ToString(data.second).CStr());
   }
   pBaseElement->LinkEndChild(pNumberData);

   // ExternalScriptObj
   if (m_isExternalScriptUsed) {
      tinyxml2::XMLElement* pExternalScriptObj = pDoc->NewElement("ExternalScriptObj");
      pExternalScriptObj->SetAttribute("varName", m_externalScriptObjVarName.CStr());
      pExternalScriptObj->SetAttribute("modulePath", m_externalScriptObjPath.CStr());
      pExternalScriptObj->SetAttribute("className", m_externalScriptObjClass.CStr());
      pBaseElement->LinkEndChild(pExternalScriptObj);
   }

   return pBaseElement;
}

} // namespace BIEngine

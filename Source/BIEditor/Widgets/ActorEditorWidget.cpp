#include "ActorEditorWidget.h"

#include <functional>

#include <imgui.h>

#include "../../BIEngine/ResourceCache/XmlLoader.h"
#include "../../BIEngine/EngineCore/GameApp.h"

#include "NumEditWidget.h"

class ActorComponentEditVec {
public:
   ActorComponentEditVec(const BIEngine::String& componentName, const BIEngine::String& settingName, BIEngine::ActorId actorId, tinyxml2::XMLElement* pActorValues)
      : m_settingName(settingName), m_actorId(actorId)
   {
      int i = 0;
      for (auto pAttribute = pActorValues->FirstAttribute(); pAttribute && i < 3; pAttribute = pAttribute->Next()) {
         m_editWidgets[i].SetValue(pAttribute->FloatValue());

         BIEngine::String parameterName = pAttribute->Name();
         m_editWidgets[i].SetText(parameterName);
         m_editWidgets[i].SetTextColor(BIEngine::ColorRgb(0.1f + i * 0.45f, 0.1f + i * 0.35f, 0.8f));

         m_editWidgets[i].SetEditCallback(
            BIEngine::MakeShared<std::function<void(float)>>([actorId = m_actorId, componentName = componentName, settingName = m_settingName, parameterName](float value) { numEdited(actorId, componentName, settingName, parameterName, value); }));

         ++i;
      }
   }

   void Show(tinyxml2::XMLElement* values)
   {
      if (ImGui::TreeNodeEx(m_settingName.CStr(), ImGuiTreeNodeFlags_DefaultOpen)) {
         int index = 0;
         for (auto attribute = values ? values->FirstAttribute() : nullptr; attribute && index < 3; attribute = attribute->Next(), ++index) {
             if (!m_editWidgets[index].IsEditing())
             {
                 m_editWidgets[index].SetValue(attribute->FloatValue());
             }
         }
         for (int i = 0; i < 3; ++i) {
            m_editWidgets[i].Update();
         }

         ImGui::TreePop();
      }
   }

   const BIEngine::String& GetSettingName() const { return m_settingName; }

private:
   static void numEdited(BIEngine::ActorId actorId, const BIEngine::String& componentName, const BIEngine::String& settingName, const BIEngine::String& parameterName, float value)
   {
      tinyxml2::XMLDocument changedActorParametrs;
      tinyxml2::XMLElement* const pRoot = changedActorParametrs.NewElement("Actor");
      tinyxml2::XMLElement* const pRootComponents = changedActorParametrs.NewElement("Components");
      pRoot->LinkEndChild(pRootComponents);


      const BIEngine::SharedPtr<BIEngine::Actor> pActor = BIEngine::g_pApp->m_pGameLogic->GetActor(actorId);

      tinyxml2::XMLDocument actorXmlDoc;
      tinyxml2::XMLElement* const pActorElement = pActor->ToXML(&actorXmlDoc);
      actorXmlDoc.LinkEndChild(pActorElement);

      tinyxml2::XMLElement* const pComponentsElement = actorXmlDoc.RootElement()->FirstChildElement("Components");
      for (tinyxml2::XMLElement* pComponentNode = pComponentsElement->FirstChildElement(); pComponentNode; pComponentNode = pComponentNode->NextSiblingElement()) {
         if (pComponentNode->Name() != componentName) {
            continue;
         }

         tinyxml2::XMLElement* const pNewComponentNode = pComponentNode->DeepClone(&changedActorParametrs)->ToElement();
         pNewComponentNode->FirstChildElement(settingName.CStr())->SetAttribute(parameterName.CStr(), value);

         pRootComponents->LinkEndChild(pNewComponentNode);
         BIEngine::g_pApp->m_pGameLogic->ModifyActor(actorId, pRoot);
         return;
      }
   }

private:
   BIEngine::String m_settingName;

   BIEngine::ActorId m_actorId;

   NumEditWidget m_editWidgets[3];
};

class ActorComponentEdit {
public:
   ActorComponentEdit(BIEngine::ActorId actorId, tinyxml2::XMLElement* actorComponentValues, tinyxml2::XMLElement* editorComponentValues)
      : m_actorId(actorId)
   {
      const char* componentName = editorComponentValues->Attribute("name");
      if (!componentName) {
         return;
      }
      m_componentName = componentName;

      for (tinyxml2::XMLElement* pNode = editorComponentValues->FirstChildElement(); pNode; pNode = pNode->NextSiblingElement()) {
         const char* namecstr = pNode->Attribute("name");
         const char* typecstr = pNode->Attribute("type");
         if (!namecstr || !typecstr) {
            continue;
         }
         BIEngine::String elementName = namecstr;
         BIEngine::String elementType = typecstr;

         tinyxml2::XMLElement* pActorValues = actorComponentValues->FirstChildElement(namecstr);

         if (elementType == "Vec3") {
            m_vectors.PushBack(ActorComponentEditVec(componentName, elementName, actorId, pActorValues));
         }
      }
   }

   void Show(tinyxml2::XMLElement* components)
   {
      if (!ImGui::CollapsingHeader(m_componentName.CStr(), ImGuiTreeNodeFlags_DefaultOpen)) {
         return;
      }

      for (int i = 0; i < m_vectors.Size(); ++i) {
         auto component = components->FirstChildElement(m_componentName.CStr());
         m_vectors[i].Show(component ? component->FirstChildElement(m_vectors[i].GetSettingName().CStr()) : nullptr);
      }
   }

private:
   BIEngine::ActorId m_actorId;

   BIEngine::String m_componentName;

   BIEngine::DynamicArray<ActorComponentEditVec> m_vectors;
};

ActorEditorWidget::ActorEditorWidget()
{
   auto pXmlExtraData = BIEngine::StaticPointerCast<BIEngine::XmlExtraData>(BIEngine::ResCache::Get()->GetHandle("editor/components.xml")->GetExtra());

   tinyxml2::XMLElement* pComponentsNode = pXmlExtraData->GetRootElement();
   if (pComponentsNode) {
      for (tinyxml2::XMLElement* pNode = pComponentsNode->FirstChildElement(); pNode; pNode = pNode->NextSiblingElement()) {
         const char* namecstr = pNode->Attribute("name");
         if (!namecstr) {
            continue;
         }
         BIEngine::String elementName = namecstr;
         m_componentsSettings[elementName] = pNode;
      }
   }
}

void ActorEditorWidget::SetCurrentEditableActorId(BIEngine::ActorId actorId)
{
   if (m_selectedActorId == actorId) {
      return;
   }

   m_selectedActorId = actorId;

   for (int i = 0; i < m_actorComponentEdits.Size(); ++i) {
      delete m_actorComponentEdits[i];
   }

   m_actorComponentEdits.Clear();

   BIEngine::SharedPtr<BIEngine::Actor> pActor = BIEngine::g_pApp->m_pGameLogic->GetActor(m_selectedActorId);

   if (!pActor) 
   {
       return;
   }

   tinyxml2::XMLDocument actorXmlDoc;
   tinyxml2::XMLElement* const pActorElement = pActor->ToXML(&actorXmlDoc);
   actorXmlDoc.LinkEndChild(pActorElement);

   tinyxml2::XMLElement* const pComponentsElement = pActorElement->FirstChildElement("Components");
   for (tinyxml2::XMLElement* pNode = pComponentsElement->LastChildElement(); pNode; pNode = pNode->PreviousSiblingElement()) {
      auto itr = m_componentsSettings.Find(pNode->Name());

      if (itr != m_componentsSettings.End()) {
         m_actorComponentEdits.PushBack(new ActorComponentEdit(m_selectedActorId, pNode, m_componentsSettings[pNode->Name()]));
      }
   }
}

void ActorEditorWidget::Show()
{
   BIEngine::SharedPtr<BIEngine::Actor> pActor = BIEngine::g_pApp->m_pGameLogic->GetActor(m_selectedActorId);
   if (!pActor) 
   {
       return;
   }

   tinyxml2::XMLDocument actorXmlDoc;
   tinyxml2::XMLElement* const pActorElement = pActor->ToXML(&actorXmlDoc);
   actorXmlDoc.LinkEndChild(pActorElement);

   if (ImGui::Begin("Actor Editor")) {
      ImGui::PushID(m_selectedActorId);

      for (int i = 0; i < m_actorComponentEdits.Size(); ++i) {
         m_actorComponentEdits[i]->Show(pActorElement->FirstChildElement("Components"));
      }

      ImGui::PopID();
   }
   ImGui::End();
}

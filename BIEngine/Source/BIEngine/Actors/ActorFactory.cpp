#include "ActorFactory.h"

#include <iostream>

#include <tinyxml2.h>

#include "../ResourceCache/XmlLoader.h"

#include "TransformComponent.h"
#include "TrajectoryMovementComponent.h"
#include "LightComponent.h"
#include "RenderComponent.h"
#include "AnimationComponent.h"
#include "Physics2DComponent.h"
#include "Physics2DTriggerComponent.h"
#include "Physics3DComponent.h"
#include "NavAgentComponent.h"
#include "ScriptComponent.h"
#include "MeshComponent.h"
#include "SkinnedMeshComponent.h"
#include "SkeletonComponent.h"
#include "BoneComponent.h"
#include "PlayerComponent.h"
#include "NetworkReplicatedComponent.h"
#include "TagComponent.h"
#include "../Utilities/Logger.h"
#include "../EngineCore/GameApp.h"

static tinyxml2::XMLElement* actorFactoryFindComponent(tinyxml2::XMLElement* components, const tinyxml2::XMLElement* value)
{
    auto candidate = components->FirstChildElement(value->Name());
    if (std::strcmp(value->Name(), "ScriptComponent") != 0) {
        return candidate;
    }

    // ScriptComponent uses its script class name as its runtime component ID.
    auto script = value->FirstChildElement("ScriptObject");
    auto className = script ? script->Attribute("className") : nullptr;
    for (; candidate && className; candidate = candidate->NextSiblingElement(value->Name())) {
        auto object = candidate->FirstChildElement("ScriptObject");
        if (object && object->Attribute("className", className)) {
            return candidate;
        }
    }
    return nullptr;
}

static void actorFactorySetChild(tinyxml2::XMLElement* parent, const tinyxml2::XMLElement* value, tinyxml2::XMLElement* previous)
{
    auto copy = value->DeepClone(parent->GetDocument());
    if (previous) {
        parent->InsertAfterChild(previous, copy);
        parent->DeleteChild(previous);
    }
    else {
        parent->InsertEndChild(copy);
    }
}

static void actorFactorySetChild(tinyxml2::XMLElement* parent, const tinyxml2::XMLElement* value)
{
    actorFactorySetChild(parent, value, parent->FirstChildElement(value->Name()));
}

namespace BIEngine {

ActorFactory::ActorFactory()
{
   m_lastActorId = -1;

   // Сюда должны добавлять все функции-конструкторы компонентов актера
   m_actorComponentCreators[TransformComponent::g_CompId] = CreateTransformComponent;
   m_actorComponentCreators[TrajectoryMovementComponent::g_CompId] = CreateTrajectoryMovementComponent;
   m_actorComponentCreators[DirectionalLightComponent::g_CompId] = CreateDirectionalLightComponent;
   m_actorComponentCreators[PointLightComponent::g_CompId] = CreatePointLightComponent;
   m_actorComponentCreators[SpotLightComponent::g_CompId] = CreateSpotLightComponent;
   m_actorComponentCreators[SpriteRenderComponent::g_CompId] = CreateSpriteRenderComponent;
   m_actorComponentCreators[BoxRenderComponent::g_CompId] = CreateBoxRenderComponent;
   m_actorComponentCreators[SphereRenderComponent::g_CompId] = CreateSphereRenderComponent;
   m_actorComponentCreators[ModelRenderComponent::g_CompId] = CreateModelRenderComponent;
   m_actorComponentCreators[Physics2DComponent::g_CompId] = CreatePhysics2DComponent;
   m_actorComponentCreators[Physics2DTriggerComponent::g_CompId] = CreatePhysics2DTriggerComponent;
   m_actorComponentCreators[Physics3DComponent::g_CompId] = CreatePhysics3DComponent;
   m_actorComponentCreators[NavAgentComponent::g_CompId] = CreateNavAgentComponent;
   m_actorComponentCreators[ScriptComponent::g_CompId] = CreateScriptComponent;
   m_actorComponentCreators[AnimationComponent::g_CompId] = CreateAnimatorComponent;
   m_actorComponentCreators[MeshComponent::g_CompId] = CreateMeshComponent;
   m_actorComponentCreators[SkinnedMeshComponent::g_CompId] = CreateSkinnedMeshComponent;
   m_actorComponentCreators[SkeletonComponent::g_CompId] = CreateSkeletonComponent;
   m_actorComponentCreators[BoneComponent::g_CompId] = CreateBoneComponent;
   m_actorComponentCreators[PlayerComponent::g_CompId] = CreateBIPlayerComponent;
   m_actorComponentCreators[TagComponent::g_CompId] = []() -> UniquePtr<ActorComponent> {
      return MakeUnique<TagComponent>();
   };
   m_actorComponentCreators[NetworkReplicatedComponent::g_CompId] = CreateNetworkReplicationComponent;
}

SharedPtr<Actor> ActorFactory::CreateActor(tinyxml2::XMLElement* pRoot, const glm::vec3* const pPosition, const glm::vec3* const pRotation, Actor* const pParent)
{
   // Create actor
   SharedPtr<Actor> pActor = CreateActorFromRootElement(pRoot, pParent);
   if (!pActor) {
      return nullptr;
   }
   Logger::WriteMsgLog("Create root actor with id %u", pActor->GetId());

   // Hack for change position before another components can read it
   auto pTransformComponent = pActor->GetComponent<TransformComponent>(TransformComponent::g_CompId).Lock();

   if ((pPosition || pRotation) && !pTransformComponent) {
      if (m_prefabListener) m_prefabListener->ForgetHierarchy(*pActor);
      Logger::WriteErrorLog("Cannot place actor without TransformComponent");
      return nullptr;
   }

   if (pPosition) {
      pTransformComponent->SetLocalPosition(*pPosition);
   }

   if (pRotation) {
      pTransformComponent->SetLocalRotation(*pRotation);
   }

   // Init components
   if (g_pApp->m_pGameLogic->IsLevelLoaded()) {
      pActor->OnLevelLoaded();
      pActor->Activate();
   }

   return pActor;
}

SharedPtr<Actor> ActorFactory::CreateActorFromRootElement(tinyxml2::XMLElement* pRoot, Actor* const pParent)
{
   DynamicArray<String> prefabStack;
   return CreateActorHierarchy(pRoot, pParent, prefabStack);
}

static void applyInstanceOverrides(tinyxml2::XMLElement* actor, const tinyxml2::XMLElement* instance)
{
   if (const char* name = instance->Attribute("name")) {
      actor->SetAttribute("name", name);
   }

   if (auto components = instance->FirstChildElement("Components")) {
      auto target = actor->FirstChildElement("Components");
      if (!target) {
          actorFactorySetChild(actor, components);
      } else {
         for (auto component = components->FirstChildElement(); component; component = component->NextSiblingElement()) {
            auto inherited = actorFactoryFindComponent(target, component);
            if (inherited && strcmp(component->Name(), "TransformComponent") == 0) {
               for (auto field = component->FirstChildElement(); field; field = field->NextSiblingElement()) {
                   actorFactorySetChild(inherited, field);
               }
            } else {
                actorFactorySetChild(target, component, inherited);
            }
         }
      }
   }
   if (auto children = instance->FirstChildElement("Children")) {
       actorFactorySetChild(actor, children);
   }
}

SharedPtr<Actor> ActorFactory::CreateActorHierarchy(tinyxml2::XMLElement* pRoot, Actor* pParent, DynamicArray<String>& prefabStack)
{
   if (!pRoot) {
      Logger::WriteErrorLog("Failed to create actor from null XML-element");
      return nullptr;
   }

   if (const char* prefabPath = pRoot->Attribute("prefab")) {
      for (const auto& alreadyLoadedPrefabs : prefabStack) {
         if (alreadyLoadedPrefabs == prefabPath) {
            Logger::WriteErrorLog("Cyclic actor prefab reference: %s", prefabPath);
            return nullptr;
         }
      }

      auto cache = ResCache::Get();
      if (!cache->HasResource(prefabPath)) {
         Logger::WriteErrorLog("Actor prefab not found: %s", prefabPath);
         return nullptr;
      }

      auto prefabHandle = cache->GetHandle(prefabPath);
      auto prefabXml = prefabHandle ? DynamicPointerCast<XmlExtraData>(prefabHandle->GetExtra()) : nullptr;
      auto prefabSource = prefabXml ? prefabXml->GetRootElement() : nullptr;
      if (!prefabSource || strcmp(prefabSource->Name(), "Actor") != 0 || prefabSource->GetDocument()->Error()) {
         Logger::WriteErrorLog("Invalid actor prefab: %s", prefabPath);
         return nullptr;
      }

      tinyxml2::XMLDocument doc;
      auto resolved = prefabSource->DeepClone(&doc)->ToElement();
      applyInstanceOverrides(resolved, pRoot);

      prefabStack.PushBack(prefabPath);
      auto actor = CreateActorHierarchy(resolved, pParent, prefabStack);
      prefabStack.PopBack();

      if (actor && m_prefabListener) {
         m_prefabListener->PrefabCreated(*actor, *pRoot);
      }

      return actor;
   }

   // Create actor
   SharedPtr<Actor> pActor = SharedPtr<Actor>(new Actor(GetNextActorId()));

   pActor->m_pParent = pParent;

   if (!pActor->Init(pRoot)) {
      Logger::WriteErrorLog("Failed to initialize actor from XML");
      return nullptr;
   }

   // Load components
   tinyxml2::XMLElement* const pComponentsElement = pRoot->FirstChildElement("Components");
   if (pComponentsElement) {
      for (tinyxml2::XMLElement* pNode = pComponentsElement->FirstChildElement(); pNode; pNode = pNode->NextSiblingElement()) {
         SharedPtr<ActorComponent> pComponent(CreateComponent(pActor, pNode));
         if (pComponent) {
            pActor->AddComponent(pComponent);
         } else {
            return nullptr;
         }
      }
   }

   tinyxml2::XMLElement* const pChildrenElement = pRoot->FirstChildElement("Children");
   if (pChildrenElement) {
      for (tinyxml2::XMLElement* pNode = pChildrenElement->FirstChildElement(); pNode; pNode = pNode->NextSiblingElement()) {
         auto child = CreateActorHierarchy(pNode, pActor.Get(), prefabStack);
         if (!child) {
            if (m_prefabListener) 
            {
                m_prefabListener->ForgetHierarchy(*pActor);
            }
            return nullptr;
         }
         pActor->AddChild(child);
      }
   }

   return pActor;
}

SharedPtr<ActorComponent> ActorFactory::CreateComponent(SharedPtr<Actor> pActor, tinyxml2::XMLElement* pData)
{
   // Создаем нового актера
   String name(pData->Value());
   SharedPtr<ActorComponent> pComponent;
   auto findIt = m_actorComponentCreators.Find(name);
   if (findIt != m_actorComponentCreators.End()) {
      ActorComponentCreator creator = findIt->second;
      pComponent.Reset(creator().Release());
   } else {
      Logger::WriteErrorLog("Couldn’t find ActorComponent named %s", name.CStr());
      return SharedPtr<ActorComponent>();
   }

   // Назначаем владельца компонента
   pComponent->SetOwner(pActor.Get());

   // Инициализируем компонент
   if (pComponent) {
      if (!pComponent->Init(pData)) {
         Logger::WriteErrorLog("Component failed to initialize : %s for actor %s", name.CStr(), pActor->GetName().CStr());
         return SharedPtr<ActorComponent>();
      }
   }

   return pComponent;
}

void ActorFactory::ModifyActor(SharedPtr<Actor> pActor, tinyxml2::XMLElement* overrides)
{
   tinyxml2::XMLElement* const pComponents = overrides->FirstChildElement("Components");
   for (tinyxml2::XMLElement* pNode = pComponents->FirstChildElement(); pNode; pNode = pNode->NextSiblingElement()) {
      String name(pNode->Value());
      auto pComponent = pActor->GetComponent<ActorComponent>(name).Lock();
      if (pComponent)
         pComponent->Init(pNode);
      else {
         pComponent = CreateComponent(pActor, pNode);
         if (pComponent) {
            pActor->AddComponent(pComponent);
            if (pActor->IsActivated()) {
               pComponent->Activate();
            }
         }
      }
   }
}
} // namespace BIEngine

#include "GameLogic.h"

#include "../Utilities/Logger.h"
#include "../ProcessManager/ProcessManager.h"
#include "../Network/NetworkManager.h"

namespace BIEngine {

GameLogic::GameLogic()
   : m_gameViews(), m_bIsLevelLoaded(false),
     m_actors(), m_pActorFactory(new ActorFactory)
{
}

GameLogic::~GameLogic()
{
   if (m_pActorFactory) {
      delete m_pActorFactory;
      m_pActorFactory = nullptr;
   }
}

UniquePtr<NetworkManager>& GameLogic::GetNetworkManager()
{
   return m_pNetworkManager;
}

bool GameLogic::Init()
{
   ProcessManager::Create();

   m_requestDestroyActorDelegateHandler = EventManager::Get()->AddListener(MAKE_EVENT_DELEGATE_FROM_MEMBER_FUNC(GameLogic::RequestDestroyActorDelegate), EvtData_Request_Destroy_Actor::sk_EventType);

   return true;
}

void GameLogic::Terminate()
{
   EventManager::Get()->RemoveListener(m_requestDestroyActorDelegateHandler);
}

bool GameLogic::LoadLevel(const String& path)
{
   const String xmlWorldPath = path + "/World.xml";

   auto resourceHandle = ResCache::Get()->GetHandle(xmlWorldPath);

   if (!resourceHandle)
      return false;

   auto levelXmlData = StaticPointerCast<XmlExtraData>(resourceHandle->GetExtra());
   Assert(levelXmlData != nullptr, "level xml data did not loaded");

   if (levelXmlData == nullptr) {
      return false;
   }

   tinyxml2::XMLElement* pRoot = levelXmlData->GetRootElement();
   if (!pRoot) {
      Assert(false, "Failed to load level-xml file %s", xmlWorldPath.CStr());
      return false;
   }

   // Необязательные скрипты для выполнения перед и после загрузки уровня
   const char* preLoadScript = nullptr;
   const char* postLoadScript = nullptr;

   tinyxml2::XMLElement* pScriptElement = pRoot->FirstChildElement("Script");
   if (pScriptElement) {
      preLoadScript = pScriptElement->Attribute("preLoad");
      postLoadScript = pScriptElement->Attribute("postLoad");
   }

   // Выполнения скрипта перед загрузкой уровня
   if (preLoadScript) {
      // Загрузки ресурсов уже автоматически исполняет скрипт, поэтому нам ничего делать не нужно
      auto pResourceHandle = ResCache::Get()->GetHandle(preLoadScript);
   }

   // Загрузка актеров
   tinyxml2::XMLElement* pActorsNode = pRoot->FirstChildElement("Actors");
   if (pActorsNode) {
      DynamicArray<ActorId> createdRoots;
      for (tinyxml2::XMLElement* pNode = pActorsNode->FirstChildElement(); pNode; pNode = pNode->NextSiblingElement()) {
         auto actor = CreateActor(pNode);
         if (!actor) {
            for (ActorId id : createdRoots) {
               DestroyActor(id);
            }
            return false;
         }
         createdRoots.PushBack(actor->GetId());
      }
   }

   if (!LoadLevelDelegate(pRoot))
      return false;

   // Выполнения скрипта после загрузки уровня
   if (postLoadScript) {
      // Загрузки ресурсов уже автоматически исполняет скрипт, поэтому нам ничего делать не нужно
      auto pResourceHandle = ResCache::Get()->GetHandle(postLoadScript);
   }

   m_bIsLevelLoaded = true;

   for (auto& actor : m_actors) {
      actor.second->OnLevelLoaded();
   }

   for (auto& actor : m_actors) {
      actor.second->Activate();
   }

   // TODO: Кидать событие загрузки уровня
   return true;
}

void GameLogic::AddGameView(SharedPtr<IGameView> pView)
{
   m_gameViews.PushBack(pView);
}

void GameLogic::RemoveGameView(SharedPtr<IGameView> pView)
{
   m_gameViews.Remove(pView);
}

void GameLogic::OnFixedUpdate(float dt)
{
    EventManager::Get()->TickUpdate();

    m_pPhysics2D->OnUpdate(dt);
    m_pPhysics2D->SyncVisibleScene(m_actors);

    m_pPhysics3D->BeforeUpdate(m_actors);

    for (const auto& actor : m_actors) {
        actor.second->OnFixedUpdate(dt);
    }

    m_pPhysics3D->OnUpdate(dt);
    m_pPhysics3D->AfterUpdate(m_actors);
}

void GameLogic::OnUpdate(GameTimer& gt)
{
   ProcessManager::Get()->UpdateProcesses(gt);

   for (const auto& actor : m_actors) {
      actor.second->OnUpdate(gt);
   }

   for (const auto view : m_gameViews) {
      view->OnUpdate(gt);
   }
}

void GameLogic::OnRender(const GameTimer& gt)
{
   for (const auto view : m_gameViews) {
      view->OnPreRender(gt);
   }

   for (const auto& actor : m_actors) {
      actor.second->OnRenderObject(gt);
   }

   for (const auto view : m_gameViews) {
      view->OnPostRender(gt);
   }
}

void GameLogic::OnRenderDebug(const GameTimer& gt)
{
}

SharedPtr<Actor> GameLogic::GetActor(ActorId id) const
{
   auto it = m_actors.Find(id);

   if (it == m_actors.CEnd()) {
      return SharedPtr<Actor>();
   }

   return it->second;
}

void GameLogic::OnPointerMove(float xpos, float ypos)
{
   for (const auto view : m_gameViews) {
      view->OnPointerMove(xpos, ypos);
   }
}

void GameLogic::SetPointerButton(int button, bool state)
{
   for (const auto view : m_gameViews) {
      view->SetPointerButton(button, state);
   }
}

void GameLogic::SetKey(int key, int scancode, bool state)
{
   for (const auto view : m_gameViews) {
      view->SetKey(key, scancode, state);
   }
}

static void gameLogicInsertActorToMap(GameLogic::ActorMap& actors, SharedPtr<Actor> pActor)
{
   actors.Insert(pActor->GetId(), pActor);
   for (const auto& child : pActor->GetChildren()) {
      gameLogicInsertActorToMap(actors, child);
   }
}

SharedPtr<Actor> GameLogic::CreateActor(tinyxml2::XMLElement* pRoot, const glm::vec3* const pPosition, const glm::vec3* const pRotation)
{
   SharedPtr<Actor> pActor = m_pActorFactory->CreateActor(pRoot, pPosition, pRotation);
   if (pActor) {
      gameLogicInsertActorToMap(m_actors, pActor);

      SharedPtr<EvtData_Actor_Created> pEvent = MakeShared<EvtData_Actor_Created>(pActor->GetId());
      EventManager::Get()->TriggerEvent(pEvent);

      return pActor;
   } else {
      Logger::WriteErrorLog("Couldn't create actor");
      return SharedPtr<Actor>();
   }
}

void GameLogic::ModifyActor(ActorId actorId, tinyxml2::XMLElement* pOverrides)
{
   auto itr = m_actors.Find(actorId);
   if (itr != m_actors.End())
      m_pActorFactory->ModifyActor(itr->second, pOverrides);
   else
      Logger::WriteErrorLog("Attempt to change a non-existent actor");
}

void GameLogic::RequestDestroyActorDelegate(IEventDataPtr pEventData)
{
   SharedPtr<EvtData_Request_Destroy_Actor> pCastEventData = StaticPointerCast<EvtData_Request_Destroy_Actor>(pEventData);
   DestroyActor(pCastEventData->GetActorId());
}

static void gameLogicDestroyActorFromMap(GameLogic::ActorMap& actors, const ActorId actorId)
{
   auto findIt = actors.Find(actorId);

   if (findIt == actors.End()) {
      return;
   }

   for (auto& child : findIt->second->GetChildren()) {
      gameLogicDestroyActorFromMap(actors, child->GetId());
   }

   findIt->second->Destroy();
   actors.Erase(findIt);
}

void GameLogic::DestroyActor(const ActorId actorId)
{
   auto findIt = m_actors.Find(actorId);

   if (findIt == m_actors.End()) {
      return;
   }
   Logger::WriteLog(Logger::LogType::MESSAGE, "Destroying root Actor " + ToString(actorId));

   // TODO: нам необходимо создать и триггерить событие фактического уничтожения актера, чтобы все системы успели выполнить подготовку к уничтожению
   SharedPtr<EvtData_Destroy_Actor> pEvent = MakeShared<EvtData_Destroy_Actor>(actorId);
   EventManager::Get()->TriggerEvent(pEvent);

   gameLogicDestroyActorFromMap(m_actors, actorId);
}
} // namespace BIEngine

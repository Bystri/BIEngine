#pragma once

#include "BIEngine/EngineCore/BIEngine.h"
#include "../TemplateGameName/BIEventListener.h"
#include "BIGCEventListener.h"

#include "BIEngine/Audio/SoundProcess.h"

#include "../TemplateGameName/BIDebugMenuController.h"
#include "../TemplateGameName/TemplateGameNameController.h"

#include "BINetworkManagerClient.h"
#include "BICameraManager.h"
#include "BIInputActiorController.h"

class TemplateGameNameClientApp : public BIEngine::GameApp {
public:
   explicit TemplateGameNameClientApp(BIEngine::SharedPtr<BIEngine::GameLogic> pGameLogic);
   virtual ~TemplateGameNameClientApp();

   virtual bool Init();
   virtual void Close();

   virtual const char* GetGameTitle() override { return "TemplateGameNameClient"; }
};

#include <fmod.hpp>

class TemplateGameNameClientHumanView : public BIEngine::HumanView {
public:
   TemplateGameNameClientHumanView(unsigned int screenWidth, unsigned int screenHeight)
      : BIEngine::HumanView(screenWidth, screenHeight)
   {
   }

   virtual bool Init() override;

private:
   void SetController(BIEngine::SharedPtr<TemplateGameNameController> pController)
   {
      m_pKeyboardHandler = pController;
      m_pPointerHandler = pController;
   }

private:
    BIEngine::WeakProcessPtr m_pMainMusicProcess;
};

class TemplateGameNameClientLogic : public BIEngine::GameLogic {
public:
   TemplateGameNameClientLogic();

   virtual bool Init() override;
   virtual void Terminate() override;

   virtual bool LoadLevelDelegate(tinyxml2::XMLElement* pRoot) override;

   void NewPlayerActorDelegate(BIEngine::IEventDataPtr pEventData);

   virtual void OnUpdate(BIEngine::GameTimer& gt) override;
   virtual void OnFixedUpdate(float dt) override;
   virtual void OnRenderDebug(const BIEngine::GameTimer& gt) override;

private:
   BIEngine::EventManager::DelegateHandler m_newPlayerActorDelegateHandler;

   BIEngine::UniquePtr<BIInputActionController> m_pInputActionController;
   BIEngine::UniquePtr<BICameraManager> m_pCameraManager;

   BIEngine::SharedPtr<TemplateGameNameClientHumanView> m_pHumanView;

#ifndef _RETAIL
   BIEngine::UniquePtr<BIDebugMenuController> m_pDebugMenuController;
#endif
};

#pragma once

#include "BIEngine/EngineCore/BIEngine.h"
#include "BIEventListener.h"

#include "BIEngine/StdLib/SharedPtr.h"

#include "BICameraManager.h"

class TemplateGameNameApp : public BIEngine::GameApp {
public:
   explicit TemplateGameNameApp(BIEngine::SharedPtr<BIEngine::GameLogic> pGameLogic);
   virtual ~TemplateGameNameApp();

   virtual bool Init();
   virtual void Close();

   virtual const char* GetGameTitle() override { return "TemplateGameName"; }
};

class TemplateGameNameHumanView : public BIEngine::HumanView {
public:
   TemplateGameNameHumanView(unsigned int screenWidth, unsigned int screenHeight)
      : BIEngine::HumanView(screenWidth, screenHeight)
   {
   }

   virtual bool Init();
};

class TemplateGameNameLogic : public BIEngine::GameLogic {
public:
   TemplateGameNameLogic();

   virtual bool Init() override;
   virtual void Terminate() override;

   virtual bool LoadLevelDelegate(tinyxml2::XMLElement* pRoot) override;

   virtual void OnUpdate(BIEngine::GameTimer& gt) override;

private:
   BIEngine::UniquePtr<BICameraManager> m_pCameraManager;
   BIEngine::SharedPtr<TemplateGameNameHumanView> m_pHumanView;
};

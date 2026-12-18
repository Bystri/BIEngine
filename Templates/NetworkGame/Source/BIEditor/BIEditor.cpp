#include "BIEditor.h"

#include "BIEngine/Graphics/WorldRenderPass.h"
#include "BIEngine/Graphics/DirLightShadowGraphicsTechnique.h"
#include "BIEngine/Graphics/PointLightShadowGraphicsTechnique.h"
#include "BIEngine/Graphics/LightGraphicsTechnique.h"
#include "BIEngine/Graphics/OpaqueGraphicsTechnique.h"
#include "BIEngine/Graphics/SkyboxGraphicsTechnique.h"
#include "BIEngine/Renderer/ShadersLoader.h"
#include "BIEngine/Renderer/PostProcessor.h"
#include "BIEngine/Renderer/Renderbuffer.h"
#include "BIEngine/Renderer/ImageLoader.h"
#include "BIEngine/StdLib/Assert.h"

#include "Graphics/ActorPickingTechnique.h"
#include "Graphics/SelectedActorOutliner.h"
#include "Widgets/ActorEditorWidget.h"

int main(int argc, char* argv[])
{
   BIEngine::SharedPtr<BIEditorLogic> pTemplateGameNameLogic = BIEngine::MakeShared<BIEditorLogic>();
   BIEditorApp TemplateGameNameApp(pTemplateGameNameLogic);

   if (!BIEngine::g_pApp) {
      return -1;
   }

   BIEngine::g_pApp->m_options.useDevelopmentAssets = true;
   BIEngine::g_pApp->m_options.isEditorMode = true;
   BIEngine::g_pApp->m_options.maximazeWindow = true;
   return BIEngine::Run(argc, argv);
}

/**********TemplateGameNameApp**********/

BIEditorApp::BIEditorApp(BIEngine::SharedPtr<BIEngine::GameLogic> pGameLogic)
   : GameApp(pGameLogic)
{
}

BIEditorApp::~BIEditorApp()
{
}

bool BIEditorApp::Init()
{
   if (!BIEngine::GameApp::Init()) {
      return false;
   }

   return true;
}

void BIEditorApp::Close()
{
   BIEngine::GameApp::Close();
}

BIEditorLogic::BIEditorLogic()
{
   m_pPhysics2D.Reset(BIEngine::CreateNullPhysics2D());
   m_pPhysics3D.Reset(BIEngine::CreateNullPhysics3D());
}

bool BIEditorLogic::Init()
{
   if (!GameLogic::Init()) {
      return false;
   }

   m_pPhysics2D->Initialize();
   m_pPhysics3D->Initialize();

   BIEngine::SharedPtr<BIEditorHumanView> humanView = BIEngine::MakeShared<BIEditorHumanView>(BIEngine::g_pApp->m_options.screenWidth, BIEngine::g_pApp->m_options.screenHeight);
   humanView->Init();
   AddGameView(humanView);

   // Загружаем стартовый мир
   LoadLevel(BIEngine::g_pApp->m_options.mainWorldResNamePath);

   return true;
}

void BIEditorLogic::OnUpdate(BIEngine::GameTimer& gt)
{
   GameLogic::OnUpdate(gt);
}

BIEditorHumanView::BIEditorHumanView(unsigned int screenWidth, unsigned int screenHeight)
   : BIEngine::HumanView(screenWidth, screenHeight),
     m_pFlyCameraSystem(nullptr),
     m_pActorEditorWidget(nullptr),
     m_wasCtrlButtonProcessed(false),
     m_bIsWindowFocused(false)
{
}

static BIEngine::SharedPtr<BIEngine::Skybox> humanViewCreateSkybox()
{
   auto xmlExtraData = BIEngine::StaticPointerCast<BIEngine::XmlExtraData>(BIEngine::ResCache::Get()->GetHandle("config/scene.xml")->GetExtra());

   if (!xmlExtraData) {
      return nullptr;
   }

   tinyxml2::XMLElement* pSkyboxSettingsNode = xmlExtraData->GetRootElement()->FirstChildElement("Skybox");
   BIEngine::Assert(pSkyboxSettingsNode, "Skybox settings did not loaded");

   if (!pSkyboxSettingsNode) {
      return nullptr;
   }

   const char* vertexShaderPath = nullptr;
   const char* fragmentShaderPath = nullptr;
   pSkyboxSettingsNode->QueryStringAttribute("vertexShaderPath", &vertexShaderPath);
   pSkyboxSettingsNode->QueryStringAttribute("fragmentShaderPath", &fragmentShaderPath);

   if (!vertexShaderPath || !fragmentShaderPath || strlen(vertexShaderPath) == 0 || strlen(fragmentShaderPath) == 0) {
      return nullptr;
   }

   BIEngine::SharedPtr<BIEngine::ShaderData> pVertShaderData = BIEngine::StaticPointerCast<BIEngine::ShaderData>(BIEngine::ResCache::Get()->GetHandle(vertexShaderPath)->GetExtra());
   BIEngine::SharedPtr<BIEngine::ShaderData> pFragShaderxData = BIEngine::StaticPointerCast<BIEngine::ShaderData>(BIEngine::ResCache::Get()->GetHandle(fragmentShaderPath)->GetExtra());
   BIEngine::SharedPtr<BIEngine::ShaderProgram> pShaderProgram = BIEngine::MakeShared<BIEngine::ShaderProgram>();
   pShaderProgram->Compile(pVertShaderData->GetShaderIndex(), pFragShaderxData->GetShaderIndex());


   BIEngine::DynamicArray<BIEngine::String> faces{
      "cubemapTextureRightPath",
      "cubemapTextureLeftPath",
      "cubemapTextureTopPath",
      "cubemapTextureBottomPath",
      "cubemapTextureFrontPath",
      "cubemapTextureBackPath"};

   BIEngine::Array<unsigned char*, 6> cubemapTextureImages;
   int width = -1;
   int height = -1;

   for (int i = 0; i < faces.Size(); ++i) {
      const char* cubemapTexturePath = nullptr;
      pSkyboxSettingsNode->QueryStringAttribute(faces[i].CStr(), &cubemapTexturePath);

      if (!cubemapTexturePath || strlen(cubemapTexturePath) == 0) {
         return nullptr;
      }

      auto cubemapTextureResExtraData = BIEngine::StaticPointerCast<BIEngine::ImageExtraData>(BIEngine::ResCache::Get()->GetHandle(cubemapTexturePath)->GetExtra());

      if (!cubemapTextureResExtraData) {
         return nullptr;
      }

      cubemapTextureImages[i] = cubemapTextureResExtraData->GetData();
      width = cubemapTextureResExtraData->GetWidth();
      height = cubemapTextureResExtraData->GetHeight();
   }

   BIEngine::SharedPtr<BIEngine::CubemapTexture> pTexture = BIEngine::CubemapTexture::Create(width, height, BIEngine::CubemapTexture::SizedFormat::RGB, BIEngine::CubemapTexture::Format::RGB, cubemapTextureImages);

   return BIEngine::MakeShared<BIEngine::Skybox>(pTexture, pShaderProgram);
}

bool BIEditorHumanView::Init()
{
   if (!BIEngine::HumanView::Init()) {
      return false;
   }

   // Keep viewport drags available for scene tools; move windows by their title bars.
   ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;

   // Editor GUI
   m_pActorEditorWidget = new ActorEditorWidget();


   // Render pipline
   constexpr std::size_t MAX_DIRECTIONAL_LIGHTS_NUM = 1;
   constexpr std::size_t MAX_POINT_LIGHTS_NUM = 1;
   constexpr std::size_t MAX_SPOT_LIGHTS_NUM = 2;

   BIEngine::SharedPtr<BIEngine::GraphicsRenderPass> pPreWorldRenderPass = BIEngine::MakeShared<BIEngine::GraphicsRenderPass>();

   BIEngine::SharedPtr<ActorPickingTechnique> pActorPickingTechnique = BIEngine::MakeShared<ActorPickingTechnique>(m_screenWidth, m_screenHeight);
   pPreWorldRenderPass->AddTechnique(pActorPickingTechnique);

   pPreWorldRenderPass->AddTechnique(BIEngine::MakeShared<BIEngine::DirLightShadowGraphicsTechnique>(MAX_DIRECTIONAL_LIGHTS_NUM));
   pPreWorldRenderPass->AddTechnique(BIEngine::MakeShared<BIEngine::PointLightShadowGraphicsTechnique>(MAX_POINT_LIGHTS_NUM));

   pPreWorldRenderPass->Init();

   m_pActorPickerInfoStorage = pActorPickingTechnique->GetPickingInfoStorage();

   m_pScene->AddRenderPass(pPreWorldRenderPass);

   m_pGameRenderTarget = BIEngine::MakeShared<BIEngine::Framebuffer>();
   m_pGameRenderTargetColorBuffer = BIEngine::Texture2D::Create(m_screenWidth, m_screenHeight, BIEngine::Texture::SizedFormat::RGB, BIEngine::Texture::Format::RGB, nullptr);
   m_pGameRenderTargetDepthBuffer = BIEngine::Renderbuffer::Create(m_screenWidth, m_screenHeight, BIEngine::Renderbuffer::Format::DEPTH24);
   FramebufferAttach(m_pGameRenderTarget, BIEngine::FramebufferAttachementType::COLOR, m_pGameRenderTargetColorBuffer);
   FramebufferAttach(m_pGameRenderTarget, BIEngine::FramebufferAttachementType::DEPTH, m_pGameRenderTargetDepthBuffer);
   if (!m_pGameRenderTarget->Check()) {
      return false;
   }

   constexpr int MsaaSamples = 4;
   BIEngine::SharedPtr<BIEngine::WorldRenderPass> pWorldRenderPass = BIEngine::MakeShared<BIEngine::WorldRenderPass>(m_screenWidth, m_screenHeight, MsaaSamples);
   pWorldRenderPass->SetRenderTarget(m_pGameRenderTarget);

   BIEngine::SharedPtr<BIEngine::LightGraphicsTechnique> pLightGraphicsTechnique = BIEngine::MakeShared<BIEngine::LightGraphicsTechnique>(MAX_DIRECTIONAL_LIGHTS_NUM, MAX_POINT_LIGHTS_NUM, MAX_SPOT_LIGHTS_NUM);
   pWorldRenderPass->AddTechnique(pLightGraphicsTechnique);

   BIEngine::SharedPtr<BIEngine::OpaqueGraphicsTechnique> pOpaqueGraphicsTechnique = BIEngine::MakeShared<BIEngine::OpaqueGraphicsTechnique>();
   pWorldRenderPass->AddTechnique(pOpaqueGraphicsTechnique);

   BIEngine::SharedPtr<BIEngine::SkyboxGraphicsTechnique> pSkyboxGraphicsTechnique = BIEngine::MakeShared<BIEngine::SkyboxGraphicsTechnique>(humanViewCreateSkybox());
   pWorldRenderPass->AddTechnique(pSkyboxGraphicsTechnique);

   BIEngine::SharedPtr<SelectedActorOutliner> pSelectedActorTechnique = BIEngine::MakeShared<SelectedActorOutliner>(m_pActorEditorWidget);
   pWorldRenderPass->AddTechnique(pSelectedActorTechnique);

   pWorldRenderPass->Init();

   m_pScene->AddRenderPass(pWorldRenderPass);

   BIEngine::SharedPtr<TemplateGameNameController> pGameController = BIEngine::MakeShared<TemplateGameNameController>();
   SetController(pGameController);

   m_pFlyCameraSystem = new BIFlyCameraSystem(m_pScene->GetCamera(), pGameController);

   return true;
}

void BIEditorHumanView::Shutdown()
{
   if (m_pActorEditorWidget) {
      delete m_pActorEditorWidget;
      m_pActorEditorWidget = nullptr;
   }

   if (m_pFlyCameraSystem) {
      delete m_pFlyCameraSystem;
      m_pFlyCameraSystem = nullptr;
   }

   BIEngine::HumanView::Shutdown();
}

void BIEditorHumanView::OnUpdate(const BIEngine::GameTimer& gt)
{
   BIEngine::HumanView::OnUpdate(gt);

   if (m_transformManipulator.IsUsing() || (m_transformManipulator.IsOver() &&
      BIEngine::StaticPointerCast<TemplateGameNameController>(m_pPointerHandler)->IsMouseButtonPressed(static_cast<int>(TemplateGameNameController::MouseButton::LEFT)))) {
      return;
   }

   if ((m_pKeyboardHandler->IsKeyPressed(GLFW_KEY_LEFT_CONTROL) || m_pKeyboardHandler->IsKeyPressed(GLFW_KEY_RIGHT_CONTROL)) == false) {
      if (m_pFlyCameraSystem && m_bIsWindowFocused) {
         m_pFlyCameraSystem->OnUpdate(gt);
      }

      m_wasCtrlButtonProcessed = false;

      return;
   }

   if (!m_wasCtrlButtonProcessed) {
      if (m_pKeyboardHandler->IsKeyPressed(GLFW_KEY_D)) {
         duplicateActor();
         m_wasCtrlButtonProcessed = true;
      } else if (m_pKeyboardHandler->IsKeyPressed(GLFW_KEY_S)) {
         saveWorld();
         m_wasCtrlButtonProcessed = true;
      }
   }
}

void BIEditorHumanView::OnPostRender(const BIEngine::GameTimer& gt)
{
   m_transformManipulator.BeginFrame();
   ImGui::BeginDisabled(m_transformManipulator.IsUsing());
   showMenu();
   showSceneTree();
   ImGui::EndDisabled();

   BIEngine::HumanView::OnPostRender(gt);

   m_bIsWindowFocused = false;
   m_pActorEditorWidget->SetHoveredActorId(BIEngine::Actor::INVALID_ACTOR_ID);
   ImGui::SetNextWindowContentSize(ImVec2(m_screenWidth, m_screenHeight));
   if (ImGui::Begin("Scene")) {
      m_transformManipulator.ShowToolbar();

      m_bIsWindowFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

      if (ImGui::BeginChild("GameRender")) {
         const ImVec2 available = ImGui::GetContentRegionAvail();
         if (available.x > 0 && available.y > 0) {
            ImGui::Image((ImTextureID)m_pGameRenderTargetColorBuffer->GetId(), 
                available, 
                ImVec2(0, 1), 
                ImVec2(1, 0));

            const ImVec2 imageMin = ImGui::GetItemRectMin();
            const ImVec2 imageMax = ImGui::GetItemRectMax();
            const bool imageHovered = ImGui::IsItemHovered();

            const BIEngine::Rect viewport{{imageMin.x, imageMin.y}, {imageMax.x, imageMax.y}};
            const auto actor = BIEngine::g_pApp->m_pGameLogic->GetActor(m_pActorEditorWidget->GetCurrentSelectedActorId());
            const bool allowInteractionWithGizmo = (imageHovered || m_transformManipulator.IsUsing()) && !ImGui::GetIO().WantTextInput;
            m_transformManipulator.Draw(actor, m_pScene->GetCamera()->GetViewMatrix(), m_pScene->GetCamera()->GetProjMatrix(),
               viewport, allowInteractionWithGizmo);
           
            if (imageHovered && !m_transformManipulator.IsOver()) {
               const ImVec2 screenPos = ImGui::GetCursorScreenPos();
               ImVec2 mousePos = ImGui::GetMousePos();

               mousePos.x -= screenPos.x;
               mousePos.y = screenPos.y - mousePos.y;

               BIEngine::ActorId hoveredId = BIEngine::Actor::INVALID_ACTOR_ID;
               if (BIEngine::SharedPtr<ActorPickerInfoStorage> spt = m_pActorPickerInfoStorage.Lock()) {
                   hoveredId = spt->GetActorId(mousePos.x, mousePos.y);
                   m_pActorEditorWidget->SetHoveredActorId(hoveredId);
               }

               if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && hoveredId != BIEngine::Actor::INVALID_ACTOR_ID) {
                  m_pActorEditorWidget->SetCurrentEditableActorId(hoveredId);
               }
            }
         }
      }
      ImGui::EndChild();
   }
   ImGui::End();
   m_transformManipulator.EndFrame();

   BIEngine::GetDefaultFramebuffer()->Bind();
   static const BIEngine::ColorRgba CLEAR_COLOR = BIEngine::ColorRgba(0.0f, 0.5f, 0.5f, 1.0f);
   m_pRenderer->Clear(BIEngine::RenderDevice::ClearFlag::COLOR | BIEngine::RenderDevice::ClearFlag::DEPTH, CLEAR_COLOR);
}

void BIEditorHumanView::showMenu()
{
   if (ImGui::BeginMainMenuBar()) {
      if (ImGui::BeginMenu("File")) {
         if (ImGui::MenuItem("Save World", "CTRL+S")) {
            saveWorld();
         }
         ImGui::EndMenu();
      }
      if (ImGui::BeginMenu("Edit")) {
         if (ImGui::MenuItem("Duplicate", "CTRL+D")) {
            duplicateActor();
         }
         ImGui::EndMenu();
      }
      ImGui::EndMainMenuBar();
   }
}

void BIEditorHumanView::showSceneTree()
{
   if (ImGui::Begin("World")) {
      for (const auto& actor : BIEngine::g_pApp->m_pGameLogic->GetActors()) {
         if (actor.second->GetParent() != nullptr) {
            continue;
         }

         showActorTreeNode(actor.second);
      }

   }
   ImGui::End();
}

void BIEditorHumanView::showActorTreeNode(BIEngine::SharedPtr<BIEngine::Actor> pActor)
{
   ImGuiTreeNodeFlags nodeFlags = ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_OpenOnArrow;
   const bool isSelected = pActor->GetId() == m_pActorEditorWidget->GetCurrentSelectedActorId();
   if (isSelected) {
      nodeFlags |= ImGuiTreeNodeFlags_Selected;
   }

   if (pActor->GetChildren().Size() == 0) {
      nodeFlags |= ImGuiTreeNodeFlags_Leaf;
   }

   const bool isOpened = ImGui::TreeNodeEx((void*)pActor.Get(), nodeFlags, pActor->GetName().CStr());

   if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
      m_pActorEditorWidget->SetCurrentEditableActorId(pActor->GetId());
   }

   if (isOpened) {
      for (const auto& child : pActor->GetChildren()) {
         ImGui::Indent(3.0f);
         showActorTreeNode(child);
         ImGui::Unindent(3.0f);
      }
   }

   if (pActor->GetId() == m_pActorEditorWidget->GetCurrentSelectedActorId()) {
      m_pActorEditorWidget->Show();
   }
}

void BIEditorHumanView::saveWorld()
{
   const BIEngine::String fileName = BIEngine::String(BIGAME_SOURCE_ASSETS) + "/" + BIEngine::g_pApp->m_options.mainWorldResNamePath + "/World.xml";

   tinyxml2::XMLDocument worldDoc;
   tinyxml2::XMLElement* const pWorldRootElement = worldDoc.NewElement("World");
   tinyxml2::XMLElement* const pActorsRoot = worldDoc.NewElement("Actors");

   for (const auto& actor : BIEngine::g_pApp->m_pGameLogic->GetActors()) {
      if (actor.second->GetParent() != nullptr) {
         continue;
      }

      tinyxml2::XMLElement* const pActorElement = actor.second->ToXML(&worldDoc);
      pActorsRoot->LinkEndChild(pActorElement);
   }
   pWorldRootElement->LinkEndChild(pActorsRoot);


   tinyxml2::XMLElement* const pScriptElement = worldDoc.NewElement("Script");

   const BIEngine::String preLoadScriptPath = BIEngine::g_pApp->m_options.mainWorldResNamePath + "/world_pre_init.luau";
   pScriptElement->SetAttribute("preLoad", preLoadScriptPath.CStr());

   const BIEngine::String postLoadScriptPath = BIEngine::g_pApp->m_options.mainWorldResNamePath + "/world_post_init.luau";
   pScriptElement->SetAttribute("postLoad", postLoadScriptPath.CStr());

   pWorldRootElement->LinkEndChild(pScriptElement);


   worldDoc.LinkEndChild(pWorldRootElement);

   worldDoc.SaveFile(fileName.CStr());
}

static void editorHumanViewUpdateDuplicateActorName(BIEngine::String& name)
{
   std::size_t pos = name.RFind('_');
   if (pos == BIEngine::String::NPos) {
      name += "_0";
      return;
   }

   BIEngine::String numStr;
   for (std::size_t i = pos + 1; i < name.Size(); ++i) {
      if (name[i] < '0' || name[i] > '9') {
         name += "_0";
         return;
      }

      numStr += name[i];
   }

   if (numStr.Size() == 0) {
      name += "_0";
      return;
   }

   int num = BIEngine::Stoi(numStr.CStr());

   ++num;

   numStr = BIEngine::ToString(num);
   name.Replace(pos + 1, name.Size() - pos - 1, numStr.CStr());
}

void BIEditorHumanView::duplicateActor()
{
   const BIEngine::SharedPtr<BIEngine::Actor> pActor = BIEngine::g_pApp->m_pGameLogic->GetActor(m_pActorEditorWidget->GetCurrentSelectedActorId());

   tinyxml2::XMLDocument actorXmlDoc;
   tinyxml2::XMLElement* const pActorElement = pActor->ToXML(&actorXmlDoc);
   actorXmlDoc.LinkEndChild(pActorElement);

   const char* name = pActorElement->Attribute("name");
   BIEngine::String strName = name;
   editorHumanViewUpdateDuplicateActorName(strName);
   pActorElement->SetAttribute("name", strName.CStr());

   BIEngine::g_pApp->m_pGameLogic->CreateActor(pActorElement);
}

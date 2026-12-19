#include "GameApp.h"

#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>

#include "../ResourceCache/ResourceFileSystem.h"
#include "../Renderer/ShadersLoader.h"
#include "../Renderer/ImageLoader.h"
#include "../Renderer/TextureLoader.h"
#include "../Renderer/MeshLoader.h"
#include "../Renderer/SkinnedMeshLoader.h"
#include "../Graphics/ModelLoader.h"
#include "../Graphics/AnimationLoader.h"
#include "../Movement/TrajectoryLoader.h"
#include "../Graphics/AnimationGraph.h"
#include "../Graphics/MaterialLoader.h"
#include "../Audio/SoundLoader.h"
#include "../ResourceCache/XmlLoader.h"
#include "../UserInterface/HumanView.h"
#include "../Scripting/ScriptRuntime.h"

#include <filesystem>

namespace BIEngine {

GameApp* g_pApp = nullptr;
GameLogic* g_pGameLogic = nullptr;

// Константы для хранилища инициализации кэша ресурсов
const unsigned int RESOURCE_CACHE_SIZE_MB = 2 * 1024;    // Размер кэша ресурсов в Мб

SharedPtr<ResourceFileSystem> CreateResourceFileSystem(bool useDevelopmentAssets)
{
   constexpr const char* ConfigPath = "ResourceFileSystem.xml";
   std::error_code error;
   if (std::filesystem::exists(ConfigPath, error) || error) {
      return ResourceFileSystem::FromConfig(ConfigPath);
   }

   auto resources = MakeShared<ResourceFileSystem>();
   if (useDevelopmentAssets) {
      resources->Mount(MakeShared<ResourceDirFile>("Assets"));
   } else {
      resources->Mount(MakeShared<ResourceZipFile>("Assets.zip"));
   }
   return resources;
}

GameApp::GameApp(SharedPtr<GameLogic> pGameLogic)
   : m_pGameLogic(pGameLogic)
{
   g_pApp = this;
   g_pGameLogic = m_pGameLogic.Get();
}

GameApp::~GameApp()
{
   if (g_pApp == this) {
      g_pGameLogic = nullptr;
      g_pApp = nullptr;
   }
}

bool GameApp::Init()
{
   Logger::SetFrameNum(m_frameNum);

   // Инициализация кэша ресурсов
   auto resources = CreateResourceFileSystem(m_options.useDevelopmentAssets);
   if (!resources || !ResCache::Create(RESOURCE_CACHE_SIZE_MB, resources)) {
      return false;
   }

   ResCache::Get()->RegisterLoader(MakeShared<XmlResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<JpgResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<PngResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<VertexShaderResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<FragmentShaderResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<GeometryShaderResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<UtilityShaderResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<ShaderProgramResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<ModelResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<SkinnedMeshResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<MeshResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<AnimationResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<TrajectoryResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<AnimationGraphLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<TextureResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<MaterialResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<OggResourceLoader>());
   ResCache::Get()->RegisterLoader(MakeShared<WavResourceLoader>());

   if (!ScriptRuntime::Get().Execute("Scripts/init.luau")) {
      return false;
   }

   m_gt.Start();

   return m_pGameLogic->Init();
}

SharedPtr<HumanView> GameApp::TryGetHumanView(unsigned int playerId)
{
   unsigned int currentPlayerId = 0;
   for (GameViewList::Iterator i = m_pGameLogic->m_gameViews.Begin(); i != m_pGameLogic->m_gameViews.End(); ++i) {
      if ((*i)->GetType() == GameViewType::Human) {
         if (currentPlayerId != playerId) {
            ++currentPlayerId;
            continue;
         }

         return StaticPointerCast<HumanView>(*i);
      }
   }

   return SharedPtr<HumanView>();
}

void GameApp::Close()
{
   m_pGameLogic->Terminate();

   // Освобождение кэша ресурсов
   ResCache::Destroy();
}

void GameApp::OnUpdate(GameTimer& gt)
{
   m_pGameLogic->OnUpdate(gt);
}

void GameApp::ProcessInput(const GameTimer& gt)
{
}

void GameApp::OnRender(const GameTimer& gt)
{
   ImGui_ImplOpenGL3_NewFrame();
   ImGui_ImplGlfw_NewFrame();
   ImGui::NewFrame();

   m_pGameLogic->OnRender(gt);
   m_pGameLogic->OnRenderDebug(gt);

   ImGui::Render();
   ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void GameApp::Process()
{
   Logger::SetFrameNum(m_frameNum);
   m_gt.Tick();

   ProcessInput(m_gt);

   const float fixedFpsDelta = 1.0f / m_options.fixedFps;
   m_fixedUpdateAccumulatedTime += m_gt.DeltaTime();
   while (m_fixedUpdateAccumulatedTime >= fixedFpsDelta)
   {
       m_pGameLogic->OnFixedUpdate(fixedFpsDelta);
       m_fixedUpdateAccumulatedTime -= fixedFpsDelta;
   }

   // Обновление логики
   ScriptRuntime::Get().Update(m_gt.DeltaTime());
   OnUpdate(m_gt);
   // Отрисовка
   OnRender(m_gt);

   ++m_frameNum;
}

void GameApp::OnPointerMove(float xpos, float ypos)
{
   m_pGameLogic->OnPointerMove(xpos, ypos);
}

void GameApp::SetPointerButton(int button, bool state)
{
   m_pGameLogic->SetPointerButton(button, state);
}

void GameApp::SetKey(int key, int scancode, bool pressed)
{
   if (key >= 0 && key < 1024) {
      m_pGameLogic->SetKey(key, scancode, pressed);
   }
}

} // namespace BIEngine

#pragma once

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include "../StdLib/SharedPtr.h"
#include "GameLogic.h"

namespace BIEngine {

String GetAssetsDirectory();

struct Options {
   String playerName;

   // Указывает, использовать ли хранилище ресурсов как обычную папку, или нет
   // То есть, если значение true - будет использована обычная папка
   // Если значение false - архив
   bool useDevelopmentAssets = false;
   bool isEditorMode = false;

   // Имя мира, который загрузится первым
   String mainWorldResNamePath = "Worlds/World";

   String hostAddress = "";
   uint16_t hostPort = 0;

   unsigned int fixedFps = 30;

   unsigned int screenWidth = 1024;
   unsigned int screenHeight = 768;
   bool maximazeWindow = false;
};

// Данный класс инициализирует все системы игрового движка и отвечает за взаимодейтсвие движка и ОС
class GameApp {
public:
   explicit GameApp(SharedPtr<GameLogic> pGameLogic);
   virtual ~GameApp();

   GameApp(const GameApp& orig) = delete;
   GameApp& operator=(const GameApp& rhs) = delete;

   virtual bool Init();
   virtual void Close();

   SharedPtr<HumanView> TryGetHumanView(unsigned int playerId);

   virtual const char* GetGameTitle() = 0; // Принудительный метод заставить пользователя дать явное название игре

   void Process();

   // Обработчик событий устройств ввода
   void OnPointerMove(float xpos, float ypos);
   void SetPointerButton(int button, bool state);
   void SetKey(int key, int scancode, bool pressed);

   const GameTimer& GetGameTimer() const
   {
      return m_gt;
   }

private:
   void ProcessInput(const GameTimer& gt);
   void OnUpdate(GameTimer& gt);
   void OnRender(const GameTimer& gt);

public:
   const SharedPtr<GameLogic> m_pGameLogic;

   Options m_options;

private:
   GameTimer m_gt;
   uint32_t m_frameNum = 0;
   float m_fixedUpdateAccumulatedTime = 0.0f;
};

extern GameApp* g_pApp;
} // namespace BIEngine

#include "TemplateGameNameController.h"

#include "BIEngine/StdLib/Assert.h"

#include "BIEventListener.h"

bool TemplateGameNameController::OnPointerMove(const Point& mousePos, const int radius)
{
   m_currentPointerPos = mousePos;

   BIEngine::SharedPtr<EvtData_OnPointerMove> pEvent = BIEngine::MakeShared<EvtData_OnPointerMove>(0, m_currentPointerPos);
   BIEngine::EventManager::Get()->QueueEvent(pEvent);

   return true;
}

static void gameControllerSetMouseButtonStatus(unsigned char& statuses, TemplateGameNameController::MouseButton mouseButton)
{
   const int statusIdx = static_cast<int>(mouseButton);
   statuses |= (1u << statusIdx);
}

static void gameControllerClearMouseButtonStatus(unsigned char& statuses, TemplateGameNameController::MouseButton mouseButton)
{
   const int statusIdx = static_cast<int>(mouseButton);
   statuses &= ~(1u << statusIdx);
}

bool TemplateGameNameController::OnPointerButtonDown(const Point& mousePos, const int radius, int buttonCode)
{
   TemplateGameNameController::MouseButton button = static_cast<TemplateGameNameController::MouseButton>(buttonCode);

   gameControllerSetMouseButtonStatus(m_mouseButtonsStatus, button);

   BIEngine::SharedPtr<EvtData_OnPointerButtonDown> pEvent = BIEngine::MakeShared<EvtData_OnPointerButtonDown>(0, m_currentPointerPos, button);
   BIEngine::EventManager::Get()->QueueEvent(pEvent);

   return true;
}

bool TemplateGameNameController::OnPointerButtonUp(const Point& mousePos, const int radius, int buttonCode)
{
   TemplateGameNameController::MouseButton button = static_cast<TemplateGameNameController::MouseButton>(buttonCode);

   gameControllerClearMouseButtonStatus(m_mouseButtonsStatus, button);

   BIEngine::SharedPtr<EvtData_OnPointerButtonUp> pEvent = BIEngine::MakeShared<EvtData_OnPointerButtonUp>(0, m_currentPointerPos, button);
   BIEngine::EventManager::Get()->QueueEvent(pEvent);

   return true;
}

bool TemplateGameNameController::IsMouseButtonPressed(int buttonCode)
{
   return (m_mouseButtonsStatus & (1u << buttonCode));
}

bool TemplateGameNameController::IsKeyPressed(int key) const
{
   BIEngine::Assert(key >= 0 && key < MAX_NUMBER_OF_KEYS, "Get incorrect key code! Got %d but max code is %d", key, MAX_NUMBER_OF_KEYS);
   if (key < 0 || key >= MAX_NUMBER_OF_KEYS) {
      return false;
   }

   return m_isKeyPressed[key];
}

bool TemplateGameNameController::OnKeyDown(int key, int scancode)
{
   BIEngine::Assert(key >= 0 && key < MAX_NUMBER_OF_KEYS, "Get incorrect key code! Got %d but max code is %d", key, MAX_NUMBER_OF_KEYS);
   if (key < 0 || key >= MAX_NUMBER_OF_KEYS) {
      return false;
   }

   // Обновляем таблицу клавиш
   m_isKeyPressed[key] = true;

   BIEngine::SharedPtr<EvtData_OnKeyDown> pEvent = BIEngine::MakeShared<EvtData_OnKeyDown>(0, static_cast<EvtData_OnKeyEvent::Key>(key));
   BIEngine::EventManager::Get()->QueueEvent(pEvent);

   return true;
}

bool TemplateGameNameController::OnKeyUp(int key, int scancode)
{
   BIEngine::Assert(key >= 0 && key < MAX_NUMBER_OF_KEYS, "Get incorrect key code! Got %d but max code is %d", key, MAX_NUMBER_OF_KEYS);
   if (key < 0 || key >= MAX_NUMBER_OF_KEYS) {
      return false;
   }

   // Обновляем таблицу клавиш
   m_isKeyPressed[key] = false;

   BIEngine::SharedPtr<EvtData_OnKeyUp> pEvent = BIEngine::MakeShared<EvtData_OnKeyUp>(0, static_cast<EvtData_OnKeyEvent::Key>(key));
   BIEngine::EventManager::Get()->QueueEvent(pEvent);

   return true;
}

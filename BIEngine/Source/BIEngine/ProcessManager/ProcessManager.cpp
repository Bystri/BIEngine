#include "ProcessManager.h"

#include <iostream>

#include "../Utilities/Logger.h"

namespace BIEngine {

ProcessManager* ProcessManager::s_pSingleton = nullptr;

ProcessManager::ProcessManager() {}

ProcessManager::~ProcessManager()
{
   ClearAllProcesses();
}

bool ProcessManager::Create()
{
   if (s_pSingleton) {
      Logger::WriteLog(Logger::LogType::ERROR, "Overwriting ProcessManager singleton");
      if (s_pSingleton) {
         delete s_pSingleton;
         s_pSingleton = nullptr;
      }
   }

   s_pSingleton = new ProcessManager();
   if (s_pSingleton)
      return true;

   return false;
}

void ProcessManager::Destroy()
{
   if (s_pSingleton) {
      delete s_pSingleton;
      s_pSingleton = nullptr;
   }
}

unsigned int ProcessManager::UpdateProcesses(const GameTimer& gt)
{
   unsigned short int successCount = 0;
   unsigned short int failCount = 0;

   ProcessList::Iterator it = m_processList.Begin();
   while (it != m_processList.End()) {
      StrongProcessPtr pCurrProcess = *it;

      if (pCurrProcess->GetState() == Process::State::UNINITIALIZED) {
         pCurrProcess->OnInit();
      }

      if (pCurrProcess->GetState() == Process::State::RUNNING) {
         pCurrProcess->OnUpdate(gt.DeltaTime());
      }

      if (pCurrProcess->IsDead()) {
         switch (pCurrProcess->GetState()) {
            case Process::State::SUCCEEDED:
               {
                  pCurrProcess->OnSuccess();
                  StrongProcessPtr pChild = pCurrProcess->RemoveChild();
                  if (pChild)
                     AttachProcess(pChild);
                  else
                     ++successCount;

                  break;
               }
            case Process::State::FAILED:
               {
                  pCurrProcess->OnFail();
                  ++failCount;
                  break;
               }
            case Process::State::ABORTED:
               {
                  pCurrProcess->OnAbort();
                  ++failCount;
                  break;
               }
            default:
               break;
         }

         it = m_processList.Erase(it);
      } else {
         ++it;
      }
   }

   return ((successCount << 16) | failCount);
}

WeakProcessPtr ProcessManager::AttachProcess(StrongProcessPtr pProcess)
{
   m_processList.PushFront(pProcess);
   return WeakProcessPtr(pProcess);
}

void ProcessManager::AbortAllProcesses(bool immediate)
{
   for (auto it = m_processList.Begin(); it != m_processList.End(); ++it) {
      StrongProcessPtr pProcess = *it;
      if (pProcess->IsAlive()) {
         pProcess->SetState(Process::State::ABORTED);

         if (immediate) {
            pProcess->OnAbort();
            it = m_processList.Erase(it);
            --it;
         }
      }
   }
}

void ProcessManager::ClearAllProcesses()
{
   m_processList.Clear();
}

} // namespace BIEngine

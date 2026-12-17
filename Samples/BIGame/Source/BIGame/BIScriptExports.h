#pragma once

#include <lualib.h>
#include "BIEngine/Actors/Actor.h"
#include "BIEngine/EngineCore/GameApp.h"
#include "BIEngine/EngineCore/GameLogic.h"
#include "BIEngine/Scripting/ScriptRuntime.h"
#include "Locomotion/LocomotionInfoComponent.h"
#include "Combat/CombatControllerComponent.h"

inline void RegisterGameScripts()
{
   auto& runtime = BIEngine::ScriptRuntime::Get();
   runtime.Register("setInputVelocity", [](lua_State* state) {
      const auto* velocity = luaL_checkvector(state, 2);
      const auto actor = BIEngine::g_pApp->m_pGameLogic->GetActor(luaL_checkunsigned(state, 1));
      if (actor) {
         auto movement = actor->GetComponent<LocomotionInfoComponent>(LocomotionInfoComponent::g_CompId).Lock();
         if (movement) {
            movement->SetInputVel({velocity[0], velocity[1], velocity[2]});
         }
      }
      return 0;
   });
   runtime.Register("requestMeleeAttack", [](lua_State* state) {
      const auto actor = BIEngine::g_pApp->m_pGameLogic->GetActor(luaL_checkunsigned(state, 1));
      if (actor) {
         auto combat = actor->GetComponent<CombatControllerComponent>(CombatControllerComponent::g_CompId).Lock();
         if (combat) {
            combat->RequestMeleeAttack();
         }
      }
      return 0;
   });
}

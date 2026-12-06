#pragma once

#include <atomic>

#include "settings.h"

using namespace RE;

namespace KnockoutExtensions
{
    // ------------------------------------------------------------------------
    // GetDeadConditionHook
    //
    // IsDeadHook (hook.h) makes the WHOLE engine treat knocked-out actors as
    // dead: AI, combat, detection AND quest conditions. This hook carves quest
    // conditions back out, so a knocked-out NPC is "alive" to anything that
    // uses the GetDead condition function (quest stages and objectives, alias
    // conditions, dialogue conditions, package conditions), while AI, combat
    // and detection keep treating them as dead.
    //
    // How: Skyrim keeps a table of every script/condition command. Each entry
    // (RE::SCRIPT_FUNCTION) holds a pointer to the native function that runs
    // when that command is used as a condition (conditionFunction, offset 0x40).
    // We swap GetDead's pointer for our own wrapper. The wrapper calls the
    // original first, then overrides the answer only when the subject is
    // currently unconscious. Every other life state gets the vanilla answer.
    //
    // No address offsets are hard-coded here: LocateScriptCommand finds the
    // entry by name, so this works on SE, AE and VR alike.
    //
    // Scope note: this only covers the CONDITION system. Papyrus scripts that
    // call Actor.IsDead() go through a separate native function and still see
    // knocked-out actors as dead.
    //
    // Install from the kDataLoaded message in plugin.cpp:
    //     KnockoutExtensions::GetDeadConditionHook::Install();
    // ------------------------------------------------------------------------
    class GetDeadConditionHook
    {
    public:
        static void Install()
        {
            // With IsConsideredDead off, IsDeadHook is never installed, so
            // conditions already see unconscious actors as alive.
            if (!Settings::GetUnconsciousConsideredDead())
            {
                SKSE::log::info("GetDead condition hook skipped: IsConsideredDead is off.");
                return;
            }

            auto* command = SCRIPT_FUNCTION::LocateScriptCommand("GetDead");
            if (!command || !command->conditionFunction)
            {
                SKSE::log::error("GetDead condition hook: could not find the GetDead command entry.");
                return;
            }

            SCRIPT_FUNCTION::Condition_t* replacement = GetDead;
            //void* replacement = GetDead;

            if (command->conditionFunction == replacement)
            {
                return; // already installed (e.g. called twice)
            }

            _GetDead = command->conditionFunction;
            REL::safe_write(reinterpret_cast<std::uintptr_t>(std::addressof(command->conditionFunction)), replacement, sizeof(SCRIPT_FUNCTION::Condition_t*));

            SKSE::log::info("GetDead condition hook installed: quest conditions treat knocked-out actors as alive.");
        }

    private:
        static bool IsKnockedOut(TESObjectREFR* a_ref)
        {
            auto* actor = a_ref ? a_ref->As<Actor>() : nullptr;
            if (!actor) { return false; }

            auto* state = actor->AsActorState();
            return state && state->GetLifeState() == ACTOR_LIFE_STATE::kUnconcious;
        }

        static bool GetDead(TESObjectREFR* a_thisObj, void* a_param1, void* a_param2, double& a_result)
        {
            // Vanilla answer first, so every non-unconscious case is untouched.
            const bool ok = _GetDead(a_thisObj, a_param1, a_param2, a_result);

            if (a_result != 0.0 && IsKnockedOut(a_thisObj))
            {
                a_result = 0.0; // "not dead"

                // Log only the first override, as in-game proof the engine
                // is routing GetDead conditions through this hook.
                if (!loggedFirstOverride.exchange(true))
                {
                    SKSE::log::info("GetDead condition override active (first actor: {} {:08X}).",
                        a_thisObj->GetName(), a_thisObj->GetFormID());
                }
            }
            return ok;
        }

        static inline SCRIPT_FUNCTION::Condition_t* _GetDead = nullptr;
        static inline std::atomic<bool> loggedFirstOverride{ false };
    };
}

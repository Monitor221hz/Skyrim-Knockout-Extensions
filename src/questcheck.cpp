#include "questcheck.h"

namespace KnockoutExtensions
{
    SCRIPT_FUNCTION::Condition_t* GetDeadConditionHook::_GetDead = nullptr;
    std::atomic<bool> GetDeadConditionHook::loggedFirstOverride{ false };

    void GetDeadConditionHook::Install()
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

        if (command->conditionFunction == replacement)
        {
            return; // already installed (e.g. called twice)
        }

        _GetDead = command->conditionFunction;
        REL::safe_write(reinterpret_cast<std::uintptr_t>(std::addressof(command->conditionFunction)), &replacement, sizeof(replacement));

        SKSE::log::info("GetDead condition hook installed: quest conditions treat knocked-out actors as alive.");
    }

    bool GetDeadConditionHook::IsKnockedOut(TESObjectREFR* a_ref)
    {
        auto* actor = a_ref ? a_ref->As<Actor>() : nullptr;
        if (!actor) { return false; }

        auto* state = actor->AsActorState();
        return state && state->GetLifeState() == ACTOR_LIFE_STATE::kUnconcious;
    }

    bool GetDeadConditionHook::GetDead(TESObjectREFR* a_thisObj, void* a_param1, void* a_param2, double& a_result)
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
}

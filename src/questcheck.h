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
        static void Install();

    private:
        static bool IsKnockedOut(TESObjectREFR* a_ref);

        static bool GetDead(TESObjectREFR* a_thisObj, void* a_param1, void* a_param2, double& a_result);

        static SCRIPT_FUNCTION::Condition_t* _GetDead;
        static std::atomic<bool> loggedFirstOverride;
    };
}

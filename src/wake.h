#pragma once

#include "knockout.h"
#include "settings.h"
#include "util.h"

using namespace RE;

namespace KnockoutExtensions
{
    // ------------------------------------------------------------------------
    // WakeInputHandler
    //
    // Lets the player wake a knocked-out NPC with a dedicated key ([Wake]
    // WakeKey in Settings.ini) while looking at them. Activate is left alone,
    // so tapping it still loots and holding it still drags the body.
    //
    // Guards against waking someone by accident:
    //   - the crosshair must be on the NPC, which also means they are within
    //     activate reach
    //   - the key must be held for WakeHoldSeconds (0 = wake on press)
    //   - one wake per key press; you can't hold the key and sweep across
    //     several bodies
    //   - nothing happens in menus, dialogue, or while activate controls are
    //     disabled (cutscenes, scripted sequences)
    //
    // Key codes use the SKSE/MCM numbering: keyboard scan codes, 256+ for
    // mouse buttons, 266+ for gamepad buttons.
    //
    // Register from the kInputLoaded message in plugin.cpp:
    //     KnockoutExtensions::WakeInputHandler::Register();
    // ------------------------------------------------------------------------
    class WakeInputHandler : public BSTEventSink<InputEvent*>
    {
    public:
        static WakeInputHandler* GetSingleton();
        static void Register();

        BSEventNotifyControl ProcessEvent(InputEvent* const* a_event, BSTEventSource<InputEvent*>* a_source) override;

    private:

        //Defines empty constructor without writing a body
        WakeInputHandler() = default;

        // Converts an engine button event to the SKSE/MCM key code numbering.
        static std::uint32_t ToKeyCode(ButtonEvent* a_button);

        static void TryWakeCrosshairTarget();

        bool firedThisPress = false;
    };
}

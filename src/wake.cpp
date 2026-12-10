#include "wake.h"

namespace KnockoutExtensions
{
    WakeInputHandler* WakeInputHandler::GetSingleton()
    {
        static WakeInputHandler singleton;
        return std::addressof(singleton);
    }

    void WakeInputHandler::Register()
    {
        auto* inputManager = BSInputDeviceManager::GetSingleton();
        if (!inputManager)
        {
            SKSE::log::error("Wake key: input manager unavailable, waking disabled.");
            return;
        }
        inputManager->AddEventSink(GetSingleton());
        SKSE::log::info("Wake key handler registered (key {}, hold {:.2f}s).",
            Settings::GetWakeKey(), Settings::GetWakeHoldSeconds());
    }

    BSEventNotifyControl WakeInputHandler::ProcessEvent(InputEvent* const* a_event, BSTEventSource<InputEvent*>*)
    {
        const auto wakeKey = Settings::GetWakeKey();
        if (!a_event || wakeKey <= 0)
        {
            return BSEventNotifyControl::kContinue;
        }

        for (auto* event = *a_event; event; event = event->next)
        {
            auto* button = event->AsButtonEvent();
            if (!button || ToKeyCode(button) != static_cast<std::uint32_t>(wakeKey))
            {
                continue;
            }

            if (button->IsDown() || button->IsUp())
            {
                firedThisPress = false; // new press, or released
            }
            if (!button->IsPressed() || firedThisPress)
            {
                continue;
            }
            if (button->HeldDuration() < Settings::GetWakeHoldSeconds())
            {
                continue;
            }

            firedThisPress = true;
            TryWakeCrosshairTarget();
        }
        return BSEventNotifyControl::kContinue;
    }

    std::uint32_t WakeInputHandler::ToKeyCode(ButtonEvent* a_button)
    {
        const auto id = a_button->GetIDCode();
        switch (a_button->GetDevice())
        {
        case INPUT_DEVICE::kKeyboard:
            return id;
        case INPUT_DEVICE::kMouse:
            return id + static_cast<std::uint32_t>(KeyUtil::KBM_OFFSETS::kMacro_MouseButtonOffset);
        case INPUT_DEVICE::kGamepad:
            return KeyUtil::Interpreter::GamepadMaskToKeycode(id);
        default:
            return static_cast<std::uint32_t>(KeyUtil::MACRO_LIMITS::kMaxMacros); // never matches
        }
    }

    void WakeInputHandler::TryWakeCrosshairTarget()
    {
        auto* ui = UI::GetSingleton();
        if (!ui || ui->GameIsPaused() || ui->IsMenuOpen(DialogueMenu::MENU_NAME))
        {
            return;
        }

        auto* controls = ControlMap::GetSingleton();
        if (!controls || !controls->IsActivateControlsEnabled())
        {
            return;
        }

        auto* pick = CrosshairPickData::GetSingleton();
        if (!pick)
        {
            return;
        }

        auto targetRef = pick->GetActiveTarget().get();
        auto* actor = targetRef ? targetRef->As<Actor>() : nullptr;
        if (!actor || actor->IsPlayerRef())
        {
            return;
        }

        auto* state = actor->AsActorState();
        if (!state || state->GetLifeState() != ACTOR_LIFE_STATE::kUnconcious)
        {
            return;
        }

        // Do the actual wake at the next safe point on the main thread,
        // like the concussion hooks do. The handle guards against the
        // actor unloading before the task runs.
        auto* taskInterface = SKSE::GetTaskInterface();
        if (!taskInterface) { return;}
        auto handle = actor->CreateRefHandle();
        //SKSE::GetTaskInterface()->AddTask(
        taskInterface->AddTask([handle]() {
            auto ref = handle.get();
            if (auto* target = ref ? ref->As<Actor>() : nullptr)
            {
                KnockoutHandler::WakeUp(target);
            }
        });
    }
}

#pragma once

#include "SimpleIni.h"

namespace KnockoutExtensions
{
    class Settings
    {
        public: 

        static void Load()
        {
            constexpr auto path = L"Data/SKSE/Plugins/Knockout_Extensions/Settings.ini";

            CSimpleIniA ini;
            ini.SetUnicode();

            if (const auto rc = ini.LoadFile(path); rc < 0)
            {
                SKSE::log::error("Failed to load settings.ini!");
                return;
            }
            knockoutTriggerOptions.backBash = ini.GetBoolValue("Triggers", "BackBash", true);
            knockoutTriggerOptions.bleedoutBash = ini.GetBoolValue("Triggers", "BleedoutBash", true);
            knockoutTriggerOptions.essentialDown = ini.GetBoolValue("Triggers", "EssentialDown", true);
            knockoutTriggerOptions.humanoidOnly = ini.GetBoolValue("Triggers", "HumanoidOnly", true);
            knockoutTriggerOptions.brawlKnockouts = ini.GetBoolValue("Triggers", "BrawlKnockouts", true); 
            knockoutTriggerOptions.finishOff = ini.GetBoolValue("Triggers", "FinishOff", true); 

            unconsciousStatusOptions.durationHours = static_cast<float>(ini.GetDoubleValue("Status", "UnconsciousDuration", 8.0));
            unconsciousStatusOptions.isCrime = ini.GetBoolValue("Status", "IsCrime", true);
            unconsciousStatusOptions.isConsideredDead = ini.GetBoolValue("Status", "IsConsideredDead", true); 

            wakeOptions.key = static_cast<int>(ini.GetLongValue("Wake", "WakeKey", 34));
            wakeOptions.holdSeconds = static_cast<float>(ini.GetDoubleValue("Wake", "WakeHoldSeconds", 0.5));

        }

        [[nodiscard]] static bool GetTriggerEssentialDown() { return knockoutTriggerOptions.essentialDown; }

        [[nodiscard]] static bool GetTriggerBackBash() { return knockoutTriggerOptions.backBash; }

        [[nodiscard]] static bool GetTriggerBleedoutBash() { return knockoutTriggerOptions.backBash; }

        [[nodiscard]] static bool GetTriggerBrawl() { return knockoutTriggerOptions.brawlKnockouts; }

        [[nodiscard]] static float GetUnconsciousDuration() { return unconsciousStatusOptions.durationHours; }

        [[nodiscard]] static bool GetKnockoutIsCrime() { return unconsciousStatusOptions.isCrime; }

        [[nodiscard]] static bool GetUnconsciousConsideredDead() { return unconsciousStatusOptions.isConsideredDead; }

        [[nodiscard]] static bool GetKnockoutHumanoidOnly() { return knockoutTriggerOptions.humanoidOnly; }

        [[nodiscard]] static bool GetFinishOff() { return knockoutTriggerOptions.finishOff; }

        [[nodiscard]] static int GetWakeKey() { return wakeOptions.key; }

        [[nodiscard]] static float GetWakeHoldSeconds() { return wakeOptions.holdSeconds; }


        private:

        struct KnockoutTriggers
        {
            bool essentialDown = true;
            bool backBash = true;
            bool bleedoutBash = true;
            bool humanoidOnly = true; 
            bool brawlKnockouts = true;
            bool finishOff = true;
        };

        struct UnconsciousStatus
        {
            float durationHours = 4.0f;
            bool isCrime = true;
            bool isConsideredDead = true; 
        };


        static inline KnockoutTriggers knockoutTriggerOptions; 

        static inline UnconsciousStatus unconsciousStatusOptions; 

        struct WakeOptions
        {
            int key = 34;             // G; 0 or less disables waking
            float holdSeconds = 0.5f; // 0 wakes on press
        };

        static inline WakeOptions wakeOptions;



    };


}
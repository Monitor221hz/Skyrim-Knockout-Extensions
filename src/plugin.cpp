#include "log.h"
#include "hook.h"
#include "settings.h"
#include "questcheck.h"
#include "wake.h"

void OnDataLoaded()
{
   
}

void MessageHandler(SKSE::MessagingInterface::Message* a_msg)
{
	if (!a_msg) { return; }
	switch (a_msg->type) {
	case SKSE::MessagingInterface::kDataLoaded:
		KnockoutExtensions::KnockoutHandler::SyncTime();
        KnockoutExtensions::Settings::Load();
		KnockoutExtensions::GetDeadConditionHook::Install();
		break;
	case SKSE::MessagingInterface::kInputLoaded:
		KnockoutExtensions::WakeInputHandler::Register();
		break;
	case SKSE::MessagingInterface::kPostLoad:
		break;
	case SKSE::MessagingInterface::kPreLoadGame:
		break;
	case SKSE::MessagingInterface::kPostLoadGame:
		KnockoutExtensions::KnockoutHandler::SyncTime();
		KnockoutExtensions::Settings::Load();
		KnockoutExtensions::KnockoutHandler::PopulateOnLoad();
        break;
	case SKSE::MessagingInterface::kNewGame:
		KnockoutExtensions::KnockoutHandler::SyncTime();
		KnockoutExtensions::Settings::Load();
		KnockoutExtensions::KnockoutHandler::ClearOnLoad();
		break;
	}
}
void InitializeSerialization()
{
	SKSE::log::trace("Initializing cosave serialization...");
	auto *serde = SKSE::GetSerializationInterface();
	if (!serde)
	{
		SKSE::log::error("Serialization interface unavailable; unconscious actors won't be saved.");
		return;
	}
	serde->SetUniqueID(KnockoutExtensions::SerializeCode);
	serde->SetSaveCallback(KnockoutExtensions::KnockoutHandler::GameSaveCallback);
	serde->SetRevertCallback(KnockoutExtensions::KnockoutHandler::GameRevertCallback);
	serde->SetLoadCallback(KnockoutExtensions::KnockoutHandler::GameLoadCallback);
	serde->SetFormDeleteCallback(KnockoutExtensions::KnockoutHandler::FormDeleteCallback);
	SKSE::log::trace("Cosave serialization initialized.");
}


SKSEPluginLoad(const SKSE::LoadInterface *skse) {
	SKSE::Init(skse, { .log = false, .trampoline = true, .trampolineSize = 128 });
    SKSE::Init(skse);
	SetupLog();


    auto* messaging = SKSE::GetMessagingInterface();
	if (!messaging || !messaging->RegisterListener("SKSE", MessageHandler)) {
		return false;
	}
	// InitializeSerialization();
	KnockoutExtensions::Settings::Load();
	KnockoutExtensions::UnconsciousFuncHook::Install();
	KnockoutExtensions::BleedoutStateHook::Install();
	KnockoutExtensions::MainUpdateHook::Install();
	KnockoutExtensions::HitEventHook::Install();
	KnockoutExtensions::ConcussionStateHook::Install(); 

	KnockoutExtensions::PlayerActivateHook::Install(); 
	if (KnockoutExtensions::Settings::GetUnconsciousConsideredDead())
	{
		KnockoutExtensions::IsDeadHook::Install(); 
	}
	// KnockoutExtensions::RagdollStateHook::Install(); 
	
    return true;
}


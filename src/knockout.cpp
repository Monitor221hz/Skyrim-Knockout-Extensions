#include "knockout.h"
#include <limits>

namespace KnockoutExtensions
{
    void KnockoutHandler::InterruptAll(Actor *a_actor)
    {
        if (!a_actor) { return; }
        if (a_actor->IsInCombat())
        {
            a_actor->StopCombat();
        }
        a_actor->InterruptCast(false); 
        //a_actor->PauseCurrentDialogue();
        a_actor->StopCurrentDialogue();
        a_actor->StopInteractingQuick(true);  
    }

    void KnockoutHandler::QueueUnconsciousAfterKillMove(Actor* a_actor, Actor* a_attacker)
    {
        if (!a_actor) { return; }
        ActorHandle target_handle = a_actor->CreateRefHandle();
        ActorHandle attacker_handle = a_attacker ? a_attacker->CreateRefHandle() : ActorHandle{};
        PendingKnockout entry {
            target_handle,
            attacker_handle
        };

        WriteLocker locker(pendingLock);
        for (auto& entry : pendingKillMoveKnockouts)
        {
            if (entry.target == target_handle) { return; }
        }
        pendingKillMoveKnockouts.push_back(std::move(entry));
    }

    void KnockoutHandler::UpdatePendingKillMoveKnockouts()
    {
        std::vector<PendingKnockout> ready;
        {
            WriteLocker locker(pendingLock);
            auto it = pendingKillMoveKnockouts.begin();
            while (it != pendingKillMoveKnockouts.end())
            {
                auto target = it->target.get();
                if (target && target->IsInKillMove())
                {
                    ++it;                                   // still animating: keep it
                    continue;
                }
                if (target) { ready.push_back(*it); }       // finished: move it out
                it = pendingKillMoveKnockouts.erase(it);    // gone or finished: remove it
            }
        }

        for (auto& entry : ready)                           // no lock held from here on
        {
            auto target = entry.target.get();
            if (!target || target->IsDead()) { continue; }
            auto attacker = entry.attacker.get();
            target->SetLifeState(ACTOR_LIFE_STATE::kUnconcious);
            ApplyUnconscious(target.get(), attacker.get());
            TrackActor(target.get());
        }
    }

    bool KnockoutHandler::IsInBrawl(Actor* a_actor)
    {
        if (!a_actor) { return false; }

        auto* aliasArray = a_actor->extraList.GetByType<ExtraAliasInstanceArray>();
        if (!aliasArray) { return false; }

        BSReadLockGuard lock(aliasArray->lock);
        for (auto* instance : aliasArray->aliases)
        {
            auto* quest = instance ? instance->quest : nullptr;
            if (quest && quest->GetFormID() == BrawlQuestFormID && quest->IsRunning())
            {
                return true;
            }
        }
        return false;
    }

    bool KnockoutHandler::CanPassOut(Actor* a_actor)
    {
        if (!a_actor) { return false; }
        // The brawl quest only registers a win when the opponent enters
        // bleedout; a knockout skips that and leaves the brawl stuck.
        if (IsInBrawl(a_actor)) { return false; }
        auto* scene = a_actor->GetCurrentScene(); 
        if (Settings::GetKnockoutHumanoidOnly())
        {
            auto* race = a_actor->GetRace();
            auto* bodyPartData = race ? race->bodyPartData : nullptr;
            if (!bodyPartData || bodyPartData->GetFormID() != 0x1d)
            {
                return false; 
            }
        }
        if (scene != nullptr && scene->isPlaying) //scene->isRunning
        {
            int i = 0; 
            for(auto formId : scene->actors)
            {
                if (formId == a_actor->GetFormID())
                {
                    if (!scene->actorFlags[i].any(SCENE_ACTOR_FLAG::kOptional))
                    {
                        //RE::DebugNotification("Non-optional actors in active Scenes cannot become unconscious.");
                        RE::SendHUDMessage::ShowHUDMessage("Non-optional actors in active Scenes cannot become unconscious.");
                        return false; 
                    }
                }
                i++; 
            }
        } 

        auto& extraList = a_actor->extraList; 
        if (extraList.HasType(ExtraDataType::kAliasInstanceArray))
        {
            auto* extra_ref_alias_array = extraList.GetByType<ExtraAliasInstanceArray>(); 
            if (!extra_ref_alias_array) { return true; }
            BSReadLockGuard extra_lock(extra_ref_alias_array->lock); 
            for(auto* extra_alias_instance : extra_ref_alias_array->aliases)
            {
                if (!extra_alias_instance) { continue; }
                auto* quest = extra_alias_instance->quest;
                if (!quest || !quest->IsRunning() || quest->GetType() != QUEST_DATA::Type::kMainQuest) { continue; }
                BSReadLockGuard lock(extra_alias_instance->quest->aliasAccessLock);
                if (auto* alias = extra_alias_instance->alias)
                {
                    if (alias->flags.any(BGSBaseAlias::FLAGS::kReserves) && !alias->flags.any(BGSBaseAlias::FLAGS::kAllowDead))
                    {
                        //RE::DebugNotification("Reserved, death disallowed actors cannot be unconscious to prevent breaking quests.");
                        RE::SendHUDMessage::ShowHUDMessage("Reserved, death disallowed actors cannot be unconscious to prevent breaking quests.");
                        return false; 
                    }
                }
            }

        }
        return true; 
    }
    void KnockoutHandler::SetUnconsciousFlags(Actor* a_actor)
    {
        if (!a_actor) { return; }
        auto* actor_state = a_actor->AsActorState(); 
        auto& rtd = a_actor->GetActorRuntimeData();
        if (actor_state)
        {
            auto& state1 = actor_state->actorState1; 
            state1.knockState = KNOCK_STATE_ENUM::kDown;
            state1.sitSleepState = SIT_SLEEP_STATE::kIsSleeping; 
        }
        rtd.boolFlags.set(Actor::BOOL_FLAGS::kDoNotShowOnStealthMeter);
        auto& extraList = a_actor->extraList; 
        // a_actor->AddChange(Actor::ChangeFlags::kLifeState);
        // extraList.SetExtraFlags(ExtraFlags::Flag::kBlockPlayerActivate, false); 
        // extraList.SetExtraFlags(ExtraFlags::Flag::kNone, true);
        // a_actor->SetActivationBlocked(false);
    }
    void KnockoutHandler::ApplyUnconscious(Actor *a_actor)
    {
        if (!a_actor) { return; }
        ReadLocker locker(actorLock);
        if (actorIDMap.count(a_actor->GetFormID()) > 0) { return; }
        locker.unlock();
        InterruptAll(a_actor); 
        NiPoint3 actorPos = a_actor->GetPosition();
        auto& rtd = a_actor->GetActorRuntimeData();
        if (a_actor->Is3DLoaded())
        {
            a_actor->SetLifeState(ACTOR_LIFE_STATE::kAlive);
            ActorUtil::Physics::PushActorAway(a_actor->GetActorRuntimeData().currentProcess, a_actor, &actorPos, std::numeric_limits<float>::min());
            a_actor->SetLifeState(ACTOR_LIFE_STATE::kUnconcious);
        }
        SetUnconsciousFlags(a_actor); 
    }
    void KnockoutHandler::ApplyUnconscious(Actor *a_actor, Actor *a_causer)
    {
        if (!a_actor) { return; }
        // No known causer (e.g. a poison whose caster is gone): knock out
        // without the crime/witness handling, which needs someone to blame.
        if (!a_causer)
        {
            ApplyUnconscious(a_actor);
            return;
        }
        ReadLocker locker(actorLock);
        if (actorIDMap.count(a_actor->GetFormID()) > 0) { return; }
        locker.unlock();
        InterruptAll(a_actor); 
        uint64_t witnessCount; 
        auto& rtd = a_actor->GetActorRuntimeData();
        if (rtd.movementController && rtd.movementController->GetAIDriven())
        {
            rtd.movementController->SetControlsDriven(); 
        }
        if (ActorUtil::Detection::GetHighestDetectionValue(a_causer, &witnessCount) > 0 && Settings::GetKnockoutIsCrime())
        {
            ActorUtil::Detection::SendAssaultAlarm(a_actor, a_causer, false);
            rtd.boolBits.set(Actor::BOOL_BITS::kMurderAlarm);
        }
        if (a_actor->Is3DLoaded())
        {
            NiPoint3 actorPos = a_causer->GetPosition();
            a_actor->SetLifeState(ACTOR_LIFE_STATE::kAlive);
            ActorUtil::Physics::PushActorAway(a_actor->GetActorRuntimeData().currentProcess, a_actor, &actorPos, std::numeric_limits<float>::min());
            a_actor->SetLifeState(ACTOR_LIFE_STATE::kUnconcious);
        }
        SetUnconsciousFlags(a_actor); 
    }

    bool KnockoutHandler::IsFinisher(const HitData* a_hitData, Actor* a_attacker)
    {
        if (!a_hitData || !a_attacker) { return false; }
        if (!Settings::GetFinishOff() || !a_attacker->IsPlayerRef()) { return false; }
        if (a_hitData->flags.any(HitData::Flag::kBash)) { return false; } // bashes knock out, never kill

        auto* weapon = a_hitData->weapon;
        if (!weapon) { return false; }

        switch (weapon->GetWeaponType())
        {
        case WEAPON_TYPE::kHandToHandMelee: // fists knock out (BrawlKnockouts)
        case WEAPON_TYPE::kStaff:           // staff hits are spells, not blades
            return false;
        default:
            return true;                    // blades, blunt, bows, crossbows
        }
    }

    void KnockoutHandler::FinishOff(Actor* a_actor, Actor* a_killer, float a_damage)
    {
        if (!a_actor) { return; }
        UntrackActor(a_actor);                           // or the wake-up timer revives the corpse
        ClearUnconsciousFlags(a_actor);                  // shared cleanup from step 1
        a_actor->SetLifeState(ACTOR_LIFE_STATE::kAlive); // IsDeadHook would otherwise say "already dead"
        a_actor->KillImpl(a_killer, a_damage, true, true);
    }

    void KnockoutHandler::ClearUnconsciousFlags(Actor* a_actor)
    {
        if (!a_actor) { return; }
        auto& rtd = a_actor->GetActorRuntimeData();
        rtd.boolFlags.reset(Actor::BOOL_FLAGS::kDoNotShowOnStealthMeter);
        rtd.boolBits.reset(Actor::BOOL_BITS::kMurderAlarm);
        if (rtd.movementController && rtd.movementController->GetControlsDriven())
        {
            rtd.movementController->SetAIDriven();

        }

        auto* actor_state = a_actor->AsActorState();
        if (actor_state)
        {
            auto& state1 = actor_state->actorState1;
            state1.sitSleepState = SIT_SLEEP_STATE::kNormal;
        }
        
    }

    void KnockoutHandler::RecoverUnconscious(Actor *a_actor)
    {
        if (!a_actor) { return; }
        auto& rtd = a_actor->GetActorRuntimeData();

        ClearUnconsciousFlags(a_actor);

        auto* actor_state = a_actor->AsActorState();
        if (actor_state)
        {
            auto& state1 = actor_state->actorState1;
            state1.knockState = KNOCK_STATE_ENUM::kGetUp;
        }

        if (a_actor->Is3DLoaded()) 
        { 
            a_actor->Update3DModel(); 
            // a_actor->DoReset3D(false); 
            a_actor->UpdateActor3DPosition(); 
            if (auto* model = a_actor->Get3D())
            {
                model->SetMaterialNeedsUpdate(true); 
            }
            NiPoint3 actorPos = a_actor->GetPosition();
            ActorUtil::Physics::PushActorAway(rtd.currentProcess, a_actor, &actorPos, std::numeric_limits<float>::min());
        }
        a_actor->EvaluatePackage(true, true); 
    }
    void KnockoutHandler::WakeUp(Actor* a_actor)
    {
        if (!a_actor) { return; }
        auto* state = a_actor->AsActorState();
        if (!state || state->GetLifeState() != ACTOR_LIFE_STATE::kUnconcious) { return; }

        // Knockout poisons and spells hold the actor down with a concussion
        // effect. Dispelling it runs ConcussionStateHook::Finish, which wakes
        // them; otherwise the effect would outlast the wake-up.
        if (auto* magicTarget = a_actor->AsMagicTarget();
            magicTarget && magicTarget->HasEffectWithArchetype(MagicTarget::Archetype::kConcussion))
        {
            magicTarget->DispelEffectsWithArchetype(MagicTarget::Archetype::kConcussion, true);
        }

        UntrackActor(a_actor); // or the wake-up timer would "wake" them again later

        if (state->GetLifeState() == ACTOR_LIFE_STATE::kUnconcious)
        {
            a_actor->SetLifeState(ACTOR_LIFE_STATE::kAlive);
            RecoverUnconscious(a_actor);
        }
        SKSE::log::info("Player woke {} {:08X}", a_actor->GetName(), a_actor->GetFormID());
    }

    void KnockoutHandler::SyncTime()
    {
        auto* calendar = Calendar::GetSingleton();
        if (calendar)
        {
            lastHoursPassed = calendar->GetHoursPassed(); 
        }
    }
    void KnockoutHandler::TrackActor(Actor *a_actor)
    {
        if (!a_actor) { return; }
        auto *calendar = Calendar::GetSingleton();
        if (!calendar)
        {
            a_actor->SetLifeState(ACTOR_LIFE_STATE::kAlive);
            RecoverUnconscious(a_actor);
            return;
        }
        float exactHoursPassed = calendar->GetHoursPassed();
        
        WriteLocker locker(actorLock); 
        actorIDMap.emplace(a_actor->GetFormID(), Settings::GetUnconsciousDuration());
    }
    void KnockoutHandler::UpdateTrackedActors()
    {
        WriteLocker locker(actorLock);
        auto* calendar = Calendar::GetSingleton(); 
        if (!calendar) { return; }
        float exactHoursPassed = calendar->GetHoursPassed();
        float timeDiff = exactHoursPassed - lastHoursPassed; 
        lastHoursPassed = exactHoursPassed; 
        float duration = Settings::GetUnconsciousDuration();
        std::vector<FormID> markedFormIDs;
        for(auto& it : actorIDMap)
        {
            auto formID = it.first; 
            it.second -= timeDiff;
            if (it.second <= 0.f)
            {
                markedFormIDs.emplace_back(formID);
                // The form can be gone by the time the timer runs out (e.g. a
                // spawned actor cleaned up on cell reset). It's already marked
                // for removal above, so just skip it.
                auto* form = TESForm::LookupByID(formID);
                auto* actor = form ? form->As<Actor>() : nullptr;
                if (actor == nullptr)
                {
                    SKSE::log::warn("Tracked unconscious actor {:08X} no longer exists; dropping it.", formID);
                    continue;
                }
                actor->SetLifeState(ACTOR_LIFE_STATE::kAlive);       
                RecoverUnconscious(actor); 
            }
            // else 
            // {
            //     auto* actor = TESForm::LookupByID(formID)->As<Actor>();
            //     actor->SetLifeState(ACTOR_LIFE_STATE::kUnconcious); 
            // }
        }
        for (auto formID : markedFormIDs)
        {
            actorIDMap.erase(formID);
        }
    }

    void KnockoutHandler::UntrackActor(Actor* a_actor)
    {
        if (!a_actor) { return; }
        WriteLocker locker(actorLock);
        actorIDMap.erase(a_actor->GetFormID());
    }

    void KnockoutHandler::PopulateOnLoad()
    {

        auto* processLists = ProcessLists::GetSingleton();
        /*auto* map = &actorIDMap;
        processLists->ForAllActors([map](Actor* actor) -> BSContainer::ForEachResult {
            auto* actorState = actor->AsActorState();*/

        if (!processLists) { return; }

        WriteLocker locker(actorLock);
        processLists->ForAllActors([](Actor* actor) -> BSContainer::ForEachResult {
            auto* actorState = actor ? actor->AsActorState() : nullptr; 
            if (!actorState || actorState->GetLifeState() != ACTOR_LIFE_STATE::kUnconcious)
            {
                return BSContainer::ForEachResult::kContinue;
            }
            if (actorIDMap.emplace(actor->GetFormID(), Settings::GetUnconsciousDuration()).second)
            {
                SKSE::log::info("Loaded unconscious actor {:08X}", actor->GetFormID());
            }
            // ApplyUnconscious(actor); 
            return BSContainer::ForEachResult::kContinue;
        });
    }

    void KnockoutHandler::ClearOnLoad()
    {
        WriteLocker locker(actorLock); 
        actorIDMap.clear();
    }

    bool KnockoutHandler::GameSave(SKSE::SerializationInterface *serde)
    {
        if (!serde) { return false; }

        ReadLocker locker(actorLock);

        const std::size_t numActors = actorIDMap.size();

        if (!serde->WriteRecordData(numActors))
        {
            SKSE::log::error("Failed to save {} unconscious actors!", numActors); 
            return false; 
        }
        uint16_t actorCount = 0;
        for (auto& it : actorIDMap)
        {
            auto formID = it.first; 
            float time = it.second;
            if (!serde->WriteRecordData(formID))
            {
                SKSE::log::error("Failed to save actor FormID {}", formID); 
                return false; 
            }
            if (!serde->WriteRecordData(time))
            {
                SKSE::log::error("Failed to save timestamp {}", time); 
                return false; 
            }
            actorCount++; 
        }
        SKSE::log::info("{} unconscious actors saved", actorCount);
        return true; 
    }
    bool KnockoutHandler::GameLoad(SKSE::SerializationInterface *serde)
    {
        assert(serde);

        std::size_t size; 
        serde->ReadRecordData(size);
        WriteLocker locker(actorLock);

        actorIDMap.clear(); 

        RE::FormID formID; 
        float hoursPassed; 
        uint16_t actorCount = 0;
        for (std::size_t i = 0; i < size; i++) {
            serde->ReadRecordData(formID); 
            if (!serde->ResolveFormID(formID, formID))
            {
                SKSE::log::error("Failed to resolve formID {}", formID);
                continue; 
            }
            serde->ReadRecordData(hoursPassed); 
            actorIDMap.emplace(formID, hoursPassed);
            actorCount++;
        }
        SKSE::log::info("{} unconscious actors loaded", actorCount);

        return true; 
    }
    void KnockoutHandler::GameRevert(SKSE::SerializationInterface *serde)
    {
        WriteLocker locker(actorLock); 

        actorIDMap.clear();
    }

    bool KnockoutHandler::RecordSave(SKSE::SerializationInterface *serde, uint32_t a_type, uint32_t a_version)
    {
        if (!serde->OpenRecord(a_type, a_version))
        {
            SKSE::log::error("Failed to open cosave record!");
            return false; 
        }
        return GameSave(serde);
    }

    void KnockoutHandler::GameSaveCallback(SKSE::SerializationInterface *serde)
    {
        if (!RecordSave(serde, SerializeActor, SerializeVersion))
        {
            SKSE::log::critical("Failed to save unconscious actors!"); 
        }
        
        SKSE::log::info("Finished game cosave."); 
    }
    void KnockoutHandler::GameLoadCallback(SKSE::SerializationInterface *serde)
    {
        uint32_t type; 
        uint32_t version; 
        uint32_t length; 

        while (serde->GetNextRecordInfo(type, version, length))
        {
            if (version != SerializeVersion)
            {
                SKSE::log::critical("Loaded data is out of date! Read ({}), expected ({}) for type code ({})", version, SerializeCode, type);
            }
            if (type == SerializeActor)
            {
                if (!GameLoad(serde)) 
                {
                    SKSE::log::info("Failed to load unconscious actors!");
                }
            }
        }

    }
    void KnockoutHandler::GameRevertCallback(SKSE::SerializationInterface *serde)
    {
        GameRevert(serde);
    }
    void KnockoutHandler::FormDeleteCallback(RE::VMHandle handle)
    {
        // WriteLocker locker(actorLock);
        // actorIDMap.erase(handle)
    }
}
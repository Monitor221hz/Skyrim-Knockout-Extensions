#pragma once 
#include <shared_mutex>

#include "settings.h"
#include "util.h"

using namespace RE; 

namespace KnockoutExtensions
{
    constexpr uint32_t SerializeCode = 'KNEX';
    constexpr uint32_t SerializeVersion = 1;
    
    constexpr uint32_t SerializeActor = 'KNAC';

    // DGIntimidateQuest in Skyrim.esm: the vanilla brawl quest.
    constexpr FormID BrawlQuestFormID = 0x00047AE6;

    class KnockoutHandler
    {

        public:
            static bool CanPassOut(Actor *a_actor);
            static bool IsInBrawl(Actor* a_actor);
            static void ApplyUnconscious(Actor* a_actor);
            static void ApplyUnconscious(Actor* a_actor, Actor* a_causer);
            //Newly added helper functions
            static bool IsFinisher(const HitData* a_hitData, Actor* a_attacker);
            static void FinishOff(Actor* a_actor, Actor* a_killer, float a_damage);
            static void QueueUnconsciousAfterKillMove(Actor* a_actor, Actor* a_attacker);
            static void UpdatePendingKillMoveKnockouts();


            static void RecoverUnconscious(Actor* a_actor);
            static void WakeUp(Actor* a_actor);

            static void UpdateTrackedActors();

            static void SyncTime(); 
            static void TrackActor(Actor* a_actor);
            static void UntrackActor(Actor* a_actor);
            static void PopulateOnLoad(); 
            static void ClearOnLoad(); 
            static void GameSaveCallback(SKSE::SerializationInterface* serde);
            static void GameLoadCallback(SKSE::SerializationInterface* serde);
            static void GameRevertCallback(SKSE::SerializationInterface* serde);
            static void FormDeleteCallback(RE::VMHandle handle);
        private:
            using Lock = std::shared_mutex;
            using ReadLocker = std::shared_lock<Lock>;
            using WriteLocker = std::unique_lock<Lock>;

            struct PendingKnockout { ActorHandle target; ActorHandle attacker; };
            
            static inline std::vector<PendingKnockout> pendingKillMoveKnockouts;
            
            static inline Lock pendingLock;

            static inline Lock actorLock; 

            static inline std::unordered_map<FormID, float> actorIDMap; 

            static inline float lastHoursPassed = 0.f; 
            

            static bool GameSave(SKSE::SerializationInterface* serde);
            static bool GameLoad(SKSE::SerializationInterface* serde); 
            static void GameRevert(SKSE::SerializationInterface* serde);

            static bool RecordSave(SKSE::SerializationInterface* serde, uint32_t a_type, uint32_t a_version);
            
            static void InterruptAll(Actor* a_actor);
            static void SetUnconsciousFlags(Actor *a_actor);
            //New helper functions
            static void ClearUnconsciousFlags(Actor* a_actor);

    };

}
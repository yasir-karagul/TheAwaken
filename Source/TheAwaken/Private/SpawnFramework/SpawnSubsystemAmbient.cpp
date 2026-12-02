// Private/SpawnFramework/SpawnSubsystemAmbient.cpp
// Doc R14 guide Steps 8 and 9: ambient top-up, phase gating, the distance check, cap trimming, and the friendly streaming rule (Step 14 item 5).
#include "SpawnFramework/SpawnSubsystem.h"
#include "SpawnFramework/SpawnPoint.h"
#include "SpawnFramework/SpawnLog.h"
#include "SpawnFramework/USpawnSettings.h"
#include "SpawnFramework/DA_SpawnWaveDefinition.h"
#include "SpawnFramework/02Tags/T_SpawnFramework.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/NPCRecordSubsystem.h"
#include "DifficultyFramework/DifficultyProfile.h"
#include "TimeFramework/TimeSubsystem.h"
#include "Engine/World.h"

namespace SpawnAmbientRules{
    // The B12 guide's Step 19 split: Dawn and Day are day.
    bool isDayNow(const UObject* worldContext){
        const UTimeSubsystem* time = UTimeSubsystem::get(worldContext);
        const E_DayNightPhase phase = time != nullptr ? time->getCurrentPhase() : E_DayNightPhase::Day;
        return phase == E_DayNightPhase::Dawn || phase == E_DayNightPhase::Day;
    }

    bool isActiveNow(const UDA_NPCProfile* profile, bool isDay){
        return profile == nullptr || (isDay ? profile->activeAtDay : profile->activeAtNight);
    }
}

int32 USpawnSubsystem::fillGroup(const FGameplayTag& populationGroupTag){
    const UDA_SpawnWaveDefinition* wave = findWave(populationGroupTag);
    if(!worldReady || !isServer() || wave == nullptr){
        return 0;
    }
    const bool isDay = SpawnAmbientRules::isDayNow(this);
    const UDifficultyProfile* difficulty = getDifficultyProfile();
    // Problem 48: only phase-active ambient actors count against the group's budget.
    int32 alive = 0;
    if(const TSet<TWeakObjectPtr<AActor>>* set = activeByGroup.Find(populationGroupTag)){
        for(const TWeakObjectPtr<AActor>& actor : *set){
            const ABaseAICharacter* character = Cast<ABaseAICharacter>(actor.Get());
            if(character != nullptr && !devActors.Contains(actor) && SpawnAmbientRules::isActiveNow(character->getProfile(), isDay)){
                alive++;
            }
        }
    }
    const int32 budget = getScaledBudget(*wave);
    // The entries that may spawn now: day gate, hostile on Peaceful, phase.
    TArray<const FS_SpawnWaveEntry*> eligible;
    int32 totalWeight = 0;
    for(const FS_SpawnWaveEntry& entry : wave->entries){
        const bool hostile = isUnitHostile(entry.unit);
        const int32 shift = hostile && difficulty != nullptr ? difficulty->lateGameSpawnDayShift : 0;
        if(FMath::Max<int64>(0, entry.minDaysPassed - shift) > getDaysPassed()){
            continue;
        }
        if(hostile && difficulty != nullptr && !difficulty->enemiesExist){
            continue;
        }
        if(!SpawnAmbientRules::isActiveNow(entry.unit.profile.LoadSynchronous(), isDay)){
            continue;   // Spawn only gates new spawns by phase; hiding what is out belongs to B12
        }
        eligible.Add(&entry);
        totalWeight += FMath::Max(1, entry.count);
    }
    int32 requested = 0;
    for(int32 slot = alive; slot < budget && eligible.Num() > 0; slot++){
        int32 roll = FMath::RandRange(0, totalWeight - 1);   // weighted by count
        const FS_SpawnWaveEntry* chosen = eligible[0];
        for(const FS_SpawnWaveEntry* entry : eligible){
            roll -= FMath::Max(1, entry->count);
            if(roll < 0){
                chosen = entry;
                break;
            }
        }
        FS_SpawnRequest request;
        request.sourceTag = T_Spawn_Source_World;
        request.unit = chosen->unit;
        request.count = 1;
        request.populationGroupTag = populationGroupTag;
        const FS_SpawnResult result = requestSpawn(request);
        if(!result.succeeded()){
            break;   // a refusal ends this run
        }
        requested += result.acceptedCount;
    }
    if(requested > 0){
        SPAWN_LOG(Verbose, this, "group %s topped up: %d requested (%d of %d alive)", *populationGroupTag.ToString(), requested, alive, budget);
        updateTimers();
    }
    return requested;
}

void USpawnSubsystem::fillAllGroups(){
    for(const UDA_SpawnWaveDefinition* wave : getWaves()){
        fillGroup(wave->populationGroupTag);
    }
}

void USpawnSubsystem::runDistanceCheck(){
    if(!worldReady){
        return;
    }
    const TArray<FVector> players = getPlayerLocations();
    const float radiusSquared = FMath::Square(USpawnSettings::get()->ambientDespawnRadiusCm);
    auto isFarFromEveryone = [&players, radiusSquared](const FVector& location){
        for(const FVector& player : players){
            if(FVector::DistSquared(player, location) <= radiusSquared){
                return false;
            }
        }
        return players.Num() > 0;   // with no player at all nothing is trimmed
    };
    // Ambient wildlife only (3.8): residents, guards and friendly NPCs are never removed by distance.
    TArray<AActor*> far;
    if(const TSet<TWeakObjectPtr<AActor>>* set = activeBySource.Find(T_Spawn_Source_World)){
        for(const TWeakObjectPtr<AActor>& actor : *set){
            if(actor.IsValid() && !devActors.Contains(actor) && isFarFromEveryone(actor->GetActorLocation())){
                far.Add(actor.Get());
            }
        }
    }
    for(AActor* actor : far){
        despawnActor(actor, E_SpawnDespawnReason::DistanceTrim);
    }
    if(far.Num() > 0){
        SPAWN_LOG(Log, this, "distance check: %d ambient actor(s) despawned (%s)", far.Num(), *T_Spawn_Rule_DistanceTrim.GetTag().ToString());
    }
    // Problem 16: an R14 friendly NPC whose ground streamed out is written to its B12 record and despawned; it comes back when the area loads.
    UNPCRecordSubsystem* records = UNPCRecordSubsystem::get(this);
    for(TPair<FGuid, FS_SpawnedFriendly>& pair : friendlyManifest){
        ABaseAICharacter* actor = pair.Value.actor.Get();
        if(actor == nullptr || isAreaLoaded(actor->GetActorLocation())){
            continue;
        }
        if(records != nullptr){
            records->writeFrom(*actor);
        }
        pair.Value.targetTransform = actor->GetActorTransform();
        if(!despawnActor(actor, E_SpawnDespawnReason::Streamed).IsValid()){
            pair.Value.actor.Reset();
            SPAWN_LOG(Log, this, "friendly NPC %s despawned: its area streamed out", *pair.Key.ToString());
        }
    }
}

void USpawnSubsystem::trimToCap(){
    const int32 cap = getScaledCap();
    int32 total = getAmbientTotal();
    if(total <= cap){
        return;
    }
    // The ambient actors farthest from every player go first (problem 28).
    const TArray<FVector> players = getPlayerLocations();
    TArray<TPair<float, AActor*>> candidates;
    if(const TSet<TWeakObjectPtr<AActor>>* set = activeBySource.Find(T_Spawn_Source_World)){
        for(const TWeakObjectPtr<AActor>& actor : *set){
            if(!actor.IsValid() || devActors.Contains(actor)){
                continue;
            }
            float nearest = TNumericLimits<float>::Max();
            for(const FVector& player : players){
                nearest = FMath::Min(nearest, static_cast<float>(FVector::DistSquared(player, actor->GetActorLocation())));
            }
            candidates.Add({nearest, actor.Get()});
        }
    }
    candidates.Sort([](const TPair<float, AActor*>& first, const TPair<float, AActor*>& second){
        return first.Key > second.Key;
    });
    int32 trimmed = 0;
    for(const TPair<float, AActor*>& candidate : candidates){
        if(total <= cap){
            break;
        }
        if(!despawnActor(candidate.Value, E_SpawnDespawnReason::CapTrim).IsValid()){
            total--;
            trimmed++;
        }
    }
    SPAWN_LOG(Log, this, "cap trim (%s): %d ambient actor(s) despawned, cap %d", *T_Spawn_Rule_CapTrim.GetTag().ToString(), trimmed, cap);
}

#include "DifficultyFramework/DifficultySubsystem.h"
#include "DifficultyFramework/DifficultyProfile.h"
#include "GameFrameworkClassTable/DifficultyCarrierComponent.h"
#include "DifficultyFramework/02Tags/T_DifficultyFramework.h"
#include "DifficultyFramework/DifficultyLog.h"

#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"

namespace{

    // The meter tags belong to Doc B03. They are looked up by name so this framework does
    // not need B03's tag file to compile. Once B03 exists you can swap these for its
    // T_Survival_Meter_* variables.
    bool matchesMeter(const FGameplayTag& meterTag, const TCHAR* meterTagName){
        const FGameplayTag candidate = FGameplayTag::RequestGameplayTag(FName(meterTagName), false);
        return candidate.IsValid() && meterTag.MatchesTagExact(candidate);
    }

}

UDifficultySubsystem* UDifficultySubsystem::get(const UObject* worldContext){
    const UWorld* world = GEngine ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
    return gameInstance ? gameInstance->GetSubsystem<UDifficultySubsystem>() : nullptr;
}

bool UDifficultySubsystem::canPlayerDie(const UObject* worldContext){
    const UDifficultySubsystem* subsystem = get(worldContext);
    return subsystem != nullptr ? subsystem->canPlayerDie() : true;
}

float UDifficultySubsystem::getHealthFloor(const UObject* worldContext){
    const UDifficultySubsystem* subsystem = get(worldContext);
    const UDifficultyProfile* profile = subsystem != nullptr ? subsystem->getProfile() : nullptr;
    return profile != nullptr ? profile->healthFloor : 1.0f;
}

float UDifficultySubsystem::getEnemyHealthMultiplier(const UObject* worldContext){
    const UDifficultySubsystem* subsystem = get(worldContext);
    const UDifficultyProfile* profile = subsystem != nullptr ? subsystem->getProfile() : nullptr;
    return profile != nullptr ? profile->enemyHealthMultiplier : 1.0f;
}

// Doc R03 damage order step 5. Same shape as getEnemyHealthMultiplier. No profile means 1.0.
float UDifficultySubsystem::getEnemyDamageMultiplier(const UObject* worldContext){
    const UDifficultySubsystem* subsystem = get(worldContext);
    const UDifficultyProfile* profile = subsystem != nullptr ? subsystem->getProfile() : nullptr;
    return profile != nullptr ? profile->enemyDamageMultiplier : 1.0f;
}

void UDifficultySubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);

    // Same as USaveSubsystem: the message subsystem exists before this one.
    collection.InitializeDependency<UGameplayMessageSubsystem>();

    loadProfiles();
}

void UDifficultySubsystem::Deinitialize(){
    profiles.Empty();
    carrier.Reset();
    Super::Deinitialize();
}

// Loads the four profiles synchronously. They hold only numbers, and the apply functions
// run before anything else, so getProfile() must not be null (guide step 6).
void UDifficultySubsystem::loadProfiles(){
    profiles.Empty();

    if(!UAssetManager::IsInitialized()){
        UE_LOG(LogAwakenDifficulty, Error, TEXT("Asset Manager is not initialized; no difficulty profiles loaded."));
        return;
    }

    UAssetManager& assetManager = UAssetManager::Get();

    TArray<FPrimaryAssetId> assetIds;
    assetManager.GetPrimaryAssetIdList(UDifficultyProfile::getPrimaryAssetType(), assetIds);

    TArray<const UDifficultyProfile*> loadedList;
    for(const FPrimaryAssetId& assetId : assetIds){
        const FSoftObjectPath assetPath = assetManager.GetPrimaryAssetPath(assetId);
        UDifficultyProfile* profile = Cast<UDifficultyProfile>(assetPath.TryLoad());

        if(profile == nullptr){
            UE_LOG(LogAwakenDifficulty, Error, TEXT("Could not load difficulty profile %s."), *assetId.ToString());
            continue;
        }

        loadedList.Add(profile);

        E_Difficulty difficulty = E_Difficulty::Normal;
        if(profile->tryGetDifficulty(difficulty) && !profiles.Contains(difficulty)){
            profiles.Add(difficulty, profile);
        }
    }

    // Set-level data check: exactly one profile for each difficulty (guide step 5).
    TArray<FString> errors;
    if(!UDifficultyProfile::validateProfileSet(loadedList, errors)){
        for(const FString& error : errors){
            UE_LOG(LogAwakenDifficulty, Error, TEXT("Difficulty data check failed: %s"), *error);
        }

#if !UE_BUILD_SHIPPING
        ensureMsgf(false, TEXT("Difficulty data check failed. See LogAwakenDifficulty."));
#endif
    }

    UE_LOG(LogAwakenDifficulty, Log, TEXT("Profiles loaded: %d of 4."), profiles.Num());
}

// ---- Queries ----

E_Difficulty UDifficultySubsystem::getDifficulty() const{
    return currentDifficulty;
}

const UDifficultyProfile* UDifficultySubsystem::getProfile() const{
    const TObjectPtr<UDifficultyProfile>* found = profiles.Find(currentDifficulty);
    if(found == nullptr){
        return nullptr;
    }

    return found->Get();
}

bool UDifficultySubsystem::isMeterActive(FGameplayTag meterTag) const{
    const UDifficultyProfile* profile = getProfile();
    if(profile == nullptr || !meterTag.IsValid()){
        return false;
    }

    if(!profile->activeMeters.HasTagExact(meterTag)){
        return false;
    }

    // On Peaceful the player's own switches filter the list further.
    // Tiredness maps to the Fatigue meter (PROPOSED: Doc B13 says tiredness, Doc B03 says Fatigue).
    if(currentDifficulty == E_Difficulty::Peaceful){
        if(matchesMeter(meterTag, TEXT("Survival.Meter.Hunger"))){
            return peacefulOptions.hunger;
        }

        if(matchesMeter(meterTag, TEXT("Survival.Meter.Thirst"))){
            return peacefulOptions.thirst;
        }

        if(matchesMeter(meterTag, TEXT("Survival.Meter.Fatigue"))){
            return peacefulOptions.tiredness;
        }

        if(matchesMeter(meterTag, TEXT("Survival.Meter.Illness"))){
            return peacefulOptions.illness;
        }
    }

    return true;
}

bool UDifficultySubsystem::canPlayerDie() const{
    const UDifficultyProfile* profile = getProfile();
    if(profile == nullptr){
        return true;
    }

    return profile->deathAllowed;
}

E_NPCRespawnRule UDifficultySubsystem::getFriendlyNPCRespawnRule() const{
    const UDifficultyProfile* profile = getProfile();
    if(profile == nullptr){
        return E_NPCRespawnRule::AfterNSleeps;
    }

    return profile->friendlyNPCRespawnRule;
}

FS_PeacefulOptions UDifficultySubsystem::getPeacefulOptions() const{
    return peacefulOptions;
}

// ---- Change request ----

FGameplayTag UDifficultySubsystem::requestChangeDifficulty(E_Difficulty newDifficulty){
    // 1. Authority only: the host, or the local player offline (Doc00 5.1).
    if(!hasAuthority()){
        const FGameplayTag reason = T_Difficulty_FailReason_NotAuthority.GetTag();
        UE_LOG(LogAwakenDifficulty, Log, TEXT("Switch refused: %s to %s, reason %s."),
            *toDebugString(currentDifficulty), *toDebugString(newDifficulty), *reason.ToString());
        return reason;
    }

    // 2. Same value: nothing happens, no message, no failure.
    if(newDifficulty == currentDifficulty){
        return FGameplayTag();
    }

    // 3. Peaceful is locked in both directions.
    if(currentDifficulty == E_Difficulty::Peaceful || newDifficulty == E_Difficulty::Peaceful){
        const FGameplayTag reason = T_Difficulty_FailReason_PeacefulLocked.GetTag();
        UE_LOG(LogAwakenDifficulty, Log, TEXT("Switch refused: %s to %s, reason %s."),
            *toDebugString(currentDifficulty), *toDebugString(newDifficulty), *reason.ToString());
        return reason;
    }

    // 4. Apply. State changes happen last (Doc02 6).
    const E_Difficulty oldDifficulty = currentDifficulty;
    currentDifficulty = newDifficulty;
    writeCarrier();
    broadcastChanged(oldDifficulty, newDifficulty);

    UE_LOG(LogAwakenDifficulty, Log, TEXT("Switch accepted: %s to %s."),
        *toDebugString(oldDifficulty), *toDebugString(newDifficulty));

    return FGameplayTag();
}

// ---- Entry points for Doc B06 ----

void UDifficultySubsystem::applyChosenDifficulty(E_Difficulty difficulty, const FS_PeacefulOptions& newPeacefulOptions){
    currentDifficulty = difficulty;
    peacefulOptions = newPeacefulOptions;

    // No GameState exists yet; the carrier takes the value at GameState begin play.
    // If one already exists (called late), keep it in step.
    writeCarrier();

    UE_LOG(LogAwakenDifficulty, Log, TEXT("applyChosenDifficulty: %s."), *toDebugString(difficulty));
}

void UDifficultySubsystem::applyLoadedDifficulty(E_Difficulty difficulty, const FS_PeacefulOptions& newPeacefulOptions){
    // The value comes from a file, so check it is one of the four.
    if(!StaticEnum<E_Difficulty>()->IsValidEnumValue(static_cast<int64>(difficulty))){
        UE_LOG(LogAwakenDifficulty, Error, TEXT("applyLoadedDifficulty: invalid difficulty value %d in the save; using Normal."), static_cast<int32>(difficulty));
        difficulty = E_Difficulty::Normal;
    }

    currentDifficulty = difficulty;
    peacefulOptions = newPeacefulOptions;
    writeCarrier();

    UE_LOG(LogAwakenDifficulty, Log, TEXT("applyLoadedDifficulty: %s."), *toDebugString(difficulty));
}

// ---- Save ----

FS_DifficultySaveRecord UDifficultySubsystem::getSnapshotForSave() const{
    FS_DifficultySaveRecord record;
    record.difficulty = currentDifficulty;
    record.peacefulOptions = peacefulOptions;
    return record;
}

void UDifficultySubsystem::restoreFromSnapshot(const FS_DifficultySaveRecord& record){
    applyLoadedDifficulty(record.difficulty, record.peacefulOptions);
}

FGameplayTag UDifficultySubsystem::getTagFor(E_Difficulty value){
    switch(value){
        case E_Difficulty::Normal:
            return T_Difficulty_Normal.GetTag();
        case E_Difficulty::Hard:
            return T_Difficulty_Hard.GetTag();
        case E_Difficulty::Survival:
            return T_Difficulty_Survival.GetTag();
        case E_Difficulty::Peaceful:
            return T_Difficulty_Peaceful.GetTag();
    }

    return FGameplayTag();
}

// ---- Carrier ----

void UDifficultySubsystem::registerCarrier(UDifficultyCarrierComponent* newCarrier){
    carrier = newCarrier;
}

void UDifficultySubsystem::unregisterCarrier(UDifficultyCarrierComponent* oldCarrier){
    if(carrier.Get() == oldCarrier){
        carrier.Reset();
    }
}

const UDifficultyCarrierComponent* UDifficultySubsystem::getCarrier() const{
    return carrier.Get();
}

void UDifficultySubsystem::receiveCarrierState(E_Difficulty newDifficulty, const FS_PeacefulOptions& newPeacefulOptions, bool raiseMessage){
    const E_Difficulty previousDifficulty = currentDifficulty;
    currentDifficulty = newDifficulty;
    peacefulOptions = newPeacefulOptions;

    if(previousDifficulty == newDifficulty){
        return;
    }

    if(raiseMessage){
        UE_LOG(LogAwakenDifficulty, Log, TEXT("Client carrier change: %s to %s."),
            *toDebugString(previousDifficulty), *toDebugString(newDifficulty));
        broadcastChanged(previousDifficulty, newDifficulty);
    }else{
        UE_LOG(LogAwakenDifficulty, Log, TEXT("Client carrier first sync: %s."), *toDebugString(newDifficulty));
    }
}

// ---- Helpers ----

// Authority = the host, or the local player offline. Only a client is refused.
bool UDifficultySubsystem::hasAuthority() const{
    const UGameInstance* gameInstance = GetGameInstance();
    const UWorld* world = gameInstance != nullptr ? gameInstance->GetWorld() : nullptr;

    // No world (for example in a test): the local machine is its own authority.
    if(world == nullptr){
        return true;
    }

    return world->GetNetMode() != NM_Client;
}

void UDifficultySubsystem::writeCarrier(){
    UDifficultyCarrierComponent* activeCarrier = carrier.Get();
    if(activeCarrier == nullptr){
        return;
    }

    // Does nothing on a client: only the server writes the carrier.
    activeCarrier->setState(currentDifficulty, peacefulOptions);
}

// Raised locally on this machine (Doc02 19.2). The host raises it when it accepts a switch;
// each client raises its own from its carrier.
void UDifficultySubsystem::broadcastChanged(E_Difficulty oldDifficulty, E_Difficulty newDifficulty) const{
    UGameInstance* gameInstance = GetGameInstance();

    // Fetched directly instead of through UGameplayMessageSubsystem::Get(), which asserts
    // when it cannot find a world.
    UGameplayMessageSubsystem* messages = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
    if(messages == nullptr){
        UE_LOG(LogAwakenDifficulty, Warning, TEXT("Difficulty.Changed not sent: no gameplay message subsystem."));
        return;
    }

    FS_DifficultyChanged payload;
    payload.oldDifficulty = oldDifficulty;
    payload.newDifficulty = newDifficulty;
    messages->BroadcastMessage(T_Difficulty_Changed.GetTag(), payload);
}

FString UDifficultySubsystem::toDebugString(E_Difficulty value){
    return StaticEnum<E_Difficulty>()->GetNameStringByValue(static_cast<int64>(value));
}
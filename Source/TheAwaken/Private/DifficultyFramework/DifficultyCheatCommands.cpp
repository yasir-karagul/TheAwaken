// Difficulty Framework (Doc B13, guide step 12, Doc B22 3.10): dev commands.
// Compiled only when the build is not Shipping (Doc B22 3.1): a shipping build holds no
// cheat code at all.
//
// These are console commands registered directly, because Unreal exec functions cannot
// have dots in their names and the commands are called Awaken.Difficulty.Set / .Dump.
// They run on the machine where they are typed. Forwarding a client's command to the
// host belongs to UAwakenCheatManager (Doc B22 3.3), which is still an empty stub. Until
// it forwards commands, a client that types Set is refused with
// Difficulty.FailReason.NotAuthority, which is the correct answer anyway.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "DifficultyFramework/DifficultySubsystem.h"
#include "DifficultyFramework/DifficultyProfile.h"
#include "GameFrameworkClassTable/DifficultyCarrierComponent.h"
#include "DifficultyFramework/DifficultyLog.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace{

    UDifficultySubsystem* findDifficultySubsystem(UWorld* world){
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        return gameInstance != nullptr ? gameInstance->GetSubsystem<UDifficultySubsystem>() : nullptr;
    }

    // UE_LOG's %d wants an integer, so booleans are printed as 0 or 1.
    int32 asInt(bool value){
        return value ? 1 : 0;
    }

    bool parseDifficulty(const FString& text, E_Difficulty& outDifficulty){
        const UEnum* enumType = StaticEnum<E_Difficulty>();

        // NumEnums() counts the hidden _MAX entry, so stop one short.
        for(int32 index = 0; index < enumType->NumEnums() - 1; index++){
            if(enumType->GetNameStringByIndex(index).Equals(text, ESearchCase::IgnoreCase)){
                outDifficulty = static_cast<E_Difficulty>(enumType->GetValueByIndex(index));
                return true;
            }
        }

        return false;
    }

    // Awaken.Difficulty.Set <Normal|Hard|Survival|Peaceful>
    // Calls requestChangeDifficulty exactly as the host menu does: same lock, same-value
    // rule and message. Running it twice gives the same result.
    void runDifficultySet(const TArray<FString>& args, UWorld* world){
        UDifficultySubsystem* subsystem = findDifficultySubsystem(world);
        if(subsystem == nullptr){
            UE_LOG(LogAwakenDifficulty, Warning, TEXT("Awaken.Difficulty.Set: no difficulty subsystem."));
            return;
        }

        E_Difficulty requested = E_Difficulty::Normal;
        if(args.Num() != 1 || !parseDifficulty(args[0], requested)){
            UE_LOG(LogAwakenDifficulty, Warning, TEXT("Usage: Awaken.Difficulty.Set <Normal|Hard|Survival|Peaceful>"));
            return;
        }

        const E_Difficulty before = subsystem->getDifficulty();
        const FGameplayTag reason = subsystem->requestChangeDifficulty(requested);

        if(reason.IsValid()){
            UE_LOG(LogAwakenDifficulty, Log, TEXT("Awaken.Difficulty.Set %s refused: %s."),
                *UDifficultySubsystem::toDebugString(requested), *reason.ToString());
        }else if(before == requested){
            UE_LOG(LogAwakenDifficulty, Log, TEXT("Awaken.Difficulty.Set %s: already the current difficulty, nothing done."),
                *UDifficultySubsystem::toDebugString(requested));
        }else{
            UE_LOG(LogAwakenDifficulty, Log, TEXT("Awaken.Difficulty.Set: %s to %s accepted."),
                *UDifficultySubsystem::toDebugString(before), *UDifficultySubsystem::toDebugString(requested));
        }
    }

    // Awaken.Difficulty.Dump
    // Prints, on this machine, the subsystem difficulty, the carrier difficulty,
    // peacefulOptions and the active profile's values. Changes nothing.
    // A subsystem and carrier that disagree are the quickest sign of a replication fault.
    void runDifficultyDump(const TArray<FString>& args, UWorld* world){
        UDifficultySubsystem* subsystem = findDifficultySubsystem(world);
        if(subsystem == nullptr){
            UE_LOG(LogAwakenDifficulty, Warning, TEXT("Awaken.Difficulty.Dump: no difficulty subsystem."));
            return;
        }

        const FS_PeacefulOptions options = subsystem->getPeacefulOptions();
        UE_LOG(LogAwakenDifficulty, Log, TEXT("Dump: subsystem difficulty %s; peaceful options hunger=%d thirst=%d tiredness=%d illness=%d."),
            *UDifficultySubsystem::toDebugString(subsystem->getDifficulty()),
            asInt(options.hunger), asInt(options.thirst), asInt(options.tiredness), asInt(options.illness));

        const UDifficultyCarrierComponent* carrier = subsystem->getCarrier();
        if(carrier == nullptr){
            UE_LOG(LogAwakenDifficulty, Log, TEXT("Dump: no carrier on the GameState (no level loaded yet?)."));
        }else{
            const FS_PeacefulOptions carrierOptions = carrier->getPeacefulOptions();
            UE_LOG(LogAwakenDifficulty, Log, TEXT("Dump: carrier difficulty %s; peaceful options hunger=%d thirst=%d tiredness=%d illness=%d."),
                *UDifficultySubsystem::toDebugString(carrier->getDifficulty()),
                asInt(carrierOptions.hunger), asInt(carrierOptions.thirst), asInt(carrierOptions.tiredness), asInt(carrierOptions.illness));
        }

        const UDifficultyProfile* profile = subsystem->getProfile();
        if(profile == nullptr){
            UE_LOG(LogAwakenDifficulty, Log, TEXT("Dump: no active profile loaded."));
            return;
        }

        UE_LOG(LogAwakenDifficulty, Log, TEXT("Dump: profile %s health x%.2f damage x%.2f count x%.2f guards %d."),
            *profile->GetName(), profile->enemyHealthMultiplier, profile->enemyDamageMultiplier,
            profile->enemyCountMultiplier, profile->guardCount);
        UE_LOG(LogAwakenDifficulty, Log, TEXT("Dump: npcRespawn=%s sleepCount=%d enemiesExist=%d deathAllowed=%d healthFloor=%.1f."),
            *StaticEnum<E_NPCRespawnRule>()->GetNameStringByValue(static_cast<int64>(profile->friendlyNPCRespawnRule)),
            profile->sleepCount, asInt(profile->enemiesExist), asInt(profile->deathAllowed), profile->healthFloor);
        UE_LOG(LogAwakenDifficulty, Log, TEXT("Dump: unlockEverything=%d directToInventory=%d questsEnabled=%d lateGameSpawnDayShift=%d activeMeters=%s."),
            asInt(profile->unlockEverything), asInt(profile->directToInventory), asInt(profile->questsEnabled),
            profile->lateGameSpawnDayShift, *profile->activeMeters.ToStringSimple());
    }

    FAutoConsoleCommandWithWorldAndArgs difficultySetCommand(
        TEXT("Awaken.Difficulty.Set"),
        TEXT("Switches difficulty exactly as the host menu does. Usage: Awaken.Difficulty.Set <Normal|Hard|Survival|Peaceful>"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runDifficultySet));

    FAutoConsoleCommandWithWorldAndArgs difficultyDumpCommand(
        TEXT("Awaken.Difficulty.Dump"),
        TEXT("Prints the subsystem, carrier, Peaceful options and active profile values on this machine. Changes nothing."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runDifficultyDump));

}

#endif

#include "AreaTriggerVolumeFramework/AreaTriggerVolume.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "ProgressionFramework/01Structs/S_ProgressionFramework.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "Components/BrushComponent.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/DataValidation.h"
#include "TimerManager.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeFramework/02Tags/T_TimeFramework.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "DifficultyFramework/DifficultyProfile.h"

DEFINE_LOG_CATEGORY(LogAwakenTrigger);

namespace{
    // SWAP POINT (Doc B13), filled: the Difficulty profile says whether story parts are on. Same rule as UProgressionComponent::readQuestsEnabled:
    // no subsystem or no profile loaded means true, so nothing is refused for a missing profile. On Peaceful grantUnlock still refuses every Story
    // part (QuestsDisabled); this check only saves one refusal line in the log per entry.
    bool volumeReadQuestsEnabled(const UObject* worldContextObject){
        const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(worldContextObject);
        const UDifficultyProfile* profile = difficulty != nullptr ? difficulty->getProfile() : nullptr;
        return profile == nullptr || profile->questsEnabled;
    }
}

AAreaTriggerVolume::AAreaTriggerVolume(){
    PrimaryActorTick.bCanEverTick = false;   // Doc02 section 5: nothing here polls
    bReplicates = false;
    bNetLoadOnClient = false;                // Doc B15 section 5: a client runs no trigger logic, so it never loads the volume
    SetCanBeDamaged(false);
    // A plain AVolume does not generate overlap events. Same profile as AEnvironmentZoneVolume.
    GetBrushComponent()->SetCollisionProfileName(FName(TEXT("OverlapAllDynamic")));
    GetBrushComponent()->SetGenerateOverlapEvents(true);
    SetActorEnableCollision(true);
}

void AAreaTriggerVolume::PostActorCreated(){
    Super::PostActorCreated();
    if(!triggerId.IsValid()){
        triggerId = FGuid::NewGuid();
    }
}

#if WITH_EDITOR
// Copy and paste of a placed volume keeps the source's id, which the validator would then reject. A pasted volume gets its own.
void AAreaTriggerVolume::PostEditImport(){
    Super::PostEditImport();
    triggerId = FGuid::NewGuid();
}
#endif

void AAreaTriggerVolume::BeginPlay(){
    Super::BeginPlay();

    if(!HasAuthority()){
        return;   // Doc B15 section 5: only the host, or the offline machine, runs trigger logic
    }

    OnActorBeginOverlap.AddDynamic(this, &AAreaTriggerVolume::onBeginOverlap);

    if(!prerequisiteTags.IsEmpty()){
        const TWeakObjectPtr<AAreaTriggerVolume> weakThis(this);
        TFunction<void(FGameplayTag, const FS_ProgressionUnlockMessage&)> onUnlock = [weakThis](FGameplayTag channel, const FS_ProgressionUnlockMessage& message){
            if(AAreaTriggerVolume* volume = weakThis.Get()){
                volume->onUnlockMessage(message.unlockedTag);
            }
        };
        unlockListener = UGameplayMessageSubsystem::Get(this).RegisterListener<FS_ProgressionUnlockMessage>(T_Progression_UnlockGranted.GetTag(), MoveTemp(onUnlock));
    }

    if(kind == E_TriggerKind::Story){
        const TWeakObjectPtr<AAreaTriggerVolume> weakThis(this);
        TFunction<void(FGameplayTag, const FS_TimeDayPassedMessage&)> onDay = [weakThis](FGameplayTag channel, const FS_TimeDayPassedMessage& message){
            if(AAreaTriggerVolume* volume = weakThis.Get()){
                volume->onDayPassed();
            }
        };
        dayListener = UGameplayMessageSubsystem::Get(this).RegisterListener<FS_TimeDayPassedMessage>(T_Time_DayPassed.GetTag(), MoveTemp(onDay));
    }

    // A volume that streams in while a player already stands inside gets no overlap event, so look once, next tick (Doc B15 3.4).
    // At world start Progression is not seeded yet, so this returns silently there and Step 9 does the work.
    GetWorldTimerManager().SetTimerForNextTick(this, &AAreaTriggerVolume::recheckAfterUnlock);
}

void AAreaTriggerVolume::EndPlay(const EEndPlayReason::Type endPlayReason){
    unlockListener.Unregister();
    dayListener.Unregister();
    Super::EndPlay(endPlayReason);
}

void AAreaTriggerVolume::onUnlockMessage(const FGameplayTag& grantedTag){
    if(!prerequisiteTags.HasTagExact(grantedTag)){
        return;
    }
    GetWorldTimerManager().SetTimerForNextTick(this, &AAreaTriggerVolume::recheckAfterUnlock);
}

void AAreaTriggerVolume::onDayPassed(){
    // A spent volume has nothing left to grant. Same deferral as onUnlockMessage: the message arrives inside Time's own broadcast.
    if(isSpent()){
        return;
    }
    GetWorldTimerManager().SetTimerForNextTick(this, &AAreaTriggerVolume::recheckAfterUnlock);
}

void AAreaTriggerVolume::recheckAfterUnlock(){
    // Same entry rule as the first check: for a Story volume only the host inside counts, for a Discovery volume any player (S6-F02).
    if(hasQualifyingPlayerInside()){
        evaluateAndGrant();
    }
}

void AAreaTriggerVolume::onBeginOverlap(AActor* overlappedActor, AActor* otherActor){
    onPlayerEntered(Cast<APawn>(otherActor));
}

void AAreaTriggerVolume::onPlayerEntered(APawn* pawn){
    if(!HasAuthority() || pawn == nullptr || !isQualifyingPlayer(*pawn)){
        return;
    }
    evaluateAndGrant();
}

void AAreaTriggerVolume::evaluateAndGrant(){
    // The header promises that a volume without an unlockTag does nothing. The validator (Step 7) fails the build on it; this keeps a volume
    // that was placed and played before validation harmless.
    if(!unlockTag.IsValid()){
        UE_LOG(LogAwakenTrigger, Verbose, TEXT("Trigger %s has no unlockTag, nothing granted."), *triggerId.ToString());
        return;
    }

    UProgressionComponent* progression = UProgressionComponent::findProgression(this);
    if(progression == nullptr || !progression->isReady()){
        UE_LOG(LogAwakenTrigger, Verbose, TEXT("Trigger %s: Progression is not ready, nothing granted."), *triggerId.ToString());
        return;
    }

    // Spent: nothing happens and nothing is stored (3.2). A second player entering a spent discovery volume gets nothing.
    if(progression->isUnlocked(unlockTag)){
        return;
    }

    // Peaceful: a Story volume is inert because everything is already unlocked at the start (3.2, Doc B13).
    if(kind == E_TriggerKind::Story && !volumeReadQuestsEnabled(this)){
        return;
    }

    for(const FGameplayTag& prerequisite : prerequisiteTags){
        if(!progression->isUnlocked(prerequisite)){
            UE_LOG(LogAwakenTrigger, Verbose, TEXT("Trigger %s: '%s' is not unlocked yet, so '%s' waits."), *triggerId.ToString(), *prerequisite.ToString(), *unlockTag.ToString());
            return;
        }
    }

    const FS_ProgressionResult result = progression->grantUnlock(unlockTag);
    if(result.success){
        UE_LOG(LogAwakenTrigger, Log, TEXT("Trigger %s (%s) granted '%s'."), *triggerId.ToString(), *GetName(), *unlockTag.ToString());
        // Step 12 adds the optional dialogue or scene here, after the grant (Doc B15 3.2: grant first, then ask for the presentation).
        return;
    }
    UE_LOG(LogAwakenTrigger, Log, TEXT("Trigger %s (%s) was refused '%s': %s"), *triggerId.ToString(), *GetName(), *unlockTag.ToString(), *result.failReason.ToString());
}

bool AAreaTriggerVolume::isInside(const APawn& pawn) const{
    // The overlap list is exact for a pawn that walked in. The point test also finds a pawn that a restore or a respawn placed inside (Doc B15 3.4).
    return IsOverlappingActor(&pawn) || EncompassesPoint(pawn.GetActorLocation());
}

bool AAreaTriggerVolume::isQualifyingPlayer(const APawn& pawn) const{
    // Players only: NPCs, animals and thrown items also overlap the brush.
    if(!pawn.IsPlayerControlled()){
        return false;
    }
    // Downed, Restrained and Arriving do not trigger (designer-confirmed, 3.2). A missing PlayerState fails closed.
    // Each refusal of a player writes one Verbose line, so "nothing happened" can be explained (Doc B22 3.2).
    const AAwakenPlayerState* playerState = pawn.GetPlayerState<AAwakenPlayerState>();
    if(playerState == nullptr){
        UE_LOG(LogAwakenTrigger, Verbose, TEXT("Trigger %s: %s has no PlayerState yet, so it does not count."), *triggerId.ToString(), *pawn.GetName());
        return false;
    }
    if(playerState->getLifeState() != E_PlayerLifeState::Healthy){
        UE_LOG(LogAwakenTrigger, Verbose, TEXT("Trigger %s: %s is not Healthy, so it does not count."), *triggerId.ToString(), *pawn.GetName());
        return false;
    }
    // Only the host advances a story part (Index A87, A93). On the host machine the host's own pawn is the locally controlled one.
    if(kind == E_TriggerKind::Story && !pawn.IsLocallyControlled()){
        UE_LOG(LogAwakenTrigger, Verbose, TEXT("Trigger %s: a Story volume counts only the host, and %s is a guest."), *triggerId.ToString(), *pawn.GetName());
        return false;
    }
    return true;
}

bool AAreaTriggerVolume::hasQualifyingPlayerInside() const{
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return false;
    }
    for(FConstPlayerControllerIterator iterator = world->GetPlayerControllerIterator(); iterator; ++iterator){
        const APlayerController* controller = iterator->Get();
        const APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
        // Inside first, so a player who is somewhere else writes no refusal line for this volume.
        if(pawn != nullptr && isInside(*pawn) && isQualifyingPlayer(*pawn)){
            return true;
        }
    }
    return false;
}

bool AAreaTriggerVolume::isSpent() const{
    const UProgressionComponent* progression = UProgressionComponent::findProgression(this);
    return progression != nullptr && progression->isUnlocked(unlockTag);
}

void AAreaTriggerVolume::recheckPlayer(const UObject* worldContextObject, APawn* pawn){
    UWorld* world = GEngine != nullptr ? GEngine->GetWorldFromContextObject(worldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
    if(world == nullptr || pawn == nullptr || world->GetNetMode() == NM_Client){
        return;
    }
    for(TActorIterator<AAreaTriggerVolume> iterator(world); iterator; ++iterator){
        AAreaTriggerVolume* volume = *iterator;
        if(volume->isInside(*pawn)){
            volume->onPlayerEntered(pawn);
        }
    }
}

#if WITH_EDITOR
namespace{
    const TCHAR* const storyChainPath = TEXT("/Game/Progression/Data/DT_StoryChain.DT_StoryChain");
}

EDataValidationResult AAreaTriggerVolume::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    bool isInvalid = false;
    auto fail = [&context, &isInvalid](const FString& text){
        context.AddError(FText::FromString(text));
        isInvalid = true;
    };

    // 1. Stable id, Doc02 19.3 kind 1: empty or duplicate fails the build. The duplicate scan sees loaded actors only (World Partition).
    if(!triggerId.IsValid()){
        fail(FString::Printf(TEXT("AAreaTriggerVolume %s has an empty triggerId"), *GetName()));
    }else if(UWorld* world = GetWorld()){
        for(TActorIterator<AAreaTriggerVolume> it(world); it; ++it){
            if(*it != this && it->triggerId == triggerId){
                fail(FString::Printf(TEXT("AAreaTriggerVolume %s has the same triggerId as %s"), *GetName(), *it->GetName()));
                break;
            }
        }
    }

    // 2. PROPOSED (not in B15 3.3, which requires it only for a volume that carries a scene or dialogue, S6-F05): every volume needs an unlock tag,
    //    because a volume without one does nothing.
    if(!unlockTag.IsValid()){
        fail(FString::Printf(TEXT("AAreaTriggerVolume %s has no unlockTag"), *GetName()));
        return EDataValidationResult::Invalid;
    }

    // 3. Kind and tag agree, both ways (S6-F13). PROPOSED (not in B15 3.3): Story.Complete is granted by the last part, never by a volume.
    const bool isStoryTag = unlockTag.MatchesTag(T_Progression_Story.GetTag());
    if(isStoryTag && kind != E_TriggerKind::Story){
        fail(FString::Printf(TEXT("AAreaTriggerVolume %s grants a Progression.Story tag, so its kind must be Story"), *GetName()));
    }
    if(!isStoryTag && kind == E_TriggerKind::Story){
        fail(FString::Printf(TEXT("AAreaTriggerVolume %s has kind Story but its unlockTag is not below Progression.Story"), *GetName()));
    }
    if(unlockTag.MatchesTagExact(T_Progression_Story_Complete.GetTag())){
        fail(FString::Printf(TEXT("AAreaTriggerVolume %s targets Progression.Story.Complete, which the last story part grants by itself"), *GetName()));
    }

    // 4. A story volume lists the prerequisite the story chain names for its part. A first part lists none (S6-F10).
    if(isStoryTag && !unlockTag.MatchesTagExact(T_Progression_Story_Complete.GetTag())){
        const UDataTable* chain = LoadObject<UDataTable>(nullptr, storyChainPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
        if(chain == nullptr){
            context.AddWarning(FText::FromString(TEXT("The story chain table was not found, so the prerequisite check was skipped")));
        }else{
            TArray<FS_StoryChainRow*> rows;
            chain->GetAllRows<FS_StoryChainRow>(TEXT("AAreaTriggerVolume::IsDataValid"), rows);
            const FS_StoryChainRow* match = nullptr;
            for(const FS_StoryChainRow* row : rows){
                if(row != nullptr && row->partTag.MatchesTagExact(unlockTag)){
                    match = row;
                    break;
                }
            }
            if(match == nullptr){
                fail(FString::Printf(TEXT("AAreaTriggerVolume %s: '%s' has no row in the story chain table"), *GetName(), *unlockTag.ToString()));
            }else if(match->prerequisiteTag.IsValid() && !prerequisiteTags.HasTagExact(match->prerequisiteTag)){
                fail(FString::Printf(TEXT("AAreaTriggerVolume %s must list prerequisite '%s', as the story chain says"), *GetName(), *match->prerequisiteTag.ToString()));
            }else if(!match->prerequisiteTag.IsValid() && !prerequisiteTags.IsEmpty()){
                fail(FString::Printf(TEXT("AAreaTriggerVolume %s is a first story part and must list no prerequisites"), *GetName()));
            }
        }
    }

    if(isInvalid){
        return EDataValidationResult::Invalid;
    }
    return result == EDataValidationResult::NotValidated ? EDataValidationResult::Valid : result;
}
#endif

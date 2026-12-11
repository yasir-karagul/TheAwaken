# Area Trigger Volume: Step-by-Step Implementation Guide

Nov 16, 2026 · @Silver

Revised after review, Nov 16, 2026. The reviewer's changes are applied, with two corrections checked against the source: the Discovery example keeps a Progression.Discovery leaf, and Step 13 uses the real Time names.

## Overview

AAreaTriggerVolume is a designer-placed volume that grants one Progression unlock when a qualifying player walks into it. Progression (Doc R06) is already built and tested, so this guide builds only the missing volume actor on top of it, as specified in Doc B15.

The whole feature is one rule: **a qualifying player is inside, every prerequisite tag is unlocked, and the target tag is not yet unlocked, so the host calls grantUnlock(unlockTag).**

Design goals, all taken from Doc B15 and Doc02:

- Server only. Clients run no trigger logic and learn of an unlock through Progression's replicated set.
- No save data of its own. A volume is spent when isUnlocked(unlockTag) is true, so a reload never re-fires it.
- Two kinds. A Discovery volume fires for any player, because unlocks are shared. A Story volume fires only when the host is inside.
- No ticking and no registry. Overlap events and the Progression.UnlockGranted message drive everything.

**What is in the project today.** The three files for this framework already exist but are empty (0 bytes): AreaTriggerVolume.h, AreaTriggerVolume.cpp and E\_AreaTriggerVolumeFramework.h. AEnvironmentZoneVolume (Doc B15 section 3.5) is out of scope here. It is already built in the Environment framework, and Doc B21 B.7 names Doc B21 as its single owner (Doc00 2.2). Doc B15 sections 0.2, 3.5, 4 and 9 still list it as B15's, which contradicts B21. That is a spec fix in Doc B15 (open item, Doc00 7.3), not something this guide builds.

## What already exists

Everything the volume calls is built except Difficulty, Dialogue, Cinematic and the Checkpoint life-state events, which are placeholders. The core volume needs none of those placeholders; only the optional presentation (Step 12) does.

| Piece | State today | How the volume uses it |
| --- | --- | --- |
| UProgressionComponent (on the GameState) | Built, tested | findProgression(this), isReady(), isUnlocked(tag), grantUnlock(tag) returning FS\_ProgressionResult |
| Progression.UnlockGranted message | Built | Listener for the re-check (Step 5). Payload is FS\_ProgressionUnlockMessage, field unlockedTag |
| Story chain rules inside grantUnlock | Built | Order, minimum days, Story.Complete and the Peaceful refusal are enforced there for every caller, so the volume never re-implements them |
| AEnvironmentZoneVolume (Doc B21) | Built | The pattern to copy: AVolume, OverlapAllDynamic brush, FGuid id, IsDataValid duplicate check |
| AAwakenPlayerState listener | Built | The pattern for RegisterListener with a weak-pointer lambda (AwakenPlayerState.cpp, BeginPlay) |
| AAwakenPlayerState::getLifeState / setLifeState | Temporary, always Healthy until Doc B02 | Qualifying-player test (Step 6) and the recovery hook (Step 10) |
| AAwakenGameMode::beginPlayerRestore | Temporary start, no B06 yet | Place for the initial check after the unlock set is seeded (Step 9) |
| UDifficultySubsystem | Placeholder, no questsEnabled | One swap point for the Peaceful rule (Step 6) |
| DA\_DialogueTree, UCinematicSubsystem, DA\_CinematicScene | Empty header files | Optional presentation only (Step 12) |
| AreaTriggerVolume.h/.cpp, E\_AreaTriggerVolumeFramework.h | Exist, 0 bytes | The three files this guide fills |

TheAwaken.Build.cs already lists GameplayTags, GameplayMessageRuntime and Engine, so it needs no change. This framework adds no tags: Doc B15 says no new tags are required, and the volume uses only the Progression.\* tags and the Progression.UnlockGranted message that Doc R06 owns. Framework tags are declared natively in the project (see T\_InteractionCoreFramework.h, which also says the project keeps no DefaultGameplayTags.ini). The zip has no Config folder, so it cannot show where content tags such as Part1 to Part3 are kept; the test tags of Step 1 go there.

Code style follows Doc02 section 20 throughout: camelCase variables and functions, no b prefix on booleans, E\_ and FS\_ type prefixes, braces on the same line and a closing brace alone on its line.

## Architecture

The volume is a thin front door: four events feed one check, and the unlocked set in Progression is the only state in the whole flow.

&#91;embedded content: architecture · 4 triggers, 2 checks, 1 grant call\]

Read it left to right. Any of the four events on the left runs the same two checks in the volume, then one call to grantUnlock. Story order, day gates and Peaceful are enforced inside grantUnlock for every caller, so the volume never repeats them. The set replicates by itself, and the message it raises is what lets a waiting volume re-check.

## Step-by-step implementation

Do the steps in order. Steps 2 to 8 are the whole volume and compile against today's code. Steps 9 and 10 connect it to start-up and recovery. Step 12 is optional and waits for Doc R11 and R17. Step 13 is optional and closes the day-gate limit of Step 6.

### Step 1. Create something to grant

A volume can only grant a tag that exists, and a Story tag also needs a row in the story chain table. Make the smallest test set now. The real list of parts and discoveries is content design (Doc B15 section 8).

- Gameplay tags: Progression.Story.Part1 and Progression.Story.Part2 for the Story volume, and Progression.Discovery.Location.TestCave for the Discovery volume. The Discovery root already exists in code (T\_Progression\_Discovery, whose comment names .NPC.\* and .Location.\*), so this leaf is test content, not a new root. Doc R06 section 6 and the Tag Registry do not list that root yet (open item at the end). The Progression tests already expect Part1 to Part3.
- Data table /Game/Progression/Data/DT\_StoryChain with row struct FS\_StoryChainRow. Part1 has no prerequisite. Part2 has prerequisite Part1. Assign the table to storyChainTable on the Progression component in the GameState Blueprint if it is not set. The built component loads it as a UDataTable through storyChainTable, and the Progression tests read /Game/Progression/Data/DT\_StoryChain. Doc R06 3.1a calls the table DA\_StoryChain; the code name is the one to use. If your asset is named differently, change storyChainPath in Step 7.
- The zip has no Config folder, so add the tags the same way Part1 to Part3 were added (Project Settings, Gameplay Tags).

### Step 2. The enum

File: Public/AreaTriggerVolumeFramework/00Enums/E\_AreaTriggerVolumeFramework.h (exists, empty). Doc B15 names it E\_TriggerKind.h, but Doc02 20.3 keeps every enum of a framework in one E\_ file, and the stub already has that name.

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_AreaTriggerVolumeFramework.generated.h"

// Doc B15 3.1. Story advances a story part and only the host counts. Discovery unlocks a blueprint, an NPC or a location and any player counts.
UENUM(BlueprintType)
enum class E_TriggerKind : uint8{
    Story,
    Discovery
};
```

### Step 3. The header

File: Public/AreaTriggerVolumeFramework/AreaTriggerVolume.h (exists, empty). Function names follow Doc B15 section 4 in camelCase: onPlayerEntered, evaluateAndGrant, onUnlockMessage (OnUnlockGranted in the spec). Recovery (OnPlayerRecovered in the spec) is the static recheckPlayer, so Step 9 and Step 10 share one entry point.

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "AreaTriggerVolumeFramework/00Enums/E_AreaTriggerVolumeFramework.h"
#include "AreaTriggerVolume.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenTrigger, Log, All);

class APawn;

// A designer-placed volume of any shape that grants one Progression unlock when a qualifying player is inside (Doc B15).
// Static level content: no registry, no tick, no save data. It is spent when isUnlocked(unlockTag) is true.
// Host only: it is not loaded on a client, and every entry point returns at once without authority.
UCLASS()
class THEAWAKEN_API AAreaTriggerVolume : public AVolume{
    GENERATED_BODY()

public:
    AAreaTriggerVolume();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual void PostActorCreated() override;

#if WITH_EDITOR
    virtual void PostEditImport() override;
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    // Stable id, kind 1: designer-placed (Doc02 19.3). The editor assigns it, so it sits under Advanced and designers leave it alone.
    // The data check fails the build on an empty or duplicate id.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category="Trigger")
    FGuid triggerId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trigger")
    E_TriggerKind kind = E_TriggerKind::Discovery;

    // The Progression tag to grant. Required: a volume without one does nothing.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trigger", meta=(Categories="Progression"))
    FGameplayTag unlockTag;

    // Every tag here must already be unlocked. Empty means none.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trigger", meta=(Categories="Progression"))
    FGameplayTagContainer prerequisiteTags;

    // Query. True when unlockTag is already unlocked: the volume is spent and does nothing.
    bool isSpent() const;

    // Command, host only. Evaluates every volume the pawn is inside. For a player who was placed inside without an overlap event
    // (world restore, respawn) or who returned to Healthy inside a volume (Doc B15 3.4, Index A108 S6-F14).
    static void recheckPlayer(const UObject* worldContextObject, APawn* pawn);

private:
    UFUNCTION()
    void onBeginOverlap(AActor* overlappedActor, AActor* otherActor);

    void onPlayerEntered(APawn* pawn);
    void onUnlockMessage(const FGameplayTag& grantedTag);
    void recheckAfterUnlock();
    void evaluateAndGrant();
    bool isInside(const APawn& pawn) const;
    bool isQualifyingPlayer(const APawn& pawn) const;
    bool hasQualifyingPlayerInside() const;

    // Host only. Released in EndPlay.
    FGameplayMessageListenerHandle unlockListener;
};
```

### Step 4. Constructor, id and networking

File: Private/AreaTriggerVolumeFramework/AreaTriggerVolume.cpp (exists, empty). This first part copies AEnvironmentZoneVolume with three differences: it is loaded on the host only (bNetLoadOnClient is false, Doc B15 section 5), it needs no end-overlap handler, and it regenerates its id when pasted so a duplicated volume never keeps its source's id. Engine names stay as Unreal spells them (Doc02 20.5, exceptions to 20.1): bCanEverTick, bReplicates and bNetLoadOnClient keep their b prefix, and BeginPlay, EndPlay, PostActorCreated, PostEditImport, IsDataValid, OnActorBeginOverlap and HasAuthority keep their engine spelling.

```cpp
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

DEFINE_LOG_CATEGORY(LogAwakenTrigger);

namespace{
    // SWAP POINT (Doc B13). When UDifficultySubsystem exposes the profile, return its questsEnabled flag here, as the same swap point in
    // ProgressionComponent.cpp does. Until then this returns true. Behaviour is still right on Peaceful, because grantUnlock refuses every
    // Story part there (QuestsDisabled); this only saves one refusal line in the log per entry.
    bool readQuestsEnabled(){
        return true;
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
```

### Step 5. BeginPlay, EndPlay and the re-check

Only the host runs this. A volume listens to Progression.UnlockGranted only when it has prerequisites, and reacts only when the tag that arrived is one of them, because nothing else can newly satisfy it (Doc B15 3.2). This is how a player who stands inside Part 2's area does not have to leave and re-enter after Part 1 is granted.

Two details. The listener mirrors AAwakenPlayerState::BeginPlay, with a weak pointer so a streamed-out volume is never called. The re-check is deferred one tick, because the message arrives inside Progression's own broadcast and the grant it may cause broadcasts again (a Part 1 volume's grant reaching a Part 2 volume).

A third detail. A volume that streams in while a player already stands inside gets no overlap event, so BeginPlay also asks for one check on the next tick. At world start Progression is not seeded yet, so that check returns silently and Step 9 does the work.

Append to AreaTriggerVolume.cpp:

```cpp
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

    // A volume that streams in while a player already stands inside gets no overlap event, so look once, next tick (Doc B15 3.4).
    // At world start Progression is not seeded yet, so this returns silently there and Step 9 does the work.
    GetWorldTimerManager().SetTimerForNextTick(this, &AAreaTriggerVolume::recheckAfterUnlock);
}

void AAreaTriggerVolume::EndPlay(const EEndPlayReason::Type endPlayReason){
    unlockListener.Unregister();
    Super::EndPlay(endPlayReason);
}

void AAreaTriggerVolume::onUnlockMessage(const FGameplayTag& grantedTag){
    if(!prerequisiteTags.HasTagExact(grantedTag)){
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
```

### Step 6. The firing rule

This is the heart of the framework. Read the order of checks in evaluateAndGrant: it is Doc B15 3.2 line by line, and every refusal is silent or logged, never an error, because standing in a volume whose prerequisite is missing is normal play.

- **Who qualifies.** A player-controlled pawn whose life state is Healthy. Downed, Restrained and Arriving do not trigger. A Bagless player can, since unlocks are not inventory. For a Story volume the pawn must also be locally controlled on the host machine, which is the host's own pawn; a guest's pawn on the host is not. Each refusal of a player writes one Verbose line that says why, so "nothing happened" can be explained.
- **Who is inside.** The overlap event is the live trigger. For re-checks and for players placed inside without an event, isInside also accepts a point test, so overlap bookkeeping can never hide a player.
- **Where the story rules live.** Order, minimum days and Story.Complete are enforced inside grantUnlock, so the volume checks only its own prerequisiteTags and passes the rest through. If the grant refuses, the reason tag is logged.
- **Known limit.** If a part is refused with TooEarly (the day gate), the volume does not re-check when the day passes, so a host who sleeps inside the volume wakes to nothing and has to leave and re-enter. The built Time framework raises Time.DayPassed after every 05:00 rollover and once after a sleep skip, so the limit can be closed. Step 13 shows how. It is optional because Doc B15 3.2 does not ask for it (PROPOSED).

Append to AreaTriggerVolume.cpp:

```cpp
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
    if(kind == E_TriggerKind::Story && !readQuestsEnabled()){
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
```

### Step 7. The editor validator

Doc B15 3.3 makes three kinds of mismatch build errors, not warnings: the story chain prerequisite (a first part lists none), the Story tag and the kind agreeing both ways, and a scene or dialogue needing an unlockTag. Add them to the same file. Two further errors are PROPOSED additions, marked in the code: every volume needs an unlockTag, and no volume may target Progression.Story.Complete. They need logging in the Index and one sentence each in Doc B15 3.3 (Doc00 6, 7.3).

The duplicate-id check walks the actors that are loaded in the editor. The project is one World Partition map (Doc02 18.1), so a duplicate in an unloaded cell passes silently. Placement and paste always assign a fresh id, so duplicates should not occur, but to prove it run Data Validation with every cell loaded.

The story chain table is read from its conventional path, the one the Progression tests use. If yours lives elsewhere, change the constant, or ask Progression for a public getter (that is a change in Doc R06, so assert it there first, Doc02 section 10).

```cpp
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
```

### Step 8. A dev command and the log

Doc B22 gives every framework one log category (LogAwakenTrigger, already declared in Step 3) and lists a Triggers debug view that shows each volume and whether it fired. This command is the minimum of that: one line per volume. Doc B22 3.5 defines the real view as a console variable, Awaken.Debug.Triggers 0 or 1, drawn by the owner (B15); that view is not built here. Doc B22 3.4 has no row for Awaken.Trigger.List, so add one there (domain Triggers, Local, owner B15), because project-wide commands are asserted in Doc B22 (Doc00 7.2). Until then the command is a team tool. Create Private/AreaTriggerVolumeFramework/AreaTriggerCheatCommands.cpp in the pattern of ProgressionCheatCommands.cpp (non-shipping, registers straight with the console, changes nothing).

```cpp
#include "AreaTriggerVolumeFramework/AreaTriggerVolume.h"

#if !UE_BUILD_SHIPPING

#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

namespace{
    FAutoConsoleCommandWithWorldAndArgs cmdTriggerList(TEXT("Awaken.Trigger.List"), TEXT("Awaken.Trigger.List. Host. Logs every area trigger volume with its kind, unlock tag and whether it is spent."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(world == nullptr){
                return;
            }
            if(world->GetNetMode() == NM_Client){
                UE_LOG(LogAwakenTrigger, Warning, TEXT("[Client] Awaken.Trigger.List ignored: volumes exist on the host only."));
                return;
            }
            int32 count = 0;
            for(TActorIterator<AAreaTriggerVolume> iterator(world); iterator; ++iterator){
                const AAreaTriggerVolume* volume = *iterator;
                UE_LOG(LogAwakenTrigger, Log, TEXT("%s  %s  %s  '%s'  %s"), *volume->triggerId.ToString(), *volume->GetName(), volume->kind == E_TriggerKind::Story ? TEXT("Story") : TEXT("Discovery"), *volume->unlockTag.ToString(), volume->isSpent() ? TEXT("spent") : TEXT("open"));
                count++;
            }
            UE_LOG(LogAwakenTrigger, Log, TEXT("%d area trigger volume(s)."), count);
        }));
}

#endif
```

To grant by hand while testing, use the existing Awaken.Unlock.Grant \<tag> from the Progression framework. Doc B22 3.4 also lists Awaken.Story.SetPart N, which unlocks story parts up to N in order; use it only once it is built.

### Step 9. The check at start-up

Overlap events do not fire reliably for a player who is placed inside a volume by a load or a respawn, so the host runs one explicit check for that player (Doc B15 3.4). It must run after the unlock set is restored, or a prerequisite is misjudged as missing. Today AAwakenGameMode::StartPlay seeds Progression before it calls onWorldRestoreFinished, so the end of beginPlayerRestore is the right place for now.

That is the temporary place. Doc B15 3.4 puts the final one after Player restore step P6, when the loading cover lifts at GroundReady (Doc B06 3.6). At P3 the pawn exists but the area around it may not have streamed in yet, so the volume may not exist and the check would find nothing. The deferred check at the end of BeginPlay (Step 5) covers a volume that streams in later with the player already inside. Until Doc B06 is built there is no GroundReady to wait for, and the end of beginPlayerRestore is the nearest place after the unlock set is restored. beginPlayerRestore is also reached for a guest who joins a running world (HandleStartingNewPlayer calls it once the world is restored), so this one call covers late guests too.

In AwakenGameMode.cpp add the include, then one call after RestartPlayer:

```cpp
#include "AreaTriggerVolumeFramework/AreaTriggerVolume.h"

void AAwakenGameMode::beginPlayerRestore(APlayerController* player){
    // ... existing lines ...
    RestartPlayer(player);
    // Doc B15 3.4: a player placed inside a volume gets no reliable overlap event. Progression is seeded by now, so prerequisites are judged on the
    // restored set. TEMPORARY place: when Doc B06 3.6 exists, this call moves to after step P6 (GroundReady, the cover lifts), as Doc B15 3.4 says.
    // It must stay after the unlock set is restored.
    AAreaTriggerVolume::recheckPlayer(this, player->GetPawn());
}
```

### Step 10. The recovery hook

A Downed or Restrained player who returns to normal inside a volume must start an evaluation, or the volume stays silent until they walk out and back in (Index A108 S6-F14). Doc B02 is not built, but the life state already has one setter, which is the one place every transition passes. Hook it there, and move the call into B02 when B02 owns the state.

In AwakenPlayerState.cpp add the include of AreaTriggerVolume.h and change setLifeState:

```cpp
void AAwakenPlayerState::setLifeState(E_PlayerLifeState newState){
    const E_PlayerLifeState oldState = lifeState;
    lifeState = newState;
    vitalsRegen->reevaluate();
    // Doc B15 (S6-F14): a player who becomes Healthy again inside a volume starts an evaluation. Also covers Arriving to Healthy after a respawn.
    if(HasAuthority() && oldState != E_PlayerLifeState::Healthy && newState == E_PlayerLifeState::Healthy){
        AAreaTriggerVolume::recheckPlayer(this, GetPawn());
    }
}
```

### Step 11. Place a volume and try it

1. Build the project. The code was written against the source in your zips but not compiled here, so expect to fix a stray include or signature on the first build. Every include path above is relative to Public/ and Private/, like the existing frameworks.
2. In the level, open Place Actors, search for AreaTriggerVolume and drag one in. Shape it with the brush tools. Leave the triggerId alone (it sits under Advanced); it is filled in on placement.
3. Set kind, unlockTag and prerequisiteTags (the Example volumes section has two ready sets).
4. Run Tools, Data Validation on the map. A mismatch fails here, not at runtime.
5. Play as Listen Server with two players and follow the testing checklist at the end.

### Step 12. Optional: a dialogue or a scene after the grant

Doc B15 3.1 lets a volume also start a dialogue (Doc R11) or a short scene (Doc R17 PlayScene, source Cinematic.Source.Volume). This cannot be built yet: DA\_DialogueTree.h, DA\_CinematicScene.h and CinematicSubsystem.h are empty files. The scene contract is fixed (Doc R17 PlayScene(SceneTag, Player, SourceTag)). The dialogue contract has a gap, noted in its bullet below, so build the scene branch first:

- The grant happens first. The presentation is requested only after a successful grant, so a refused or spent volume never plays one. The hook is the comment line in evaluateAndGrant.
- It plays for the player who entered. Change evaluateAndGrant to take that pawn: onPlayerEntered passes the entering pawn, and recheckAfterUnlock passes the first qualifying pawn, so replace hasQualifyingPlayerInside with a function that returns the pawn.
- A scene is one new field (a Cinematic.Scene.\* tag) and one call to PlayScene on the host, which tells that player's client to play it. Doc R17 keeps its own waiting request if the player is busy.
- A dialogue is one new soft reference to a DA\_DialogueTree and one scripted StartDialogue call on the host. If R11 refuses it, Doc B15 3.2 says the host keeps one transient request for that player and retries when the player is free. It is never saved, which Doc B15 states as a known limit. Gap: Doc R11's StartDialogue(Player, NPC) takes an NPC, and a volume has none. Doc R11 3.3 and 3.6 call the volume start a scripted conversation but give no form without an NPC. Open item for Doc R11: a scripted start from a tree and a speaker. Do not build the dialogue branch until R11 defines it.
- The validator already requires an unlockTag, which is what these volumes need so that their spent state exists (S6-F05).

Add the function names exactly as the built R11 and R17 headers spell them, in camelCase by Doc02 section 20.

### Step 13. Optional: re-check when the day passes (PROPOSED)

This closes the TooEarly limit of Step 6. Doc R12 3.3 and 3.6 specify Time.DayPassed, and the built Time framework raises it (T\_Time\_DayPassed, payload FS\_TimeDayPassedMessage) after every 05:00 rollover and once after a sleep skip. Doc B15 3.2 does not ask for this re-check, so it is a PROPOSED addition: log it in the Index and add one sentence to Doc B15 3.2 if you keep it (Doc00 6, 7.3).

Only a Story volume needs it, because only a Story part is refused for its day gate, and grantUnlock reads the day at the moment of the grant. The re-check reuses recheckAfterUnlock, so the entry rule is the same as everywhere else: for a Story volume the host must be inside.

The names below were taken from the source in your zip (the registration pattern is the one UWeatherSubsystem uses for the same message) but not compiled. Add the two includes to AreaTriggerVolume.cpp:

```cpp
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeFramework/02Tags/T_TimeFramework.h"
```

In the header, next to unlockListener:

```cpp
    // Host only, Story volumes only (Step 13). Released in EndPlay.
    FGameplayMessageListenerHandle dayListener;

    void onDayPassed();
```

In BeginPlay, after the prerequisiteTags block:

```cpp
    if(kind == E_TriggerKind::Story){
        const TWeakObjectPtr<AAreaTriggerVolume> weakThis(this);
        TFunction<void(FGameplayTag, const FS_TimeDayPassedMessage&)> onDay = [weakThis](FGameplayTag channel, const FS_TimeDayPassedMessage& message){
            if(AAreaTriggerVolume* volume = weakThis.Get()){
                volume->onDayPassed();
            }
        };
        dayListener = UGameplayMessageSubsystem::Get(this).RegisterListener<FS_TimeDayPassedMessage>(T_Time_DayPassed.GetTag(), MoveTemp(onDay));
    }
```

In EndPlay, before Super::EndPlay:

```cpp
    dayListener.Unregister();
```

New function, next to onUnlockMessage:

```cpp
void AAreaTriggerVolume::onDayPassed(){
    // A spent volume has nothing left to grant. Same deferral as onUnlockMessage: the message arrives inside Time's own broadcast.
    if(isSpent()){
        return;
    }
    GetWorldTimerManager().SetTimerForNextTick(this, &AAreaTriggerVolume::recheckAfterUnlock);
}
```

### Files changed

| File | Change |
| --- | --- |
| Public/AreaTriggerVolumeFramework/00Enums/E\_AreaTriggerVolumeFramework.h | Fill (Step 2) |
| Public/AreaTriggerVolumeFramework/AreaTriggerVolume.h | Fill (Step 3; two lines more if Step 13 is built) |
| Private/AreaTriggerVolumeFramework/AreaTriggerVolume.cpp | Fill (Steps 4 to 7; Step 13 adds to BeginPlay and EndPlay if built) |
| Private/AreaTriggerVolumeFramework/AreaTriggerCheatCommands.cpp | New (Step 8) |
| Private/GameFrameworkClassTable/AwakenGameMode.cpp | Include and one call (Step 9) |
| Private/GameFrameworkClassTable/AwakenPlayerState.cpp | Include and setLifeState (Step 10) |

## Example volumes

Two placements cover both kinds. The names are placeholders: the real list of parts and discoveries is content design, and Doc R06 says to fill its content table (ID, story part, trigger, what it unlocks) for the first area only, enough to test the flow.

| Field | Story Part 2 | Discovery cave |
| --- | --- | --- |
| kind | Story | Discovery |
| unlockTag | Progression.Story.Part2 | Progression.Discovery.Location.TestCave |
| prerequisiteTags | Progression.Story.Part1 | empty |
| DT\_StoryChain row | Part2, prerequisite Part1 | none (not a story tag) |
| Who fires it | The host only | Any player |

What each volume does in play:

| Situation | Part 2 volume | Cave volume |
| --- | --- | --- |
| Host enters, prerequisite missing | Nothing, logged at Verbose | Not applicable |
| Host stands inside, Part 1 is then granted | Part 2 is granted on the next tick, with no need to leave | Not applicable |
| Guest enters, host is elsewhere | Nothing | Granted |
| A second player enters after it fired | Nothing | Nothing, the volume is spent |
| Save, then load | Nothing, still spent | Nothing, still spent |
| Peaceful difficulty | Nothing, grantUnlock refuses with QuestsDisabled | Granted |

## Testing and troubleshooting

Run these in order with Play as Listen Server and two players (window 1 is the host). Raise the log first with Log LogAwakenTrigger Verbose. Awaken.Trigger.List shows each volume as open or spent, and Awaken.Unlock.Grant \<tag> moves Progression by hand.

- [ ] Data Validation passes a correct volume and fails each of these: an empty triggerId, two volumes with the same triggerId (Advanced section: copy the value from one volume to the other), kind Story on a Discovery tag, Part 2 without Part 1 listed, Part 1 with a prerequisite listed, a volume with no unlockTag, a volume that targets Progression.Story.Complete. Run it with every World Partition cell loaded.
- [ ] Copy and paste a volume: the copy has a different triggerId.
- [ ] Discovery volume: the guest enters, the log says granted, Awaken.Trigger.List says spent. The host entering afterwards gets nothing.
- [ ] Part 1 volume: the guest enters and nothing happens, and with Verbose on one line says that a Story volume counts only the host. The host enters and it is granted.
- [ ] Part 2 volume before Part 1: the host enters and nothing happens, with no warning or error.
- [ ] Stand in the Part 2 volume, run Awaken.Unlock.Grant Progression.Story.Part1: Part 2 is granted without moving.
- [ ] Only if Step 13 is built: give the Part 2 row a minimumDays above the current day, sleep inside the volume and wake on the new day: Part 2 is granted without leaving.
- [ ] Save at a Save Point and load: the volumes are still spent and entering them grants nothing a second time.
- [ ] Put a PlayerStart inside a volume: the grant happens at start-up (Step 9).
- [ ] Join a guest whose start is inside a Discovery volume: the grant happens (Step 9).
- [ ] Move so that a volume streams in around a player who is standing still: it fires on its first tick (Step 5).
- [ ] Call setLifeState(Downed) on a player inside a volume: nothing fires. Call setLifeState(Healthy): it fires (Step 10). This needs a temporary call because Doc B02 is not built.
- [ ] Play Standalone: a Story volume fires for the one player.
- [ ] On the guest window, Awaken.Trigger.List says it was ignored, and the volume is not loaded there.
- [ ] After Doc B13 exists and the swap point is filled: on Peaceful a Story volume does nothing and logs no refusal.

| Symptom | Likely cause | Fix |
| --- | --- | --- |
| Nothing logs when a player enters | The brush does not overlap, the volume is on a client, or the player does not count (a guest on a Story volume, not Healthy, no PlayerState yet) | Check Collision in Details shows OverlapAllDynamic. Check you are on the host. With Log LogAwakenTrigger Verbose a player who does not count gets one line that says why |
| Verbose line says Progression is not ready | The unlocked set was never seeded | Make sure the GameState Blueprint has UProgressionComponent and the start-up seeding in StartPlay still runs |
| Refused with PrerequisiteMissing | The volume's prerequisiteTags differ from the story chain row | Run Data Validation and fix the list |
| Refused with UnknownStoryPart | The tag has no row, or the table is not set on the component | Add the row and assign storyChainTable on the GameState Blueprint |
| Refused with TooEarly | The row has minimumDays above the current day | Re-enter the volume after that day, or build Step 13 so the volume re-checks when the day passes |
| Refused with QuestsDisabled | Peaceful difficulty | Expected, no fix needed |
| A guest cannot fire a Story volume | By design (Index A87, A93) | Use a Discovery volume if any player should fire it |
| Duplicate triggerId error | The volume was copied by a route that kept the id | Place a fresh volume. Paste already assigns a new id |
| A story volume never fires on a dedicated server | No local host pawn exists there | Expected for now: no dedicated server is in scope (Doc00 5.1 lists one as future, 5.3 says nothing may assume one). If one is added, "the host's pawn" needs a new definition, and this volume must be revisited |

## Open items for other documents

These are spec gaps this guide found. It does not fix them, because each belongs to another document's owner (Doc00 7.2).

1. **Doc R06 and the Tag Registry:** the Progression.Discovery root exists in code (T\_Progression\_Discovery, with .NPC.\* and .Location.\* named in its comment) but is not listed in Doc R06 section 6 or the Tag Registry. Doc B15 3.1 speaks of "a discovery tag" without naming one.
2. **Doc B15:** sections 0.2, 3.5, 4 and 9 still list AEnvironmentZoneVolume as B15's, while Doc B21 B.7 says B21 owns it (Doc00 2.2). One of them must change.
3. **Doc B15 3.3:** add the two PROPOSED validator errors (unlockTag on every volume, no volume on Story.Complete), or drop them from Step 7.
4. **Doc B15 3.2:** add one sentence for the day re-check if Step 13 is kept.
5. **Doc B22 3.4:** add a row for Awaken.Trigger.List (domain Triggers, Local, owner B15). Section 3.5 already has the Triggers debug view.
6. **Doc R11:** define a scripted start from a tree and a speaker, because StartDialogue(Player, NPC) has no form for a volume.
7. **Doc B15 section 9:** lists E\_TriggerKind.h, while Doc02 20.3 keeps every enum of a framework in one E\_ file. The guide follows Doc02.

Not verified: that the code compiles, including the engine calls (EncompassesPoint, SetTimerForNextTick, IsOverlappingActor) and the include paths.

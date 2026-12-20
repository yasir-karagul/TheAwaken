# Cinematic Framework (Doc R17): Implementation Guide

Nov 16, 2026 · @mohammad

The Cinematic framework is a thin scene player. Its seven scaffold files are empty, so this guide writes them in 10 steps, plus one new relay component, wires the Camera framework, which is already waiting for the scene messages, and ends with the Dev Tools and Testing section that Doc B22 3.10 asks for.

> **AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** What changed in this guide, and nothing else:
> 1. **The protection tag uses two calls, not one (decision 7).** UE 5.8 has no `AddReplicatedLooseGameplayTag`, so `setProtection` adds `AddLooseGameplayTag` (the host's gates read it) and `AddMinimalReplicationGameplayTag` (it reaches the clients; the Ability System is in Mixed mode), and removes both. Every add still has exactly one remove. The old call would not have compiled.
> 2. **A teardown guard (`tearingDown`).** `UCinematicSubsystem::Deinitialize` sets it first. While it is true the subsystem raises no scene message, sends no `clientStopScene`, reports nothing to the host and retries no waiting request: the router and the controllers may already be gone (the same rule as SIM-CARRY-001).
> 3. **Not changed:** the records, the end causes, the opening-scene rule, the confirmation and safety timers, the relay.
> 4. Not yet written into this guide (read the file): the `scenePlainArgs` helper of `CinematicCheatCommands.cpp`.

## Where the project stands

The Cinematic folders are scaffolded but every file in them is 0 bytes, so nothing about this framework is written yet. The code that already exists is what the framework plugs into.

| Area | State in the project |
| --- | --- |
| Cinematic files (7) | `CinematicSubsystem.h/.cpp`, `DA_CinematicScene.h/.cpp`, `S_CinematicFramework.h`, `T_CinematicFramework.h/.cpp`: all empty |
| Missing from the scaffold | `00Enums/E_CinematicFramework.h` and a relay component on the PlayerController (this guide adds both) |
| Camera (Doc B04) | Ready. `UFirstPersonCameraComponent::onSceneStarted()` and `onSceneEnded()` exist, with the `SceneYielded` view mode and the screen-effect hold. `CameraMessageBindings.cpp` only logs a warning for `Cinematic.SceneStarted` and `SceneEnded` until a payload struct exists |
| Damage and attack protection | `UAS_CoreVitals::isHealthLossRefused` already refuses on `Player.State.Incapacitated`, and Doc R03 says a scene lock grants that tag. Granting it on the host is enough, with no Stats change |
| Stubs waiting for a scene check | `AAwakenPlayerState::canRegisterToSleep` (returns true, comment says a scene adds the check); `FInteractionRules::stateAllows(isIncapacitated, isInScene, isEscape)` has the argument but nothing feeds it |
| Not built yet | Checkpoint (B02), Area Trigger (B15), Session (B05/B20), UI manager (B17), Dialogue (R11), Audio (R09), NPC (R16). No caller of `playScene` exists, so the dev commands of the closing Dev Tools and Testing section are how you test |
| Build setup | `TheAwaken.Build.cs` has no `LevelSequence` or `MovieScene` module |
| `OpeningSceneDone` | No field exists anywhere in code yet (Doc R13, Doc R17 section 6) |

## Decisions this guide takes

Doc R17 leaves some points open or says two things at once. Per Doc00 2.6 each choice below is marked PROPOSED and should be logged in the Index. The code in the steps follows these rows.

| # | Decision (all PROPOSED) | Reason |
| --- | --- | --- |
| 1 | `playScene` is a host command. It opens the host record and sends one client call to the player's machine, which runs a private local playback. Offline, both happen on the same machine | R17 3.2 says it runs on the player's machine, but section 5 says Doc B02 and B15 run on the server and tell the client |
| 2 | Names are camelCase: `playScene`, `stopScene`, `isScenePlaying` (Doc02 20.1). One new host query, `isPlayerInScene(APlayerState*)` | The spec says the host record drives sleep, damage and NPC hand-back but names no query |
| 3 | `Cinematic.SceneStarted` and `SceneEnded` are raised on the host when the scene's player is not the host's own player, and on the player's machine at playback. A host playing its own scene raises once | Matches "Server, then local" (Index A89) without a double message |
| 4 | Every message payload carries the player. A listener that acts on the local player only (Camera, HUD, Audio) ignores a message whose player is not its own local player. A listener that acts on host state (Interaction lock, NPC hand-off, Dialogue, sleep) picks its target from `player` and `actors` and does not filter on the local player | The host also receives the scenes of its guests (decision 3). A local-only listener that did not filter would yield the host's camera for a guest. A host-side listener that did filter would never see a guest's scene |
| 5 | The host talks to the client through `UCinematicRelayComponent` on the PlayerController | Subsystems cannot send RPCs. Same pattern as `UCosmeticEventRelayComponent` |
| 6 | Input lock = one high-priority Enhanced Input mapping context that blocks gameplay input, added when the scene starts and removed when it ends, plus `SetIgnoreMoveInput` and `SetIgnoreLookInput`, behind `lockLocalInput` and `unlockLocalInput`. No snapshot of other contexts is taken | R17 8 leaves the mechanism open and R17 1 asks for "one mapping context that blocks gameplay input". Other contexts, and any input change made during the scene (the player ends the Enemy-checkpoint scene Restrained, B02 4.5), are left alone. B17's Scene input mode can replace the two functions later |
| 7 | Protection while a record is open = the host adds the replicated, counted loose tag `Player.State.Incapacitated` on the player's Ability System Component | R03 (the damage order and `IsAttackAllowed`) already reads it. B02 3.5, R11 3.5 and R04-R08-IG23 use the replicated form, so every machine sees the tag |
| 8 | A scene is a Primary Data Asset of type `CinematicScene` whose asset name is the scene tag string. No asset under that name = `UnregisteredSceneTag`. Asset or sequence fails to load = `SceneAssetUnresolved` | Doc02 19.8 and the two spec fail reasons |
| 9 | `lengthSeconds` and `safetyMarginSeconds` are fields of the scene asset | R17 3.2 says both are "data" |
| 10 | Busy start check = the player has `Dialogue.State.Active`, or the scene lists an actor that another player's open record already lists. A refused request is kept once per player and retried when any record closes, and on a 1 second timer that runs only while one waits | R17 4 names AlreadyPlaying and Busy. R17 3.4 says a second scene that lists the same NPC waits, and the host records already hold the actor lists. No other check is invented |
| 11 | `OpeningSceneDone` is set when a record opened with source `Cinematic.Source.Start` closes by client report or time limit, never by player leave, a failed playback or a missing start confirmation | R17 section 6 for the first two. The last two are decisions 18 and 21 |
| 12 | Until Session and GameFlow raise their messages, `AAwakenGameMode::Logout` closes the player's record, as it already does for Time and Interaction | Same stand-in pattern in `AwakenGameMode.cpp` |
| 13 | Cue points are Sequencer event keys whose Director Blueprint endpoint calls `reportCuePoint(tag)` on the subsystem | Needs no extra actor class |
| 14 | Skip is a stored flag only. No skip input exists | R17 3.6 and Index A87: not skippable for now |
| 15 | The sequence actor is never replicated: `SetReplicates(false)` right after spawn | R17 section 5: playback is never replicated |

Rows 4, 6, 7 and 10 were revised after a review of the first draft. Seven more were added: 16 and 17 while writing the steps, 18 to 22 after the review.

- **16.** The actors a scene takes over are the placed actors that carry an Actor Tag equal to the scene tag string. The host collects them at start for the `actors` list of the message (R17 3.4). A level actor cannot be referenced from a data asset, and the Level Sequence binding API changes between engine versions.
- **17.** `stopScene` takes the player, because one host serves several players. R17 4 writes `StopScene()` with no argument.

* **18.** A scene that fails to play on the player's machine reports a failure, and the host closes the record with the cause `PlaybackFailed`. A failed scene never sets `OpeningSceneDone`, so the opening scene plays again. Before, every failure reported a normal end, and a client that could not play the opening scene was marked as having seen it.
* **19.** (Dec 2026: Start Again is removed from the UI, so the rule below now matters only for a new guest and a system-given character.) The code that creates a new character sets `OpeningSceneDone` back to false. The PlayerState outlives a character: a guest's Start Again gives a new character in the same world (Doc B20 3.12), so the flag would stay true and the opening scene would not replay. R17 section 6 owes one sentence for this.
* **20.** The relay passes the controller, not the PlayerState. A joining client may not have its PlayerState yet, so the player's-machine half waits for it with a short retry and reports a failure if it never arrives.
* **21.** The host safety clock starts when the player's machine confirms it is playing, not when the host opens the record. Until then a longer start limit runs, and a record that never gets the confirmation closes with `StartTimeout`, which does not set `OpeningSceneDone`. An end report is refused before the confirmation, and for a scene that is not skippable it is also refused when it arrives clearly before the scene length has passed.
* **22.** When a scene starts for a player who is already registered for the group sleep, that player is dropped from the wait (R12: a player in a scene counts as awake). This is designer ruling A of the review.

## How a scene runs

&#91;embedded content: how a scene runs · host and player machine, 6 steps and 1 fallback\]

The host owns the record and the tag. The player's machine owns the camera, the input and the sequence. The host closes the record when the player's machine reports the end (cause 0) or reports a failure (cause 5), when the safety clock fires first (cause 3), or when no "playing" confirmation arrives in time (cause 6). A player who leaves also closes it (cause 1), and so does a cleared world (cause 2). A stop from other host code is cause 4.

### Networking statement (Doc02 19.1)

Carrier: none. The host record is server-only and clients do not need it. The one piece of replicated state is the protection tag on the player's Ability System Component (decision 7). The relay component has four reliable calls and no replicated properties, so no property uses `COND_None` or `COND_OwnerOnly`. Messages are local to the machine that raises them (Doc02 19.2): `Cinematic.SceneStarted` and `SceneEnded` are raised on the host for a guest and on the player's machine for playback, and `Cinematic.CuePointReached` on the player's machine only.

## Steps 1 to 3: module, tags, enum

All code follows Doc02 section 20: camelCase names, no `b` prefix, `FS_` and `E_` and `T_` prefixes, `){` on one line, `}` alone, `}else{` joined. Where Unreal forces a name (`BeginPlay`, `_Implementation`, `OnRep_`), it is an exception under 20.5.

### Step 1: add the Level Sequence modules

In `TheAwaken.Build.cs`, add two names to the public list:

```csharp
PublicDependencyModuleNames.AddRange(new string[]
{
    "Core", "CoreUObject", "Engine",
    "InputCore", "EnhancedInput",
    "GameplayAbilities", "GameplayTasks",
    "GameplayTags", "DeveloperSettings",
    "Json", "JsonUtilities",
    "GameplayMessageRuntime",
    "NetCore",
    "PhysicsCore",
    "LevelSequence", "MovieScene"      // Doc R17: ULevelSequencePlayer, ALevelSequenceActor, ULevelSequence
});
```

Regenerate the project files and build once. If the build says it cannot find the `LevelSequence` module, open Edit, Plugins and enable the plugin that provides it, so it is listed in the `.uproject`, then build again. Check the plugin name in your 5.8 editor: the runtime module and the editor tools may be listed as two plugins (Level Sequence and Level Sequence Editor), and the build tells you which one it needs.

The tier 2 test of the closing section runs in the editor and uses the editor's test helpers. Add this under the lists in `TheAwaken.Build.cs`, so shipping and server builds never see it. If the project already adds `UnrealEd` for another framework's tests, skip it:

```csharp
if(Target.bBuildEditor){
    PrivateDependencyModuleNames.Add("UnrealEd");
}
```

### Step 2: tags

The message, source and fail-reason tags are native, like the Camera and Time tags. Scene and cue-point leaves are content, so they go in the config file in Step 10.

`Public/CinematicFramework/02Tags/T_CinematicFramework.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Doc R17 4. Tag strings stay Domain.Noun.Verb; only the C++ variable takes the T_ form (Doc02 20.2).

// Messages
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_SceneStarted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_SceneEnded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_CuePointReached);

// Source tags: who asked for the scene (Doc R17 3.2)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_Source_Checkpoint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_Source_Start);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_Source_Volume);

// Fail reasons (Doc R17 4)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_FailReason_UnregisteredSceneTag);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_FailReason_SceneAssetUnresolved);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_FailReason_AlreadyPlaying);
// PROPOSED here
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_FailReason_Busy);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_FailReason_NotAuthority);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_FailReason_InvalidPlayer);
```

`Private/CinematicFramework/02Tags/T_CinematicFramework.cpp`:

```cpp
#include "CinematicFramework/02Tags/T_CinematicFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Cinematic_SceneStarted, "Cinematic.SceneStarted");
UE_DEFINE_GAMEPLAY_TAG(T_Cinematic_SceneEnded, "Cinematic.SceneEnded");
UE_DEFINE_GAMEPLAY_TAG(T_Cinematic_CuePointReached, "Cinematic.CuePointReached");

UE_DEFINE_GAMEPLAY_TAG(T_Cinematic_Source_Checkpoint, "Cinematic.Source.Checkpoint");
UE_DEFINE_GAMEPLAY_TAG(T_Cinematic_Source_Start, "Cinematic.Source.Start");
UE_DEFINE_GAMEPLAY_TAG(T_Cinematic_Source_Volume, "Cinematic.Source.Volume");

UE_DEFINE_GAMEPLAY_TAG(T_Cinematic_FailReason_UnregisteredSceneTag, "Cinematic.FailReason.UnregisteredSceneTag");
UE_DEFINE_GAMEPLAY_TAG(T_Cinematic_FailReason_SceneAssetUnresolved, "Cinematic.FailReason.SceneAssetUnresolved");
UE_DEFINE_GAMEPLAY_TAG(T_Cinematic_FailReason_AlreadyPlaying, "Cinematic.FailReason.AlreadyPlaying");
UE_DEFINE_GAMEPLAY_TAG(T_Cinematic_FailReason_Busy, "Cinematic.FailReason.Busy");
UE_DEFINE_GAMEPLAY_TAG(T_Cinematic_FailReason_NotAuthority, "Cinematic.FailReason.NotAuthority");
UE_DEFINE_GAMEPLAY_TAG(T_Cinematic_FailReason_InvalidPlayer, "Cinematic.FailReason.InvalidPlayer");
```

### Step 3: the end-cause enum

A small closed set that drives branching, so an enum and not tags (Doc02 3). Create the folder `Public/CinematicFramework/00Enums/` and add `E_CinematicFramework.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_CinematicFramework.generated.h"

// Why a host record closed (Doc R17 3.2, items a to d, plus a stop from other host code, a failed playback and a missing start confirmation).
// Only ClientReport and TimeLimit set OpeningSceneDone (Doc R17 section 6). The player's machine also uses this enum to say why it ended locally.
UENUM(BlueprintType)
enum class E_CinematicEndCause : uint8{
    ClientReport,
    PlayerLeft,
    WorldCleared,
    TimeLimit,
    HostStopped,
    PlaybackFailed,   // the player's machine could not play the scene (decision 18)
    StartTimeout      // no "playing" confirmation arrived in time (decision 21)
};
```

## Steps 4 and 5: structs and the scene data asset

### Step 4: structs

R17 section 9 names a separate `S_CinematicResult.h`. Doc02 20.3 says one struct file per framework, and the scaffold already has `S_CinematicFramework.h`, so every struct goes there.

The two message structs are what other frameworks listen to, so keep their fields stable. The two `record` and `pending` structs are host-side only and are not messages.

`Public/CinematicFramework/01Structs/S_CinematicFramework.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "S_CinematicFramework.generated.h"

class AActor;
class APlayerState;

// What playScene returns (Doc R17 4). A refusal is always explained by a tag (Doc02 6).
USTRUCT(BlueprintType)
struct FS_CinematicResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    bool success = false;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag failReason;
};

// Payload of Cinematic.SceneStarted and Cinematic.SceneEnded.
// player is the player the scene plays for. A listener that acts on the local player only (Camera, HUD, Audio) ignores a message whose player is not its own local player. A host-side listener picks its target from player (decision 4).
USTRUCT(BlueprintType)
struct FS_CinematicSceneMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag sceneTag;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag sourceTag;

    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<APlayerState> player;

    // The actors the sequence uses, for the NPC hand-off of Doc R17 3.4. Empty on SceneEnded is allowed.
    UPROPERTY(BlueprintReadOnly)
    TArray<TObjectPtr<AActor>> actors;
};

// Payload of Cinematic.CuePointReached. Local to the player's machine.
USTRUCT(BlueprintType)
struct FS_CinematicCuePointMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag cueTag;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag sceneTag;

    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<APlayerState> player;
};

// Host only, never saved, never replicated (Doc R17 2 and 3.2). One per player in a scene.
struct FS_CinematicSceneRecord{
    FGameplayTag sceneTag;
    FGameplayTag sourceTag;
    double startRealSeconds = 0.0;
    TArray<TWeakObjectPtr<AActor>> actors;
    // One handle for both host clocks: first the start limit, then, after the confirmation, the safety clock (decision 21).
    FTimerHandle safetyTimer;
    // The scene's data values, copied when the record opens so the end checks do not need the asset again.
    float lengthSeconds = 0.0f;
    float limitSeconds = 0.0f;
    bool skippable = false;
    // True once the player's machine confirmed it is playing. playingRealSeconds is the time of that confirmation.
    bool playingConfirmed = false;
    double playingRealSeconds = 0.0;
    // True when openRecord added the counted protection tag, so closeRecord removes it exactly once.
    bool protectionGranted = false;
};

// Host only. The one transient request kept per player when a start check refused (Doc R17 4, Index A108 S6-F05).
struct FS_CinematicPendingRequest{
    FGameplayTag sceneTag;
    FGameplayTag sourceTag;
};

// The Character-save record of this framework (Doc R17 section 6, Doc R13 3.10). Written by UCinematicSaveParticipant (Step 9d).
// Only properties flagged SaveGame are saved, and saved fields are never renamed or reordered (Doc02 19.3).
USTRUCT(BlueprintType)
struct FS_CinematicSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    int32 version = 1;

    UPROPERTY(SaveGame)
    bool openingSceneDone = false;
};
```

### Step 5: the scene data asset

The asset is a Primary Data Asset (Doc02 19.8). Its primary asset name is the scene tag string, so the subsystem finds a scene from its tag with no table (decision 8). R17 lists four fields (tag, sequence, skippable, music state); `lengthSeconds` and `safetyMarginSeconds` are the two data values the safety limit needs (decision 9).

`Public/CinematicFramework/DA_CinematicScene.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DA_CinematicScene.generated.h"

class ULevelSequence;

// One authored scene (Doc R17 4). Runtime state is never stored here (Doc02 12).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_CinematicScene : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    // The key. The primary asset name is this tag's string, so the asset file name does not matter.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Categories="Cinematic.Scene"))
    FGameplayTag sceneTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<ULevelSequence> levelSequence;

    // Stored only. No skip input exists (Doc R17 3.6, Index A87).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool skippable = false;

    // Optional. Doc R09 reads it when it exists.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag musicStateTag;

    // The authored length. The host safety limit is lengthSeconds + safetyMarginSeconds (Doc R17 3.2 d).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1", Units="s"))
    float lengthSeconds = 10.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", Units="s"))
    float safetyMarginSeconds = 5.0f;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
    static FPrimaryAssetId makeAssetId(const FGameplayTag& tag);

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
```

`Private/CinematicFramework/DA_CinematicScene.cpp`:

```cpp
#include "CinematicFramework/DA_CinematicScene.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#include "LevelSequence.h"
#include "MovieScene.h"

namespace{
    // PROPOSED. How far lengthSeconds may differ from the sequence (decision 21). It must stay below the early-report tolerance in CinematicSubsystem.cpp.
    constexpr double lengthToleranceSeconds = 0.5;
}
#endif

FPrimaryAssetId UDA_CinematicScene::makeAssetId(const FGameplayTag& tag){
    return tag.IsValid() ? FPrimaryAssetId(FPrimaryAssetType("CinematicScene"), tag.GetTagName()) : FPrimaryAssetId();
}

FPrimaryAssetId UDA_CinematicScene::GetPrimaryAssetId() const{
    return makeAssetId(sceneTag);
}

#if WITH_EDITOR
EDataValidationResult UDA_CinematicScene::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const TCHAR* text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(!sceneTag.IsValid() || !sceneTag.ToString().StartsWith(TEXT("Cinematic.Scene."))){
        fail(TEXT("sceneTag must be a leaf under Cinematic.Scene"));
    }
    if(levelSequence.IsNull()){
        fail(TEXT("levelSequence is empty"));
    }
    if(lengthSeconds <= 0.0f || safetyMarginSeconds < 0.0f){
        fail(TEXT("lengthSeconds must be above 0 and safetyMarginSeconds must not be negative"));
    }
    // lengthSeconds must match the sequence. Shorter: the safety limit would cut the scene. Longer: the host would refuse the end report as too early (decision 21).
    const ULevelSequence* sequence = levelSequence.LoadSynchronous();
    const UMovieScene* movieScene = sequence != nullptr ? sequence->GetMovieScene() : nullptr;
    if(movieScene != nullptr){
        const FFrameNumber frames = movieScene->GetPlaybackRange().Size<FFrameNumber>();
        const double sequenceSeconds = movieScene->GetTickResolution().AsSeconds(FFrameTime(frames));
        if(FMath::Abs(lengthSeconds - sequenceSeconds) > lengthToleranceSeconds){
            fail(TEXT("lengthSeconds must match the Level Sequence length: shorter cuts the scene at the safety limit, longer makes the host refuse the end report as too early"));
        }
    }
    return result;
}
#endif
```

The duplicate-id rule of Doc02 19.8 (two assets with one `sceneTag`) is reported by the Asset Manager as a duplicate primary asset id. Add that message to the project's build-time data check when that check exists.

## Step 6: the relay component

The host must tell one player's machine to play, stop, and the machine must report the end back. A subsystem cannot send RPCs, so a small component on the PlayerController carries four calls. It holds no state and is never saved. Copy the shape of `UCosmeticEventRelayComponent`, with two differences: these calls are **Reliable** (a lost start or stop would leave a player locked), and the component is added to `AAwakenPlayerController` by you.

On the host's own controller (offline or listen server), a Client call runs locally at once, so the same code path serves every case.

`Public/CinematicFramework/CinematicRelayComponent.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CinematicRelayComponent.generated.h"

// The calls between the host and one player's machine for a scene (Doc R17 5). Lives on the PlayerController.
// PROPOSED (decision 5): Doc B19 3.4 gets one row for it, like UCosmeticEventRelayComponent.
UCLASS(ClassGroup=(Awaken))
class THEAWAKEN_API UCinematicRelayComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UCinematicRelayComponent();

    // Host to the player's machine: start playback.
    UFUNCTION(Client, Reliable)
    void clientPlayScene(FGameplayTag sceneTag, FGameplayTag sourceTag);

    // Host to the player's machine: stop at once (safety limit, player-leave handler, any other host stop).
    UFUNCTION(Client, Reliable)
    void clientStopScene();

    // The player's machine to the host: the sequence is loaded and playing. Starts the host safety clock (decision 21).
    UFUNCTION(Server, Reliable)
    void serverReportScenePlaying(FGameplayTag sceneTag);

    // The player's machine to the host: the sequence ended, or it could not play (failed, decision 18). The host validates it (Doc02 19.6).
    UFUNCTION(Server, Reliable)
    void serverReportSceneEnded(FGameplayTag sceneTag, bool failed);
};
```

`Private/CinematicFramework/CinematicRelayComponent.cpp`:

```cpp
#include "CinematicFramework/CinematicRelayComponent.h"
#include "CinematicFramework/CinematicSubsystem.h"

#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

UCinematicRelayComponent::UCinematicRelayComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);   // a component RPC needs a replicated component
}

// _Implementation is the suffix Unreal generates, an exception to Doc02 20.1 that 20.5 allows.
void UCinematicRelayComponent::clientPlayScene_Implementation(FGameplayTag sceneTag, FGameplayTag sourceTag){
    APlayerController* controller = Cast<APlayerController>(GetOwner());
    UCinematicSubsystem* subsystem = UCinematicSubsystem::get(this);
    if(controller == nullptr || subsystem == nullptr){
        return;
    }
    // A joining client may not have its PlayerState yet (decision 20), so the controller is passed and the subsystem waits for the PlayerState.
    subsystem->playLocalScene(sceneTag, sourceTag, controller);
}

void UCinematicRelayComponent::clientStopScene_Implementation(){
    if(UCinematicSubsystem* subsystem = UCinematicSubsystem::get(this)){
        subsystem->stopLocalScene();
    }
}

void UCinematicRelayComponent::serverReportScenePlaying_Implementation(FGameplayTag sceneTag){
    const APlayerController* controller = Cast<APlayerController>(GetOwner());
    UCinematicSubsystem* subsystem = UCinematicSubsystem::get(this);
    if(controller == nullptr || subsystem == nullptr){
        return;
    }
    subsystem->handleClientPlaying(controller->PlayerState.Get(), sceneTag);
}

void UCinematicRelayComponent::serverReportSceneEnded_Implementation(FGameplayTag sceneTag, bool failed){
    const APlayerController* controller = Cast<APlayerController>(GetOwner());
    UCinematicSubsystem* subsystem = UCinematicSubsystem::get(this);
    if(controller == nullptr || subsystem == nullptr){
        return;
    }
    subsystem->handleClientReport(controller->PlayerState.Get(), sceneTag, failed);
}
```

Add it to the controller, the same way `cosmeticRelay` is added.

In `Public/GameFrameworkClassTable/AwakenPlayerController.h`, add `class UCinematicRelayComponent;` with the other forward declarations, and in the private section:

```cpp
    // Doc R17 5 (PROPOSED, decision 5): the calls between the host and this player's machine for a scene.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCinematicRelayComponent> cinematicRelay;
```

In `AwakenPlayerController.cpp`, include `CinematicFramework/CinematicRelayComponent.h` and add one line to the constructor, next to the other `CreateDefaultSubobject` calls:

```cpp
    cinematicRelay = CreateDefaultSubobject<UCinematicRelayComponent>(TEXT("CinematicRelay"));
```

The subsystem functions the relay calls (`playLocalScene`, `stopLocalScene`, `handleClientPlaying`, `handleClientReport`) are written in Steps 7 and 8.

## Step 7: the subsystem, host side

The subsystem exists on every machine (Doc B19 3.6). On the host it keeps one small record per player. Write the host half first and compile it with the player's-machine functions of Step 8 stubbed empty.

The host half follows Doc02 6: every check runs first and changes nothing, then state changes happen last. `stopScene` takes a player here, unlike `StopScene()` in R17 4, because the host serves several players.

### 7a: the opening-scene interface

The subsystem must set `OpeningSceneDone` without including the PlayerState. Use an interface, as Time does with `BPI_SleepEligibility`. `Public/CinematicFramework/03Interfaces/BPI_OpeningSceneState.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_OpeningSceneState.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_OpeningSceneState : public UInterface{
    GENERATED_BODY()
};

// Implemented by AAwakenPlayerState (Step 9). Doc R17 section 6 and Doc R13 3.10: a missing flag reads as false, so the scene plays.
class THEAWAKEN_API IBPI_OpeningSceneState{
    GENERATED_BODY()
public:
    // Query
    UFUNCTION(BlueprintNativeEvent, Category = "Cinematic")
    bool getOpeningSceneDone() const;

    // Command. Host only.
    UFUNCTION(BlueprintNativeEvent, Category = "Cinematic")
    void setOpeningSceneDone(bool done);
};
```

### 7b: the header

This is the whole header. The functions marked Step 8 are written in the next section.

`Public/CinematicFramework/CinematicSubsystem.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/StreamableManager.h"
#include "GameplayTagContainer.h"
#include "CinematicFramework/00Enums/E_CinematicFramework.h"
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenCinematic, Log, All);   // Doc B22 3.6

class ALevelSequenceActor;
class APlayerController;
class APlayerState;
class UAbilitySystemComponent;
class UCinematicRelayComponent;
class UDA_CinematicScene;
class UInputMappingContext;
class ULevelSequencePlayer;

// The scene player (Doc R17). A UWorldSubsystem that exists on every machine (Doc B19 3.6).
// Playback is local presentation and is never replicated. The host keeps one unsaved record per player.
UCLASS()
class THEAWAKEN_API UCinematicSubsystem : public UWorldSubsystem{
    GENERATED_BODY()
public:
    static UCinematicSubsystem* get(const UObject* worldContext);
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void Deinitialize() override;

    // ---- Host (Step 7) ----
    // Command. The one entry for Doc B02, B05, B06 and B15. Validates, opens the record, tells the player's machine to play.
    FS_CinematicResult playScene(const FGameplayTag& sceneTag, APlayerState* player, const FGameplayTag& sourceTag);

    // Command. Ends the player's scene early and restores input (Doc R17 4).
    void stopScene(APlayerState* player);

    // Query, host. True while the player has an open record. Sleep, interaction, dialogue and NPC code read this, never the client's lock.
    UFUNCTION(BlueprintPure, Category = "Cinematic")
    bool isPlayerInScene(const APlayerState* player) const;

    // Command, host. Called by the relay when a client confirms it is playing. Starts the safety clock (decision 21).
    void handleClientPlaying(APlayerState* player, const FGameplayTag& sceneTag);

    // Command, host. Called by the relay when a client reports the end of its scene, or that it could not play it (failed, decision 18).
    void handleClientReport(APlayerState* player, const FGameplayTag& sceneTag, bool failed);

    // Command, host. Called by AAwakenGameMode::Logout now, and by the Session.PlayerLeft listener later.
    void handlePlayerLeft(APlayerState* player);

    // Command, host. A host change or a load: closes every record (Doc R17 3.2 c). Also runs in Deinitialize.
    void clearAllRecords();

    // The two end rules that need no world, so the tier 1 tests can call them (Dev Tools and Testing).
    static bool causeSetsOpeningSceneDone(E_CinematicEndCause cause);
    static bool isEndReportTooEarly(bool skippable, double secondsSincePlaying, float lengthSeconds);

    // ---- The player's machine (Step 8) ----
    void playLocalScene(const FGameplayTag& sceneTag, const FGameplayTag& sourceTag, APlayerController* controller);
    void stopLocalScene();

    // Command, local, every machine. A host change, a load, a join or a travel clears the local scene state (Doc R17 3.2, Doc R11 3.6). Reports nothing to the host.
    void clearLocalState();

    // Query, local. True while a scene is loading or playing on this machine (Doc R17 4).
    UFUNCTION(BlueprintPure, Category = "Cinematic")
    bool isScenePlaying() const;

    // Command, local. The Director Blueprint endpoint of a sequence event key calls this (decision 13).
    UFUNCTION(BlueprintCallable, Category = "Cinematic")
    void reportCuePoint(FGameplayTag cueTag);

#if !UE_BUILD_SHIPPING
    // Doc B22: Awaken.Scene.* commands. Dev Tools and Testing.
    FS_CinematicResult devPlayScene(const FGameplayTag& sceneTag, APlayerState* player, const FGameplayTag& sourceTag);
    FString devDescribe(const APlayerState* player) const;
#endif

private:
    // ---- helpers shared by both halves ----
    bool isAuthority() const;
    FString roleName() const;
    bool isLocalPlayer(const APlayerState* player) const;
    UCinematicRelayComponent* getRelay(const APlayerState* player) const;
    UAbilitySystemComponent* getAbilitySystem(const APlayerState* player) const;
    const UDA_CinematicScene* resolveScene(const FGameplayTag& sceneTag, FGameplayTag& failReason);
    void collectSceneActors(const FGameplayTag& sceneTag, TArray<TWeakObjectPtr<AActor>>& actors) const;
    void raiseSceneMessage(const FGameplayTag& channel, const FGameplayTag& sceneTag, const FGameplayTag& sourceTag, const TArray<TWeakObjectPtr<AActor>>& actors, APlayerState* player) const;

    // ---- host ----
    bool isPlayerBusy(const APlayerState* player) const;
    bool isAnyActorInScene(const TArray<TWeakObjectPtr<AActor>>& actors) const;
    bool setProtection(APlayerState* player, bool on);
    void openRecord(APlayerState* player, const UDA_CinematicScene& scene, const FGameplayTag& sceneTag, const FGameplayTag& sourceTag, const TArray<TWeakObjectPtr<AActor>>& actors);
    void closeRecord(APlayerState* player, E_CinematicEndCause cause);
    void onStartTimeout(TWeakObjectPtr<APlayerState> player);
    void onSafetyLimit(TWeakObjectPtr<APlayerState> player);
    void keepPending(APlayerState* player, const FGameplayTag& sceneTag, const FGameplayTag& sourceTag);
    void retryPending(const TWeakObjectPtr<APlayerState>& key);
    void retryAllPending();
    void onPendingTimer();

    TMap<TWeakObjectPtr<APlayerState>, FS_CinematicSceneRecord> records;
    TMap<TWeakObjectPtr<APlayerState>, FS_CinematicPendingRequest> pending;
    FTimerHandle pendingTimer;

    UPROPERTY()
    TMap<FGameplayTag, TObjectPtr<UDA_CinematicScene>> sceneCache;

    // ---- the player's machine (Step 8) ----
    void tryBeginLocalScene();
    void beginLocalScene(const UDA_CinematicScene& scene);
    void startPlayback(const UDA_CinematicScene& scene);
    void finishLocalScene(E_CinematicEndCause cause);
    void lockLocalInput(APlayerController* controller);
    void unlockLocalInput(APlayerController* controller);

    UFUNCTION()
    void onSequenceFinished();

    bool localActive = false;
    // True from the start of Deinitialize (SIM-CARRY-001 pattern). A world being torn down raises no message and sends no call (the router and the controllers may already be gone).
    bool tearingDown = false;
    bool localLocked = false;
    int32 playerStateAttempts = 0;
    FGameplayTag localSceneTag;
    FGameplayTag localSourceTag;
    TWeakObjectPtr<APlayerController> localController;
    TWeakObjectPtr<APlayerState> localPlayerState;
    TArray<TWeakObjectPtr<AActor>> localActors;
    FTimerHandle playerStateTimer;
    TSharedPtr<FStreamableHandle> sequenceLoadHandle;

    // The one blocking context that lockLocalInput added (decision 6).
    UPROPERTY()
    TObjectPtr<UInputMappingContext> localBlockContext;

    UPROPERTY()
    TObjectPtr<ALevelSequenceActor> localSequenceActor;

    UPROPERTY()
    TObjectPtr<ULevelSequencePlayer> localSequencePlayer;
};
```

### 7c: the host functions

`Private/CinematicFramework/CinematicSubsystem.cpp`, first half. The player's-machine functions follow in Step 8 in the same file.

```cpp
#include "CinematicFramework/CinematicSubsystem.h"
#include "CinematicFramework/CinematicRelayComponent.h"
#include "CinematicFramework/DA_CinematicScene.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "CinematicFramework/03Interfaces/BPI_OpeningSceneState.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogAwakenCinematic);

namespace{
    // PROPOSED. Code constants until a Cinematic settings asset exists (Doc00 2.7).
    constexpr float pendingRetrySeconds = 1.0f;
    // Host: how long the player's machine may take to confirm it is playing (network plus the asynchronous load) before the record closes (decision 21).
    constexpr float startLimitSeconds = 20.0f;
    // Host: an end report this much earlier than the scene length is refused (decision 21). It covers the network difference between the two reports.
    constexpr float earlyReportToleranceSeconds = 1.0f;
    // Player's machine: how long to wait for the PlayerState of a joining client, in steps (decision 20).
    constexpr float playerStateRetrySeconds = 0.1f;
    constexpr int32 playerStateMaxAttempts = 50;
    // The blocking input context (Step 10e) and its priority, above every project context (decision 6). Use your own folder.
    const TCHAR* sceneBlockContextPath = TEXT("/Game/Awaken/Cinematics/Input/IMC_SceneBlock.IMC_SceneBlock");
    constexpr int32 sceneBlockPriority = 10000;

#if !UE_BUILD_SHIPPING
    // Dev only (tests 5, 8 and 9 of Dev Tools and Testing). Each variable lasts for the whole editor process: set it back to 0 when the test is over.
    // With 1 the player's machine never reports the end, so the host safety clock can be tested.
    TAutoConsoleVariable<int32> cvarSuppressEndReport(TEXT("Awaken.Scene.SuppressEndReport"), 0, TEXT("1 = never send the scene end report to the host (tests the safety limit)."), ECVF_Cheat);
    // With 1 the player's machine never confirms it is playing, so the host start limit can be tested.
    TAutoConsoleVariable<int32> cvarSuppressPlayingReport(TEXT("Awaken.Scene.SuppressPlayingReport"), 0, TEXT("1 = never send the scene playing confirmation to the host (tests the start limit)."), ECVF_Cheat);
    // With 1 every local playback fails at once, so the failure report can be tested.
    TAutoConsoleVariable<int32> cvarFailPlayback(TEXT("Awaken.Scene.FailPlayback"), 0, TEXT("1 = every local scene playback fails at once (tests the failure report)."), ECVF_Cheat);
#endif
}

UCinematicSubsystem* UCinematicSubsystem::get(const UObject* worldContext){
    const UWorld* world = GEngine ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world ? world->GetSubsystem<UCinematicSubsystem>() : nullptr;
}

bool UCinematicSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UCinematicSubsystem::Deinitialize(){
    tearingDown = true;
    clearAllRecords();
    clearLocalState();
    Super::Deinitialize();
}

bool UCinematicSubsystem::isAuthority() const{
    const UWorld* world = GetWorld();
    return world && world->GetNetMode() != NM_Client;
}

FString UCinematicSubsystem::roleName() const{
    const UWorld* world = GetWorld();
    if(!world){
        return TEXT("Offline");
    }
    if(world->GetNetMode() == NM_Client){
        return TEXT("Client");
    }
    if(world->GetNetMode() == NM_Standalone){
        return TEXT("Offline");
    }
    return TEXT("Host");
}

bool UCinematicSubsystem::isLocalPlayer(const APlayerState* player) const{
    const APlayerController* controller = player != nullptr ? player->GetPlayerController() : nullptr;
    return controller != nullptr && controller->IsLocalController();
}

UCinematicRelayComponent* UCinematicSubsystem::getRelay(const APlayerState* player) const{
    APlayerController* controller = player != nullptr ? player->GetPlayerController() : nullptr;
    return controller != nullptr ? controller->FindComponentByClass<UCinematicRelayComponent>() : nullptr;
}

UAbilitySystemComponent* UCinematicSubsystem::getAbilitySystem(const APlayerState* player) const{
    const IAbilitySystemInterface* owner = Cast<IAbilitySystemInterface>(player);
    return owner != nullptr ? owner->GetAbilitySystemComponent() : nullptr;
}

const UDA_CinematicScene* UCinematicSubsystem::resolveScene(const FGameplayTag& sceneTag, FGameplayTag& failReason){
    if(const TObjectPtr<UDA_CinematicScene>* cached = sceneCache.Find(sceneTag)){
        if(cached->Get() != nullptr){
            return cached->Get();
        }
    }
    const FPrimaryAssetId assetId = UDA_CinematicScene::makeAssetId(sceneTag);
    const FSoftObjectPath path = assetId.IsValid() ? UAssetManager::Get().GetPrimaryAssetPath(assetId) : FSoftObjectPath();
    if(!path.IsValid()){
        failReason = T_Cinematic_FailReason_UnregisteredSceneTag;
        return nullptr;
    }
    UDA_CinematicScene* scene = Cast<UDA_CinematicScene>(path.TryLoad());
    if(scene == nullptr || scene->levelSequence.IsNull()){
        failReason = T_Cinematic_FailReason_SceneAssetUnresolved;
        return nullptr;
    }
    sceneCache.Add(sceneTag, scene);
    return scene;
}

// Decision 16: the actors a scene takes over are the placed actors that carry the Actor Tag equal to the scene tag string.
void UCinematicSubsystem::collectSceneActors(const FGameplayTag& sceneTag, TArray<TWeakObjectPtr<AActor>>& actors) const{
    TArray<AActor*> found;
    UGameplayStatics::GetAllActorsWithTag(GetWorld(), sceneTag.GetTagName(), found);
    for(AActor* actor : found){
        actors.Add(actor);
    }
}

void UCinematicSubsystem::raiseSceneMessage(const FGameplayTag& channel, const FGameplayTag& sceneTag, const FGameplayTag& sourceTag, const TArray<TWeakObjectPtr<AActor>>& actors, APlayerState* player) const{
    if(tearingDown){
        return;   // the router may already be gone (SIM-CARRY-001 pattern)
    }
    FS_CinematicSceneMessage message;
    message.sceneTag = sceneTag;
    message.sourceTag = sourceTag;
    message.player = player;
    for(const TWeakObjectPtr<AActor>& actor : actors){
        if(actor.IsValid()){
            message.actors.Add(actor.Get());
        }
    }
    UGameplayMessageSubsystem::Get(this).BroadcastMessage(channel, message);
}

// ---------------------------------------------------------------------------------------------
// Host
// ---------------------------------------------------------------------------------------------

FS_CinematicResult UCinematicSubsystem::playScene(const FGameplayTag& sceneTag, APlayerState* player, const FGameplayTag& sourceTag){
    FS_CinematicResult result;
    // 1. Checks. Fail-fast, nothing is changed (Doc02 6).
    if(!isAuthority()){
        result.failReason = T_Cinematic_FailReason_NotAuthority;
        return result;
    }
    UCinematicRelayComponent* relay = getRelay(player);
    if(relay == nullptr){
        result.failReason = T_Cinematic_FailReason_InvalidPlayer;
        return result;
    }
    FGameplayTag failReason;
    const UDA_CinematicScene* scene = resolveScene(sceneTag, failReason);
    if(scene == nullptr){
        result.failReason = failReason;
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] playScene refused: %s for %s"), *roleName(), *failReason.ToString(), *sceneTag.ToString());
        return result;
    }
    TArray<TWeakObjectPtr<AActor>> sceneActors;
    collectSceneActors(sceneTag, sceneActors);
    const TWeakObjectPtr<APlayerState> key(player);
    if(records.Contains(key)){
        result.failReason = T_Cinematic_FailReason_AlreadyPlaying;
    }else if(isPlayerBusy(player) || isAnyActorInScene(sceneActors)){
        // Busy: a conversation is open, or another player's scene already holds one of the NPCs this scene lists (Doc R17 3.4, decision 10).
        result.failReason = T_Cinematic_FailReason_Busy;
    }
    if(result.failReason.IsValid()){
        // A start check refused: keep one transient request and play it when the player is free (Doc R17 4).
        keepPending(player, sceneTag, sourceTag);
        UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] playScene refused: %s for %s, request kept"), *roleName(), *result.failReason.ToString(), *sceneTag.ToString());
        return result;
    }
    // 2. State changes, last.
    openRecord(player, *scene, sceneTag, sourceTag, sceneActors);
    relay->clientPlayScene(sceneTag, sourceTag);
    result.success = true;
    return result;
}

void UCinematicSubsystem::stopScene(APlayerState* player){
    if(!isAuthority()){
        return;
    }
    closeRecord(player, E_CinematicEndCause::HostStopped);
}

bool UCinematicSubsystem::isPlayerInScene(const APlayerState* player) const{
    return records.Contains(TWeakObjectPtr<APlayerState>(const_cast<APlayerState*>(player)));
}

bool UCinematicSubsystem::isPlayerBusy(const APlayerState* player) const{
    const UAbilitySystemComponent* abilitySystem = getAbilitySystem(player);
    return abilitySystem != nullptr && abilitySystem->HasMatchingGameplayTag(T_Dialogue_State_Active);
}

// Decision 10, Doc R17 3.4: a second scene that lists an NPC that another open record already lists waits.
bool UCinematicSubsystem::isAnyActorInScene(const TArray<TWeakObjectPtr<AActor>>& actors) const{
    for(const TPair<TWeakObjectPtr<APlayerState>, FS_CinematicSceneRecord>& entry : records){
        for(const TWeakObjectPtr<AActor>& actor : actors){
            if(actor.IsValid() && entry.Value.actors.Contains(actor)){
                return true;
            }
        }
    }
    return false;
}

// Decision 7. A loose tag plus the minimal replication tag (amended Dec 18: 5.8 has no replicated loose tag call). Every add is matched by exactly one remove, because only openRecord adds and only closeRecord removes.
// Returns true when the tag was added, so closeRecord knows whether there is anything to remove.
bool UCinematicSubsystem::setProtection(APlayerState* player, bool on){
    UAbilitySystemComponent* abilitySystem = getAbilitySystem(player);
    if(abilitySystem == nullptr){
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] no Ability System Component for %s: the scene gives no damage protection"), *roleName(), player != nullptr ? *player->GetPlayerName() : TEXT("null"));
        return false;
    }
    // UE 5.8 has no (Add|Remove)ReplicatedLooseGameplayTag. Same pattern as the low-health tag in VitalsRegenComponent: the loose tag is the host's
    // state and the minimal replication tag carries it to the clients (the Ability System is in Mixed mode). Every add still has exactly one remove.
    if(on){
        abilitySystem->AddLooseGameplayTag(T_Player_State_Incapacitated);
        abilitySystem->AddMinimalReplicationGameplayTag(T_Player_State_Incapacitated);
    }else{
        abilitySystem->RemoveLooseGameplayTag(T_Player_State_Incapacitated);
        abilitySystem->RemoveMinimalReplicationGameplayTag(T_Player_State_Incapacitated);
    }
    return true;
}

void UCinematicSubsystem::openRecord(APlayerState* player, const UDA_CinematicScene& scene, const FGameplayTag& sceneTag, const FGameplayTag& sourceTag, const TArray<TWeakObjectPtr<AActor>>& actors){
    FS_CinematicSceneRecord record;
    record.sceneTag = sceneTag;
    record.sourceTag = sourceTag;
    record.startRealSeconds = FPlatformTime::Seconds();
    record.actors = actors;
    record.lengthSeconds = scene.lengthSeconds;
    // Doc R17 3.2 d: the safety limit is the scene length plus a margin, both data. The clock starts when the player's machine confirms it is playing (decision 21).
    record.limitSeconds = scene.lengthSeconds + scene.safetyMarginSeconds;
    record.skippable = scene.skippable;
    record.protectionGranted = setProtection(player, true);
    const TWeakObjectPtr<APlayerState> key(player);
    // Until the confirmation arrives a longer fixed limit runs, so a record can never wait for ever.
    GetWorld()->GetTimerManager().SetTimer(record.safetyTimer, FTimerDelegate::CreateUObject(this, &UCinematicSubsystem::onStartTimeout, key), startLimitSeconds, false);
    records.Add(key, record);
    // "Server, then local" (Index A89) without a double: a host that plays its own scene raises once, in playLocalScene.
    if(!isLocalPlayer(player)){
        raiseSceneMessage(T_Cinematic_SceneStarted, sceneTag, sourceTag, record.actors, player);
    }
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] scene %s started for %s (source %s, protection %d, start limit %.1f s)"), *roleName(), *sceneTag.ToString(), *player->GetPlayerName(), *sourceTag.ToString(), record.protectionGranted ? 1 : 0, startLimitSeconds);
}

void UCinematicSubsystem::closeRecord(APlayerState* player, E_CinematicEndCause cause){
    const TWeakObjectPtr<APlayerState> key(player);
    const FS_CinematicSceneRecord* found = records.Find(key);
    if(found == nullptr){
        return;
    }
    // Copy first, then remove, so nothing a listener does can reach a half-closed record.
    FS_CinematicSceneRecord closed = *found;
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(closed.safetyTimer);
    }
    records.Remove(key);
    if(closed.protectionGranted){
        setProtection(player, false);
    }
    // Doc R17 section 6: only a finished scene counts. A player who left, a failed playback and a missing confirmation play it again.
    if(causeSetsOpeningSceneDone(cause) && closed.sourceTag == T_Cinematic_Source_Start && player != nullptr && player->GetClass()->ImplementsInterface(UBPI_OpeningSceneState::StaticClass())){
        IBPI_OpeningSceneState::Execute_setOpeningSceneDone(player, true);
        UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] OpeningSceneDone set for %s"), *roleName(), *player->GetPlayerName());
    }
    if(!isLocalPlayer(player)){
        raiseSceneMessage(T_Cinematic_SceneEnded, closed.sceneTag, closed.sourceTag, closed.actors, player);
    }
    // The player's machine may still be playing in every case except the three where it already ended or is gone (Doc R17 3.2 d, decision 18).
    const bool machineAlreadyEnded = cause == E_CinematicEndCause::ClientReport || cause == E_CinematicEndCause::PlaybackFailed || cause == E_CinematicEndCause::PlayerLeft;
    if(!machineAlreadyEnded && !tearingDown){
        if(UCinematicRelayComponent* relay = getRelay(player)){
            relay->clientStopScene();
        }
    }
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] scene %s closed for %s after %.1f s, cause %d"), *roleName(), *closed.sceneTag.ToString(), player != nullptr ? *player->GetPlayerName() : TEXT("null"), FPlatformTime::Seconds() - closed.startRealSeconds, static_cast<int32>(cause));
    // Any closing record can free a waiting request of another player (a shared NPC, decision 10), so every waiting request is tried.
    if(!tearingDown){
        retryAllPending();
    }
}

void UCinematicSubsystem::onSafetyLimit(TWeakObjectPtr<APlayerState> player){
    UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] safety limit reached: no end report arrived"), *roleName());
    closeRecord(player.Get(), E_CinematicEndCause::TimeLimit);
}

// Decision 21: the player's machine never confirmed it is playing. The record closes, and the scene does not count as seen.
void UCinematicSubsystem::onStartTimeout(TWeakObjectPtr<APlayerState> player){
    UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] start limit reached: the player's machine never confirmed it is playing"), *roleName());
    closeRecord(player.Get(), E_CinematicEndCause::StartTimeout);
}

// Doc02 19.6: the host validates what a client sends. The confirmation must match an open record of that player and its scene.
// It starts the safety clock (decision 21). A late or duplicate confirmation finds no record, or one already confirmed, and is ignored.
void UCinematicSubsystem::handleClientPlaying(APlayerState* player, const FGameplayTag& sceneTag){
    if(!isAuthority()){
        return;
    }
    const TWeakObjectPtr<APlayerState> key(player);
    FS_CinematicSceneRecord* record = records.Find(key);
    if(record == nullptr || record->sceneTag != sceneTag || record->playingConfirmed){
        UE_LOG(LogAwakenCinematic, Verbose, TEXT("[%s] playing confirmation without a matching open record: ignored"), *roleName());
        return;
    }
    record->playingConfirmed = true;
    record->playingRealSeconds = FPlatformTime::Seconds();
    // The same handle now holds the safety clock instead of the start limit.
    FTimerManager& timers = GetWorld()->GetTimerManager();
    timers.ClearTimer(record->safetyTimer);
    timers.SetTimer(record->safetyTimer, FTimerDelegate::CreateUObject(this, &UCinematicSubsystem::onSafetyLimit, key), record->limitSeconds, false);
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] scene %s is playing for %s, safety limit %.1f s"), *roleName(), *sceneTag.ToString(), *player->GetPlayerName(), record->limitSeconds);
}

// Doc02 19.6: the report must match an open record of that player and its scene. A late or duplicate report finds no record and is ignored.
void UCinematicSubsystem::handleClientReport(APlayerState* player, const FGameplayTag& sceneTag, bool failed){
    if(!isAuthority()){
        return;
    }
    const FS_CinematicSceneRecord* record = records.Find(TWeakObjectPtr<APlayerState>(player));
    if(record == nullptr){
        UE_LOG(LogAwakenCinematic, Verbose, TEXT("[%s] end report with no open record: ignored"), *roleName());
        return;
    }
    if(record->sceneTag != sceneTag){
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] end report names %s but the record is %s: refused"), *roleName(), *sceneTag.ToString(), *record->sceneTag.ToString());
        return;
    }
    if(failed){
        // A failure is accepted at any time. It closes the record and never counts as a finished scene (decision 18).
        closeRecord(player, E_CinematicEndCause::PlaybackFailed);
        return;
    }
    if(!record->playingConfirmed){
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] end report before the playing confirmation: refused"), *roleName());
        return;
    }
    const double secondsSincePlaying = FPlatformTime::Seconds() - record->playingRealSeconds;
    if(isEndReportTooEarly(record->skippable, secondsSincePlaying, record->lengthSeconds)){
        // A report that arrives long before the scene can have ended would skip a scene that is not skippable (decision 21).
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] end report after %.1f s of a %.1f s scene: refused as too early"), *roleName(), secondsSincePlaying, record->lengthSeconds);
        return;
    }
    closeRecord(player, E_CinematicEndCause::ClientReport);
}

void UCinematicSubsystem::handlePlayerLeft(APlayerState* player){
    if(!isAuthority()){
        return;
    }
    pending.Remove(TWeakObjectPtr<APlayerState>(player));
    closeRecord(player, E_CinematicEndCause::PlayerLeft);
}

void UCinematicSubsystem::clearAllRecords(){
    // Drop every waiting request first, so a closing record cannot start the request of another player in the middle of the clear.
    pending.Empty();
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(pendingTimer);
    }
    TArray<TWeakObjectPtr<APlayerState>> keys;
    records.GetKeys(keys);
    for(const TWeakObjectPtr<APlayerState>& key : keys){
        closeRecord(key.Get(), E_CinematicEndCause::WorldCleared);
    }
    // closeRecord cannot find a record whose player is already gone, so nothing may stay behind.
    records.Empty();
}

// Doc R17 3.2 and Doc R11 3.6: a host change, a load, a join or a travel clears the local scene state. Nothing is reported to the host.
void UCinematicSubsystem::clearLocalState(){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(playerStateTimer);
    }
    if(localActive){
        finishLocalScene(E_CinematicEndCause::WorldCleared);
    }
}

// Doc R17 section 6: only a client report or the safety limit counts as a finished scene.
bool UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause cause){
    return cause == E_CinematicEndCause::ClientReport || cause == E_CinematicEndCause::TimeLimit;
}

// Decision 21: a scene that is not skippable cannot be over before its length has passed, less a tolerance for the network.
bool UCinematicSubsystem::isEndReportTooEarly(bool skippable, double secondsSincePlaying, float lengthSeconds){
    return !skippable && secondsSincePlaying < static_cast<double>(lengthSeconds) - earlyReportToleranceSeconds;
}

bool UCinematicSubsystem::isScenePlaying() const{
    return localActive;
}

// ---- the one transient request per player (Doc R17 4, Index A108 S6-F05) ----

void UCinematicSubsystem::keepPending(APlayerState* player, const FGameplayTag& sceneTag, const FGameplayTag& sourceTag){
    const TWeakObjectPtr<APlayerState> key(player);
    if(pending.Contains(key)){
        UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] a request is already waiting for this player: %s is dropped"), *roleName(), *sceneTag.ToString());
        return;
    }
    FS_CinematicPendingRequest request;
    request.sceneTag = sceneTag;
    request.sourceTag = sourceTag;
    pending.Add(key, request);
    // Short-lived: this timer runs only while a request waits (Doc02 5).
    FTimerManager& timers = GetWorld()->GetTimerManager();
    if(!timers.IsTimerActive(pendingTimer)){
        timers.SetTimer(pendingTimer, this, &UCinematicSubsystem::onPendingTimer, pendingRetrySeconds, true);
    }
}

void UCinematicSubsystem::retryPending(const TWeakObjectPtr<APlayerState>& key){
    const FS_CinematicPendingRequest* request = pending.Find(key);
    if(request == nullptr){
        return;
    }
    APlayerState* player = key.Get();
    if(player == nullptr){
        pending.Remove(key);
        return;
    }
    if(records.Contains(key) || isPlayerBusy(player)){
        return;   // still not free
    }
    const FS_CinematicPendingRequest copy = *request;
    pending.Remove(key);
    // A new refusal keeps the request again inside playScene.
    playScene(copy.sceneTag, player, copy.sourceTag);
}

// Any record that closes can free a waiting request of another player (a shared NPC, decision 10), so every request is tried.
void UCinematicSubsystem::retryAllPending(){
    TArray<TWeakObjectPtr<APlayerState>> keys;
    pending.GetKeys(keys);
    for(const TWeakObjectPtr<APlayerState>& key : keys){
        retryPending(key);
    }
}

void UCinematicSubsystem::onPendingTimer(){
    retryAllPending();
    if(pending.IsEmpty()){
        GetWorld()->GetTimerManager().ClearTimer(pendingTimer);
    }
}
```

Why the checks are in this order: bad scene data is a content bug and is never queued, so it is refused before the start checks. A request refused by AlreadyPlaying or Busy is the only kind that waits. Busy covers two cases: a conversation is open, or another player's scene already holds one of the NPCs this scene lists (Doc R17 3.4). Because the holder of that NPC is another player, any record that closes retries every waiting request, not only the closing player's own.

## Step 8: the subsystem, the player's machine

These functions run on the machine of the player the scene is for. The relay calls `playLocalScene` and `stopLocalScene`. A dedicated server never gets here.

Order inside `playLocalScene`: take the controller, wait for its PlayerState if a joining client does not have it yet (decision 20), find the scene, lock input, raise `Cinematic.SceneStarted`, load the sequence without blocking, create the sequence actor, play, and then tell the host the scene is playing (decision 21). Order inside `finishLocalScene` is the reverse, and the end message is raised **last**, so the Camera's "take the view back" runs after the sequence has let go of it. Every path that cannot play ends in `finishLocalScene(E_CinematicEndCause::PlaybackFailed)`, which reports a failure and not an end (decision 18).

Add these includes to the top of `CinematicSubsystem.cpp`:

```cpp
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieSceneSequencePlaybackSettings.h"
```

Add the second half to `CinematicSubsystem.cpp`:

```cpp
// ---------------------------------------------------------------------------------------------
// The player's machine
// ---------------------------------------------------------------------------------------------

void UCinematicSubsystem::playLocalScene(const FGameplayTag& sceneTag, const FGameplayTag& sourceTag, APlayerController* controller){
    const UWorld* world = GetWorld();
    if(world == nullptr || world->GetNetMode() == NM_DedicatedServer || controller == nullptr){
        return;   // a dedicated server never plays a scene (Doc R17 5)
    }
    if(localActive){
        // The host refuses AlreadyPlaying, so a second start here is a bug. Starting again would orphan the first sequence.
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] start of %s ignored: %s is still playing"), *roleName(), *sceneTag.ToString(), *localSceneTag.ToString());
        return;
    }
    localActive = true;
    localSceneTag = sceneTag;
    localSourceTag = sourceTag;
    localController = controller;
    localPlayerState.Reset();
    localActors.Reset();
    collectSceneActors(sceneTag, localActors);
    playerStateAttempts = 0;
    tryBeginLocalScene();
}

// Decision 20: a joining client may not have its PlayerState yet. Try again in short steps, then give up and report a failure.
void UCinematicSubsystem::tryBeginLocalScene(){
    UWorld* world = GetWorld();
    const APlayerController* controller = localController.Get();
    if(!localActive || world == nullptr || controller == nullptr){
        finishLocalScene(E_CinematicEndCause::PlaybackFailed);
        return;
    }
    if(controller->PlayerState == nullptr){
        if(playerStateAttempts >= playerStateMaxAttempts){
            UE_LOG(LogAwakenCinematic, Error, TEXT("[%s] no PlayerState arrived for scene %s: playback failed"), *roleName(), *localSceneTag.ToString());
            finishLocalScene(E_CinematicEndCause::PlaybackFailed);
            return;
        }
        ++playerStateAttempts;
        world->GetTimerManager().SetTimer(playerStateTimer, this, &UCinematicSubsystem::tryBeginLocalScene, playerStateRetrySeconds, false);
        return;
    }
    localPlayerState = controller->PlayerState.Get();

    FGameplayTag failReason;
    const UDA_CinematicScene* scene = resolveScene(localSceneTag, failReason);
    if(scene == nullptr){
        // The host found the asset, this machine did not. Report a failure at once instead of leaving the host to wait for its limit.
        UE_LOG(LogAwakenCinematic, Error, TEXT("[%s] scene asset %s did not resolve here: %s"), *roleName(), *localSceneTag.ToString(), *failReason.ToString());
        finishLocalScene(E_CinematicEndCause::PlaybackFailed);
        return;
    }
    beginLocalScene(*scene);
}

void UCinematicSubsystem::beginLocalScene(const UDA_CinematicScene& scene){
    lockLocalInput(localController.Get());
    raiseSceneMessage(T_Cinematic_SceneStarted, localSceneTag, localSourceTag, localActors, localPlayerState.Get());

    // Do not block the game thread on a large sequence. The input is already locked and the player is protected on the host.
    const UDA_CinematicScene* scenePtr = &scene;
    const FGameplayTag expectedTag = localSceneTag;
    sequenceLoadHandle = UAssetManager::Get().GetStreamableManager().RequestAsyncLoad(scene.levelSequence.ToSoftObjectPath(), FStreamableDelegate::CreateWeakLambda(this, [this, scenePtr, expectedTag](){
        if(!localActive || localSceneTag != expectedTag){
            return;   // the scene was stopped while it loaded
        }
        startPlayback(*scenePtr);
    }));
}

void UCinematicSubsystem::startPlayback(const UDA_CinematicScene& scene){
    UWorld* world = GetWorld();
    ULevelSequence* sequence = scene.levelSequence.Get();
    if(world == nullptr || sequence == nullptr){
        UE_LOG(LogAwakenCinematic, Error, TEXT("[%s] the Level Sequence of %s did not load"), *roleName(), *localSceneTag.ToString());
        finishLocalScene(E_CinematicEndCause::PlaybackFailed);
        return;
    }
#if !UE_BUILD_SHIPPING
    if(cvarFailPlayback.GetValueOnGameThread() != 0){
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] playback failure forced by Awaken.Scene.FailPlayback"), *roleName());
        finishLocalScene(E_CinematicEndCause::PlaybackFailed);
        return;
    }
#endif
    FMovieSceneSequencePlaybackSettings settings;
    settings.bAutoPlay = false;
    settings.bPauseAtEnd = false;
    // Input and the HUD are ours (lockLocalInput, Doc B17), so the sequence's own switches stay off.
    ALevelSequenceActor* sequenceActor = nullptr;
    ULevelSequencePlayer* sequencePlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(world, sequence, settings, sequenceActor);
    if(sequencePlayer == nullptr || sequenceActor == nullptr){
        UE_LOG(LogAwakenCinematic, Error, TEXT("[%s] could not create a sequence player for %s"), *roleName(), *localSceneTag.ToString());
        finishLocalScene(E_CinematicEndCause::PlaybackFailed);
        return;
    }
    // Playback is local presentation and is never replicated (Doc R17 5, decision 15).
    sequenceActor->SetReplicates(false);
    sequenceActor->bReplicatePlayback = false;
    localSequenceActor = sequenceActor;
    localSequencePlayer = sequencePlayer;
    localSequencePlayer->OnFinished.AddDynamic(this, &UCinematicSubsystem::onSequenceFinished);
    localSequencePlayer->Play();
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] playing %s"), *roleName(), *localSceneTag.ToString());

    // Tell the host the scene is playing: its safety clock starts now (decision 21).
#if !UE_BUILD_SHIPPING
    if(cvarSuppressPlayingReport.GetValueOnGameThread() != 0){
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] playing confirmation suppressed by Awaken.Scene.SuppressPlayingReport"), *roleName());
        return;
    }
#endif
    if(const APlayerController* controller = localController.Get()){
        if(UCinematicRelayComponent* relay = controller->FindComponentByClass<UCinematicRelayComponent>()){
            relay->serverReportScenePlaying(localSceneTag);
        }
    }
}

// The sequence reached its end. Tell the host (Doc R17 3.2 a).
void UCinematicSubsystem::onSequenceFinished(){
    finishLocalScene(E_CinematicEndCause::ClientReport);
}

// The host asked for the stop. It already closed its record, so nothing is reported back.
void UCinematicSubsystem::stopLocalScene(){
    finishLocalScene(E_CinematicEndCause::HostStopped);
}

void UCinematicSubsystem::finishLocalScene(E_CinematicEndCause cause){
    if(!localActive){
        return;
    }
    // Only a normal end and a failure are reported. A stop the host asked for, a cleared state and a teardown are not.
    const bool failed = cause == E_CinematicEndCause::PlaybackFailed;
    const bool reportToHost = !tearingDown && (failed || cause == E_CinematicEndCause::ClientReport);
    // Copy what the end message needs, then clear the state, so nothing a listener does can see a half-ended scene.
    const FGameplayTag sceneTag = localSceneTag;
    const FGameplayTag sourceTag = localSourceTag;
    const TArray<TWeakObjectPtr<AActor>> actors = localActors;
    APlayerState* player = localPlayerState.Get();
    APlayerController* controller = localController.Get();

    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(playerStateTimer);
    }
    if(sequenceLoadHandle.IsValid()){
        sequenceLoadHandle->CancelHandle();
        sequenceLoadHandle.Reset();
    }
    if(localSequencePlayer != nullptr){
        localSequencePlayer->OnFinished.RemoveAll(this);
        localSequencePlayer->Stop();
        localSequencePlayer = nullptr;
    }
    if(localSequenceActor != nullptr){
        localSequenceActor->Destroy();
        localSequenceActor = nullptr;
    }
    unlockLocalInput(controller);
    localActive = false;
    localSceneTag = FGameplayTag();
    localSourceTag = FGameplayTag();
    localController.Reset();
    localPlayerState.Reset();
    localActors.Reset();

    // Last: the Camera takes the view back on this message (Doc B04 amendment). Nothing is raised when the scene never started here (no PlayerState arrived).
    if(player != nullptr){
        raiseSceneMessage(T_Cinematic_SceneEnded, sceneTag, sourceTag, actors, player);
    }
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] scene %s ended locally, cause %d, report to host: %d"), *roleName(), *sceneTag.ToString(), static_cast<int32>(cause), reportToHost ? 1 : 0);

#if !UE_BUILD_SHIPPING
    if(cvarSuppressEndReport.GetValueOnGameThread() != 0){
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] end report suppressed by Awaken.Scene.SuppressEndReport"), *roleName());
        return;
    }
#endif
    if(reportToHost && controller != nullptr){
        if(UCinematicRelayComponent* relay = controller->FindComponentByClass<UCinematicRelayComponent>()){
            relay->serverReportSceneEnded(sceneTag, failed);
        }
    }
}

// ---- input lock (decision 6). The only two functions that know how the lock works. ----
// Doc B17's Scene input mode replaces these two bodies when LocalUIManager exists. The blocking context is made in Step 10e.

void UCinematicSubsystem::lockLocalInput(APlayerController* controller){
    if(controller == nullptr || localLocked){
        return;
    }
    UEnhancedInputLocalPlayerSubsystem* input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(controller->GetLocalPlayer());
    if(input != nullptr){
        // One blocking context at a high priority. It consumes the keys it lists, and every other context is left exactly as it is.
        localBlockContext = LoadObject<UInputMappingContext>(nullptr, sceneBlockContextPath);
        if(localBlockContext != nullptr){
            input->AddMappingContext(localBlockContext, sceneBlockPriority);
        }else{
            UE_LOG(LogAwakenCinematic, Error, TEXT("[%s] the blocking input context %s did not load: the scene locks move and look only"), *roleName(), sceneBlockContextPath);
        }
    }
    // Both are counted by the engine, so each call here is matched by one in unlockLocalInput.
    controller->SetIgnoreMoveInput(true);
    controller->SetIgnoreLookInput(true);
    localLocked = true;
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] input locked"), *roleName());
}

void UCinematicSubsystem::unlockLocalInput(APlayerController* controller){
    if(!localLocked){
        return;
    }
    localLocked = false;
    if(controller != nullptr){
        UEnhancedInputLocalPlayerSubsystem* input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(controller->GetLocalPlayer());
        if(input != nullptr && localBlockContext != nullptr){
            input->RemoveMappingContext(localBlockContext);
        }
        controller->SetIgnoreMoveInput(false);
        controller->SetIgnoreLookInput(false);
    }
    localBlockContext = nullptr;
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] input unlocked"), *roleName());
}

// ---- cue points (Doc R17 3.1) ----

void UCinematicSubsystem::reportCuePoint(FGameplayTag cueTag){
    if(!localActive){
        UE_LOG(LogAwakenCinematic, Verbose, TEXT("[%s] cue point %s ignored: no scene is playing here"), *roleName(), *cueTag.ToString());
        return;
    }
    FS_CinematicCuePointMessage message;
    message.cueTag = cueTag;
    message.sceneTag = localSceneTag;
    message.player = localPlayerState.Get();
    UGameplayMessageSubsystem::Get(this).BroadcastMessage(T_Cinematic_CuePointReached, message);
}
```

Build now. The framework compiles on its own. Nothing calls `playScene` yet, which the dev commands of the closing Dev Tools and Testing section fix.

A line started by a cue point is text and voice only, with no conversation, no lock and no responses (R17 3.1). That rule belongs to Dialogue (Doc R11): it listens to `Cinematic.CuePointReached` and starts a line. This framework only raises the message.

## Step 9: hook-ups in other frameworks

After Step 8 the framework works alone. These changes make the rest of the game respect a scene. Each one is small and can be tested alone, so do them in this order.

### 9a: Camera (Doc B04)

Camera already has `onSceneStarted()` and `onSceneEnded()`. Only the payload adapter is missing, and, as a listener that acts on the local player only, it filters by player (decision 4): the host also receives the scenes of its guests, and the host's own camera must not yield for them. The filter has two parts. The scene's player must be this pawn's player, and this pawn must be the one this machine controls. A guest's pawn also exists on the host, and its player matches the message, so the first part alone would make that camera yield.

In `Private/CameraFramework/CameraMessageBindings.cpp`, add the includes:

```cpp
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "GameFramework/PlayerState.h"
```

Add a helper to the anonymous namespace:

```cpp
    // True when the scene is for the player this camera's Character belongs to, and this machine controls that Character (R17 decision 4).
    // The host also holds a guest's pawn: it matches the player but is not locally controlled, so its camera does not yield.
    bool isOwnPlayer(const UFirstPersonCameraComponent* camera, const APlayerState* player){
        const APawn* pawn = camera != nullptr ? Cast<APawn>(camera->GetOwner()) : nullptr;
        return pawn != nullptr && player != nullptr && pawn->IsLocallyControlled() && pawn->GetPlayerState() == player;
    }
```

In `bindFirstPersonCamera`, replace the two `reportUnwired` lines for `Cinematic.SceneStarted` and `Cinematic.SceneEnded` with:

```cpp
    // Doc R17: the scene takes the view and gives it back. Filtered to this camera's own player.
    UGameplayMessageSubsystem& router = UGameplayMessageSubsystem::Get(camera);
    const TWeakObjectPtr<UFirstPersonCameraComponent> weakCamera(camera);
    handles.Add(router.RegisterListener<FS_CinematicSceneMessage>(T_Cinematic_SceneStarted.GetTag(), [weakCamera](FGameplayTag, const FS_CinematicSceneMessage& payload){
        UFirstPersonCameraComponent* target = weakCamera.Get();
        if(target != nullptr && isOwnPlayer(target, payload.player)){
            target->onSceneStarted();
        }
    }));
    handles.Add(router.RegisterListener<FS_CinematicSceneMessage>(T_Cinematic_SceneEnded.GetTag(), [weakCamera](FGameplayTag, const FS_CinematicSceneMessage& payload){
        UFirstPersonCameraComponent* target = weakCamera.Get();
        if(target != nullptr && isOwnPlayer(target, payload.player)){
            target->onSceneEnded();
        }
    }));
```

Then update the `STATUS` comment at the top of the file: remove `Cinematic.SceneStarted/Ended` from the NOT wired list.

### 9b: a player leaves (GameMode)

Until `Session.PlayerLeft` exists, `AAwakenGameMode::Logout` already stands in for it for Time and Interaction. Add a third call in the same block (decision 12). Include `CinematicFramework/CinematicSubsystem.h` at the top of `AwakenGameMode.cpp`.

```cpp
    if(exiting != nullptr && exiting->PlayerState != nullptr){
        if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
            time->cancelSleepWait(exiting->PlayerState);
        }
        // Doc R17 3.2 b: the record closes and the pending request is dropped. A player who leaves replays the opening scene.
        if(UCinematicSubsystem* cinematic = UCinematicSubsystem::get(this)){
            cinematic->handlePlayerLeft(exiting->PlayerState);
        }
    }
```

When Doc B20 raises `Session.PlayerLeft` and Doc B06 raises `GameFlow.LoadStarted`, move these calls to listeners. For a load and for a host change, call `clearAllRecords()` on the host and `clearLocalState()` on every machine (Doc R17 3.2, Doc R11 3.6): a client clears its local scene state when the host changes, a load starts, or it joins or travels. `Deinitialize` already calls both.

### 9c: sleep eligibility

`AAwakenPlayerState::canRegisterToSleep_Implementation` already says a scene adds the check. Replace its body (include `CinematicFramework/CinematicSubsystem.h`):

```cpp
bool AAwakenPlayerState::canRegisterToSleep_Implementation(){
    // False in a scene (Doc R17 3.2). Dialogue adds its own check (Dialogue.State.Active, R11).
    const UCinematicSubsystem* cinematic = UCinematicSubsystem::get(this);
    return cinematic == nullptr || !cinematic->isPlayerInScene(this);
}
```

A player who is already registered for the group sleep when a scene starts must also leave the wait (decision 22, designer ruling A). R12 says a player in a scene counts as awake, and `canRegisterToSleep` above only stops new registrations. R12-IG7 puts the `cancelSleepWait` call in the project glue, not in the framework, so until Session and GameFlow exist the GameMode does it. It exists on the host only, which is where the wait lives. The listener picks its target from the message and does not filter on the local player (decision 4).

In `AwakenGameMode.h`, include `GameFramework/GameplayMessageSubsystem.h` and `CinematicFramework/01Structs/S_CinematicFramework.h`, and add:

```cpp
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type reason) override;

private:
    // Doc R17 decision 22: a scene that starts removes the player from the sleep wait.
    void onCinematicSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message);
    FGameplayMessageListenerHandle cinematicStartedHandle;
```

In `AwakenGameMode.cpp`, include `CinematicFramework/CinematicSubsystem.h` and `CinematicFramework/02Tags/T_CinematicFramework.h`. If the class already has `BeginPlay` or `EndPlay`, add the lines to them:

```cpp
void AAwakenGameMode::BeginPlay(){
    Super::BeginPlay();
    UGameplayMessageSubsystem& router = UGameplayMessageSubsystem::Get(this);
    cinematicStartedHandle = router.RegisterListener(T_Cinematic_SceneStarted.GetTag(), this, &AAwakenGameMode::onCinematicSceneStarted);
}

void AAwakenGameMode::EndPlay(const EEndPlayReason::Type reason){
    UGameplayMessageSubsystem::Get(this).UnregisterListener(cinematicStartedHandle);
    Super::EndPlay(reason);
}

void AAwakenGameMode::onCinematicSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    if(message.player == nullptr){
        return;
    }
    // cancelSleepWait does nothing for a player who is not waiting.
    if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
        time->cancelSleepWait(message.player);
        UE_LOG(LogAwakenCinematic, Log, TEXT("scene started: %s asked to leave the sleep wait"), *message.player->GetPlayerName());
    }
}
```

The host's own player raises `Cinematic.SceneStarted` in `playLocalScene` and a guest's is raised in `openRecord`, so this one listener sees both. The player registers again after the scene.

### 9d: OpeningSceneDone on the PlayerState and in the Character save

No field for it exists yet. It is host-only state, not replicated, and it is saved in the Character file (R17 section 6, R13 3.10). A missing flag reads as false, so an old character plays the scene.

In `AwakenPlayerState.h`, add the interface to the base list, a forward declaration, and the members:

```cpp
#include "CinematicFramework/03Interfaces/BPI_OpeningSceneState.h"
class UCinematicSaveParticipant;

class THEAWAKEN_API AAwakenPlayerState : public APlayerState, public IAbilitySystemInterface, public IBPI_SavePlayerSubject, public IBPI_SleepEligibility, public IBPI_OpeningSceneState{
    // ...
    virtual bool getOpeningSceneDone_Implementation() const override;
    virtual void setOpeningSceneDone_Implementation(bool done) override;

    // Doc R17 section 6. Host only, not replicated. Saved by UCinematicSaveParticipant.
    UPROPERTY()
    bool openingSceneDone = false;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCinematicSaveParticipant> cinematicSave;
};
```

In `AwakenPlayerState.cpp`, include `CinematicFramework/CinematicSaveParticipant.h`, add a line to the constructor next to `equipment`, and add the two functions:

```cpp
    cinematicSave = CreateDefaultSubobject<UCinematicSaveParticipant>(TEXT("CinematicSave"));

bool AAwakenPlayerState::getOpeningSceneDone_Implementation() const{
    return openingSceneDone;
}

void AAwakenPlayerState::setOpeningSceneDone_Implementation(bool done){
    if(HasAuthority()){
        openingSceneDone = done;
    }
}
```

The save participant follows the Time pattern, with scope `Character` like the Equipment component. `Public/CinematicFramework/CinematicSaveParticipant.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "CinematicSaveParticipant.generated.h"

UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UCinematicSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()
public:
    UCinematicSaveParticipant(){
        saveKey = TEXT("Cinematic");   // never rename after release (Doc02 19.3)
        scope = E_SaveScope::Character;
        snapshotVersion = 1;
    }

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
};
```

`Private/CinematicFramework/CinematicSaveParticipant.cpp`:

```cpp
#include "CinematicFramework/CinematicSaveParticipant.h"
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicFramework/03Interfaces/BPI_OpeningSceneState.h"

#include "GameFramework/PlayerState.h"

bool UCinematicSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const APlayerState* owner = getSaveOwner_Implementation();
    if(owner == nullptr || !owner->GetClass()->ImplementsInterface(UBPI_OpeningSceneState::StaticClass())){
        return false;   // nothing new to say: Save keeps the previous record
    }
    FS_CinematicSaveRecord record;
    record.openingSceneDone = IBPI_OpeningSceneState::Execute_getOpeningSceneDone(owner);
    snapshot = FInstancedStruct::Make(record);
    return true;
}

bool UCinematicSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_CinematicSaveRecord* record = snapshot.GetPtr<FS_CinematicSaveRecord>();
    APlayerState* owner = getSaveOwner_Implementation();
    if(record == nullptr || owner == nullptr || !owner->GetClass()->ImplementsInterface(UBPI_OpeningSceneState::StaticClass())){
        return false;
    }
    IBPI_OpeningSceneState::Execute_setOpeningSceneDone(owner, record->openingSceneDone);
    return true;
}
```

**A new character resets the flag (decision 19).** The flag belongs to the character, but the PlayerState outlives it. A new guest gets a new character at Doc B20 3.4 step 8, and a guest's Start Again gives a new character in the same world (Doc B20 3.12). In both cases the PlayerState can be the one that already holds a true flag, so left alone the opening scene never plays again. The code that creates a new character must set the flag back before it asks for the opening scene:

```cpp
// On the host, in the new-character path (Doc B05 and the Start Again path of Doc B06), before the opening-scene check of 9f:
if(playerState->GetClass()->ImplementsInterface(UBPI_OpeningSceneState::StaticClass())){
    IBPI_OpeningSceneState::Execute_setOpeningSceneDone(playerState, false);
}
```

Neither path exists yet, so the line is listed in the Session row of 9f and owed to Doc R17 section 6 (open items). The dev command `Awaken.Scene.ResetOpening` runs the same two lines, so the replay can be tested now.

### 9e: Interaction (Doc B18)

`UInteractionComponent::setLockedIntoScene(bool)` already exists and cancels a hold and releases locks on the host. Nothing calls it yet. Add a listener in the component, registered on every machine and **for every pawn**, because the host must lock its copy of a guest's pawn. Filter on the owner's PlayerState. Include the two Cinematic headers (the struct file and the tag file), and declare onSceneMessage in the component header. Register in `BeginPlay`, release in `EndPlay`, like the component's other handles:

```cpp
// UInteractionComponent, new member: FGameplayMessageListenerHandle sceneStartHandle; FGameplayMessageListenerHandle sceneEndHandle;

void UInteractionComponent::onSceneMessage(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    const APlayerController* controller = getOwnerController();
    if(controller == nullptr || message.player != controller->PlayerState){
        return;   // another pawn's player. A host-side listener picks its target from player (R17 decision 4)
    }
    setLockedIntoScene(channel == T_Cinematic_SceneStarted.GetTag());
}
```

```cpp
    // in BeginPlay
    UGameplayMessageSubsystem& router = UGameplayMessageSubsystem::Get(this);
    sceneStartHandle = router.RegisterListener(T_Cinematic_SceneStarted.GetTag(), this, &UInteractionComponent::onSceneMessage);
    sceneEndHandle = router.RegisterListener(T_Cinematic_SceneEnded.GetTag(), this, &UInteractionComponent::onSceneMessage);

    // in EndPlay
    UGameplayMessageSubsystem::Get(this).UnregisterListener(sceneStartHandle);
    UGameplayMessageSubsystem::Get(this).UnregisterListener(sceneEndHandle);
```

### 9f: callers and later consumers

The protection does not need a change in Stats or Combat. The host's `Player.State.Incapacitated` tag already refuses damage and attacks. The frameworks below do not exist yet in the project; add these lines when each one is written.

| Framework | What it does with Cinematic |
| --- | --- |
| Checkpoint (B02) | After `Arriving`, call `playScene(vibeSceneTag, playerState, T_Cinematic_Source_Checkpoint)` for the vibe's intro scene |
| Session / first join (B05, B06) | In the new-character path, first `IBPI_OpeningSceneState::Execute_setOpeningSceneDone(playerState, false)` (decision 19, Step 9d). Then `if(!IBPI_OpeningSceneState::Execute_getOpeningSceneDone(playerState)){ cinematic->playScene(openingTag, playerState, T_Cinematic_Source_Start); }` where `openingTag` comes from `FGameplayTag::RequestGameplayTag("Cinematic.Scene.OpeningBag")`. Call it only after the loading cover has lifted for that player (every required gate of Doc B16 3.3 is open), or the first seconds of the scene play under the cover |
| Area Trigger (B15) | A volume with a scene reference calls `playScene(sceneTag, playerState, T_Cinematic_Source_Volume)` on the host |
| Dialogue (R11) | Refuses a conversation with `NotAllowedInState` while `isPlayerInScene` (R11 3.3 already says so). Listens to `Cinematic.CuePointReached` for cue lines |
| NPC (R16) | On `Cinematic.SceneStarted` (raised on the host for guests) it pauses the NPCs in `actors`. It is a host-side listener: it takes its targets from `actors` and does not filter on the local player (decision 4). A second scene that lists the same NPC is held back by the host (decision 10), so the control requests never overlap. On `SceneEnded` it resumes them from live state, not from the sequence's last pose |
| UI manager (B17) | Switches to the Scene input mode for its own player, hides the HUD, does not read the pause key, and leaves the mode on `SceneEnded`. It then replaces `lockLocalInput` and `unlockLocalInput` |
| Audio (R09) | Ducks the mix on `SceneStarted`. It reads `musicStateTag` from the scene asset, and no public reader for that exists yet (open item below) |

## Step 10: content in the editor

The code needs one scene to play. Build the smallest real one first, a test scene, and use it for the tests in Dev Tools and Testing. Real scenes (the opening bag scene, checkpoint vibes) repeat the same five actions.

### 10a: scene tags

Scene and cue-point leaves are content, so they go in `Config/DefaultGameplayTags.ini` (R17 section 4), not in C++:

```ini
[/Script/GameplayTags.GameplayTagsSettings]
+GameplayTagList=(Tag="Cinematic.Scene.Test",DevComment="PROPOSED name. Doc R17: the 5 second test scene of the guide, Step 10")
+GameplayTagList=(Tag="Cinematic.Scene.OpeningBag",DevComment="PROPOSED name. Doc R17 section 6: the opening bag scene, called with source Cinematic.Source.Start")
+GameplayTagList=(Tag="Cinematic.CuePoint.Test",DevComment="PROPOSED name. Doc R17 3.1: the test cue point")
```

Name the checkpoint-vibe scenes when Doc B02's content is authored, one leaf per vibe.

### 10b: register the asset type

In Project Settings, Game, Asset Manager, add one entry to Primary Asset Types to Scan, in the same place `TimeSettings` is registered. Doc02 19.8 requires that every data asset type is registered, and `resolveScene` finds scenes only through the Asset Manager. Saved in `Config/DefaultGame.ini` it reads:

```ini
[/Script/Engine.AssetManagerSettings]
+PrimaryAssetTypesToScan=(PrimaryAssetType="CinematicScene",AssetBaseClass="/Script/TheAwaken.DA_CinematicScene",bHasBlueprintClasses=False,bIsEditorOnly=False,Directories=((Path="/Game/Awaken/Cinematics/Scenes")),Rules=(Priority=-1,ChunkId=-1,bApplyRecursively=True,CookRule=AlwaysCook))
```

The folder is an example. Use your own content layout, and keep every scene asset in that one folder. `AlwaysCook` matters: scenes are loaded by id, so nothing references them and a packaged build would otherwise leave them out.

### 10c: the test Level Sequence

1. Create a Level Sequence, `LS_Test`, and set its playback range to 5 seconds.
2. Add a **Camera Cuts** track with a Cine Camera Actor as a spawnable, and key a small move so the view is clearly not the player's.
3. Add an **Event** track. At 2 seconds add a Trigger key, choose Create New Endpoint, and in the Director Blueprint function that opens, call the automatic **Get Cinematic Subsystem** node and then **Report Cue Point** with `Cinematic.CuePoint.Test` (decision 13).
4. Do not rely on the sequence's own input or HUD switches. The framework locks input itself.

Rules for the real scenes:

- Every actor that the scene takes over (an NPC, for the hand-off of R17 3.4) carries the **Actor Tag** `Cinematic.Scene.<Name>`, equal to the scene tag string (decision 16). In the level: select the actor, Details, Actor, Tags.
- The sequence length must match `lengthSeconds` of its asset, within half a second. The data check in Step 5 enforces that.
- Sequences are authored in world space. Playing a scene relative to a checkpoint is an open item below.

### 10d: the scene asset

In the Content Browser: Add, Miscellaneous, Data Asset, class `DA_CinematicScene`. Name it `DA_CinematicScene_Test` and put it in the folder of 10b. Set:

| Field | Value for the test scene |
| --- | --- |
| `sceneTag` | `Cinematic.Scene.Test` |
| `levelSequence` | `LS_Test` |
| `lengthSeconds` | 5 (the sequence length) |
| `safetyMarginSeconds` | 5 |
| `skippable` | off |
| `musicStateTag` | empty |

Save it, then run Tools, Validate Data on the asset. A tag outside `Cinematic.Scene`, an empty sequence, or a `lengthSeconds` that does not match the sequence fails here, and not at 3 a.m. in a playtest.

### 10e: the blocking input context

`lockLocalInput` adds one Enhanced Input mapping context while a scene plays, and `unlockLocalInput` removes it (decision 6). You make it once:

1. Create an Input Action `IA_SceneBlock` with value type Digital and leave **Consume Input** on. It has no binding anywhere.
2. Create an Input Mapping Context `IMC_SceneBlock`. Map every key and axis that your gameplay contexts use to `IA_SceneBlock`: move, look, interact, attack, jump, crouch, sprint, the build keys, the gamepad sticks and buttons, and the pause key (B17 3.3: the pause key is not read while a scene plays).
3. Save it at the path in `sceneBlockContextPath` (Step 7c). The subsystem adds it at priority 10000, above every project context, so the keys it lists reach nothing below it.

When a gameplay context gains a new key, add that key here. A missing key is not dangerous for the game state, because the host protection tag and the host's `setLockedIntoScene` still refuse the action, but the player could still press it during the scene. If the asset is missing, `lockLocalInput` logs an Error and the scene plays with only `SetIgnoreMoveInput` and `SetIgnoreLookInput`.

## Files to create, open items, checklist

### Files to create

Layout follows Doc02 20.3: one file per category, the same tree under `Public/` and `Private/`. The scaffold already holds `S_CinematicFramework.h`, `T_CinematicFramework.h/.cpp`, `DA_CinematicScene.h/.cpp` and `CinematicSubsystem.h/.cpp`, all empty. The guide fills them.

**Public/CinematicFramework/**

- `00Enums/E_CinematicFramework.h` (new, Step 3)
- `01Structs/S_CinematicFramework.h` (exists, Step 4)
- `02Tags/T_CinematicFramework.h` (exists, Step 2)
- `03Interfaces/BPI_OpeningSceneState.h` (new, Step 7)
- `04Delegates/`: no file. The framework raises Gameplay Messages and declares no delegate. If a delegate is added later it goes in `D_CinematicFramework.h`.
- `DA_CinematicScene.h` (exists, Step 5)
- `CinematicRelayComponent.h` (new, Step 6)
- `CinematicSubsystem.h` (exists, Step 7)
- `CinematicSaveParticipant.h` (new, Step 9d)

**Private/CinematicFramework/**

- `02Tags/T_CinematicFramework.cpp` (exists)
- `DA_CinematicScene.cpp` (exists)
- `CinematicRelayComponent.cpp` (new)
- `CinematicSubsystem.cpp` (exists)
- `CinematicSaveParticipant.cpp` (new)
- `CinematicCheatCommands.cpp` (new, Dev Tools and Testing)
- `Tests/CinematicFrameworkTests.cpp` (new, Dev Tools and Testing)

**Content assets (Step 10 and the closing section)**

- `LS_Test` and `DA_CinematicScene_Test` (Step 10c and 10d)
- `IA_SceneBlock` and `IMC_SceneBlock` (Step 10e)
- `L_CinematicTest`, the empty test map of the tier 2 test (Dev Tools and Testing)

**Existing files that change**

- `TheAwaken.Build.cs`: adds `LevelSequence` and `MovieScene`, and `UnrealEd` for editor builds (Step 1)
- `Public/GameFrameworkClassTable/AwakenPlayerController.h` and its `.cpp`: the `cinematicRelay` component (Step 6)
- `AwakenGameMode.h/.cpp`: `Logout` calls `handlePlayerLeft` (Step 9b), and a listener takes a registered sleeper out of the sleep wait (Step 9c)
- `AwakenPlayerState.h/.cpp`: the `IBPI_OpeningSceneState` interface and the `openingSceneDone` field (Step 9d)
- `Private/CameraFramework/CameraMessageBindings.cpp`: the camera adapter (Step 9a)
- The Time framework's sleep check, `canRegisterToSleep`: reads `isPlayerInScene` (Step 9c)
- The Interaction framework: a listener that calls `setLockedIntoScene` (Step 9e)
- `Config/DefaultGameplayTags.ini` and `Config/DefaultGame.ini`: test tags and the Asset Manager entry for `CinematicScene` (Step 10)

### Open items

Every row marked PROPOSED in the decision table is also owed to the Index (Doc00 2.6). None of them blocks the build. Each can be changed later in one place.

- **PROPOSED, needs a designer answer:** where `playScene` runs (R17 3.2 against section 5), the `stopScene` player argument, the single message per machine, the input-lock mechanism, the actor list by Actor Tag, the relay transport, decisions 18 to 22 (failure cause, reset on a new character, PlayerState wait, start confirmation, sleep drop), the blocking input context asset, `Awaken.Scene.Stop`, `Awaken.Scene.Status` and `Awaken.Scene.ResetOpening`, and the `Awaken.Scene.SuppressEndReport`, `Awaken.Scene.SuppressPlayingReport` and `Awaken.Scene.FailPlayback` test variables.
- **Tuning in code until a settings asset exists:** `pendingRetrySeconds` (1.0 s), `startLimitSeconds` (20 s), `earlyReportToleranceSeconds` (1 s), `playerStateRetrySeconds` (0.1 s, up to 50 tries), `sceneBlockPriority` (10000) and the data check tolerance `lengthToleranceSeconds` (0.5 s).
- **Not built here, belongs to the later consumers:** music, subtitles, skip UI and the opening scene content itself. Step 9f lists who calls `playScene` and who listens.

* **Owed to other documents, for the Index:** decisions 18 to 22, and the changed rows 4, 6, 7 and 10 of the decisions table. Doc R17 section 6 gains one sentence: "OpeningSceneDone is set back to false when a new character is created (Doc B20 3.4 step 8 and 3.12)." Doc B20 and Doc B06 own the new-character paths that make that call. Doc B05 and Doc B06 call `playScene` for the opening scene only after the loading cover has lifted (Doc B16 3.3). Doc R12 learns that a scene removes a registered sleeper from the wait (designer ruling A). Doc B19 3.4 gets the row for `UCinematicRelayComponent`.

### Confirm against the Unreal Engine 5.8 headers

These names and signatures are written from memory of the 5.x API. Open the header and check each before the first compile:

- `ULevelSequencePlayer::CreateLevelSequencePlayer` and its `FMovieSceneSequencePlaybackSettings`, and the `OnFinished` delegate name
- `ALevelSequenceActor::GetSequencePlayer`
- `FStreamableManager::RequestAsyncLoad` overloads
- `UGameplayMessageSubsystem::RegisterListener` and `BroadcastMessage` template forms in the project's plugin copy
- `UEnhancedInputLocalPlayerSubsystem::AddMappingContext` and `RemoveMappingContext`, with the signatures of 5.8
- `FAutoConsoleCommandWithWorldAndArgs` and `TAutoConsoleVariable` with `ECVF_Cheat`
- `UPrimaryDataAsset::GetPrimaryAssetId` and the `PrimaryAssetTypesToScan` key in `DefaultGame.ini`

* That a mapping in a higher-priority mapping context takes the same key away from lower ones when its Input Action has `bConsumeInput` on. The whole input lock of decision 6 rests on this
* `UAbilitySystemComponent::AddLooseGameplayTag` with `AddMinimalReplicationGameplayTag` (and the two `Remove` twins): authority only, and that two adds (a scene plus Downed) need two removes. (Amended Dec 18: 5.8 has no `AddReplicatedLooseGameplayTag`.)
* `FEditorLoadMap`, `FStartPIECommand`, `FEndPlayMapCommand`, `FWaitLatentCommand`, `DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER` and `AutomationCommon::GetAnyGameWorld` (the headers `Tests/AutomationEditorCommon.h` and `Tests/AutomationCommon.h`), used by the tier 2 test
* `APawn::IsLocallyControlled` on the host's copy of a guest's pawn

### Doc02 20.7 checklist

- No PascalCase variable or function is declared by the project, and no boolean has a `b` prefix. Done: `lockLocalInput`, `skippable`, `protectionGranted`, `playingConfirmed`, `failed`, `openingSceneDone`.
- Enums are `E_`, structs `FS_`, the interface `BPI_`, tag variables `T_`. Done. There is no delegate.
- Enum values are PascalCase and tag strings are unchanged. Done.
- Files To Create shows the `00Enums` to `04Delegates` layout, one file per category. Done above, with `04Delegates` empty by design.
- Every block follows 20.4: `){` on one line, `}` alone, `}else{` joined, braces always present. Done.
- Names Unreal forces (20.5): `GetPrimaryAssetId`, `IsDataValid`, `Initialize`, `Deinitialize`, `ShouldCreateSubsystem`, `Logout`, `BeginPlay`, `EndPlay`, `GetLifetimeReplicatedProps` and the `Client`/`Server` RPC prefixes in the relay component are engine-fixed names, kept as the engine defines them.

## Dev Tools and Testing

Doc B22 3.10 asks every framework guide to end with this section. All the code here is non-shipping. Nothing calls `playScene` until Doc B02, B05 and B15 exist, so these commands and tests are how a scene is run for now.

### Commands

The commands follow Doc B22 3.2. Each is `Awaken.Scene.` plus a verb. A command about a player takes an optional `player=<name or number>` argument: a number is the position in the GameState player list (0 is the first), a name is the player name, and with no argument the command acts on the host's own player. Every command writes one line to `LogAwakenCinematic` with its result. A command that changes state is a Host command, and a client that types one is refused with a log line (Doc B22 3.2). The Doc B22 cheat manager will forward it to the host later (3.3), and the code below is written so that only the registration moves. The commands follow `TimeCheatCommands.cpp`: registered straight with the console, non-shipping only.

| Command | Where it runs | What it does |
| --- | --- | --- |
| `Awaken.Scene.Play <sceneTag> [player=...] [start]` | Host with target | Plays a scene for the player (the row of Doc B22 3.4, `id` is the scene tag). `start` uses the source `Cinematic.Source.Start`, so a finished scene sets `OpeningSceneDone` |
| `Awaken.Scene.Stop [player=...]` | Host with target | Ends the player's scene as the host (cause 4) and says whether there was one |
| `Awaken.Scene.Status [player=...]` | Local (read) | Prints the host record, the opening-scene flag, the waiting request and the local playback state. On a client the host-only values read 0 |
| `Awaken.Scene.ResetOpening [player=...]` | Host with target | Sets `OpeningSceneDone` back to false, as a new character does (decision 19) |
| `Awaken.Scene.SuppressEndReport 0 or 1` | Local (variable) | The situation most likely to break. With 1 this machine never reports the end, so the host safety clock has to close the record (test 8) |
| `Awaken.Scene.SuppressPlayingReport 0 or 1` | Local (variable) | With 1 this machine never confirms it is playing, so the host start limit has to close the record (test 9) |
| `Awaken.Scene.FailPlayback 0 or 1` | Local (variable) | With 1 every local playback fails at once, so the failure report can be tested (test 5) |

Doc B22 3.4 gives only the `Play` row. `Stop`, `Status`, `ResetOpening` and the three variables are PROPOSED additions that the tests need. The three variables last for the whole editor process, so set each back to 0 when its test is over. They are defined in `CinematicSubsystem.cpp` (Step 7c) and used in Step 8.

`Private/CinematicFramework/CinematicCheatCommands.cpp`:

```cpp
// Non-shipping dev commands (Doc B22: Awaken.Scene.*).
// They register straight with the console, like TimeCheatCommands.cpp. When B22 exists, move the registration there and keep the dev* functions.
// Delete this file to remove them.
#include "CinematicFramework/CinematicSubsystem.h"

#if !UE_BUILD_SHIPPING

#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "CinematicFramework/03Interfaces/BPI_OpeningSceneState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"

FS_CinematicResult UCinematicSubsystem::devPlayScene(const FGameplayTag& sceneTag, APlayerState* player, const FGameplayTag& sourceTag){
    return playScene(sceneTag, player, sourceTag);
}

FString UCinematicSubsystem::devDescribe(const APlayerState* player) const{
    const bool done = player != nullptr && player->GetClass()->ImplementsInterface(UBPI_OpeningSceneState::StaticClass()) && IBPI_OpeningSceneState::Execute_getOpeningSceneDone(player);
    const bool waiting = pending.Contains(TWeakObjectPtr<APlayerState>(const_cast<APlayerState*>(player)));
    return FString::Printf(TEXT("[%s] inScene=%d openingSceneDone=%d localScenePlaying=%d requestWaiting=%d"), *roleName(), isPlayerInScene(player) ? 1 : 0, done ? 1 : 0, localActive ? 1 : 0, waiting ? 1 : 0);
}

namespace{
    UCinematicSubsystem* cinematicOf(UWorld* world){
        return world != nullptr ? world->GetSubsystem<UCinematicSubsystem>() : nullptr;
    }

    // Doc B22 3.2: a Host command typed on a client is refused with a log line. The cheat manager of B22 3.3 will forward it instead.
    bool refusedOnClient(const UWorld* world, const TCHAR* command){
        if(world != nullptr && world->GetNetMode() == NM_Client){
            UE_LOG(LogAwakenCinematic, Warning, TEXT("%s is a host command: refused on a client"), command);
            return true;
        }
        return false;
    }

    // player=<name or number>. A number is the position in the player list. No argument means the host's own player.
    APlayerState* playerFromArgs(UWorld* world, const TArray<FString>& args){
        FString value;
        for(const FString& arg : args){
            if(arg.StartsWith(TEXT("player="), ESearchCase::IgnoreCase)){
                value = arg.Mid(7);
            }
        }
        const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
        if(gameState == nullptr){
            return nullptr;
        }
        if(value.IsEmpty()){
            const APlayerController* local = world->GetFirstPlayerController();
            return local != nullptr ? local->PlayerState.Get() : nullptr;
        }
        if(value.IsNumeric()){
            const int32 index = FCString::Atoi(*value);
            return gameState->PlayerArray.IsValidIndex(index) ? gameState->PlayerArray[index].Get() : nullptr;
        }
        for(APlayerState* candidate : gameState->PlayerArray){
            if(candidate != nullptr && candidate->GetPlayerName().Equals(value, ESearchCase::IgnoreCase)){
                return candidate;
            }
        }
        return nullptr;
    }

    // The arguments that are not player=..., in order.
    TArray<FString> plainArgs(const TArray<FString>& args){
        TArray<FString> plain;
        for(const FString& arg : args){
            if(!arg.StartsWith(TEXT("player="), ESearchCase::IgnoreCase)){
                plain.Add(arg);
            }
        }
        return plain;
    }

    FAutoConsoleCommandWithWorldAndArgs cmdPlay(TEXT("Awaken.Scene.Play"), TEXT("Awaken.Scene.Play <sceneTag> [player=<name or number>] [start]. Host only. 'start' uses the source Cinematic.Source.Start, which sets OpeningSceneDone."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Scene.Play"))){
                return;
            }
            UCinematicSubsystem* cinematic = cinematicOf(world);
            const TArray<FString> plain = plainArgs(args);
            if(cinematic == nullptr || plain.Num() < 1){
                UE_LOG(LogAwakenCinematic, Warning, TEXT("Usage: Awaken.Scene.Play <sceneTag> [player=<name or number>] [start]"));
                return;
            }
            const FGameplayTag sceneTag = UGameplayTagsManager::Get().RequestGameplayTag(FName(*plain[0]), false);
            const bool asStart = plain.Num() > 1 && plain[1].Equals(TEXT("start"), ESearchCase::IgnoreCase);
            APlayerState* player = playerFromArgs(world, args);
            if(!sceneTag.IsValid() || player == nullptr){
                UE_LOG(LogAwakenCinematic, Warning, TEXT("Awaken.Scene.Play: the tag does not exist or the player was not found"));
                return;
            }
            const FGameplayTag source = asStart ? T_Cinematic_Source_Start.GetTag() : T_Cinematic_Source_Volume.GetTag();
            const FS_CinematicResult result = cinematic->devPlayScene(sceneTag, player, source);
            UE_LOG(LogAwakenCinematic, Log, TEXT("Awaken.Scene.Play: %s %s"), result.success ? TEXT("started") : TEXT("refused"), *result.failReason.ToString());
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdStop(TEXT("Awaken.Scene.Stop"), TEXT("Awaken.Scene.Stop [player=<name or number>]. Host only. Ends the player's scene as the host."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Scene.Stop"))){
                return;
            }
            UCinematicSubsystem* cinematic = cinematicOf(world);
            APlayerState* player = playerFromArgs(world, args);
            if(cinematic == nullptr || player == nullptr){
                UE_LOG(LogAwakenCinematic, Warning, TEXT("Awaken.Scene.Stop: the player was not found"));
                return;
            }
            const bool wasInScene = cinematic->isPlayerInScene(player);
            cinematic->stopScene(player);
            UE_LOG(LogAwakenCinematic, Log, TEXT("Awaken.Scene.Stop: %s"), wasInScene ? TEXT("the scene was stopped") : TEXT("nothing to stop, the player is not in a scene"));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdStatus(TEXT("Awaken.Scene.Status"), TEXT("Awaken.Scene.Status [player=<name or number>]. Local. Prints the record, the opening-scene flag, the waiting request and the local playback state."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UCinematicSubsystem* cinematic = cinematicOf(world);
            const APlayerState* player = playerFromArgs(world, args);
            if(cinematic != nullptr){
                UE_LOG(LogAwakenCinematic, Log, TEXT("%s"), *cinematic->devDescribe(player));
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdResetOpening(TEXT("Awaken.Scene.ResetOpening"), TEXT("Awaken.Scene.ResetOpening [player=<name or number>]. Host only. Sets OpeningSceneDone back to false, as a new character does."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Scene.ResetOpening"))){
                return;
            }
            APlayerState* player = playerFromArgs(world, args);
            if(player == nullptr || !player->GetClass()->ImplementsInterface(UBPI_OpeningSceneState::StaticClass())){
                UE_LOG(LogAwakenCinematic, Warning, TEXT("Awaken.Scene.ResetOpening: the player was not found or has no opening-scene flag"));
                return;
            }
            IBPI_OpeningSceneState::Execute_setOpeningSceneDone(player, false);
            UE_LOG(LogAwakenCinematic, Log, TEXT("Awaken.Scene.ResetOpening: OpeningSceneDone is false for %s"), *player->GetPlayerName());
        }));
}

#endif
```

### Debug view

None. This framework has no `Awaken.Debug` view and Doc B22 3.5 lists none for Doc R17. What it knows is one record per player and one local playback flag, and `Awaken.Scene.Status` prints all of it in one line, so a drawn view would show nothing more.

### Log category

`LogAwakenCinematic` (Doc B22 3.6). Every state change the framework makes writes a Log-level line, and every refusal writes a Warning. Each line starts with the role in brackets (`Host`, `Client` or `Offline`).

| State change | Line |
| --- | --- |
| A record opens | `scene ... started for ... (source, protection, start limit)` |
| The player's machine confirms playing | `scene ... is playing for ..., safety limit ... s` |
| A record closes | `scene ... closed for ... after ... s, cause N` |
| `OpeningSceneDone` is set | `OpeningSceneDone set for ...` |
| A request is kept or dropped | `playScene refused: ..., request kept` and `a request is already waiting for this player: ... is dropped` |
| A registered sleeper is taken out of the wait | `scene started: ... asked to leave the sleep wait` |
| Local playback | `playing ...`, `input locked`, `input unlocked`, `scene ... ended locally, cause N, report to host: N` |
| A refusal | Warnings: `playScene refused`, `end report ... refused`, `end report ... refused as too early`, `start limit reached`, `safety limit reached` |

### Automated tests

Five tests, in four kinds: the normal case, a refusal and an edge, and save and restore (Doc B22 3.7). Four are tier 1 and run in seconds. `Awaken.Cinematic.HostRecord` is tier 2, and it is also the tier 3 test when it is run as a listen server with one client. Run with `Automation RunTests Awaken.Cinematic`.

| Test | Tier | What it sets up | What it checks |
| --- | --- | --- | --- |
| `Awaken.Cinematic.SceneId` | 1 | No world. Asset ids from tags | An invalid tag has no id. A valid tag gives the type `CinematicScene` and the tag string as the name |
| `Awaken.Cinematic.SceneData` | 1 | Scene assets made in the transient package | An empty asset is invalid. A tag outside `Cinematic.Scene` is invalid |
| `Awaken.Cinematic.EndRules` | 1 | No world. The two static rules | Only `ClientReport` and `TimeLimit` set `OpeningSceneDone`, and a leave, a clear, a host stop, a failed playback and a missing confirmation do not. An end report is too early before the scene length less 1 s when the scene is not skippable, and never too early when it is skippable |
| `Awaken.Cinematic.SaveRecord` | 1 | The Character save record and an instanced struct | A fresh record reads false, so the scene plays (R17 section 6). A true flag survives the snapshot |
| `Awaken.Cinematic.HostRecord` | 2 (3 with a client) | PIE on `L_CinematicTest` with the test scene of Step 10. The player is the last in the player list | A start is accepted, the host holds a record and the protection tag is on. A second start is refused with `AlreadyPlaying`. Stopping the first scene starts the request the host kept. A second stop closes the record and removes the tag |

For the tier 2 test, make `L_CinematicTest`: an empty level, the project's GameMode set in World Settings, and one Player Start. No scene content is in the map, because the scene asset comes from Step 10. To run the same test as tier 3, start PIE as Play As Listen Server with one client. The test then acts on the client's player, which is the last in the list.

`Private/CinematicFramework/Tests/CinematicFrameworkTests.cpp`:

```cpp
// Run: Automation RunTests Awaken.Cinematic
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "CinematicFramework/CinematicSubsystem.h"
#include "CinematicFramework/DA_CinematicScene.h"
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "StructUtils/InstancedStruct.h"
#include "UObject/Package.h"
#if WITH_EDITOR
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagsManager.h"
#include "Misc/DataValidation.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCinematicSceneIdTest, "Awaken.Cinematic.SceneId", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCinematicSceneIdTest::RunTest(const FString& parameters){
    TestFalse(TEXT("an invalid tag has no asset id"), UDA_CinematicScene::makeAssetId(FGameplayTag()).IsValid());

    // Any registered tag shows the rule: the type is CinematicScene and the name is the tag string.
    const FGameplayTag tag = T_Cinematic_Source_Start.GetTag();
    const FPrimaryAssetId id = UDA_CinematicScene::makeAssetId(tag);
    TestTrue(TEXT("a valid tag gives a valid id"), id.IsValid());
    TestEqual(TEXT("asset type"), id.PrimaryAssetType.GetName().ToString(), FString(TEXT("CinematicScene")));
    TestEqual(TEXT("asset name is the tag string"), id.PrimaryAssetName.ToString(), tag.ToString());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCinematicSceneDataTest, "Awaken.Cinematic.SceneData", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCinematicSceneDataTest::RunTest(const FString& parameters){
#if WITH_EDITOR
    UDA_CinematicScene* scene = NewObject<UDA_CinematicScene>(GetTransientPackage());
    FDataValidationContext context;
    TestTrue(TEXT("an empty scene asset is invalid"), scene->IsDataValid(context) == EDataValidationResult::Invalid);

    // A tag outside Cinematic.Scene is invalid, whatever else is set.
    UDA_CinematicScene* wrongTag = NewObject<UDA_CinematicScene>(GetTransientPackage());
    wrongTag->sceneTag = T_Cinematic_Source_Start.GetTag();
    FDataValidationContext wrongContext;
    TestTrue(TEXT("a tag outside Cinematic.Scene is invalid"), wrongTag->IsDataValid(wrongContext) == EDataValidationResult::Invalid);
#endif
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCinematicEndRulesTest, "Awaken.Cinematic.EndRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCinematicEndRulesTest::RunTest(const FString& parameters){
    // Doc R17 section 6: only a client report or the safety limit counts as a finished scene.
    TestTrue(TEXT("a client report sets the flag"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::ClientReport));
    TestTrue(TEXT("the time limit sets the flag"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::TimeLimit));
    TestFalse(TEXT("a player who left does not"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::PlayerLeft));
    TestFalse(TEXT("a cleared world does not"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::WorldCleared));
    TestFalse(TEXT("a host stop does not"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::HostStopped));
    TestFalse(TEXT("a failed playback does not"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::PlaybackFailed));
    TestFalse(TEXT("a missing confirmation does not"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::StartTimeout));

    // A scene of 10 s that is not skippable: a report is too early before 9 s (the tolerance is 1 s).
    TestTrue(TEXT("a report at once is too early"), UCinematicSubsystem::isEndReportTooEarly(false, 0.5, 10.0f));
    TestTrue(TEXT("a report at 8.9 s is too early"), UCinematicSubsystem::isEndReportTooEarly(false, 8.9, 10.0f));
    TestFalse(TEXT("a report at 9.5 s is accepted"), UCinematicSubsystem::isEndReportTooEarly(false, 9.5, 10.0f));
    TestFalse(TEXT("a report at 10.2 s is accepted"), UCinematicSubsystem::isEndReportTooEarly(false, 10.2, 10.0f));
    TestFalse(TEXT("a skippable scene is never too early"), UCinematicSubsystem::isEndReportTooEarly(true, 0.0, 10.0f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCinematicSaveRecordTest, "Awaken.Cinematic.SaveRecord", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCinematicSaveRecordTest::RunTest(const FString& parameters){
    const FS_CinematicSaveRecord fresh;
    TestFalse(TEXT("a missing flag reads as false, so the scene plays (Doc R17 section 6)"), fresh.openingSceneDone);
    TestEqual(TEXT("the save version"), fresh.version, 1);

    FS_CinematicSaveRecord done;
    done.openingSceneDone = true;
    const FInstancedStruct snapshot = FInstancedStruct::Make(done);
    const FS_CinematicSaveRecord* restored = snapshot.GetPtr<FS_CinematicSaveRecord>();
    TestNotNull(TEXT("the snapshot holds the record"), restored);
    if(restored != nullptr){
        TestTrue(TEXT("the flag survives the snapshot"), restored->openingSceneDone);
    }
    return true;
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCinematicHostRecordTest, "Awaken.Cinematic.HostRecord", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCinematicHostRecordCheck, FAutomationTestBase*, test);

bool FCinematicHostRecordCheck::Update(){
    UWorld* world = AutomationCommon::GetAnyGameWorld();
    UCinematicSubsystem* cinematic = world != nullptr ? world->GetSubsystem<UCinematicSubsystem>() : nullptr;
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    if(cinematic == nullptr || gameState == nullptr || gameState->PlayerArray.Num() == 0){
        return false;   // the world is not ready yet: this command runs again
    }
    // The last player: the host's own player offline, the client when the test runs as a listen server with a client (tier 3).
    APlayerState* player = gameState->PlayerArray.Last();
    const IAbilitySystemInterface* owner = Cast<IAbilitySystemInterface>(player);
    const UAbilitySystemComponent* abilitySystem = owner != nullptr ? owner->GetAbilitySystemComponent() : nullptr;
    const FGameplayTag sceneTag = UGameplayTagsManager::Get().RequestGameplayTag(TEXT("Cinematic.Scene.Test"), false);
    test->TestTrue(TEXT("the test scene tag exists (Step 10a)"), sceneTag.IsValid());
    test->TestNotNull(TEXT("the player has an Ability System Component"), abilitySystem);
    if(!sceneTag.IsValid() || abilitySystem == nullptr){
        return true;
    }

    const FGameplayTag source = T_Cinematic_Source_Volume.GetTag();
    const FS_CinematicResult first = cinematic->playScene(sceneTag, player, source);
    test->TestTrue(TEXT("the first start is accepted"), first.success);
    test->TestTrue(TEXT("the host holds a record"), cinematic->isPlayerInScene(player));
    test->TestTrue(TEXT("the player is protected while the record is open"), abilitySystem->HasMatchingGameplayTag(T_Player_State_Incapacitated));

    const FS_CinematicResult second = cinematic->playScene(sceneTag, player, source);
    test->TestFalse(TEXT("a second start is refused"), second.success);
    test->TestTrue(TEXT("the reason is AlreadyPlaying"), second.failReason == T_Cinematic_FailReason_AlreadyPlaying.GetTag());

    // Stopping the first scene starts the request the host kept for the second one (Doc R17 4).
    cinematic->stopScene(player);
    test->TestTrue(TEXT("the kept request starts when the first scene closes"), cinematic->isPlayerInScene(player));
    cinematic->stopScene(player);
    test->TestFalse(TEXT("the second stop closes the record"), cinematic->isPlayerInScene(player));
    test->TestFalse(TEXT("the protection tag is gone"), abilitySystem->HasMatchingGameplayTag(T_Player_State_Incapacitated));
    return true;
}

bool FCinematicHostRecordTest::RunTest(const FString& parameters){
    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Awaken/Maps/L_CinematicTest")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FCinematicHostRecordCheck(this));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
#endif
```

### Two-player check

Run offline first (Play As Standalone), because that is the main way the game is played (Doc B22 3.8). Tests 1 to 5 are offline. Tests 6 to 15 need Play As Listen Server with one client, and the host's console runs the commands unless a row says otherwise.

| # | Where | Test | Expected |
| --- | --- | --- | --- |
| 1 | Offline | `Awaken.Scene.Play Cinematic.Scene.Test` | The view cuts to the sequence camera. Move, look, interact and attack do nothing. A cue-point message arrives at about 2 s. At 5 s the view returns to the Character and input works again. The log shows `started`, `is playing`, `playing`, `input locked`, `input unlocked`, `ended locally` and `closed ... cause 0` |
| 2 | Offline | `Awaken.Scene.Status` during the scene, and after it | `inScene=1`, then `inScene=0` |
| 3 | Offline | Play twice at once | The second returns `AlreadyPlaying` and `requestWaiting=1`. It plays when the first ends |
| 4 | Offline | `Awaken.Scene.Play Cinematic.Scene.Test start`, let it finish, then `Status`, then `Awaken.Scene.ResetOpening`, then `Status` | `openingSceneDone=1` after the end, and 0 after the reset |
| 5 | Offline | `Awaken.Scene.FailPlayback 1`, then play the test scene with `start`, then set the variable back to 0 | The scene fails at once, input and the view come back, the log shows `playback failure forced` and `closed ... cause 5`, and `Status` shows `openingSceneDone=0` and `inScene=0` |
| 6 | Listen server | Scene for the host's own player: `Awaken.Scene.Play Cinematic.Scene.Test` | One `started` line on the host and one start of the camera yield. In the client window `obj list class=LevelSequenceActor` shows 0 results, so nothing is replicated |
| 7 | Listen server | Scene for the client: `Awaken.Scene.Play Cinematic.Scene.Test player=1` | Only the client's view cuts. The host keeps playing and its Camera does **not** yield, and neither does the host's copy of the client's pawn (decision 4). The host window shows 0 sequence actors, the client window 1. `showdebug abilitysystem` in the client window lists `Player.State.Incapacitated` during the scene and not after |
| 8 | Listen server | In the client window run `Awaken.Scene.SuppressEndReport 1`, then play the test scene for player 1 (add `start`), then set the variable back to 0 | The client's own scene ends at 5 s and its input returns at 5 s. The host closes the record 10 s after the playing confirmation (5 s scene plus 5 s margin): the host logs `safety limit reached` and `closed ... cause 3`, and the protection tag goes at that moment and not before. With `start`, `openingSceneDone=1` |
| 9 | Listen server | In the client window run `Awaken.Scene.SuppressPlayingReport 1`, then play the test scene for player 1 (add `start`), then set the variable back to 0 | The client plays normally. At about 5 s the host logs `end report before the playing confirmation: refused`. At 20 s it logs `start limit reached` and `closed ... cause 6`. With `start`, `openingSceneDone` stays 0 |
| 10 | Listen server | Play the test scene for the client and close that client's window mid-scene | The host logs `cause 1`. The other players are unaffected. `Awaken.Scene.Status player=1` for a rejoined player shows `inScene=0` |
| 11 | Listen server | `Awaken.Scene.Play Cinematic.Scene.Test start` for player 0, let it finish, run `Status`, then save and load. Repeat with the client closed mid-scene | `openingSceneDone=1` after the end, and still 1 after the load. With the client closed mid-scene it stays 0 |
| 12 | Listen server | Optional, needs a second scene. Copy the test scene asset, give it the tag `Cinematic.Scene.Test2` (add the tag to the config), and give one placed actor both Actor Tags. Play `Test` for player 0 and `Test2` for player 1 | The second returns `Busy` with `requestWaiting=1` and plays when the first ends (decision 10) |
| 13 | Listen server | Register a player for the group sleep (hold the sleep interaction at a bed, Time framework), then play the test scene for that player | The player no longer appears in the waiting list of `Time.SleepWaitingForGroup`. After the scene the player must register again (decision 22) |
| 14 | Listen server | Name a tag that exists in the config but has no asset, for example `Cinematic.Scene.OpeningBag` before its asset exists | `UnregisteredSceneTag` and no state changed |
| 15 | Listen server | A scene asset with an empty `levelSequence`, if the data check is bypassed | `SceneAssetUnresolved` and no state changed |

What the client must see in the two-player check: only its own scene. A scene for the host does not cut the client's view or touch its input (test 6). A scene for the client cuts only the client's view, locks only its input, and gives both back at the end (test 7). No sequence actor of another player's scene exists in the client window.

### Done when

The commands run and each logs its result. The five automated tests pass. Manual tests 1 to 11 and 13 to 15 pass offline and on a listen server with one client (test 12 when a second scene exists). The two-player check has been done and the client has been seen to behave as described above.

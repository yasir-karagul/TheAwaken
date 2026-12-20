# Audio Framework — Step-by-Step Implementation Guide

Nov 22, 2026 · @silver

Audio is not built yet: apart from a six-line placeholder component, every file in `AudioFramework/` is empty, so this guide builds the whole framework from Doc R09 in 16 steps. Each step ends with something that compiles and can be checked before the next one starts.

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `AudioSubsystemFootsteps.cpp` | A footstep is skipped when the AI tier has footsteps off, or when it is farther than `DA_AudioTuning::footstepMaxDistanceCm` (new, 3000) from the local camera. The floor comes from `CharacterMovement CurrentFloor` instead of a new trace. | FIX-21, D6 |
| `AudioSubsystem::startSound` | The "no sound spawned" refusal logs at Verbose (it is common for distant sounds). | FIX-20 (OPT-AUD-001) |
| `AudioSubsystemFootsteps.cpp` | The tier gate is `URelevanceSubsystem::areFootstepsAllowed(walker)` for any registered character (players, AI, corpses), not only AI. The local player's own steps always pass. The camera distance check (`footstepMaxDistanceCm`) is unchanged. | FIX-10 |

---

## Overview

Audio plays every sound the player hears and decides nothing in the game. Gameplay frameworks broadcast Gameplay Messages and cosmetic events; Audio listens, looks up a data row, and plays a sound. A missing, doubled or late sound never changes a result, and Audio never feeds enemy hearing (Doc B12 does that from gameplay noise events).

Five rules from Doc R09 3.1 shape every step:

- Audio listens and is never called by gameplay (Doc00 4.3).
- A sound is a tag plus a data row. No sound is chosen in code.
- Only local messages are read. A message raised on the host never reaches a client (Doc02 19.2).
- A sound that is not loaded is skipped, never waited for.
- Nothing in Audio is replicated or saved. The subsystem does not exist on a dedicated server.

### What the repository already has

The guide is written against the actual code in `TheAwaken.zip` and `Framework_v14.zip`, not only the spec. These nine findings change what you do:

| # | Finding | What this guide does |
| --- | --- | --- |
| 1 | 11 header and 3 source files under `AudioFramework/` are empty (0 bytes), plus `UAudioListenerComponent`, marked TEMPORARY | Steps 2 to 13 fill them in place, keeping the file names |
| 2 | The stub `DA_AudioMapping.h` implies a data asset, but Doc R09 3.3 says data table, and Doc02 19.8 allows a table for flat rows of tags and numbers | The mapping is a DataTable with row struct `FS_AudioMappingRow`. The stub becomes `DA_AudioTuning.h` (the numbers) |
| 3 | `UAudioOutputDeviceSubsystem` already exists in `UIHUDSettingsFramework` and its header says R09 may take it over unchanged | Leave it where it is. No step, no duplicate |
| 4 | `AAwakenPlayerController::BeginPlay` already creates the `audioListener` component on local controllers | No controller change. The component must work before a pawn exists |
| 5 | `UCosmeticEventSubsystem::resolveRadius` still uses `fallbackHearingDistance` because Doc R09 named no accessor (gap G9) | Step 6 adds `getHearingDistance()` and one line in B21 reads it |
| 6 | `FS_CosmeticEvent` has four fields and no detail tag, so a remote NPC voice line or a player cough cannot name its line or kind yet (B21-IG-4, held) | The local half is built. The remote half is a marked seam in Step 9 |
| 7 | Character and Animation (R07) is empty: no `Locomotion.StateChanged`, no climb kind tags | The footstep notify and surface lookup are built now and wired when R07 lands |
| 8 | The spec says `GetLocalShelter()`. The code has `AAwakenCharacter::getShelter()->getShelterState()` | The listener component uses the real accessor |
| 9 | The single-player pause (`ULocalUIManager::updatePause`) raises no message, so Audio cannot know about it | One proposed message, a change report to the B17 owner (Step 14) |

### The 16 steps

1. Module and project settings
2. Gameplay tags
3. Enums, structs and fail reasons
4. Data assets, tuning and the settings class
5. Sound classes and the base mix (editor content)
6. `UAudioSubsystem`: lifecycle and the request interface
7. The mix stack
8. Messages and cosmetic events become sounds
9. Voice
10. Footsteps and surfaces
11. The listener component
12. Audio zones, ambience, weather and thunder
13. Music
14. Settings, loading, pause, scenes and sleep
15. Log, commands and debug view
16. Tests

## Architecture

Audio has one hub. `UAudioSubsystem` lives on the game instance and listens to messages that other frameworks already raise. It reads its rules from data assets and sends the result to the engine's own sound classes, mixes and MetaSounds. Two things sit outside the hub because they need the local player or the level: the listener component and the placed audio zones.

&#91;embedded content: audio framework · one subsystem, data in, engine out\]

Read the picture from left to right. Messages arrive in the adapters, the sound pipeline checks the request and plays it, and the mix stack decides which mix is effective. Data flows into the hub from the right: assets say what to play, and the listener component reports what the player is standing in. Nothing flows out to other frameworks, except the one message `Audio.Music.StateChanged` that nobody has to hear.

### Who owns what

| Class or asset | Where it lives | Its one job | Step |
| --- | --- | --- | --- |
| `UAudioSubsystem` | Game instance, local only | Adapters, sound pipeline, mix stack, voice rules, ambience beds | 6 to 9, 12 |
| `UMusicDirector` | Owned by the subsystem | Picks the music state and crossfades the tracks | 13 |
| `UAudioListenerComponent` | One per local player controller | Samples shelter, danger and water; pushes the mixes that follow the player | 11 |
| `AAudioZone` | Placed in levels | Names a bed, reverb and a location for the music | 12 |
| `UAnimNotify_AwakenFootstep` | In animations | Asks the subsystem for a footstep | 10 |
| `UDA_SoundDefinition` and the four other asset types | Primary Data Assets | What a sound is, how it is played, which class it uses | 4 |
| `UDA_AudioTuning` and `UAwakenAudioSettings` | Data asset and developer setting | The numbers, and where the data assets are found | 4 |

The split follows one rule from Doc02: code decides *how*, data decides *what and how much*. If you find yourself writing a number or a sound name in C++, it belongs in one of the last two rows.

## Before you start

You need Unreal Engine 5.8, the `TheAwaken` module building cleanly, and these four things checked. None takes more than a few minutes.

1. **Name collisions.** Doc R09 asks for a collision check at implementation time. Search the engine for the names you are about to claim:

   ```bash
   grep -rnE "class [A-Z_]*API (UAudioSubsystem|AAudioZone|UAudioListenerComponent)\b" "$UE_ROOT/Engine/Source" "$UE_ROOT/Engine/Plugins"
   ```

   No output means the names are free. `UAudioListenerComponent` already compiles in the project, so only the other two can still clash.
2. **Plugins.** `GameplayMessageRouter` is already used by the project. If any sound will be a MetaSound (the ambience beds are, see Step 12), the MetaSound plugin must be enabled in `TheAwaken.uproject`. The `.uproject` was not in the zip, so confirm this yourself.
3. **The code style of Doc02 section 20.** The samples below follow it, and it is the part most often broken by copy and paste or by an editor's format-on-save (switch that off, Doc02 20.6).
4. **A test map** with a player start, flat ground, a wall and a closed room. Steps 6 to 12 are checked by walking around it.

### Code style in one table

| Rule | Write | Never |
| --- | --- | --- |
| Variables, parameters, functions | `soundTag`, `playVoice()` | `SoundTag`, `m_soundTag` |
| Booleans | `isLooping`, `hasPriority` | `bIsLooping` |
| Enum | `E_MusicState`, values `Calm`, `Combat` | `calm` as a value |
| Struct | `FS_SoundHandle` (shown as `S_SoundHandle`) | `FSoundHandle` |
| Interface | `UBPI_AudioDangerSource` and `IBPI_AudioDangerSource` | `IAudioDangerSource` |
| Tag variable | `T_Audio_Source_Combat` for `"Audio.Source.Combat"` | `TAG_Audio_...` |
| Braces | `if(isReady){` ... `}else{` ... `}` with `}` alone on its line | `if (x)` with `{` on the next line, or one-line bodies |

Names the engine defines stay as the engine writes them (Doc02 20.5): `BeginPlay`, `Initialize`, `ShouldCreateSubsystem`, `Num()`, `bIsUISound` on a sound class, and so on. A `UFUNCTION` that overrides one keeps the engine's name.

### How each step is laid out

Every step lists **Files** (full path, in the `00Enums` to `04Delegates` layout of Doc02 20.3), then the **Code**, then a **Check** you can run before moving on. Paths are relative to `Source/TheAwaken/`; a file under `Public/` has its twin under `Private/` with the same folder.

## Step-by-step implementation

### Step 1. Module and project settings

The module needs no new dependency. `TheAwaken.Build.cs` already lists `GameplayTags`, `GameplayMessageRuntime`, `DeveloperSettings`, `PhysicsCore` (the physical material for footsteps) and, privately, `AudioMixer`. Sound classes, mixes, attenuation, concurrency and `UAudioComponent` are all in `Engine`. Do not add a module you do not use.

**Do three things in the editor:**

1. Rename `Public/AudioFramework/DA_AudioMapping.h` to `DA_AudioTuning.h` (finding 2). Leave it empty for now.
2. Create the content folders under `Content/Audio/`: `Classes`, `Mix`, `Sounds`, `Voice`, `Ambience`, `Music`, `Attenuation`, `Concurrency`, `Tables`.
3. In Project Settings, Asset Manager, add five Primary Asset Types. The base class is the class you create in Step 4, so come back to this once Step 4 compiles. Doc02 19.8 requires every definition that points at sounds to be a Primary Data Asset registered here.

| Primary Asset Type | Base class | Directory |
| --- | --- | --- |
| `SoundDefinition` | `DA_SoundDefinition` | `/Game/Audio/Sounds` |
| `VoicePool` | `DA_VoicePool` | `/Game/Audio/Voice` |
| `AmbienceBed` | `DA_AmbienceBed` | `/Game/Audio/Ambience` |
| `MusicRules` | `DA_MusicRules` | `/Game/Audio/Music` |
| `AudioMix` | `DA_AudioMix` | `/Game/Audio/Mix` |

Set each to scan recursively and always cook, like the existing `CinematicScene` type.

**Check:** the project still builds and the editor opens. Nothing is visible yet.

### Step 2. Gameplay tags

Tags split in two. Tags that C++ reads by name are native, declared in code. Tags that content extends (one per sound, per voice pool, per surface) live in `Config/Tags/AudioTags.ini` so a designer adds one without a rebuild (Doc02 section 3).

**Files**

- `Public/AudioFramework/02Tags/T_AudioFramework.h`
- `Private/AudioFramework/02Tags/T_AudioFramework.cpp`
- `Config/Tags/AudioTags.ini`

**T\_AudioFramework.h**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Source tags: who owns a sound, so StopForSource can stop everything of one owner (Doc R09 3.3).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Combat);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Building);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Items);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_AI);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Checkpoint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Weather);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_World);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Voice);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_UI);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Music);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Ambience);

// The seven starting mix states (Doc R09 3.2). Code pushes these by name.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_VoiceDuck);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_Downed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_Underwater);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_Sheltered);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_Scene);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_Pause);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_Sleep);

// Messages Audio raises, local on each machine (Doc R09 5).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Voice_Started);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Voice_Ended);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Music_StateChanged);

// The one stinger that code plays by name (Step 8). The Death, Downed and Revive stingers are content tags, added when B02 exists (Step 13).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Music_Stinger_Unlock);

// Refusal reasons (Doc02 6). A failed request returns one of these, never a bare false.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_FailReason_UnregisteredSoundTag);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_FailReason_SoundAssetUnresolved);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_FailReason_VoiceLimitReached);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_FailReason_ConcurrencyLimitReached);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_FailReason_SpeakerBusy);   // PROPOSED: R09 lists four reasons. A speaker who is already speaking is refused with this one (Step 9).

namespace AudioTags{
    // Every Audio.Source.* tag above. The data check compares sound definitions against this list.
    THEAWAKEN_API const TArray<FGameplayTag>& getSourceTags();
    THEAWAKEN_API const TArray<FGameplayTag>& getMixTags();
}
```

**T\_AudioFramework.cpp** repeats each line as `UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_Combat, "Audio.Source.Combat");` and builds the two lists once:

```cpp
#include "AudioFramework/02Tags/T_AudioFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_Combat, "Audio.Source.Combat");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_Building, "Audio.Source.Building");
// ... the other nine sources, the seven mixes, the three messages, the unlock stinger (Audio.Music.Stinger.Unlock) and the five fail reasons (the fifth is Audio.FailReason.SpeakerBusy), same pattern.

const TArray<FGameplayTag>& AudioTags::getSourceTags(){
    static const TArray<FGameplayTag> tags = {
        T_Audio_Source_Combat, T_Audio_Source_Building, T_Audio_Source_Items, T_Audio_Source_AI,
        T_Audio_Source_Checkpoint, T_Audio_Source_Weather, T_Audio_Source_World, T_Audio_Source_Voice,
        T_Audio_Source_UI, T_Audio_Source_Music, T_Audio_Source_Ambience
    };
    return tags;
}
```

**AudioTags.ini** holds the starting surface set. Sounds and voice pools are added by content as they are authored:

```ini
[/Script/GameplayTags.GameplayTagsList]
GameplayTagList=(Tag="Audio.Surface.Grass")
GameplayTagList=(Tag="Audio.Surface.Dirt")
GameplayTagList=(Tag="Audio.Surface.Stone")
GameplayTagList=(Tag="Audio.Surface.Wood")
GameplayTagList=(Tag="Audio.Surface.Snow")
GameplayTagList=(Tag="Audio.Surface.Ice")
GameplayTagList=(Tag="Audio.Surface.ShallowWater")
```

The roots `Audio.Sound.*`, `Audio.Voice.*` and `Audio.Music.*` belong to R09 (Tag Registry, Index A89). Extend them; do not create a second root (Doc02 section 2). Declare no tag that another framework already declares: `Settings.Changed`, `Cosmetic.Received`, `Environment.LightningFlash`, `Loading.Finished` and `Loading.Failed` are included, not redeclared. `Audio.FailReason.SpeakerBusy` and `Audio.Music.Stinger.Unlock` are new: R09 section 4 lists four fail reasons and no stinger tag, so they go into the change report to the R09 owner (see the integration section).

**Check:** build, open Project Settings, Gameplay Tags, and confirm the `Audio` root shows the native tags and the seven surfaces.

### Step 3. Enums, structs and fail reasons

Only two enums are closed and small enough to drive code (Doc02 section 3): the music state and the voice class. Everything open-ended, such as sounds, surfaces and mix states, stays a tag. The other enums below are small closed switches: three for the data rows, one for the ambience inputs and one for the danger level of an enemy.

**Files**

- `Public/AudioFramework/00Enums/E_AudioFramework.h`
- `Public/AudioFramework/01Structs/S_AudioFramework.h`

**E\_AudioFramework.h**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_AudioFramework.generated.h"

// Doc R09 3.8. Small and closed: the music state machine switches on it.
UENUM(BlueprintType)
enum class E_MusicState : uint8{
    Menu,
    Calm,
    Tension,
    Combat,
    Scene,
    None    // entered only by a hard silence request, left on the next music-state request (Doc R09 3.8)
};

// Doc R09 3.7. Written lowest first so a higher class compares greater: Dialogue cuts Combat cuts Ambient.
UENUM(BlueprintType)
enum class E_VoicePriority : uint8{
    Ambient,
    Combat,
    Dialogue
};

// How a message row plays its sound (Doc R09 3.3, the "space" column of DT_AudioMapping).
UENUM(BlueprintType)
enum class E_AudioSpace : uint8{
    AtLocation,
    AttachedToInstigator,
    TwoD
};

// What a sound definition does with the Magnitude of a cosmetic event (Doc R09 3.3).
UENUM(BlueprintType)
enum class E_AudioMagnitudeUse : uint8{
    None,
    Volume,
    Pitch
};

// The result carried by Audio.Voice.Ended (Doc R09 3.7, item 116).
UENUM(BlueprintType)
enum class E_VoiceEndResult : uint8{
    Finished,
    Interrupted
};

// The inputs a looping ambience bed can bind to a MetaSound parameter (Doc R09 3.9, Step 12).
UENUM(BlueprintType)
enum class E_AmbienceInput : uint8{
    Phase,
    Season,
    WeatherType,
    WeatherStrength,
    Wind,
    Shelter,
    WaterCloseness
};

// What one enemy reports to the danger estimate (Doc B12 3.11a replicates it per enemy, Step 11).
UENUM(BlueprintType)
enum class E_AudioDangerLevel : uint8{
    Idle,
    Aware,
    Fighting
};
```

**S\_AudioFramework.h** (the reflected types first, then the plain structs; every struct of the framework is in this file, Doc02 20.3)

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "AudioFramework/00Enums/E_AudioFramework.h"
#include "S_AudioFramework.generated.h"

class AActor;
class UAudioComponent;
class UPhysicalMaterial;
class USoundBase;

// An id and a weak pointer to the playing sound (Doc R09 4). id 0 is invalid.
USTRUCT(BlueprintType)
struct FS_SoundHandle{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    int32 id = 0;

    UPROPERTY(BlueprintReadOnly)
    TWeakObjectPtr<UAudioComponent> component;

    bool isValid() const{
        return id != 0;
    }
};

// What every request returns: the handle, or the reason it failed (Doc02 6). On a machine with no audio output
// or on a dedicated server the handle is invalid and failReason stays empty, because nothing went wrong.
USTRUCT(BlueprintType)
struct FS_AudioResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FS_SoundHandle handle;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag failReason;
};

// One row of DT_AudioMapping: a message becomes a sound (Doc R09 3.4). The row name is free.
USTRUCT(BlueprintType)
struct FS_AudioMappingRow : public FTableRowBase{
    GENERATED_BODY()

    // The message channel, for example Cosmetic.Received or Weather.Changed. Server-only channels are refused by the data check.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag sourceMessageTag;

    // For Cosmetic.Received this is the event tag (Cosmetic.Event.Combat.Hit). Otherwise it is the payload tag the adapter reports, or empty.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag payloadTag;

    // The payload value filter: the adapter reports one number (a tier, a magnitude). The row matches inside this range.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float minValue = -1000000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float maxValue = 1000000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(Categories="Audio.Sound"))
    FGameplayTag soundTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(Categories="Audio.Source"))
    FGameplayTag sourceTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_AudioSpace space = E_AudioSpace::AtLocation;

    // A limit of plays per second for this row. 0 means no limit.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0"))
    int32 maxPerSecond = 0;
};

// The messages Audio itself raises, one struct per channel as the project does (Doc B06 decision D10).
USTRUCT(BlueprintType)
struct FS_AudioVoiceStartedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    TWeakObjectPtr<AActor> speaker;

    UPROPERTY(BlueprintReadOnly)
    FName textKey;

    UPROPERTY(BlueprintReadOnly)
    float durationSeconds = 0.0f;
};

USTRUCT(BlueprintType)
struct FS_AudioVoiceEndedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    TWeakObjectPtr<AActor> speaker;

    UPROPERTY(BlueprintReadOnly)
    FName textKey;

    UPROPERTY(BlueprintReadOnly)
    E_VoiceEndResult result = E_VoiceEndResult::Finished;
};

USTRUCT(BlueprintType)
struct FS_AudioMusicStateMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_MusicState oldState = E_MusicState::Menu;

    UPROPERTY(BlueprintReadOnly)
    E_MusicState newState = E_MusicState::Menu;
};

// Not reflected. What a message adapter (Step 8) hands to the one mapping function.
struct FS_AudioMessageContext{
    FGameplayTag channel;
    FGameplayTag payloadTag;
    float value = 0.0f;
    bool hasLocation = false;
    FVector location = FVector::ZeroVector;
    TWeakObjectPtr<AActor> instigator;
    float magnitude = 0.0f;
};

// Not reflected. One enemy as the danger estimate sees it (Step 11).
struct FS_DangerSample{
    E_AudioDangerLevel level = E_AudioDangerLevel::Idle;
    float weight = 0.0f;
    float distance = 0.0f;
};

// Not reflected. One voice for the drop rule (Step 9). The new voice is the last entry of the list.
struct FS_VoiceCandidate{
    E_VoicePriority priority = E_VoicePriority::Ambient;
    float distance = 0.0f;       // from the listener
    double startTime = 0.0;      // the new voice carries the newest time
};

// Not reflected. What the music decision reads (Step 13).
struct FS_MusicInput{
    bool isSceneActive = false;
    bool isInMenu = false;
    bool isInWorld = false;
    bool isSilenceHeld = false;
    float danger = 0.0f;
    bool isTensionLocation = false;
    E_MusicState current = E_MusicState::None;
    double secondsInCurrent = 0.0;
};

// One line of a voice pool (Step 4, Doc R09 3.3).
USTRUCT(BlueprintType)
struct FS_VoiceLine{
    GENERATED_BODY()

    // The default voice. Empty means a text-only line.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundBase> sound;

    // The key of the subtitle text in Doc R10.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName textKey;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName speakerLabel;

    // A voice per culture, used instead of sound when ULocalizationService::hasVoice(culture) is true (Step 9).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TMap<FName, TSoftObjectPtr<USoundBase>> soundByCulture;
};

// One entry of DA_SurfaceMap (Step 10): a physical material turned into an Audio.Surface.* tag.
USTRUCT(BlueprintType)
struct FS_SurfaceEntry{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TSoftObjectPtr<UPhysicalMaterial> material;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(Categories="Audio.Surface"))
    FGameplayTag surfaceTag;

    // True for ground that snow covers (grass, dirt, stone). A wood floor of a building piece is false, so it keeps its sound (Doc R09 3.6).
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool isCoveredBySnow = false;
};
```

**Check:** build. In the editor, create a Data Table from `S_AudioMappingRow` and save it as `Content/Audio/Tables/DT_AudioMapping`. Leave it empty.

### Step 4. Data assets, tuning and the settings class

Every number in Audio is data (project standing rule). Content lives in five Primary Data Assets, the numbers in one tuning asset, and one `UDeveloperSettings` class tells the code where all of it is, the same way `UCombatSettings` does for Combat.

**Files**

- `Public/AudioFramework/DA_SoundDefinition.h`, `DA_VoicePool.h`, `DA_AmbienceBed.h`, `DA_MusicRules.h`, `DA_AudioMix.h` (the stubs)
- `Public/AudioFramework/DA_AudioTuning.h` (the renamed stub from Step 1)
- `Public/AudioFramework/AwakenAudioSettings.h` (new, not in Doc R09 section 9)
- the five `.cpp` twins under `Private/AudioFramework/`, each holding `makeAssetId`, `GetPrimaryAssetId` and `IsDataValid`

**DA\_SoundDefinition.h** is the pattern the other four copy. It is `UDA_CinematicScene` with different fields:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "AudioFramework/00Enums/E_AudioFramework.h"
#include "DA_SoundDefinition.generated.h"

class USoundBase;
class USoundClass;
class USoundAttenuation;
class USoundConcurrency;

// One per Audio.Sound tag (Doc R09 3.3). Runtime state is never stored here (Doc02 12).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_SoundDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    // The key. The primary asset name is this tag's string, so the asset file name does not matter.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Categories="Audio.Sound"))
    FGameplayTag soundTag;

    // One entry is the sound. Several are a random pick that avoids the last one played. A MetaSound is a USoundBase too.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<TSoftObjectPtr<USoundBase>> sounds;

    // The bus. In this project a bus is a sound class (Step 5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundClass> soundClass;

    // Near, Medium or Far preset (Doc R09 3.5). Empty means a 2D sound.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundAttenuation> attenuation;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundConcurrency> concurrency;

    // Orders sounds when the engine voice limit is reached (Doc R09 3.11). Higher wins.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0"))
    float priority = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FVector2D pitchRange = FVector2D(1.0, 1.0);

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FVector2D volumeRange = FVector2D(1.0, 1.0);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", Units="s"))
    float cooldownSeconds = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool isLooping = false;

    // What the Magnitude of a cosmetic event does. magnitudeOutput.X is the value at magnitude 0, .Y at magnitude 1.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_AudioMagnitudeUse magnitudeUse = E_AudioMagnitudeUse::None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(EditCondition="magnitudeUse != E_AudioMagnitudeUse::None"))
    FVector2D magnitudeOutput = FVector2D(0.5, 1.0);

    // True for sets used all the time (footsteps, hits, UI): loaded at start. Area sets load with the area (Doc R09 3.11).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool preload = false;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
    static FPrimaryAssetId makeAssetId(const FGameplayTag& tag);

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
```

`makeAssetId` returns `FPrimaryAssetId(FPrimaryAssetType("SoundDefinition"), tag.GetTagName())`, exactly like `UDA_CinematicScene::makeAssetId`. `IsDataValid` fails, with a message each, when: the tag is not under `Audio.Sound.`; `sounds` is empty or has a null entry; `soundClass` is empty; `volumeRange` or `pitchRange` has X above Y or a value at or below 0; `cooldownSeconds` is negative; or `attenuation` is empty on a sound that names a concurrency group. Doc02 19.8 requires this check to fail the build.

**The other four**, field by field:

| Class | Primary type | Fields (all data) | Validator fails when |
| --- | --- | --- | --- |
| `UDA_VoicePool` | `VoicePool` | `voiceTag` (`Audio.Voice`); `lines`, each `FS_VoiceLine` (Step 3): `sound`, `textKey` (R10), `speakerLabel`, `soundByCulture` (`TMap<FName, TSoftObjectPtr<USoundBase>>`) | `lines` is empty; a line has neither sound nor text key |
| `UDA_AmbienceBed` | `AmbienceBed` | `bedTag`; `loop` (a looping MetaSound); `bindings`, each an `E_AmbienceInput` (Phase, Season, WeatherType, WeatherStrength, Wind, Shelter, WaterCloseness) and a MetaSound parameter name; `blendSeconds` | `loop` is empty; two bindings share a parameter name |
| `UDA_MusicRules` | `MusicRules` | `rules`, each: `state` (`E_MusicState`), optional phase, season, weather and location tags, `track`, `crossfadeSeconds`; one default rule per state; per state `minHoldSeconds`; the danger thresholds `tensionEnter`, `tensionExit`, `combatEnter`, `combatExit`; `tensionLocations` (location tags that count as Tension); `stingers`, each a tag, a sound and a `duckSeconds` | a state has no default rule; `crossfadeSeconds` is 0 or less; `minHoldSeconds` is below 0; an exit threshold is above its enter threshold |
| `UDA_AudioMix` | `AudioMix` | `mixTag` (`Audio.Mix`); `soundMix` (an engine `USoundMix`, which carries its own fade times); `priority` | the tag is not one of `AudioTags::getMixTags()`; `soundMix` is empty |

Put one helper on the voice pool for the Dialogue validator (Doc R11, Doc R09 3.7): `static bool hasExactlyOneLine(const FGameplayTag& voiceTag)`. A dialogue node whose pool has more than one line is a validator error there, not here.

**DA\_AudioTuning.h** holds the numbers. Every default below is a placeholder, not a designer decision (Doc R09 section 3: numbers are data):

| Field | Meaning | Doc R09 |
| --- | --- | --- |
| `hearingDistance` | The one distance at which a conversation line or a body sound is heard. Read by B21 (Step 6) | 3.7 |
| `maxVoices` | Simultaneous voices. The first value to lower on a weak PC | 3.7, 3.11 |
| `occlusionRadius` | Occlusion is only evaluated inside this radius of the player | 3.5 |
| `mixReleaseDelaySeconds` | Delay before temporary mixes are released on a world change | Index A87, item 117 |
| `dangerRadius`, `dangerWeights`, `dangerEnter`, `dangerExit`, `dangerHoldSeconds` | The danger estimate and its hysteresis | 3.8 |
| `musicSampleSeconds`, `stingerDuckSeconds` | How often the music director re-evaluates, and the brief duck of the current layer under a stinger. The hold times and thresholds of the music states are in `DA_MusicRules` (Step 13) | 3.8 |
| `thunderSpeed`, `weatherBlendSeconds`, `zoneBlendSeconds` | Thunder delay, weather bed blend (about 30 s to match B21 B.3), zone blend | 3.9, 3.10 |
| `footstepTraceLength`, `snowLevelThreshold` | The downward trace and the snow level above which snow is used | 3.6 |
| `listenerSampleSeconds`, `shelteredEnter`, `shelteredExit` | The period of the listener sampler (a placeholder of 0.5 s) and the two shelter values that push and pop the Sheltered mix | 3.5 |
| `fullScore`, `awareFactor` | The danger estimate: the weighted sum that counts as 1, and how much an Aware enemy weighs next to a Fighting one | 3.8 |
| `thunderSoundTag`, `weatherBeds` | The sound tag thunder plays, and the map from weather type to ambience bed (`TMap<E_WeatherType, TSoftObjectPtr<UDA_AmbienceBed>>`) | 3.10 |
| `textOnlyLineSeconds` | How long a line with a text key and no sound lasts (Step 9, proposed) | 3.7 |
| `coverGateTimeoutSeconds`, `coverExemptSources` | The loading-cover gate: its safety timeout, and the sources that still play under the cover (UI and Music) (Step 14, proposed) | 3.13 |
| soft pointers | `mappingTable`, `footstepTable`, `surfaceMap`, `musicRules`, the six sound classes and the base mix of Step 5 |  |

**AwakenAudioSettings.h** (Project Settings, Game, Awaken Audio). It copies `UCombatSettings`, with one soft pointer, so the asset can move without a code change:

```cpp
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Audio"))
class THEAWAKEN_API UAwakenAudioSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    static const UAwakenAudioSettings* get(){
        return GetDefault<UAwakenAudioSettings>();
    }

    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TSoftObjectPtr<UDA_AudioTuning> tuning;
};
```

The subsystem loads `tuning` once in `Initialize` and keeps a hard pointer, as `UCinematicSubsystem` does for scenes.

**Check:** build. In the editor create one asset of each class, point Project Settings at the tuning asset, and run Tools, Data Validation. An empty `DA_SoundDefinition` must fail with your messages. Now return to Step 1 and register the five Primary Asset Types.

### Step 5. Sound classes and the base mix (editor content)

Doc R09 leaves the choice of bus technology to the implementer (section 8, last bullet). This guide uses **Sound Classes and Sound Mixes**, because they are in the engine already, need no plugin, are cheap on a weak PC (Doc R09 3.11) and have a push and pop API. The alternative, the Audio Modulation plugin, adds a plugin and per-sound modulation setup for no feature Audio needs. A sound class is the "bus" of the spec everywhere in this guide.

This step is editor work only, no code.

**Sound classes** in `Content/Audio/Classes`:

| Asset | Parent | Notes | Slider (Doc B17) |
| --- | --- | --- | --- |
| `SC_Master` | none | Root. Every other class is its child | Master |
| `SC_Music` | `SC_Master` | Tick "Is Music" | Music |
| `SC_Effects` | `SC_Master` | World sounds: hits, tools, building, footsteps, animals | Effects |
| `SC_Voice` | `SC_Master` | NPC and player voice lines, barks, dialogue | Voice |
| `SC_Ambience` | `SC_Master` | Beds and weather loops | Ambient |
| `SC_UI` | `SC_Effects` | Child of Effects, so the Effects slider moves it (designer-approved, item 81). Tick "Is UI Sound" so UI sounds still play while single-player pause has paused the world | Effects |

In Project Settings, Audio, set **Default Sound Class** to `SC_Effects`, so a sound with no class is never unrouted. The property names above are the editor's labels in 5.x; check them against the 5.8 sound class panel.

**Sound mixes** in `Content/Audio/Mix`. Each adjusts classes by volume, pitch and low-pass frequency. The fade times are properties of the mix asset itself, so set them there:

| Asset | Used by | Adjusts |
| --- | --- | --- |
| `SM_UserVolumes` | The five sliders (Step 14) | Empty at rest. Code writes class overrides into it |
| `SM_VoiceDuck` | A dialogue or combat line | Music and Ambience volume down a little |
| `SM_Downed` | Local player Downed | Master low-pass, Effects and Ambience down. The heartbeat bed is a looping sound played by Step 8, not part of the mix |
| `SM_Underwater` | Local player diving | Strong low-pass on Effects and Ambience, Ambience air bed down |
| `SM_Sheltered` | Shelter value high | Weather beds muffled (low-pass), rain and wind down |
| `SM_Scene` | A cinematic plays | Music and Ambience down so the scene's own sound is clear |
| `SM_Pause` | Single-player pause | Music down low. UI class untouched. The world sounds are held by the engine's own pause, which spares only sound classes ticked "Is UI Sound" (confirm in the Step 14 check) |
| `SM_Sleep` | The group sleep fade | Master to zero |

Then create one `DA_AudioMix` asset per row above, named `DA_Mix_<State>`, set its tag, point it at the matching sound mix and give it a priority. Starting priorities (placeholders, the designer decides): Sleep 100, Scene 80, Pause 70, Downed 60, Underwater 50, Sheltered 20, VoiceDuck 10. Start each mix asset at a Fade In Time of 0.3 s and a Fade Out Time of 0.5 s.

**Attenuation presets** in `Content/Audio/Attenuation` (Doc R09 3.5): `ATT_Near` (footsteps, tools), `ATT_Medium` (hits, voices), `ATT_Far` (storms, collapses). Switch **Enable Occlusion** on in Near and Medium only, with a line trace. Occlusion is evaluated by the engine only for sounds inside its own range, and Step 4's `occlusionRadius` is the number you keep in step with the preset's falloff end, so the cost stays low.

**Concurrency groups** in `Content/Audio/Concurrency` (Doc R09 3.11): `CON_Footsteps`, `CON_Hits`, `CON_Voices`, `CON_AmbienceOneShots`. Set **Max Count** from the worst case, eight players in one place, and a **Resolution Rule** per group: stop quietest for footsteps and hits, prevent new for voices, stop oldest for ambience one-shots. The numbers are data and are tuned in the grey-box test.

**Check:** play any test sound from the content browser with `SC_Effects` assigned. In the editor, call Push Sound Mix Modifier with `SM_Downed` from the level Blueprint and confirm the sound muffles. If the sound does not change, the sound's class is not a child of the class the mix adjusts.

### Step 6. `UAudioSubsystem`: lifecycle and the request interface

This is the heart of the framework: a `UGameInstanceSubsystem`, local to every machine, that must exist in the Main Menu before any world (the menu has music, Doc R09 2). It is never created on a dedicated server.

**Files**

- `Public/AudioFramework/AudioSubsystem.h` and `Private/AudioFramework/AudioSubsystem.cpp` (the stubs)
- `Public/AudioFramework/DA_AudioTuning.h` gains the static `get()` below

**AudioSubsystem.h**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "Engine/StreamableManager.h"
#include "AudioFramework/00Enums/E_AudioFramework.h"
#include "AudioFramework/01Structs/S_AudioFramework.h"
#include "AudioSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenAudio, Log, All);   // Doc B22 3.6

class UAudioComponent;
class UDA_AudioTuning;
class UDA_SoundDefinition;
class USoundBase;
class USoundAttenuation;
class USoundConcurrency;
class UAudioListenerComponent;   // Step 11
class UMusicDirector;            // Step 13

// Everything the player hears (Doc R09). Local on every machine. Never created on a dedicated server.
// It plays sound and decides nothing: a failed request changes no result.
UCLASS()
class THEAWAKEN_API UAudioSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()
public:
    static UAudioSubsystem* get(const UObject* worldContext);   // null on a dedicated server: callers check it

    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    // ---- The request interface (Doc R09 3.3) ----
    // Command. A 3D sound at a point.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    FS_AudioResult playSoundAtLocation(FGameplayTag soundTag, FVector location, FGameplayTag sourceTag, float magnitude = 0.0f);

    // Command. A 3D sound that follows an actor.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    FS_AudioResult playSoundAttached(FGameplayTag soundTag, AActor* actor, FName socket, FGameplayTag sourceTag, float magnitude = 0.0f);

    // Command. A non-spatial sound: UI, a stinger.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    FS_AudioResult play2D(FGameplayTag soundTag, FGameplayTag sourceTag);

    // Command. Step 9.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    FS_AudioResult playVoice(FGameplayTag voiceTag, AActor* speaker, E_VoicePriority priority);

    // Commands.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    void stopSound(const FS_SoundHandle& handle);

    UFUNCTION(BlueprintCallable, Category = "Audio")
    void stopForSource(FGameplayTag sourceTag);

    // Commands. Step 7.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    FS_SoundHandle pushMix(FGameplayTag mixTag);

    UFUNCTION(BlueprintCallable, Category = "Audio")
    void popMix(const FS_SoundHandle& handle);

    // Query.
    UFUNCTION(BlueprintPure, Category = "Audio")
    bool isSoundActive(const FS_SoundHandle& handle) const;

private:
    struct FS_ActiveSound{
        int32 id = 0;
        FGameplayTag sourceTag;
        FGameplayTag soundTag;
        TWeakObjectPtr<UAudioComponent> component;
    };

    FString roleName() const;   // "Host", "Client" or "Offline" for log lines (Doc B22 3.6)
    const UDA_SoundDefinition* resolveDefinition(const FGameplayTag& soundTag, FGameplayTag& failReason);
    FS_AudioResult startSound(const FGameplayTag& soundTag, const FGameplayTag& sourceTag, float magnitude, TFunctionRef<UAudioComponent*(USoundBase*, float, float, USoundAttenuation*, USoundConcurrency*)> spawn);
    bool isOnCooldown(const UDA_SoundDefinition& definition);
    USoundBase* pickSound(const UDA_SoundDefinition& definition);
    void rememberSound(int32 id, UAudioComponent* component, const FGameplayTag& sourceTag, const FGameplayTag& soundTag);
    void onAudioFinished(UAudioComponent* component);
    void startPreload();

    UPROPERTY()
    TObjectPtr<const UDA_AudioTuning> tuning;

    UPROPERTY()
    TMap<FGameplayTag, TObjectPtr<UDA_SoundDefinition>> definitionCache;

    TMap<int32, FS_ActiveSound> activeSounds;
    TMap<FGameplayTag, double> lastPlayedTime;     // real time, for cooldowns
    TMap<FGameplayTag, int32> lastPickedIndex;     // so a random pick avoids the last one
    TArray<TSharedPtr<FStreamableHandle>> preloadHandles;
    int32 nextHandleId = 1;
};
```

**Lifecycle (AudioSubsystem.cpp).** A game-instance subsystem has no world, so the test is on the process and on the game instance. The process test (`IsRunningDedicatedServer()`, as the Localization and Loading Screen subsystems use it) is false for a "Play as dedicated server" session inside the editor, so the game instance is asked too. Confirm `UGameInstance::IsDedicatedServerInstance()` in the 5.8 header:

```cpp
bool UAudioSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    // Doc R09 2: never on a dedicated server, and not in a commandlet (cooking, data validation).
    if(IsRunningDedicatedServer() || IsRunningCommandlet()){
        return false;
    }
    // A dedicated-server session inside the editor is not a dedicated-server process, so ask the game instance as well.
    const UGameInstance* gameInstance = Cast<UGameInstance>(outer);
    return gameInstance == nullptr || !gameInstance->IsDedicatedServerInstance();
}

void UAudioSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<UGameplayMessageSubsystem>();
    tuning = UDA_AudioTuning::get();
    if(tuning == nullptr){
        UE_LOG(LogAwakenAudio, Warning, TEXT("[%s] No tuning asset: set Project Settings, Awaken Audio"), *roleName());
    }
    startPreload();
    // Steps 7 to 14 add their listeners and state here, in this order.
}

void UAudioSubsystem::Deinitialize(){
    stopForSource(FGameplayTag());   // an empty tag stops everything (see stopForSource)
    Super::Deinitialize();
}
```

`get()` goes through the game instance, so it works from any object that has a world:

```cpp
UAudioSubsystem* UAudioSubsystem::get(const UObject* worldContext){
    const UWorld* world = GEngine != nullptr ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UAudioSubsystem>() : nullptr;
}
```

**The tuning asset has to be readable without the subsystem**, because the cosmetic channel runs on the host, and a future dedicated server has no `UAudioSubsystem` but must still know the hearing distance. Add this to `UDA_AudioTuning`:

```cpp
const UDA_AudioTuning* UDA_AudioTuning::get(){
    return UAwakenAudioSettings::get()->tuning.LoadSynchronous();
}
```

Then close gap G9 with the one-line change in B21. In `CosmeticEventSubsystem.cpp`, `resolveRadius`:

```cpp
float UCosmeticEventSubsystem::resolveRadius(const FS_CosmeticEventRule& rule) const{
    if(rule.readsHearingDistance){
        // The one hearing distance is owned by Doc R09 (UDA_AudioTuning).
        const UDA_AudioTuning* audioTuning = UDA_AudioTuning::get();
        if(audioTuning != nullptr){
            return audioTuning->hearingDistance;
        }
        return settings ? settings->fallbackHearingDistance : rule.relevanceRadius;
    }
    return rule.relevanceRadius;
}
```

Send a change report to the B21 owner for this edit (Doc02 section 10): it touches another framework's file.

**The request path.** All three play functions share one function, `startSound`, so the checks run once and in one order. This follows Doc02 6: validate everything first, change state last, and the first failure wins.

```cpp
FS_AudioResult UAudioSubsystem::startSound(const FGameplayTag& soundTag, const FGameplayTag& sourceTag, float magnitude, TFunctionRef<UAudioComponent*(USoundBase*, float, float, USoundAttenuation*, USoundConcurrency*)> spawn){
    FS_AudioResult result;
    // 1. No output device: an invalid handle at once, and not an error (Doc R09 3.3).
    if(GEngine == nullptr || GEngine->GetMainAudioDeviceRaw() == nullptr){
        return result;
    }
    // 1b. The loading-cover gate (Step 14, item 6): a quiet skip for every source that is not exempt.
    if(isCoverGateActive && !isCoverExempt(sourceTag)){
        return result;
    }
    // 2. The tag must have a definition.
    const UDA_SoundDefinition* definition = resolveDefinition(soundTag, result.failReason);
    if(definition == nullptr){
        return result;
    }
    // 3. Cooldown: a quiet skip, not an error.
    if(isOnCooldown(*definition)){
        return result;
    }
    // 4. The sound, its attenuation and its concurrency group must be loaded (pickSound). A sound that is not ready is skipped, never waited for (Doc R09 3.1).
    USoundBase* sound = pickSound(*definition);
    if(sound == nullptr){
        result.failReason = T_Audio_FailReason_SoundAssetUnresolved;
        return result;
    }
    float volume = FMath::FRandRange(definition->volumeRange.X, definition->volumeRange.Y);
    float pitch = FMath::FRandRange(definition->pitchRange.X, definition->pitchRange.Y);
    if(definition->magnitudeUse != E_AudioMagnitudeUse::None){
        const float mapped = FMath::Lerp(definition->magnitudeOutput.X, definition->magnitudeOutput.Y, FMath::Clamp(magnitude, 0.0f, 1.0f));
        if(definition->magnitudeUse == E_AudioMagnitudeUse::Volume){
            volume *= mapped;
        }else{
            pitch *= mapped;
        }
    }
    // 5. Spawn. The engine's concurrency group may refuse it, and then spawn returns null.
    UAudioComponent* component = spawn(sound, volume, pitch, definition->attenuation.Get(), definition->concurrency.Get());
    if(component == nullptr){
        result.failReason = T_Audio_FailReason_ConcurrencyLimitReached;
        return result;
    }
    // 6. State changes last.
    result.handle.id = nextHandleId++;
    result.handle.component = component;
    rememberSound(result.handle.id, component, sourceTag, soundTag);
    return result;
}
```

`playSoundAtLocation` is a thin wrapper that passes a lambda calling `UGameplayStatics::SpawnSoundAtLocation(world, sound, location, FRotator::ZeroRotator, volume, pitch, 0.0f, attenuation, concurrency, true)`. `playSoundAttached` does the same with `SpawnSoundAttached` on the actor's root or the named socket, and falls back to `playSoundAtLocation` at the actor's last known position when the actor is not loaded (B21 A.5). `play2D` uses `SpawnSound2D`.

The other pieces are short:

- `resolveDefinition` copies `UCinematicSubsystem::resolveScene`: cache by tag, otherwise `UAssetManager::Get().GetPrimaryAssetPath(UDA_SoundDefinition::makeAssetId(soundTag))`, returning `T_Audio_FailReason_UnregisteredSoundTag` when the path is invalid and `T_Audio_FailReason_SoundAssetUnresolved` when the asset does not load or has no sounds.
- `pickSound` takes a loaded entry when there is one (with several it picks randomly and avoids `lastPickedIndex`). The definition's `attenuation` and `concurrency` are soft pointers too, and `Get()` on a soft pointer is null until the asset is in memory, so a sound is used only when all three are loaded. Otherwise `pickSound` starts `UAssetManager::GetStreamableManager().RequestAsyncLoad` for the entries, the attenuation and the concurrency group together and returns `nullptr`. Without this a sound could play with no concurrency group, and the eight-player limit of Step 5 would not hold.
- `isOnCooldown` compares `FPlatformTime::Seconds()` with `lastPlayedTime` (real time, Doc02 19.4, because a short gameplay timer uses real time; the platform clock needs no world, and at boot or in the menu there may be none).
- `rememberSound` stores the entry and binds `component->OnAudioFinishedNative.AddUObject(this, &UAudioSubsystem::onAudioFinished)`, which erases it. Confirm the delegate name in the 5.8 header.
- `stopSound` finds the entry by id and calls `component->Stop()`. `stopForSource` loops the map and stops every entry whose `sourceTag` matches, or all of them when the tag passed is empty. `isSoundActive` is true while the component is valid and `IsPlaying()`.
- `startPreload` asks the Asset Manager for every `SoundDefinition` id whose `preload` is true and, once those are in memory, requests their sounds, attenuations and concurrency groups in a second request. It holds the `FStreamableHandle`s in `preloadHandles`. It does not block start-up.

**One more validator rule for Step 4.** `UDA_SoundDefinition::IsDataValid` must also load the first sound and fail when `sound->GetSoundClass()` is not the definition's `soundClass`. The bus is set on the sound asset, and the definition only names it, so a mismatch means the sound goes through the wrong slider.

**Check:** write one definition, `Audio.Sound.Test.Beep`, point it at any short sound, and run this from the console in PIE. Add a temporary `Exec` function or use the dev command of Step 15 once it exists:

- a valid tag returns a handle with `id` above 0 and you hear the sound;
- `Audio.Sound.Nothing` returns `Audio.FailReason.UnregisteredSoundTag` and plays nothing;
- calling it twice inside the cooldown plays once;
- starting PIE as a dedicated server (or a `-server` launch) logs no `UAudioSubsystem` and no crash.

### Step 7. The mix stack

A mix state is pushed with a handle and popped with that handle, so two can overlap (Doc R09 3.2). The engine can push several sound mixes at once, but it does not know our priority rule: the higher priority wins a conflict, and on equal priority the state that started later wins (designer-approved, Index A108, S6-F25). So the subsystem keeps its own list, decides the order, and only then talks to the engine.

**Files**

- `Public/AudioFramework/AudioSubsystem.h` and `Private/AudioFramework/AudioSubsystem.cpp` (the stubs, extended)

**Add to the header.** The comparison is a public static so a tier 1 test can call it with no world (Step 16):

```cpp
public:
    // Doc R09 3.2. The higher priority wins. On equal priority the later start wins (Index A108, S6-F25).
    static bool outranks(int32 priorityA, int64 orderA, int32 priorityB, int64 orderB);

private:
    struct FS_ActiveMix{
        int32 id = 0;
        FGameplayTag mixTag;
        int32 priority = 0;
        int64 startOrder = 0;
        TWeakObjectPtr<USoundMix> soundMix;
    };

    const UDA_AudioMix* resolveMix(const FGameplayTag& mixTag);
    void applyMixes();
    void releaseAllMixes();

    UPROPERTY()
    TMap<FGameplayTag, TObjectPtr<UDA_AudioMix>> mixCache;

    TArray<FS_ActiveMix> activeMixes;
    TArray<TWeakObjectPtr<USoundMix>> appliedMixes;   // what the engine has right now
    int64 nextMixOrder = 1;
```

**The three functions**

```cpp
bool UAudioSubsystem::outranks(int32 priorityA, int64 orderA, int32 priorityB, int64 orderB){
    if(priorityA != priorityB){
        return priorityA > priorityB;
    }
    return orderA > orderB;
}

FS_SoundHandle UAudioSubsystem::pushMix(FGameplayTag mixTag){
    FS_SoundHandle handle;
    const UDA_AudioMix* definition = resolveMix(mixTag);
    if(definition == nullptr){
        UE_LOG(LogAwakenAudio, Warning, TEXT("[%s] pushMix: no mix for %s"), *roleName(), *mixTag.ToString());
        return handle;
    }
    FS_ActiveMix entry;
    entry.id = nextHandleId++;
    entry.mixTag = mixTag;
    entry.priority = definition->priority;
    entry.startOrder = nextMixOrder++;
    entry.soundMix = definition->soundMix.LoadSynchronous();   // a mix is small and the player is waiting for the muffle
    activeMixes.Add(entry);
    handle.id = entry.id;
    applyMixes();
    return handle;
}

void UAudioSubsystem::popMix(const FS_SoundHandle& handle){
    const int32 removed = activeMixes.RemoveAll([&handle](const FS_ActiveMix& entry){
        return entry.id == handle.id;
    });
    if(removed > 0){
        applyMixes();
    }
}
```

`applyMixes` is the one place that touches the engine. It pops what is applied and pushes every active mix again from the lowest rank to the highest, so the winner goes in last:

```cpp
void UAudioSubsystem::applyMixes(){
    UWorld* world = GetGameInstance() != nullptr ? GetGameInstance()->GetWorld() : nullptr;
    if(world == nullptr){
        return;   // no world yet (boot): the mix stays in activeMixes, and the world hook below calls applyMixes() again
    }
    TArray<FS_ActiveMix> ordered = activeMixes;
    ordered.Sort([](const FS_ActiveMix& left, const FS_ActiveMix& right){
        return outranks(right.priority, right.startOrder, left.priority, left.startOrder);   // lowest rank first
    });
    for(const TWeakObjectPtr<USoundMix>& applied : appliedMixes){
        if(applied.IsValid()){
            UGameplayStatics::PopSoundMixModifier(world, applied.Get());
        }
    }
    appliedMixes.Reset();
    for(const FS_ActiveMix& entry : ordered){
        if(entry.soundMix.IsValid()){
            UGameplayStatics::PushSoundMixModifier(world, entry.soundMix.Get());
            appliedMixes.Add(entry.soundMix);
        }
    }
}
```

**Release on a world change** (Doc R09, amendment of Index A87). Temporary mixes are all released when the world changes: menu to game, Start Again, a load. In `Initialize` register for `T_GameFlow_LoadStarted` (payload `FS_GameFlowLoadStartedMessage`) and also bind `FWorldDelegates::OnWorldCleanup` as a safety net for a travel that did not pass through Game Flow. Both call `releaseAllMixes()`, which clears `activeMixes` and calls `applyMixes()`. The release is delayed by `tuning->mixReleaseDelaySeconds` through `GetGameInstance()->GetTimerManager()`, so the Voice Duck of Step 9 does not flutter between two lines. The things that produce a state, such as the listener component for Downed, push it again when they are true in the new world (Step 11). Also bind `FWorldDelegates::OnPostWorldInitialization` in `Initialize` (a game world only, unbound in `Deinitialize`). It calls `applyMixes()` again, for mixes pushed before any world existed, and applies the user volumes when they are pending (Step 14, item 1).

**Verify at test time (Index A87, item 117).** Three things depend on engine behaviour that this guide could not check against the 5.8 source:

1. Whether the engine lets the mix pushed last win when two mixes adjust the same class. Test with `Pause` (low priority adjustments on Music) and `Scene` (higher) both on, and measure the Music volume. If the engine multiplies the two instead of letting the last win, replace the push loop with a single runtime mix: build one `USoundMix` from the winning adjustment per class (resolved by `outranks`), push only that one, and keep everything else in this step unchanged.
2. Whether popping and pushing inside one frame produces a click. If it does, push the new set first and pop the old one second.
3. Whether re-pushing a mix that is already on restarts its fade. `applyMixes` pops and pushes every active mix on each change, so with Sheltered on, pushing Voice Duck might make the Sheltered muffle dip and come back. Listen for it with the dev command of Step 15. If it dips, change `applyMixes` to pop only the mixes that left the set and push only the ones that joined, and then check item 1 again.

**Check:** this is covered in Step 16 as a tier 1 test for `outranks` and a tier 2 test for the first verification and listening tests for the other two. Until then, push `Audio.Mix.Downed` and `Audio.Mix.Scene` from the dev command of Step 15 and listen to both.

### Step 8. Messages and cosmetic events become sounds

This step makes the rule "a new sound is a data row, never new code" true (Doc R09 3.4). Every sound has one of three origins: a local message, a cosmetic event, or an animation notify (Step 10). The first two end in the same function and the same table.

A Gameplay Message listener is typed by its payload struct, so there is no way to listen to "any message". Each channel therefore needs one small **adapter** that turns its payload into a neutral `FS_AudioMessageContext` (Step 3). The adapter is code, about eight lines, written once per channel. The *sound* for that channel is data, written as often as designers like.

**Files**

- `Public/AudioFramework/AudioSubsystem.h` and `Private/AudioFramework/AudioSubsystem.cpp` (extended)
- `Content/Audio/Tables/DT_AudioMapping` (from Step 3)

**Add to the header**

```cpp
public:
    // Query. The message router of the game instance, null when the game instance is going away.
    // Not UGameplayMessageSubsystem::Get(this): that needs a world.
    UGameplayMessageSubsystem* getMessages() const;

private:
    void registerListeners();
    void handleContext(const FS_AudioMessageContext& context);
    bool doesRowMatch(const FS_AudioMappingRow& row, const FS_AudioMessageContext& context) const;
    bool isRowLimited(const FS_AudioMappingRow& row);
    void playRow(const FS_AudioMappingRow& row, const FS_AudioMessageContext& context);
    bool isLocalPlayerState(const APlayerState* player) const;

    // One adapter per channel.
    void onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& event);
    // Combat.WeaponBroke is deliberately not listened to (see the table below).
    void onHotbarChanged(FGameplayTag channel, const FS_HotbarChangedMessage& message);
    void onItemCrafted(FGameplayTag channel, const FS_CraftingItemCraftedMessage& message);
    void onUnlockGranted(FGameplayTag channel, const FS_ProgressionUnlockMessage& message);

    TArray<FGameplayMessageListenerHandle> listenerHandles;

    UPROPERTY()
    TObjectPtr<UDataTable> mappingTable;

    // Built in Step 13. The unlock adapter below checks it for null until then.
    UPROPERTY()
    TObjectPtr<UMusicDirector> musicDirector;

    TMultiMap<FGameplayTag, const FS_AudioMappingRow*> mappingByChannel;
    TMap<const FS_AudioMappingRow*, TArray<double>> rowPlayTimes;   // real time, for maxPerSecond
```

**Register, in `Initialize`** (after `tuning` is loaded). The router is a game-instance subsystem, so ask the game instance for it. `UGameplayMessageSubsystem::Get(this)` needs a world, and the menu has none yet at this point:

```cpp
void UAudioSubsystem::registerListeners(){
    UGameplayMessageSubsystem* router = GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>();
    if(router == nullptr){
        return;
    }
    listenerHandles.Add(router->RegisterListener(T_Cosmetic_Received.GetTag(), this, &UAudioSubsystem::onCosmeticReceived));
    // Combat.WeaponBroke is not listened to: the cosmetic event already reaches the owner (see the table below).
    listenerHandles.Add(router->RegisterListener(T_Hotbar_Changed.GetTag(), this, &UAudioSubsystem::onHotbarChanged));
    listenerHandles.Add(router->RegisterListener(T_Crafting_ItemCrafted.GetTag(), this, &UAudioSubsystem::onItemCrafted));
    listenerHandles.Add(router->RegisterListener(T_Progression_UnlockGranted.GetTag(), this, &UAudioSubsystem::onUnlockGranted));
    // Steps 12 to 14 add Environment.LightningFlash, Weather.Changed, Time.PhaseChanged, GameFlow.LoadStarted,
    // Settings.Changed, Cinematic.SceneStarted and SceneEnded, Time.SkipStarted and SkipEnded, Loading.Finished and Loading.Failed.
}
```

Unregister every handle in `Deinitialize`. Build `mappingByChannel` once from `tuning->mappingTable->GetAllRows<FS_AudioMappingRow>(...)`. `getMessages()` returns `GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>()`, the way Game Flow and Combat reach the router.

**Three adapters** show the whole pattern:

```cpp
void UAudioSubsystem::onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& event){
    FS_AudioMessageContext context;
    context.channel = channel;
    context.payloadTag = event.eventTag;
    context.hasLocation = true;
    context.location = event.location;
    context.magnitude = event.magnitude;
    const UWorld* world = GetGameInstance()->GetWorld();
    const UCosmeticEventSubsystem* cosmetic = world != nullptr ? world->GetSubsystem<UCosmeticEventSubsystem>() : nullptr;
    if(cosmetic != nullptr){
        context.instigator = cosmetic->findInstigatorActor(event);   // null when not loaded here: playRow falls back to the location (B21 A.5)
    }
    handleContext(context);
}

void UAudioSubsystem::onHotbarChanged(FGameplayTag channel, const FS_HotbarChangedMessage& message){
    if(!isLocalPlayerState(message.player)){
        return;   // another player's equip is heard through that player's own animation, not here
    }
    FS_AudioMessageContext context;
    context.channel = channel;
    context.value = static_cast<float>(message.slotIndex);
    handleContext(context);
}

void UAudioSubsystem::onItemCrafted(FGameplayTag channel, const FS_CraftingItemCraftedMessage& message){
    const APawn* crafter = Cast<APawn>(message.crafter.Get());
    if(crafter == nullptr || !crafter->IsLocallyControlled()){
        return;   // others hear a craft through Cosmetic.Event.Craft.*
    }
    FS_AudioMessageContext context;
    context.channel = channel;
    context.value = static_cast<float>(message.outputQuantity);
    context.instigator = message.crafter.Get();
    handleContext(context);
}
```

`onUnlockGranted` is the odd one out. A new unlock is a stinger, and stingers belong to the music director (Step 13), which ducks the current layer under them, so this adapter does not use the mapping table:

```cpp
void UAudioSubsystem::onUnlockGranted(FGameplayTag channel, const FS_ProgressionUnlockMessage& message){
    if(musicDirector != nullptr){
        musicDirector->playStinger(T_Audio_Music_Stinger_Unlock);
    }
}
```

`UProgressionComponent` already raises nothing for the first sync after a join (R06 7, S6-F04), so Audio needs no extra rule for it.

**The one mapping function**

```cpp
void UAudioSubsystem::handleContext(const FS_AudioMessageContext& context){
    TArray<const FS_AudioMappingRow*> rows;
    mappingByChannel.MultiFind(context.channel, rows);
    for(const FS_AudioMappingRow* row : rows){
        if(!doesRowMatch(*row, context) || isRowLimited(*row)){
            continue;
        }
        playRow(*row, context);
    }
}

bool UAudioSubsystem::doesRowMatch(const FS_AudioMappingRow& row, const FS_AudioMessageContext& context) const{
    if(row.payloadTag.IsValid() && !context.payloadTag.MatchesTag(row.payloadTag)){
        return false;
    }
    return context.value >= row.minValue && context.value <= row.maxValue;
}

void UAudioSubsystem::playRow(const FS_AudioMappingRow& row, const FS_AudioMessageContext& context){
    AActor* instigator = context.instigator.Get();
    if(row.space == E_AudioSpace::TwoD){
        play2D(row.soundTag, row.sourceTag);
    }else if(row.space == E_AudioSpace::AttachedToInstigator && instigator != nullptr){
        playSoundAttached(row.soundTag, instigator, NAME_None, row.sourceTag, context.magnitude);
    }else if(context.hasLocation){
        playSoundAtLocation(row.soundTag, context.location, row.sourceTag, context.magnitude);
    }else if(instigator != nullptr){
        playSoundAtLocation(row.soundTag, instigator->GetActorLocation(), row.sourceTag, context.magnitude);
    }else{
        UE_LOG(LogAwakenAudio, Verbose, TEXT("[%s] No place to play %s for %s"), *roleName(), *row.soundTag.ToString(), *context.channel.ToString());
    }
}
```

`isRowLimited` keeps the last second of play times per row in `rowPlayTimes` (read from `FPlatformTime::Seconds()`, like the cooldowns of Step 6) and returns true when `maxPerSecond` is reached. `isLocalPlayerState` is true when `player->GetPlayerController()` is non-null and `IsLocalController()`.

**What each channel carries today**

| Channel | Payload | Context filled | Notes |
| --- | --- | --- | --- |
| `Cosmetic.Received` | `FS_CosmeticEvent` | event tag, location, magnitude, instigator | The path for hits, deaths, weapon breaks, doors, splashes, builds. One row per `Cosmetic.Event.*` leaf |
| `Hotbar.Changed` | `FS_HotbarChangedMessage` | value = slot | Local player only |
| `Crafting.ItemCrafted` | `FS_CraftingItemCraftedMessage` | instigator = crafter, value = quantity | Local crafter only. Others use `Cosmetic.Event.Craft.*` |
| `Progression.UnlockGranted` | `FS_ProgressionUnlockMessage` | none, it is not a mapping row | The adapter calls `UMusicDirector::playStinger(Audio.Music.Stinger.Unlock)` (Step 13): a 2D one-shot on the Music bus with a brief duck |
| `Interaction.ToggleStateChanged`, `GrabBegun`, `GrabEnded` | see `S_InteractionFrameworkExtension.h` | instigator = the actor, magnitude 1 for active and 0 for the other state | Doors, switches, fire, grab |

Three channels from the spec's table cannot be used the way it hopes:

- `Inventory.Changed` carries only an inventory id, with no item and no delta, so a pickup sound cannot be derived from it. Use `Cosmetic.Event.Carry.Picked` or an `Interaction.*` message, or ask the R01 owner for a payload.
- `Combat.DamageApplied` and `Combat.Death` are server only. Audio never listens to them; the hit and death sounds arrive as `Cosmetic.Event.Combat.Hit` and `Cosmetic.Event.Combat.Death`.
- `Combat.WeaponBroke` would play the break twice. `UCombatComponent::raiseWeaponBroke` passes the owner to the cosmetic channel as `ownerPlayer`, which exempts the owner from the radius but does not exclude them, so the owner already receives `Cosmetic.Event.Combat.WeaponBroke`. Map only the cosmetic event.

**Add the data check now** (Doc02 19.8; it also enforces "rows that listen to something server only are not allowed"). Put it in `Private/AudioFramework/AudioValidation.cpp`. It fails on: a `sourceMessageTag` that is in the server-only list (`Combat.DamageApplied`, `Combat.Death`, `AI.Zone.Cleared`, `AI.Phase.Changed`, `Water.Entered`, `Water.Exited`) or has no adapter; a `soundTag` with no `DA_SoundDefinition`; a `sourceTag` not in `AudioTags::getSourceTags()`; `minValue` above `maxValue`; a negative `maxPerSecond`; a `Cosmetic.Received` row with an empty `payloadTag` (it would match every cosmetic event); two rows with the same channel, payload tag, value range and sound tag (a duplicate); a row for `Progression.UnlockGranted` (that channel goes to the music director, not to the table).

**Check:** add two rows to `DT_AudioMapping`. One is `Cosmetic.Received` with `payloadTag` `Cosmetic.Event.Combat.Hit`, `soundTag` `Audio.Sound.Test.Beep`, space `AtLocation`. The other is `Hotbar.Changed`, space `TwoD`. In PIE, fire the cosmetic event (the `Awaken.Cosmetic.Fire` command of Doc B22 3.4 if it is registered, otherwise `raiseCosmeticEvent` with `localOnly` true from a test Blueprint) and change the hotbar slot. You hear the beep at the event position and flat for the hotbar. Remove a row and the sound stops with no code change.

### Step 9. Voice

Voice is the one place where Audio has real rules of its own: three priority classes, one voice per speaker, a limit on simultaneous voices, subtitles, and the voice language. Barks, dialogue and combat reactions all call one function, `playVoice` (Doc R09 3.7). The bark cooldown, jitter, radius and the shared two-second gate stay in Doc R16; Audio does not repeat that logic.

**Files**

- `Public/AudioFramework/AudioSubsystem.h` and `Private/AudioFramework/AudioSubsystemVoice.cpp` (a new `.cpp` so the subsystem file stays readable)
- `DA_VoicePool.h` gains two fields: `attenuation` and `concurrency` (soft pointers, the same types as in `DA_SoundDefinition`), because a voice line is not a `DA_SoundDefinition`

**The rules, in the order the code checks them**

1. The pool for the tag must exist, else `Audio.FailReason.UnregisteredSoundTag`.
2. A speaker that is already speaking is never interrupted by an equal or lower class: the new request returns `Audio.FailReason.SpeakerBusy` (PROPOSED, a fifth reason; R09 lists four). A higher class cuts it, and the cut voice ends with `Interrupted`.
3. If the voice limit is reached, drop one voice, chosen by `chooseVoiceToDrop` below. If that voice is the new one, return `Audio.FailReason.VoiceLimitReached`. A dropped bark is simply not heard and is never queued.
4. The pool picks a line that was not the last one played.
5. The voice language is chosen per line: the `soundByCulture` entry for `ULocalizationService::getActiveCulture()` when `hasVoice(culture)` is true and the entry exists, otherwise the default `sound` with its subtitle.
6. The line plays, the Voice Duck is pushed if the class is Dialogue or Combat, and `Audio.Voice.Started` is raised.

**Add to the header** (the list of playing voices and the Voice Duck counter described below):

```cpp
private:
    // Command. What playVoice calls. isHeardByTalker is explained below.
    FS_AudioResult playVoiceInternal(const FGameplayTag& voiceTag, AActor* speaker, E_VoicePriority priority, bool isHeardByTalker);

    struct FS_ActiveVoice{
        TWeakObjectPtr<AActor> speaker;
        FGameplayTag voiceTag;
        E_VoicePriority priority = E_VoicePriority::Ambient;
        double startTime = 0.0;
        FName textKey;
        TWeakObjectPtr<UAudioComponent> component;
    };

    void onVoiceFinished(UAudioComponent* component);
    void cutVoice(int32 index);          // stops the component, removes the entry, raises Ended with Interrupted
    void changeDuckCount(int32 delta);   // the Voice Duck counter (below)

    TArray<FS_ActiveVoice> activeVoices;
    int32 duckVoiceCount = 0;
    FS_SoundHandle duckHandle;
    FTimerHandle duckReleaseTimer;
```

**The drop rule is a pure function**, so a tier 1 test can call it with no world (Doc R09 3.7, designer-approved Index A108 S6-F25: the lowest class loses, then the farthest from the listener, then the oldest):

```cpp
// In AudioSubsystem.h, public. FS_VoiceCandidate (priority, distance from the listener, start time) is in S_AudioFramework.h, Step 3.

// Returns the index of the voice to drop. The new voice is the last entry.
static int32 chooseVoiceToDrop(const TArray<FS_VoiceCandidate>& candidates);
```

```cpp
int32 UAudioSubsystem::chooseVoiceToDrop(const TArray<FS_VoiceCandidate>& candidates){
    int32 chosen = INDEX_NONE;
    for(int32 index = 0; index < candidates.Num(); index++){
        if(chosen == INDEX_NONE){
            chosen = index;
            continue;
        }
        const FS_VoiceCandidate& current = candidates[chosen];
        const FS_VoiceCandidate& other = candidates[index];
        if(other.priority != current.priority){
            if(other.priority < current.priority){
                chosen = index;   // a lower class loses first
            }
        }else if(!FMath::IsNearlyEqual(other.distance, current.distance)){
            if(other.distance > current.distance){
                chosen = index;   // then the farthest
            }
        }else if(other.startTime < current.startTime){
            chosen = index;       // then the oldest
        }
    }
    return chosen;
}
```

Only voices inside `hearingDistance` of the listener count toward `maxVoices`. This is this guide's reading of "the lowest class that is still within range is dropped" (Doc R09 3.7). Confirm it with the designer; a voice nobody can hear then never costs another voice its place.

**The playing voices** are kept in a small private list: speaker, pool, class, start time, text key, the audio component. When a component finishes, `onVoiceFinished` removes the entry and raises `Audio.Voice.Ended` with `Finished`. When the code cuts a voice, it stops the component first, removes the entry and raises `Ended` with `Interrupted`. A skipped sound also raises `Ended` with `Interrupted` (designer-approved, Index A108 Q-07).

```cpp
FS_AudioResult UAudioSubsystem::playVoice(FGameplayTag voiceTag, AActor* speaker, E_VoicePriority priority){
    return playVoiceInternal(voiceTag, speaker, priority, false);
}
```

`playVoiceInternal` takes one more argument, `isHeardByTalker`. It is true only on the machine of the player in the conversation, and then the line plays 2D with no distance fading (Doc R09, amendment of Index A88). Everyone else hears the same line as 3D from the NPC.

**Subtitles.** `Audio.Voice.Started` carries the speaker, the text key and the duration (the sound's duration, or 0 for a text-only line). Doc B17 shows the subtitle when `E_SettingsValue::SubtitlesEnabled` is on and takes the text from `ULocalizationService` by the key. A line with a text key and no sound still raises `Started`. The spec does not say when a text-only line *ends*. This guide proposes a data value `textOnlyLineSeconds` in `DA_AudioTuning`, after which `Ended` is raised with `Finished`. Ask the B17 owner whether the widget would rather time it itself.

**The Voice Duck.** Keep one counter of active Dialogue and Combat voices. Going from 0 to 1 calls `pushMix(T_Audio_Mix_VoiceDuck)`. Going from 1 to 0 pops it after `tuning->mixReleaseDelaySeconds`, using a timer on the game instance, and a new voice that starts inside the delay cancels the timer and keeps the same duck. This is the "does not flutter between two lines" rule of Index A87.

**Three callers that do not exist yet.** Write them when their frameworks land; none needs a change in this step.

| Caller | What it calls | Why it waits |
| --- | --- | --- |
| Dialogue (R11) `Dialogue.NodeReached`, local to the talking player | `playVoiceInternal(..., Dialogue, true)` from a small adapter | `DialogueComponent.h` is a placeholder today |
| Ambient barks (R16) | `playVoice(tag, npc, Ambient)` | R16 is empty |
| Combat reactions (B12) | `playVoice(tag, npc, Combat)` | B12 is empty |

**Two things that cannot be built yet.** The remote half of an NPC conversation line (`Cosmetic.Event.Interaction.NPCVoice`) and a player's cough or stomach growl heard by others (`Cosmetic.Event.Survival.PlayerBodySound`) both need to carry a voice tag or a sound kind, and `FS_CosmeticEvent` has only four fields. B21-IG-4 holds this until the designer decides on one optional detail tag in Doc02 19.2. When it lands, add one adapter row to Step 8 that reads the detail tag and calls `playVoiceInternal(tag, instigatorActor, Dialogue, false)`. The owner of the sound plays it locally from the tier change, never twice (Doc R09 3.7, Index A111).

**Check:** create `DA_VoicePool` with two lines and tag `Audio.Voice.Test`. From a test Blueprint call `playVoice` twice in a row on one speaker: the second is refused with `Audio.FailReason.SpeakerBusy`. Call it for five different speakers with `maxVoices` set to 3: the fourth and fifth drop the lowest class first, and the log shows which. Switch the game language to one with no voice and the subtitle message still fires.

### Step 10. Footsteps and surfaces

A footstep is an animation notify on the character. Every machine plays the notify on every character it draws, so other players' footsteps need no network event (Doc R09 3.6, Doc B21 A.6). On the notify, Audio traces down from the foot, reads the physical material, turns it into a surface tag, and looks up the sound for the state and the surface in data. It is a sound only and never a noise event for the AI (Doc R09 3.1).

**Files**

- `Public/AudioFramework/AnimNotify_AwakenFootstep.h` and its `.cpp` (new)
- `Public/AudioFramework/DA_SurfaceMap.h` and its `.cpp` (new)
- `Private/AudioFramework/AudioSubsystemFootsteps.cpp` (new)
- `S_AudioFramework.h` gains `FS_FootstepRow` (`FS_SurfaceEntry` is already there from Step 3)
- `Content/Audio/Tables/DT_Footsteps`

These four are additions to the file list in Doc R09 section 9, which does not name the notify or the maps. Send the owner a change report.

**FS\_FootstepRow** in `S_AudioFramework.h`:

```cpp
USTRUCT(BlueprintType)
struct FS_FootstepRow : public FTableRowBase{
    GENERATED_BODY()

    // The locomotion state this row is for: walk, sprint, crouch, land, swim. The tag is set on the notify itself (below).
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag stateTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(Categories="Audio.Surface"))
    FGameplayTag surfaceTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(Categories="Audio.Sound"))
    FGameplayTag soundTag;

    // 0 to 1. Becomes the Magnitude of the request, so a sprint is loud and a crouch quiet (Doc R09 3.6).
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.0", ClampMax="1.0"))
    float magnitude = 1.0f;
};
```

**DA\_SurfaceMap** turns a physical material into `Audio.Surface.*`. It is the same idea as `physicalMaterialTags` in `UDA_GroundTypeMap` (B21), kept separate because the two tag sets differ (wood and ice matter to footsteps, not to the map). `FS_SurfaceEntry` (a physical material, its `Audio.Surface.*` tag and `isCoveredBySnow`) is in `S_AudioFramework.h` with the other structs (Step 3).

The asset holds `TArray<FS_SurfaceEntry> entries` and a `defaultSurface`. Put the asset in `DA_SurfaceMap.h`. Add `TSoftObjectPtr<UDA_SurfaceMap> surfaceMap` to the tuning asset (it is already in the Step 4 table).

**The notify.** The animator puts `Awaken Footstep` on the foot-down frames of each animation and sets the state tag there, so Audio needs no locomotion message and no dependency on R07 at all:

```cpp
UCLASS(meta = (DisplayName = "Awaken Footstep"))
class THEAWAKEN_API UAnimNotify_AwakenFootstep : public UAnimNotify{
    GENERATED_BODY()
public:
    // The state this animation plays in. A row of DT_Footsteps has the same tag.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag stateTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName footBone = TEXT("foot_l");

    virtual void Notify(USkeletalMeshComponent* meshComponent, UAnimSequenceBase* animation, const FAnimNotifyEventReference& eventReference) override;
    virtual FString GetNotifyName_Implementation() const override;
};
```

```cpp
void UAnimNotify_AwakenFootstep::Notify(USkeletalMeshComponent* meshComponent, UAnimSequenceBase* animation, const FAnimNotifyEventReference& eventReference){
    Super::Notify(meshComponent, animation, eventReference);
    const UWorld* world = meshComponent != nullptr ? meshComponent->GetWorld() : nullptr;
    if(world == nullptr || !world->IsGameWorld()){
        return;   // the editor's animation preview plays no game sound
    }
    UAudioSubsystem* audio = UAudioSubsystem::get(world);
    if(audio == nullptr){
        return;   // a dedicated server
    }
    audio->playFootstep(stateTag, meshComponent->GetOwner(), meshComponent->GetSocketLocation(footBone));
}
```

**Add to the header**

```cpp
public:
    // Command. Called by the footstep notify, on every machine, for every character it draws.
    FS_AudioResult playFootstep(FGameplayTag stateTag, AActor* walker, FVector footLocation);

private:
    FGameplayTag resolveSurface(AActor* walker, const FVector& footLocation) const;
    const FS_FootstepRow* findFootstepRow(const FGameplayTag& stateTag, const FGameplayTag& surfaceTag) const;

    UPROPERTY()
    TObjectPtr<UDataTable> footstepTable;   // keeps the rows alive

    // Built once in Initialize from DT_Footsteps, keyed by the pair (state tag, surface tag).
    TMap<TPair<FGameplayTag, FGameplayTag>, const FS_FootstepRow*> footstepRows;
```

**`playFootstep`** (public on the subsystem) resolves the surface, finds the row and plays:

```cpp
FS_AudioResult UAudioSubsystem::playFootstep(FGameplayTag stateTag, AActor* walker, FVector footLocation){
    const FGameplayTag surface = resolveSurface(walker, footLocation);
    const FS_FootstepRow* row = findFootstepRow(stateTag, surface);
    if(row == nullptr){
        return FS_AudioResult();   // no row means no sound, and it is content's job to add one
    }
    return playSoundAtLocation(row->soundTag, footLocation, T_Audio_Source_World, row->magnitude);
}
```

`resolveSurface` follows this order and stops at the first match:

1. **Water under the foot.** `UWaterRegistrySubsystem::get(world)->isLocationInWater(foot)` is true: if `isFrozenWalkable(foot)` use `Audio.Surface.Ice`, otherwise `Audio.Surface.ShallowWater` (or read `getWaterKindAt` if the designer wants a surface per kind, Doc B21 C.2). A swim is a state tag on the notify, not a surface.
2. **The physical material.** Trace down from the foot with `LineTraceSingleByChannel` on `ECC_Visibility`, `bReturnPhysicalMaterial = true`, ignoring the walker, a length of `tuning->footstepTraceLength`. Find `hit.PhysMaterial` in `DA_SurfaceMap`. A building piece carries its own material, so a wood floor sounds like wood with no special building rule.
3. **Snow.** If the entry is `isCoveredBySnow` and `UWeatherSubsystem::getSnowLevel()` is above `tuning->snowLevelThreshold`, use `Audio.Surface.Snow`.
4. **Fallback.** No hit or no entry: `defaultSurface` of the map.

`findFootstepRow` looks the pair of tags up in `footstepRows`, which `Initialize` builds in one pass over `DT_Footsteps`.

**Climbing.** Doc R09 3.6 (Index A117, PROPOSED) wants hand and foot sounds on the climb loops by `Locomotion.ClimbKind.*`, so a rope sounds unlike a ladder. They are the same notify, with the climb kind set as the notify's `stateTag`, so they need nothing more here. They wait for R07's climb animations. The camera step shake (`Camera.Shake.Footstep`, Doc B04) is a separate mapping on the same notify point.

**Check:** put the notify on any walk animation in a test Animation Blueprint, with `stateTag` set to a tag you create under the state root of your choice, and add three rows to `DT_Footsteps` for grass, stone and wood. Walk across three physical materials: you hear three different sounds, and a sprint is louder than a walk because of `magnitude`. Force snow with `Awaken.Weather.Set snow 100` and wait until `Awaken.Weather.Dump` shows a snow level above the threshold: grass turns to snow and a wood floor does not. With eight characters walking in one place, the footstep concurrency group (Step 5) keeps the count at its maximum.

### Step 11. The listener component

`UAudioListenerComponent` holds what needs the local player's pawn: the shelter value, the danger estimate and the water closeness (Doc R09 2). The placeholder already exists and `AAwakenPlayerController::BeginPlay` already creates it with `NewObject` and `RegisterComponent` on local controllers only, so this step changes no controller code. Do not move it to a default subobject: other local-only components of the project follow the same pattern.

The component has one job beyond reading values: it is the only object that exists once per local player, so it also **pushes and pops the mixes that follow the player's own state** (Sheltered, Underwater, Downed) and owns the one sampler that the zones and the music need.

**Files**

- `Public/AudioFramework/AudioListenerComponent.h` and `Private/AudioFramework/AudioListenerComponent.cpp` (replace the placeholders)
- `Public/AudioFramework/03Interfaces/BPI_AudioDangerSource.h` (new)

**Why a sampler, and why only one.** Doc02 5 forbids per-frame polling for anything that has an event. The shelter value has none: `UShelterComponent` replicates it to the owner and raises no message. So the component keeps a single timer, at `tuning->listenerSampleSeconds` (a placeholder of 0.5 s), that runs only while the controller is local and possessing a pawn. One timer, four reads.

**The danger source seam.** Enemy awareness is a replicated field per enemy (Doc B12 3.11a: Idle, Aware or Fighting). B12 is empty today, and Doc00 4.2 says a framework that does not exist yet is reached only through an interface, never a class. So Audio defines the interface and B12's enemy implements it. This is PROPOSED:

```cpp
// E_AudioDangerLevel (Idle, Aware, Fighting) is in E_AudioFramework.h, Step 3.

UINTERFACE(BlueprintType)
class UBPI_AudioDangerSource : public UInterface{
    GENERATED_BODY()
};

class IBPI_AudioDangerSource{
    GENERATED_BODY()

public:
    // Query. Reads the replicated awareness field. Never asks the server.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    E_AudioDangerLevel getDangerLevel() const;

    // Query. The weight of this kind of enemy in the estimate (a boss counts more than a rat). Data on the enemy's profile.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    float getDangerWeight() const;
};
```

The component finds sources with one sphere overlap of radius `tuning->dangerRadius` around the pawn per sample, on the pawn channel, and keeps the actors that implement the interface. Enemies never register with Audio, so nothing calls up into it.

**AudioListenerComponent.h**

```cpp
UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API UAudioListenerComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UAudioListenerComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    // Query. 0 to 1, after hysteresis and the minimum hold time (Doc R09 3.8).
    UFUNCTION(BlueprintPure, Category = "Audio")
    float getDanger() const{
        return danger;
    }

    // Query. 0 to 1. The local player's own shelter value, owner only (Doc B14 3.7).
    UFUNCTION(BlueprintPure, Category = "Audio")
    float getShelter() const{
        return shelter;
    }

    // Commands. The states that other frameworks will report when they exist (Downed from B02, diving from R07).
    // They are public so the dev commands of Step 15 can drive them today.
    void setMixState(const FGameplayTag& mixTag, bool isActive);

    // The pure part of the estimate, so a tier 1 test can run it with no world.
    static float computeDangerScore(const TArray<FS_DangerSample>& samples, float fullScore, float awareFactor);

    // Command. The dev override of Step 15: the danger value is forced while it is set. An optional, so "not forced" is not a magic number.
    void setForcedDanger(TOptional<float> value);

    // Query. For the debug view.
    bool isDangerForced() const{
        return forcedDanger.IsSet();
    }

    // Query. Where the local player looks from, which is where the audio listener is (GetPlayerViewPoint on the owning APlayerController).
    FVector getViewLocation() const;

private:
    void sample();
    void sampleShelter(APawn* pawn);
    void sampleDanger(APawn* pawn);
    void sampleWater(APawn* pawn);
    void sampleZones(const FVector& location);

    FTimerHandle sampleTimer;
    float danger = 0.0f;
    float shelter = 0.0f;
    double dangerHoldUntil = 0.0;      // real time
    TOptional<float> forcedDanger;     // Step 15
    TMap<FGameplayTag, FS_SoundHandle> heldMixes;
};
```

`FS_DangerSample` (in `S_AudioFramework.h`, Step 3) holds the level, the weight and the distance of one enemy. `computeDangerScore` adds `weight` for a `Fighting` enemy and `weight × awareFactor` for an `Aware` one, ignoring `Idle`, and returns the sum divided by `fullScore`, clamped to 0 to 1. `fullScore` and `awareFactor` are tuning data that the sampler passes in, so the function needs no world and no asset.

**The sampler body**

```cpp
void UAudioListenerComponent::sample(){
    const AController* controller = Cast<AController>(GetOwner());
    APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
    if(pawn == nullptr){
        return;   // between lives: keep the last values and the held mixes
    }
    sampleShelter(pawn);
    sampleDanger(pawn);
    sampleWater(pawn);
    sampleZones(pawn->GetActorLocation());
}

void UAudioListenerComponent::sampleShelter(APawn* pawn){
    const AAwakenCharacter* character = Cast<AAwakenCharacter>(pawn);
    const UShelterComponent* component = character != nullptr ? character->getShelter() : nullptr;
    if(component == nullptr){
        return;
    }
    shelter = component->getShelterState().shelterValue;   // the spec's GetLocalShelter()
    const UDA_AudioTuning* tuning = UDA_AudioTuning::get();
    const bool isHeld = heldMixes.Contains(T_Audio_Mix_Sheltered);
    // Two thresholds, so standing on the edge of a roof does not flutter the mix.
    if(!isHeld && shelter >= tuning->shelteredEnter){
        setMixState(T_Audio_Mix_Sheltered, true);
    }else if(isHeld && shelter <= tuning->shelteredExit){
        setMixState(T_Audio_Mix_Sheltered, false);
    }
}
```

`setMixState(tag, true)` calls `UAudioSubsystem::pushMix` and stores the handle in `heldMixes`; `false` pops it and erases the entry. `sampleDanger` runs the overlap, builds the samples, calls `computeDangerScore`, and applies the hold: the value rises at once, and it may fall only after `dangerHoldUntil` (set to now plus `tuning->dangerHoldSeconds` each time the score is above `dangerExit`), so a fight that pauses for a second does not drop the music. `sampleWater` reports 1 to the ambience when `UWaterRegistrySubsystem::isLocationInWater` is true at the pawn, else 0. The registry has no distance query today, so nearness to a shore is handled by placing an `AAudioZone` around the shore (Step 12). If the designer wants a distance, ask the B21 owner for `getDistanceToNearestWater`.

`BeginPlay` starts `sampleTimer` and attaches the component to the subsystem (`attachListener(this)`, so Step 13 can read `getDanger()`); `EndPlay` clears the timer, pops every held mix, and calls `detachListener(this)`. Add to the subsystem header:

```cpp
public:
    // Commands. The listener component attaches itself, so the subsystem can read getDanger() and the view location.
    void attachListener(UAudioListenerComponent* component);
    void detachListener(UAudioListenerComponent* component);

    // Query. Where the local player hears from (the component's getViewLocation()). The zero vector when no listener is attached.
    FVector getListenerLocation() const;

private:
    TWeakObjectPtr<UAudioListenerComponent> listener;
```

A new life or a new world creates a new component, and its first sample pushes whatever is true again. That is why the world-change release of Step 7 needs no help from here.

**Check:** stand in the open, then in a closed room of the test map, with rain forced by `Awaken.Weather.Set rain 100`. `shelter` goes from near 0 to near 1, and `Audio.Mix.Sheltered` is pushed and popped once per crossing. Put an actor that implements `BPI_AudioDangerSource` and reports `Fighting` inside the radius: `getDanger()` rises to 1, and stays up for the hold time after you kill it.

### Step 12. Audio zones, ambience, weather and thunder

Ambience is layered beds that blend by parameters, so it never restarts (Doc R09 3.9). Three layers play at once: the **zone bed** (a forest, a cave), the **weather beds** (rain, wind, snow), and the **parameters** that every bed reads (phase, season, weather, wind, shelter, water). A bed is a looping MetaSound, and a parameter is a MetaSound input set from code.

**Files**

- `Public/AudioFramework/AudioZone.h` and `Private/AudioFramework/AudioZone.cpp` (the stubs)
- `Public/AudioFramework/AudioSubsystem.h` gains the ambience functions below

**AAudioZone** is a placed volume holding the place-specific bed, the reverb and a location tag for the music (Doc R09 3.9). Derive it from the engine's `AAudioVolume`, which already carries reverb settings and the interior settings of a sound, so reverb is free. Confirm the base class in the 5.8 headers; if it does not suit, derive from `AVolume` and set the reverb through a `UAudioVolumeSubsystem` call instead.

```cpp
UCLASS()
class THEAWAKEN_API AAudioZone : public AAudioVolume{
    GENERATED_BODY()
public:
    // The bed that plays while the listener is inside. Empty means the zone only sets reverb and the music location.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
    TSoftObjectPtr<UDA_AmbienceBed> bed;

    // Read by the music rules (Doc R09 3.8): forest, rock face, base, cave. A tag, so content can add places.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
    FGameplayTag locationTag;

    // The higher number wins where zones overlap. The blend between two zones is tuning->zoneBlendSeconds.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
    int32 zonePriority = 0;

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
};
```

`BeginPlay` and `EndPlay` register and unregister the zone with the subsystem, so a zone that streams in with World Partition (Doc02 18.1) is known the moment it loads and forgotten when it streams out. Zones are local presentation and the volume does nothing on a dedicated server.

The subsystem does not use overlap events. The listener component already samples once per 0.5 s, so `sampleZones(location)` asks each registered zone `EncompassesPoint(location)` and calls `UAudioSubsystem::setActiveZone(...)` with the highest `zonePriority` that contains the point. This avoids collision profiles on a volume the engine treats as non-colliding, and a half second of lag disappears inside a blend of several seconds.

**A cave or a dungeon sublevel** pairs its `AAudioZone` with the `AEnvironmentZoneVolume` of B21 on the same placement, so one placement gives both the sound and the look (Doc R09 3.9, PROPOSED EF1). The data check warns when a flagged cave sublevel has one and not the other.

**Beds and parameters (in the subsystem)**

```cpp
// Public.
void setActiveZone(AAudioZone* zone);                              // Command. Crossfades the zone bed.
void setAmbienceInput(E_AmbienceInput input, float value);         // Command. Sets the parameter on every playing bed that binds it.

// Private.
TWeakObjectPtr<UAudioComponent> zoneBedA;   // two components, so a blend is a fade out of one and a fade in of the other
TWeakObjectPtr<UAudioComponent> zoneBedB;
TMap<E_WeatherType, TWeakObjectPtr<UAudioComponent>> playingWeatherBeds;
TMap<E_AmbienceInput, float> ambienceInputs;   // the last value of each, applied to a bed when it starts
```

`setActiveZone` loads the zone's `DA_AmbienceBed`, starts its loop with `UGameplayStatics::SpawnSound2D` on the other of the two components, calls `FadeIn(zoneBlendSeconds, 1.0f)` on it and `FadeOut(zoneBlendSeconds, 0.0f)` on the old one, then applies every stored input through the bed's `bindings` with `SetFloatParameter(parameterName, value)`. Beds go through the Ambience sound class, so the Ambient slider moves them. A bed that is not loaded yet is skipped and tried again on the next sample (Doc R09 3.1).

**Who sets the inputs, and when.** Every input has an event except two, and those two ride the 0.5 s sampler:

| Input | Set from | Kind |
| --- | --- | --- |
| Phase | `Time.PhaseChanged` (`FS_TimePhaseChangedMessage.newPhase`, `E_DayNightPhase` as 0 to 3) | event |
| Season | `Time.SeasonChanged`, and `UTimeSubsystem::getCurrentSeason()` at start | event |
| WeatherType | `Weather.Changed` (`newType`, `E_WeatherType` as its integer) | event |
| WeatherStrength | `UWeatherSubsystem::getRainStrength()` or `getSnowStrength()` | sampler |
| Wind | the environment manager's blended wind | sampler, **blocked**: `AEnvironmentManager` has no public wind getter. Ask the B21 owner for `getWindStrength()`, a change report |
| Shelter | `UAudioListenerComponent::getShelter()` | sampler |
| WaterCloseness | `sampleWater` above | sampler |

Register the three event listeners in `registerListeners()` from Step 8.

**Weather beds.** On `Weather.Changed` the subsystem starts the bed for the new weather type and fades the old one out over `tuning->weatherBlendSeconds`, about 30 s to match the visual blend (Doc R09 3.10, Doc B21 B.3). Which `DA_AmbienceBed` belongs to which weather type is a data map in the tuning asset (`TMap<E_WeatherType, TSoftObjectPtr<UDA_AmbienceBed>> weatherBeds`). Rain and wind are muffled indoors by the Sheltered mix of Step 11, not by this code. A bed that is already playing for the new type is kept, so Rain to Storm raises the strength without a restart.

**Thunder.** Register `T_Environment_LightningFlash` with payload `FS_LightningFlashMessage` (a direction and a distance, chosen once per flash by the environment manager so the bolt and the thunder agree, Doc B21 B.5). The flash is local and not synchronised between machines, and neither is the thunder:

```cpp
void UAudioSubsystem::onLightningFlash(FGameplayTag channel, const FS_LightningFlashMessage& message){
    const float delaySeconds = message.distance / FMath::Max(tuning->thunderSpeed, 1.0f);
    const FVector place = getListenerLocation() + message.direction.GetSafeNormal() * message.distance;
    FTimerDelegate delegate = FTimerDelegate::CreateUObject(this, &UAudioSubsystem::playThunder, place);
    FTimerHandle handle;
    GetGameInstance()->GetTimerManager().SetTimer(handle, delegate, FMath::Max(delaySeconds, 0.01f), false);
    pendingThunder.Add(handle);   // cleared on a world change, so thunder never plays in the menu
}
```

`playThunder(place)` calls `playSoundAtLocation(tuning->thunderSoundTag, place, T_Audio_Source_Weather)`. The sound tag is a tuning field, so the sound is still data, and its definition names `ATT_Far`. `thunderSpeed` is in centimetres per second and is a tuned value for the game's scale, not the physical one. Add to the subsystem header:

```cpp
private:
    void onLightningFlash(FGameplayTag channel, const FS_LightningFlashMessage& message);
    void playThunder(FVector place);
    void cancelPendingThunder();   // called by releaseAllMixes() and the GameFlow.LoadStarted handler

    TArray<FTimerHandle> pendingThunder;
```

`getListenerLocation()` is the one of Step 11.

**Check:** walk into a forest `AAudioZone` and out: the bed crossfades over `zoneBlendSeconds` with no restart and the reverb changes inside a cave zone. `Awaken.Weather.Set storm 100`: the rain bed fades in over about 30 s, `Time.PhaseChanged` at dusk changes the bed's phase parameter with no gap, and a flash is followed by thunder after `distance / thunderSpeed` seconds. In the closed room the rain is muffled.

### Step 13. Music

Music is a small state machine, not a playlist (Doc R09 3.8). It has six states (`E_MusicState` from Step 3: None, Menu, Calm, Tension, Combat, Scene). It reads the danger estimate and the location tag, and it changes state by crossfade with a minimum hold time, so the track never flutters at the edge of a fight.

**Files**

- `Public/AudioFramework/MusicDirector.h` and `Private/AudioFramework/MusicDirector.cpp` (new, a plain `UObject` owned by `UAudioSubsystem`, so the subsystem header stays short)
- `DA_MusicRules` (already defined in Step 4), one asset for the whole game

The director is a plain object and not a second subsystem on purpose: it has no lifecycle of its own and must die with the audio subsystem. The subsystem creates it in `Initialize` (into the `musicDirector` member of Step 8) and forwards the events that matter.

**What decides the state.** In order, first match wins:

| Priority | Condition | State |
| --- | --- | --- |
| 1 | A cinematic scene is playing for the local player | Scene |
| 2 | The game is in the main menu, or a load has just started | Menu |
| 3 | `getDanger()` at or above `combatEnter` | Combat |
| 4 | `getDanger()` at or above `tensionEnter`, or the zone's `locationTag` is in the rules' tension list | Tension |
| 5 | Otherwise, in a world | Calm |

**None is not in the table.** R09 3.8 says it is entered only by a hard silence request and left on the next music-state request. The director has `requestSilence()` for that (a scene that wants silence calls it, and so can a quiet-beat stinger row). It sets `isSilenceHeld`, `evaluate()` then changes nothing, and the next request the director gets clears the flag: `onSceneStarted`, `onSceneEnded`, `onLoadStarted` or `onWorldReady`. In the short gap between two worlds, with no menu and no world, `evaluate()` also changes nothing: the current state stays.

Two thresholds per state (an enter and an exit value) give the hysteresis, and `minHoldSeconds` per state stops a state from ending too early. All of them are fields of `DA_MusicRules`, so the designer tunes feel with no code.

**The pure part.** The decision is one static function with no world, so a tier 1 test can run it (Step 16):

```cpp
// FS_MusicInput is in S_AudioFramework.h (Step 3).
class FMusicDirectorLogic{
public:
    // Returns the state to be in now. Applies the enter and exit thresholds and the minimum hold time.
    static E_MusicState decide(const FS_MusicInput& input, const UDA_MusicRules& rules);
};
```

`decide` follows the table, and returns `current` when `isSilenceHeld` is set or when no row applies (a gap between worlds). For the danger rows it uses the enter value when `current` is lower and the exit value when `current` is the same or higher, so Combat is entered at `combatEnter` and left only below `combatExit`. If `secondsInCurrent` is under the hold time of `current`, it returns `current` for every case except Scene and Menu, which always win (a cutscene must never wait for a fight track to finish its hold).

**The director**

```cpp
UCLASS()
class THEAWAKEN_API UMusicDirector : public UObject{
    GENERATED_BODY()
public:
    void init(UAudioSubsystem* owner);
    void shutdown();

    // Command. Called on a slow timer by the subsystem (tuning->musicSampleSeconds) and on the events below.
    void evaluate();

    // Events forwarded by the subsystem.
    void onSceneStarted(const FGameplayTag& musicStateTag);
    void onSceneEnded();
    void onLoadStarted();
    void onWorldReady();
    void playStinger(const FGameplayTag& stingerTag);

    // Command. A hard silence request: enters None. The next request (the events above) leaves it.
    void requestSilence();

    // Query.
    E_MusicState getState() const{
        return state;
    }

private:
    void changeState(E_MusicState next);
    void startLayer(const TSoftObjectPtr<USoundBase>& track, float fadeSeconds);

    TWeakObjectPtr<UAudioSubsystem> subsystem;
    E_MusicState state = E_MusicState::None;
    double stateStartedAt = 0.0;
    TWeakObjectPtr<UAudioComponent> layerA;   // the two music components crossfade, like the zone beds of Step 12
    TWeakObjectPtr<UAudioComponent> layerB;
    bool isSceneActive = false;
    bool isSilenceHeld = false;
    FGameplayTag sceneMusicTag;
};
```

**changeState**

```cpp
void UMusicDirector::changeState(E_MusicState next){
    if(next == state){
        return;
    }
    const UDA_MusicRules* rules = UDA_MusicRules::get();
    if(rules == nullptr){
        return;   // no rules asset: no music, one warning at boot from the data check
    }
    const E_MusicState previous = state;
    state = next;
    stateStartedAt = FPlatformTime::Seconds();
    // Crossfade: the new track in over the rule's fade, the old one out over the same time.
    // The track itself is a MetaSound or a sound cue named by the rules, loaded with the asset manager.
    // A track not loaded yet keeps the old state's music and tries again at the next evaluate().
    startLayer(rules->getTrack(next), rules->getFadeSeconds(previous, next));
    FS_AudioMusicStateMessage message;
    message.oldState = previous;
    message.newState = next;
    UGameplayMessageSubsystem* messages = subsystem.IsValid() ? subsystem->getMessages() : nullptr;
    if(messages != nullptr){
        messages->BroadcastMessage(T_Audio_Music_StateChanged, message);
    }
}
```

`startLayer` is the same two-component swap as the zone bed: spawn on the free component with `SpawnSound2D`, `FadeIn`, then `FadeOut` the other. Music goes through the Music sound class, so the Music slider moves it. The director never plays a track that is already the current one, so an `evaluate()` that decides on the same state does nothing.

`UDA_MusicRules` has three small helpers that the director uses, so it never reads rule fields directly: `static const UDA_MusicRules* get()` (it loads `tuning->musicRules`, like `UDA_AudioTuning::get()`), `getTrack(state)` (a rule with a phase, season, weather or location tag that matches the current inputs wins over the default rule of the state) and `getFadeSeconds(from, to)` (the `crossfadeSeconds` of the rule of `to`).

**Stingers.** A stinger is a short one-shot over the current track: death, Downed, revive, a new unlock. They are rows of `DA_MusicRules` keyed by tag, and they play through the Music class with a brief Duck of the current layer (`tuning->stingerDuckSeconds`), so they never start a state change. The events that trigger them:

| Stinger | Triggered by | Ready now? |
| --- | --- | --- |
| Unlock | `Progression.UnlockGranted`: the adapter of Step 8 calls `playStinger(Audio.Music.Stinger.Unlock)` | yes |
| Death, Downed, Revive | the life-state messages of B02 | **no**, B02 is not built. The director exposes `playStinger(tag)` and the dev command of Step 15 calls it, so the row can be tested today. Their tags (`Audio.Music.Stinger.Death`, `.Downed`, `.Revive`) are content tags, added with the rows |

**Cinematics.** `UDA_CinematicScene` already has `musicStateTag`. The subsystem listens to `Cinematic.SceneStarted` and `Cinematic.SceneEnded` (Step 14 registers them) and passes `musicStateTag` to `onSceneStarted`. The tag selects a track in the rules, so a scene may have its own music, or silence: a rule with an empty track makes `onSceneStarted` call `requestSilence()`. When the scene ends, `evaluate()` falls back to the normal table, and the crossfade time out of Scene is the rule's too.

**Where the director takes its inputs.** `getDanger()` and the zone's `locationTag` come from the listener component and the active zone of Steps 11 and 12. `isInMenu` is true from boot until `GameFlow.ReadyForGameplay`, and again from `GameFlow.LoadStarted` (Step 14). Nothing polls the game flow; the director keeps the two bools from the events.

**Announcing the state.** `Audio.Music.StateChanged` is a local message (Doc02 19.2). Today nothing in the repo listens to it. The proposed listener is the UI (an optional music-title toast) and B16 tutorial hints; neither is built, so the message is raised and nobody needs to hear it yet.

**Check:** from the menu the Menu track plays. Load a world: Menu fades out and Calm fades in over the rule's time. Force `Awaken.Audio.SetDanger 1`: Combat starts, and it stays for at least `minHoldSeconds` after `SetDanger 0`. Start a cinematic scene with a `musicStateTag`: the Scene track replaces whatever was playing, and the previous state resumes when the scene ends. In `Awaken.Debug.Audio` the state name and the seconds in it are shown.

### Step 14. Settings, game flow, pause and cutscenes

This step wires the last inputs that arrive as messages from other frameworks. Each is one adapter in the style of Step 8, added to `registerListeners()`. Nothing new is polled.

**Files**

- `Private/AudioFramework/AudioSubsystem.cpp` (adapters)
- `Public/AudioFramework/AudioSubsystem.h` (the handler declarations and the stored handles)

**1. Volume sliders.** The settings screen of B17 stores five volumes in `UAwakenGameUserSettings` (`E_SettingsValue`: VolumeMaster, VolumeMusic, VolumeEffects, VolumeVoice, VolumeAmbient). The subsystem applies them to the sound classes by a mix, so no sound ever reads a slider:

```cpp
void UAudioSubsystem::applyUserVolumes(){
    const UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings == nullptr){
        return;
    }
    const UDA_AudioTuning* tuning = UDA_AudioTuning::get();
    // One class override per slider, on the SM_UserVolumes mix of Step 5, set to the new value on the class.
    setUserVolume(tuning->masterClass,  settings->getValue(E_SettingsValue::VolumeMaster));
    setUserVolume(tuning->musicClass,   settings->getValue(E_SettingsValue::VolumeMusic));
    setUserVolume(tuning->effectsClass, settings->getValue(E_SettingsValue::VolumeEffects));
    setUserVolume(tuning->voiceClass,   settings->getValue(E_SettingsValue::VolumeVoice));
    setUserVolume(tuning->ambientClass, settings->getValue(E_SettingsValue::VolumeAmbient));
}
```

`setUserVolume` calls `UGameplayStatics::SetSoundMixClassOverride(world, SM_UserVolumes, soundClass, volume, 1.0f, 0.0f, true)` on the first world available and pushes `SM_UserVolumes` once with `PushSoundMixModifier`. This mix is **not** part of the priority stack of Step 7: it is permanent, it is under every other mix, and it never pops.

Call `applyUserVolumes()` from `Initialize` after the sound mix asset loads, from the handler of `Settings.Changed`, and from the world hook of Step 7. `SetSoundMixClassOverride` and `PushSoundMixModifier` need a world, and at boot there may be none yet, so when `applyUserVolumes()` finds no world it sets `isUserVolumesPending` and returns. The hook `FWorldDelegates::OnPostWorldInitialization` applies the volumes when that flag is set and clears it. The first game world is the menu world, which initialises before the menu is drawn, so a player who muted the game still hears nothing in the menu. That message has an empty payload, so the handler reads all five values each time, exactly like `UDisplayGradeSubsystem` does for its own settings. Five reads are cheaper than five messages.

The subtitle toggle (`SubtitlesEnabled`) is not applied here: the voice code of Step 9 reads it when a line starts.

**2. Game flow.** Register `GameFlow.LoadStarted` (`FS_GameFlowLoadStartedMessage{slotName, isReload}`), `GameFlow.ReadyForGameplay` and `GameFlow.WorldRestored`:

- `LoadStarted`: call `releaseAllMixes()` (the world is going away, Step 7), cancel pending thunder, stop voices with `E_VoiceEndResult::Interrupted`, tell the director `onLoadStarted()` so it crossfades to Menu music while the world loads, and open the cover gate (item 6).
- `ReadyForGameplay`: call `onWorldReady()` so the director leaves Menu. Re-push the user volume mix (a new world has no overrides) and let the listener component of the new controller re-push its own mixes by its first sample.
- `WorldRestored`: nothing in Audio. A restore changes no audio state, because the saved game stores no audio state (Doc R09 3.12). Write that in the data check so nobody adds a save field later.

**3. Pause.** (Dec 2026, Doc B17 v5: the "pause menu" is now the Settings page of the field tablet. Single player pauses the world only while that page is shown; co-op never pauses. `updatePause` is the same function, so this item is unchanged.) The pause mix (Doc R09 3.2 and 3.13, `Audio.Mix.Pause`) must hold the world sounds, duck the music and keep the UI sounds audible. **Blocked:** `ULocalUIManager::updatePause` pauses the game with no message, and Audio must not poll the pause state. This is a change report to the B17 owner (PROPOSED): raise `T_UI_PauseChanged` with `FS_UIPauseChangedMessage{isPaused}` from `updatePause`. Until it exists, the Pause mix can be tested only by the dev command of Step 15. When it exists, the adapter is the usual one: `isPaused` pushes `Audio.Mix.Pause`, and `false` pops it. The Pause mix leaves the UI class untouched (`SM_Pause` adjusts only Music, Step 5), and the engine's pause spares the sound classes ticked "Is UI Sound", so the pause menu's own clicks still play. Pause freezes world time, so the voice timers and the music hold are real-time, not game time (Step 9 and Step 13 already use `FPlatformTime`).

**4. Sleep and time skip.** Register `Time.SkipStarted` (`FS_TimeSkipStartedMessage{fadeOutSeconds}`) and `Time.SkipEnded`. Started pushes `Audio.Mix.Sleep` with a fade of `fadeOutSeconds` (the mix asset's own fade is the default, the message value overrides it for this call), ended pops it. The screen fades to black and the sound fades with it, so both end together.

**5. Cinematics.** Register `Cinematic.SceneStarted` and `Cinematic.SceneEnded` with payload `FS_CinematicSceneMessage{sceneTag, sourceTag, player, actors}`. The scene message is sent on the server and the clients; ignore it unless `player` is this machine's local player or the list of `actors` contains the local pawn (a scene shown to everyone near a campfire counts for them all). A match pushes `Audio.Mix.Scene` and calls the director's `onSceneStarted(scene->musicStateTag)`. Look the scene up with `UAssetManager` through the `sceneTag`, since the message carries a tag, not the asset. The mix ducks the music and ambience (Step 5) so the scene's own sound is clear.

**6. The loading cover (PROPOSED).** R09 3.13 says gameplay sounds are silent during the cover and start when it lifts. It matters most for a guest who joins: a guest who joins travels to the host's map and may not pass through a Game Flow load at all. B16 raises `Loading.Finished` (payload `FS_LoadingMessage{reason, failCode}`) after the cover is fully gone, and `Loading.Failed`, but nothing when the cover goes up: the UI learns that through `IBPI_LoadingLayerHost::pushLoadingCover`, which is a call and not a message. So the gate closes at the world change instead, and a timer is the safety net. Add to the subsystem header:

```cpp
private:
    void onLoadingFinished(FGameplayTag channel, const FS_LoadingMessage& message);
    void onLoadingFailed(FGameplayTag channel, const FS_LoadingMessage& message);
    void openCoverGate();                                      // sets isCoverGateActive and (re)starts coverGateTimer
    void closeCoverGate(const TCHAR* why);                     // clears the flag and the timer, and logs why
    bool isCoverExempt(const FGameplayTag& sourceTag) const;   // sourceTag is in tuning->coverExemptSources (UI and Music)

    bool isCoverGateActive = false;
    bool isUserVolumesPending = false;                         // item 1
    FTimerHandle coverGateTimer;
```

- `openCoverGate()` is called from the `OnWorldCleanup` safety net of Step 7 and from the `GameFlow.LoadStarted` handler (item 2). The timer lives on the game instance's timer manager and runs for `tuning->coverGateTimeoutSeconds`.
- `closeCoverGate()` is called by `Loading.Finished`, by `Loading.Failed` and by the timer. When the timer is the one that closes it, it logs a warning, so a world change that never showed a cover cannot leave the game mute without a trace.
- While the flag is set, `startSound` (Step 6) and `playVoiceInternal` (Step 9, before its first rule) return an invalid handle with no fail reason, for every source that is not exempt. Music and UI sounds are exempt, so the failure dialogue of B16 still clicks.
- The ambience beds are not gated. They are not gameplay sounds, and they fade in over seconds behind the cover. If the designer wants silence under the cover, gate `setActiveZone` and the weather beds the same way.
- B16 raises no message when the cover goes up, so this is a stand-in. A `Loading.Started` message (change report to the B16 owner, see the integration section) would move `openCoverGate()` from the world change to the message, and the timer would stay as the net.

**Check:** drag the Music slider to zero in the settings screen: the music is silent at once and stays silent after a level change. Open a pause menu through the dev command: the music ducks, the world sounds stop and the menu clicks stay (if the world sounds keep playing, the engine's pause is not sparing only the UI class: check the class flags of Step 5). `Awaken.Time.Skip`, if it exists, fades the sound over the black screen. Start a cutscene: Scene mix is pushed, and popped when it ends, with the music following the scene's tag. Travel to another map through the loading cover (or join as a guest): world sounds stay silent until the cover is gone, music and UI sounds still play, and a travel that never shows a cover releases the gate after `coverGateTimeoutSeconds` with a warning in the log.

### Step 15. Dev tools: log, console commands and debug view

The developer tools of a framework are part of the framework (Doc B22). Without them the Check paragraphs of Steps 6 to 14 cannot be run. Write this step early in practice: do the log category and the first two commands right after Step 6, and the rest as the matching step lands.

**Files**

- `Private/AudioFramework/AudioSubsystem.cpp`: defines the log category
- `Private/AudioFramework/DevTools/AudioCheatCommands.cpp` (new): the console commands, built in non-shipping only
- `Private/AudioFramework/DevTools/AudioDebugView.cpp` (new): the on-screen overlay

**The log category.** Declare it in `AudioSubsystem.h` and define it once in `AudioSubsystem.cpp`, as the other frameworks do:

```cpp
// AudioSubsystem.h
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenAudio, Log, All);

// AudioSubsystem.cpp
DEFINE_LOG_CATEGORY(LogAwakenAudio);
```

Use it for every refusal and every skipped asset: `UE_LOG(LogAwakenAudio, Warning, TEXT("startSound refused: %s"), *failReasonTag.ToString());`. A silent refusal is the first thing a designer asks about ("why did my sound not play?"), and the answer must be in the log. Verbose logging of every started sound goes at `Verbose`, so it is off by default.

**The commands.** Register them with `FAutoConsoleCommandWithWorldAndArgs`, the way `CinematicCheatCommands.cpp` does, inside `#if !UE_BUILD_SHIPPING`. Every command goes through the same public functions that the game uses; none may touch a private member.

| Command | What it does | Drives |
| --- | --- | --- |
| `Awaken.Audio.Play <SoundTag>` | Plays the definition 2D and logs the result tag if it was refused | `startSound` (Step 6) |
| `Awaken.Audio.PlayAt <SoundTag> <x> <y> <z>` | Plays at a place, with the default source tag | `playSoundAtLocation` |
| `Awaken.Audio.PushMix <MixTag>` | Pushes a mix and prints the handle number | `pushMix` (Step 7) |
| `Awaken.Audio.PopMix <HandleNumber>` | Pops that handle | `popMix` |
| `Awaken.Audio.ListMixes` | Prints the mix stack in priority order, top first, with the winner marked | Step 7 |
| `Awaken.Audio.ListVoices` | Prints the active voice lines, their priorities and the one that would be dropped | Step 9 |
| `Awaken.Audio.SetDanger <0..1>` | Forces the danger value, until `SetDanger -1` clears it | Steps 11 and 13 |
| `Awaken.Audio.SetMusicState <Name>` | Forces a music state, until `Auto` | Step 13 |
| `Awaken.Audio.Stinger <Tag>` | Plays a stinger | Step 13 |
| `Awaken.Audio.Pause <0\|1>` | Pushes or pops the Pause mix | Step 14 |
| `Awaken.Audio.Thunder <distance>` | Raises a lightning flash message at that distance | Step 12 |
| `Awaken.Audio.DumpSounds` | Lists every playing sound with its class, volume and distance (wraps the engine's `au.Debug.Sounds`) | all |

Two rules from Doc B22 apply. First, a command that forces a value (`SetDanger`, `SetMusicState`) must show in the debug view that it is forced, so nobody tunes against a lie. Second, a command never writes a save and never works in a shipping build.

The forced danger value is stored on the listener component as an optional override (`forcedDanger`, `setForcedDanger` and `isDangerForced` are in the listener header of Step 11), and `sampleDanger` returns it when it is set:

```cpp
void UAudioListenerComponent::setForcedDanger(TOptional<float> value){
    forcedDanger = value;   // an optional, so 'not forced' is not a magic number
}
```

**The debug view.** Register one view with the project's debug system as `Awaken.Debug.Audio`, in the style of the other `Awaken.Debug.*` views. It prints, per frame it is on:

- The mix stack (tag, priority, who pushed it, seconds since it started), the winner in a different colour.
- The music state, the seconds in it, the danger value and whether it is forced.
- The active zone and its location tag.
- The shelter value and the water closeness.
- The voice lines: speaker, priority, seconds left.
- A counter of active sounds against the concurrency limits.

The view only reads; it never changes a value. It is off in a shipping build with the same `#if` as the commands.

**Check:** `Awaken.Audio.Play` with a tag that does not exist logs a refusal with the `Audio.FailReason.UnregisteredSoundTag` tag, not a crash. `ListMixes` after two pushes shows both and marks the one with the higher priority. `Awaken.Debug.Audio` shows `FORCED` after `SetDanger 1`.

### Step 16. Tests

Doc B22 asks for three or more automation tests per framework, with at least one that is not tier 1. The tests live in `Private/AudioFramework/Tests/AudioFrameworkTests.cpp`, in the style of `Private/CinematicFramework/Tests/CinematicFrameworkTests.cpp`, and the names start with `Awaken.Audio.` so that one command runs them all.

**The macro, as the repo uses it**

```cpp
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioMixPriorityTest, "Awaken.Audio.Mix.Priority",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAudioMixPriorityTest::RunTest(const FString& parameters){
    // arrange, act, assert with TestEqual and TestTrue
    return true;
}
```

**Tier 1 tests** need no world and no assets. They call the pure functions that the earlier steps kept separate on purpose:

| Test name | What it checks | Function under test |
| --- | --- | --- |
| `Awaken.Audio.Mix.Priority` | A higher priority outranks a lower one; on a tie the later start wins; the resolver is a pure function of the entries (Index A108 S6-F25) | `UAudioSubsystem::outranks` (Step 7) |
| `Awaken.Audio.Voice.Drop` | With the voice limit reached, a Dialogue line is never dropped for an Ambient one, and the lowest class goes first, then the farthest, then the oldest | `chooseVoiceToDrop` (Step 9) |
| `Awaken.Audio.Music.Hysteresis` | Combat is entered at `combatEnter` and left only below `combatExit`; the hold time delays the fall; Scene and Menu win at once; `None` comes back only while `isSilenceHeld` is set | `FMusicDirectorLogic::decide` (Step 13) |
| `Awaken.Audio.Danger.Score` | With `fullScore` and `awareFactor` passed in: Idle adds nothing; Aware adds `weight × awareFactor`; the sum is clamped to 1 | `UAudioListenerComponent::computeDangerScore` (Step 11) |
| `Awaken.Audio.Tags.Registered` | Every native tag of Step 2 resolves to a valid tag; `getSourceTags` and `getMixTags` have no duplicates | `AudioTags` (Step 2) |
| `Awaken.Audio.Assets.Ids` | `makeAssetId` of each data asset type gives the same id as `GetPrimaryAssetId` of a loaded default object | Step 4 |
| `Awaken.Audio.Mapping.Validate` | A mapping table with a duplicate row, a missing sound tag, a server-only channel or a `Cosmetic.Received` row with an empty `payloadTag` fails the data check with the right reason | `IsDataValid` (Step 4, Step 8) |

The first three are the core and protect the rules that are easiest to break by accident. Keep the other four short.

**Tier 2 tests** need the editor world or a loaded asset. They check what the pure tests cannot:

| Test name | What it checks |
| --- | --- |
| `Awaken.Audio.Mix.Engine` | The first verify-at-test item of Step 7 (items 2 and 3, the click and the dip, are listening tests): with two mixes pushed in the order low then high, the effective class volume is the high one, and after popping the high one it returns to the low one. If the engine multiplies instead, **this test fails and tells you to use the single runtime-built mix fallback of Step 7**. |
| `Awaken.Audio.Settings.Volumes` | `applyUserVolumes` with a stored 0 for Music gives class volume 0 on the music class (Step 14) |
| `Awaken.Audio.Messages.Adapters` | Broadcast a `Cosmetic.Received` message with a mapped `eventTag`: the subsystem requests exactly one sound; a `WeaponBroke` event requests none from the unlock or the hotbar adapter (the double-play rule of Step 8) |
| `Awaken.Audio.World.Release` | After a simulated `GameFlow.LoadStarted`, the mix stack is empty, no pending thunder remains and the cover gate is closed to non-exempt sources; a simulated `Loading.Finished` opens it again (Step 14) |

The first one is the most valuable: it is the only way to learn the engine's real mix behaviour before the whole mix system depends on it. Run it as soon as Step 7 compiles.

**Running them**

- In the editor: open **Tools > Session Frontend > Automation**, filter by `Awaken.Audio`, tick the tests, press Start.
- From the editor console: `Automation RunTests Awaken.Audio`
- From the command line, headless: `UnrealEditor-Cmd.exe TheAwaken.uproject -ExecCmds="Automation RunTests Awaken.Audio; Quit" -unattended -nullrhi`

A tier 1 test that fails is a bug in the code. A tier 2 test that fails may be a wrong assumption about the engine, so read its message before changing anything.

**Check:** all seven tier 1 tests pass in under a second with no assets loaded; the four tier 2 tests pass in the editor; deliberately break `outranks` (swap the tie rule) and watch `Awaken.Audio.Mix.Priority` go red.

## Integration with the existing game frameworks

Audio is a listener. It never calls into another framework to ask for a sound, and no other framework calls into Audio (Doc00 4.2). So "integration" here means three things: which messages and queries Audio reads, which of them exist today, and which small changes other frameworks owe to Audio.

### What exists today and what waits

| Source | What Audio reads | Used in | State in the repo |
| --- | --- | --- | --- |
| Cosmetic events (B21) | `Cosmetic.Received`, `FS_CosmeticEvent` | Step 8 | **Exists.** Most sounds come through here |
| Hotbar / Inventory | the hotbar-changed message | Step 8 | Exists |
| Progression | `Progression.UnlockGranted` | Steps 8, 13 | Exists |
| Time | `Time.PhaseChanged`, `Time.SeasonChanged`, `Time.SkipStarted/Ended` | Steps 12, 14 | Exists |
| Weather | `Weather.Changed`, `getRainStrength`, `getSnowStrength` | Step 12 | Exists |
| Environment (B21) | `Environment.LightningFlash`, `UWaterRegistrySubsystem` | Steps 11, 12 | Exists. **No wind getter** |
| Shelter (B14) | `getShelter()->getShelterState()` | Step 11 | Exists |
| Settings (B17) | `Settings.Changed`, `UAwakenGameUserSettings::getValue` | Step 14 | Exists. **No pause message** |
| Game flow (B06) | `GameFlow.LoadStarted`, `ReadyForGameplay` | Step 14 | Exists |
| Loading (B16) | `Loading.Finished`, `Loading.Failed` | Step 14 | Exists. **No message when the cover goes up** |
| Cinematic | `Cinematic.SceneStarted/Ended`, `musicStateTag` | Steps 13, 14 | Exists |
| Localization | `getActiveCulture`, `hasVoice` | Step 9 | Exists |
| Character animation (R07) | footstep notifies, climbing, diving | Step 10 | **Not built.** `UAnimNotify_AwakenFootstep` waits for the first walk cycle |
| Life state (B02) | Downed, Dead, Revive | Steps 11, 13 | **Not built.** Tested with the dev commands |
| Dialogue | voice line start and end | Step 9 | **Not built.** `DialogueComponent.h` is a placeholder |
| AI (B12) | enemy awareness | Step 11 | **Not built.** Reached by `IBPI_AudioDangerSource` |
| Combat | hits, blocks, weapon breaks | Step 8 | Through cosmetic events (B21) only, nothing direct |
| Harvest, Building, Processing, Transport, Survival, VFX | tool, build, craft, ride, hunger sounds | Step 8 | **Not built.** Each raises cosmetic events (B21) when it exists, and Audio needs a mapping row, not code |

The last row is the one that matters for planning. Because the table of Step 8 is data, a framework that is built later needs **zero changes to Audio**: its owner adds an event tag and the designer adds a mapping row. That is the reason to keep the adapter list short and the mapping table long.

### Changes other frameworks owe to Audio

All of these are change reports (Doc00 6), not edits you make yourself in someone else's framework. Each is small.

| To | Change | Why | Blocks |
| --- | --- | --- | --- |
| B21 Environment | In `resolveRadius`, one line that reads the hearing distance of an event from the audio tuning when the event has none (the B21 hearing-distance change in Step 6) | One distance for sound and for AI hearing | nothing, there is a default |
| B21 Environment | `getWindStrength()` on `AEnvironmentManager` | The wind input of the ambience beds | the Wind input only |
| B21 Environment | A distance query on the water registry (deferred: revisit after the beds are tuned) | A smoother shore sound than a placed zone | nothing |
| B17 UI | `T_UI_PauseChanged` with `FS_UIPauseChangedMessage{isPaused}` raised from `ULocalUIManager::updatePause` | The Pause mix | the Pause mix in play |
| B12 AI | The enemy implements `IBPI_AudioDangerSource` | The danger estimate and the combat music | combat music in play |
| B02 Life state | Messages for Downed, Dead and Revive (or a documented tag set) | Downed mix and stingers | those two |
| B21 Cosmetic events | The pickup event needs a payload that names the item class | Pickup sounds by item type | the pickup row |
| B21 / Detail tags | A detail tag for `NPCVoice` and `PlayerBodySound` (B21-IG-4) | The two sources the data check cannot place yet | those two sources |
| B16 Loading | A `Loading.Started` message (payload `FS_LoadingMessage`) raised when the cover goes up | Closes the cover gate at the right moment, instead of at the world change with a timer as the net (Step 14, item 6) | nothing, there is a stand-in |
| Spec sections 4 and 9 | The new files of this guide are not in the file list of Doc R09 9, and `Audio.FailReason.SpeakerBusy` and `Audio.Music.Stinger.Unlock` are not in section 4 | Keeps the spec in step with the code | nothing |

None of these stops you from finishing Steps 1 to 16. Every blocked item has a stand-in in Step 15 that lets you test the Audio side now.

**Order to ask in.** First, in one message: the two Doc R09 tag additions and file-list update, B02 (Downed, Dead and Revive messages) and B21 (the wind getter and the B21-IG-4 detail tag, which needs a designer decision). Ask B12, B17, B16 and R01 when each framework is being built. Pause is never polled: Audio waits for the B17 message. The ready-to-send text is in the doc "Audio Framework — Change Reports to Other Owners".

### Rules to keep when you add integrations later

- A new listener is one adapter in `registerListeners()` and one row in the channel table of Step 8. Do not add a new subsystem for it.
- Every payload struct that Audio reads is read-only to Audio. If a field is missing, ask the owner; never add a field to someone else's struct.
- A message that fires on the server and the clients (the cinematic scene message) is filtered by local player first, and played second.
- Audio holds no gameplay state. If something would need to be saved, it belongs to the framework that owns the cause, not to Audio.

## Testing, verification and troubleshooting

The automated tests are in Step 16, and each step has its own **Check** paragraph. This section is the whole-framework pass to run once all sixteen steps are in, and the table of what to look at first when a sound is wrong.

### Before you test

1. The project compiles with no warnings in `AudioFramework/`, in Development Editor and in Development Server (the server build must not create the subsystem).
2. `Automation RunTests Awaken.Audio` is green (Step 16).
3. The data check (**Tools > Data Validation**) reports no errors for the five Primary Asset Types, the tuning asset and the mapping tables.

### Manual checklist on the test map

Work down the list in order. Each line names the step that should be blamed if it fails.

| # | Do this | You should hear or see | Step |
| --- | --- | --- | --- |
| 1 | Start the editor, open the menu | Menu music at the slider volume, no world sounds | 13, 14 |
| 2 | Set Music to 0, load the world | Music stays silent after the load | 14 |
| 3 | Swing a tool at a tree | One impact sound, positioned at the tree, not doubled | 8 |
| 4 | Walk on grass, stone, snow, then into water | The footstep changes with the surface and stops being a footstep in deep water | 10 |
| 5 | Walk toward a placed `AAudioZone` | The bed crossfades, no restart, no click | 12 |
| 6 | `Awaken.Weather.Set rain 100`, then step inside a shelter | Rain bed fades in over about 30 s, then is muffled indoors | 11, 12 |
| 7 | `Awaken.Audio.Thunder 20000` | Thunder after `distance / thunderSpeed` seconds | 12 |
| 8 | `Awaken.Audio.SetDanger 1`, then `0` | Combat music in, and out only after the hold time | 11, 13 |
| 9 | Start a cinematic scene | Scene mix, scene music, then back to the previous state | 13, 14 |
| 10 | Play 12 hit sounds at once at one place | The concurrency limit holds, no pile-up | 5, 6 |
| 11 | Start two voice lines | The higher priority wins; the other is dropped with a log line | 9 |
| 12 | Push two mixes with different priorities, pop the higher one | The effective mix follows the stack | 7 |
| 13 | Change level, then play | No mix from the old level remains (`ListMixes` is empty) | 7, 14 |
| 14 | Run as a client with a dedicated server (a `-server` launch, or PIE dedicated) | The server has no audio subsystem; the client has sound | 6 |
| 15 | Travel to another map through the loading cover, or join as a guest | World sounds are silent until the cover is gone; music and UI sounds still play | 14 |

Line 14 is the multiplayer check of Doc02 19.2: audio is local presentation, so it must be present on every client and absent from the server.

### Troubleshooting

| Symptom | Look at first | Likely cause |
| --- | --- | --- |
| A sound never plays | The log for `LogAwakenAudio` warnings | A refusal with a `FailReason` tag: unregistered sound tag, sound asset unresolved, concurrency limit, voice limit or speaker busy. No log line at all means a quiet skip: a cooldown, no audio device, or the cover gate |
| World sounds silent after a level change | `LogAwakenAudio` for a cover-gate warning | The gate stayed shut: `Loading.Finished` did not arrive and `coverGateTimeoutSeconds` has not run out yet |
| The sound plays, but silent | The sound's class in `DumpSounds` | The class is not under the Master class, or the user volume override is 0 |
| Plays twice | The channel table of Step 8 | Two adapters match the same event (the WeaponBroke case): map the cosmetic event only |
| Plays at the wrong place | The `location` field of the event | The raiser sent the actor's origin, not the hit point, or the instigator was not found |
| Music flutters between states | `Awaken.Debug.Audio` | Thresholds too close together, or `minHoldSeconds` of 0 in `DA_MusicRules` |
| The mix does not release | `ListMixes` | A pushed handle that was never popped; or a mix pushed from an actor that ended without `EndPlay` |
| Two mixes multiply instead of the last winning | The tier 2 test `Awaken.Audio.Mix.Engine` | The engine behaves differently from the assumption of Step 7: use the single runtime-built mix fallback |
| Ambience restarts at a zone border | The two zone bed components | The new bed was spawned before the old one faded, on the same component |
| Subtitles missing | `SubtitlesEnabled` and `hasVoice` | The setting is off, or the voice exists for the culture and the text is not asked for |
| Nothing plays in a packaged build | The asset manager settings | One of the five Primary Asset Types is missing from the cook rules (Step 1) |
| Footsteps silent on one surface | `resolveSurface` order of Step 10 | The physical material has no row in `DA_SurfaceMap` |

### Done when

- All sixteen Check paragraphs pass.
- The seven tier 1 and four tier 2 tests pass.
- The manual checklist is green, with the items that wait on other frameworks (those involving B02, B12 and R07) tested by the dev commands.
- The change reports of the integration section are filed with their owners.

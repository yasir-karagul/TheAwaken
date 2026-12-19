# Loading Screen Framework — Step-by-Step Implementation Guide

> **AMENDED Dec 2026 for the field tablet (Doc B17 v5).** The pause menu is now the Settings page of the field tablet, and its Exit entry is still a quit to the Main Menu with **no cover**. **Start Again is removed from the UI**, so the two Start Again rows below (`T_Loading_Reason_StartAgain`, and the new pawn after Start Again) are **dormant**: keep the reason tag, do not wire a caller now. Nothing else changes.

Nov 16, 2026 · @silver

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| Gate `Loading.Gate.ShadersReady` (new) | Added to MenuToWorld, ReloadSave, JoinSession and StartAgain. `checkShadersReady` (in the tick) opens it once MapLoaded and PawnReady are open, the preload is done and both PSO counters are 0, or after `shadersReadyTimeoutSeconds` (10). It never fails the load. | D10, FIX-6 |
| `UAwakenPreloadSubsystem` (new) | Game instance subsystem. `beginPreload` loads the module primary assets and the soft references in the module settings, then the soft references inside the loaded data assets; handles are held for the session. `showLoading` starts it. | FIX-7 |
| `findLayerHost` | The found host is cached (weak) instead of walking every object each time. | OPT-LDS-002 |
| Build.cs | Needs `RHI` and `RenderCore` (PSO counters). | FIX-6 |
| Game Flow wiring | Game Flow now drives the cover (see B06); a failed cover offers Retry and Return to menu that work. | SIM-LOAD-001/002 |

---
> **AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** Optimization decision D10 and cards FIX-6, FIX-7 added a new gate and a preload to this framework. What changed in this guide, and nothing else:
> 1. **A new gate, `Loading.Gate.ShadersReady` (D10, FIX-6, OPT-LDS-001).** Every covered reason now waits for it. It opens when the GPU pipeline states are built (`PipelineStateCache::NumActivePrecacheRequests` and `FShaderPipelineCache::NumPrecompilesRemaining` are both 0) **and** the asset preload is done, **or** after `shadersReadyTimeoutSeconds` (10 s, "a starting value to be tested") from the cover going up, whichever comes first. It is a soft gate: it never fails the load. It does not start checking until `MapLoaded` and `PawnReady` are open. Each machine waits for its own pipeline states. The two engine counters are internals: verify their meaning after an engine update. `T_Loading_Gate_ShadersReady` is in `T_LoadingScreenFramework.h`; `AwakenLoadingSettings.cpp` adds it to every reason's required gates.
> 2. **New `UAwakenPreloadSubsystem` (FIX-7).** A game instance subsystem. `beginPreload()` (called when a cover goes up, once per session) loads every primary data asset of the module and the soft references of the module's settings (phase 1), then the soft references those data assets hold (phase 2), and keeps them loaded for the session. After that a `LoadSynchronous` at a use site returns at once instead of stalling the game thread. Twelve OPT ids feed it: OPT-CLS-002, OPT-CMB-001, OPT-ABL-001, OPT-HRV-002, OPT-TRN-002, OPT-BLD-004, OPT-SPN-001, OPT-AI-006, OPT-ANI-004, OPT-VFX-001, OPT-UI-001, OPT-UI-002. `isPreloadComplete()` is what the gate reads.
> 3. **The host found by the last search is kept** (OPT-LDS-002) instead of walking all objects again.
> 4. **Game Flow now drives the cover** (Doc B06 Step 6, rewritten): B06 shows the cover, opens the gates it owns and completes on `Loading.Finished`. `Loading.Failed`, `Loading.RetryRequested` and `Loading.ReturnToMenuRequested` are heard by B06.
> 5. **Not changed:** the reasons, the other gates, the phases, the timeouts, the failure dialogue and the two buttons.
> 6. Not yet written into this guide (read the files): `LoadingBridgeWidget` and `LoadingCoverWidget` (the Common UI side). Appendix X at the end has the new code.

## Overview

This guide builds the Loading Screen framework (Doc B16) in 13 steps, from deleting the empty placeholder files (step 0) to the two-player check (step 12). **One thing to know first: the seven Loading Screen files in the project zip exist but are empty (0 bytes).** They only reserve names, and step 0 deletes them. The Game Flow (B06), UI/HUD (B17) and Session/Lobby (B20) frameworks that call it are empty too. So this guide writes the framework from the B16 spec, in the code style your finished frameworks use (Session Handshake, Localization, Time).

The framework shows one cover screen on the local machine, keeps it up across the map switch, and lifts it only when every required readiness gate is open. Nothing is replicated and nothing is saved.

**The cover is one screen, with no tips and no progress bar.** It is one widget with a background image, the game name and a small looping symbol (a turning half circle, three dots, or similar) that shows the game is still working. There are two background images, chosen by the reason and never at random: the main image, and a different one for a reload after death. A join and a Start Again use the main image. Quitting to the Main Menu and starting the game show no cover. The engine-level screen of step 9 hides the map switch for the menu.

### What each loading reason needs

This is the table from Doc B16 3.1 and 3.3. Steps 4 and 7 turn it into data and code. BootToMenu and WorldToMenu of the original spec are gone: neither needs a cover (designer decision, see the amendment in B16).

| Reason tag | Cover | Required gates | Timeout (s) |
| --- | --- | --- | --- |
| Loading.Reason.MenuToWorld | Yes, main image | MapLoaded, SaveRestored, PawnReady, CharacterRestored, GroundReady | 60 |
| Loading.Reason.ReloadSave | Yes, reload image | MapLoaded, SaveRestored, PawnReady, CharacterRestored, GroundReady | 60 |
| Loading.Reason.JoinSession | Yes, guest only, main image | MapLoaded, PawnReady, CharacterRestored, GroundReady, WorldStateReceived, SleepSkipDone | 90 |
| Loading.Reason.SubLevelEntry | No (designer-approved) | none | n/a |
| Loading.Reason.StartAgain | Yes, host and guest (B17 3.15), main image | MapLoaded (opened at once), PawnReady, CharacterRestored, GroundReady | 60 (proposed) |

### How one load runs

1. Game Flow (B06) calls `showLoading(reason)`. The cover goes onto the top-most Common UI layer.
2. The engine starts the map switch. The MoviePlayer bridge starts an engine-level screen, because widgets die with the old map. It does this for every map switch after the game has started, with or without a cover (so quitting to the Main Menu is covered too).
3. The engine's post-load-map event opens the MapLoaded gate and the cover is built again on the new map.
4. Each framework calls `openGate(gate)` when its part is ready. This framework opens GroundReady and SleepSkipDone itself.
5. When every required gate is open and the minimum show time has passed, the cover fades and the `Loading.Finished` message is sent.
6. If a gate stays closed past the timeout, or the map fails to load, a failure dialogue offers Try Again and Return To Main Menu. This framework builds that dialogue (step 5) and puts it on the same top-most layer, above the cover.

## Before you start

The project's build file lacks five modules this framework needs, and four of the frameworks it talks to are not written yet. Plan for that: the guide marks each hook as "call this once B06 exists" instead of assuming code that isn't there.

### What the project zip contains

| Piece | State in the zip | What it means for this guide |
| --- | --- | --- |
| Loading Screen (B16), 7 files | All 0 bytes, kept as name placeholders | Step 0 deletes them. The same names are recreated in steps 2 to 9 |
| TheAwaken.Build.cs | No CommonUI, UMG, Slate, SlateCore or MoviePlayer. Has `AssetRegistry` (private) for the Camera framework | Step 1 adds the five modules and removes nothing |
| Localization (R10) | Complete, 14 files | Used for the game name and the failure text (`getText`, `getReasonText`) |
| Time (R12) | Complete; `UTimeSubsystem::isGroupSleepSkipRunning()` exists | Used by the SleepSkipDone gate |
| Session Handshake (B05) | Complete | Pattern for subsystem, settings, tags and tests |
| Save (R13) | 32 of 34 files filled. `T_SaveFramework.h` already declares `T_Save_FailReason_RestoreNotFinished` and `T_Save_FailReason_SlotUnreadable` | Reads the SaveRestored gate (step 11). Both tags are used as they are |
| Game Flow (B06) | 6 of 6 files empty | The caller. Step 11 lists the exact calls to add |
| UI/HUD (B17) | 15 of 15 files empty | Owns the layer container (B17 3.2). This framework owns what sits on the Loading layer: the cover and its failure dialogue (step 5). Step 5 defines a small interface that B17 implements to host them |
| Session/Lobby (B20) | 6 of 6 files empty | Calls the join cover. Step 11 |
| Dev Tools (B22) | 2 of 4 files empty | Step 12 follows the per-framework DevTools pattern of Equipment |

### Code rules to follow (Doc02 section 20)

- camelCase for every variable and function, no `b` prefix on booleans.
- Types: `E_` enum, `FS_` struct, `UBPI_`/`IBPI_` interface, `T_` tag variable. This framework has no delegate types: its four events are Gameplay Messages (open item 11). Enum values are PascalCase.
- `if(x){` on one line, `}` alone on its line, `}else{` joined, braces always.
- Names Unreal forces (`Initialize`, `Deinitialize`, `ShouldCreateSubsystem`, `Execute_` functions) keep their engine spelling.

### Files to create

Paths are under `TheAwaken/`. The same tree is used under `Public/` and `Private/` (Doc02 20.3). "Placeholder name" means the file is in your zip as an empty file and step 0 deletes it; the guide then creates the same name again, so the names you reserved are kept.

| File | State | Holds |
| --- | --- | --- |
| Public/LoadingScreenFramework/00Enums/`E_LoadingScreenFramework.h` | New | `E_LoadingPhase`, `E_LoadingFailChoice` |
| Public/LoadingScreenFramework/01Structs/`S_LoadingScreenFramework.h` | Placeholder name | `FS_LoadingScreenRow`, `FS_LoadingReasonRule`, `FS_LoadingPresentation`, `FS_LoadingMessage, FS_LoadingState` |
| Public/LoadingScreenFramework/02Tags/`T_LoadingScreenFramework.h` (+ .cpp in Private) | Placeholder name | Reason, gate and fail-reason tags |
| Public/LoadingScreenFramework/03Interfaces/`BPI_LoadingLayerHost.h` | New | The hook B17 implements |
| Public/LoadingScreenFramework/`AwakenLoadingSettings.h`/.cpp | New | Developer settings: rules, timeouts, ground radius |
| Public/LoadingScreenFramework/`LoadingCoverWidget.h`/.cpp | New | C++ base of W\_LoadingScreen |
| Public/LoadingScreenFramework/`LoadingBridgeWidget.h`/.cpp | New | C++ base of the engine-level bridge widget |
| Public/LoadingScreenFramework/`LoadingFailureWidget.h` (.cpp in step 8) | New | C++ base of W\_LoadingFailure, the failure dialogue (B16 3.6) |
| Public/LoadingScreenFramework/`LoadingScreenSubsystem.h`/.cpp | Placeholder name | `ULoadingScreenSubsystem` |
| Public/LoadingScreenFramework/`MoviePlayerBridgeSubsystem.h`/.cpp | Placeholder name | `UMoviePlayerBridgeSubsystem` |
| Private/LoadingScreenFramework/DevTools/`LoadingDevCommands.cpp` | New | Console commands (step 12) |
| Private/LoadingScreenFramework/Tests/`LoadingScreenTest.cpp` | New | Automation tests (step 12) |
| Content: DT\_LoadingScreen, W\_LoadingScreen, W\_LoadingScreenBridge, W\_LoadingFailure, DT\_ReasonText rows, ST\_Reasons and ST\_UI entries | New | Step 10 |

**Two name changes from the spec.** B16 section 8 says `FLoadingScreenRow` in `S_LoadingScreenRow.h`. Doc02 20.2 and 20.3 require the `FS_` prefix and one struct file per framework, so the row lives in `S_LoadingScreenFramework.h`. The settings class follows the handshake pattern (`AwakenHandshakeSettings`), so it is `UAwakenLoadingSettings`.

## Implementation steps

Build and compile after steps 1, 3, 8 and 9. Steps 4 to 7 do not build on their own: the settings class of step 4 names widget classes that step 5 declares, the failure widget of step 5 calls the subsystem (so its `.cpp` waits for step 8), and the subsystem is declared in step 6 and defined across steps 7 and 8. A line marked *Verify* names an engine call whose exact signature should be checked against UE 5.8; your own code already carries the same kind of note.

### Step 0. Delete the empty placeholder files

The zip holds seven empty files that reserve this framework's names, so that no agent invents other names and causes conflicts. This guide uses exactly those names (see "Files to create"), so the reservation is no longer needed and the empty files would only get in the way: an empty header that another file includes declares nothing, and the compiler then reports the class as undeclared.

Before step 1, delete the two folders (every file in them is 0 bytes):

- `Public/LoadingScreenFramework`
- `Private/LoadingScreenFramework`

The steps below create the files again, one by one, under the same names. I searched your zip: no other file includes any of these seven, so the delete cannot break another framework.

**Check:** after deleting, regenerate the project files so the IDE stops listing the removed files. Then continue with step 1. Because the files are gone, a step that includes a header you have not written yet fails with "cannot open include file". That is why steps 4 to 7 are not built: the order of the steps already prevents it.

### Step 1. Add the modules and the Common UI plugin

In `TheAwaken.Build.cs`, add `UMG`, `Slate`, `SlateCore` and `CommonUI` to the public list (the widget base classes sit in public headers) and `MoviePlayer` to the private list. Keep every existing entry. In particular, `AssetRegistry` in the private list stays: the Camera framework's `DA_ScreenEffectMapping.cpp` needs it.

```csharp
// Add these four to the existing PublicDependencyModuleNames.AddRange(...) list:
"UMG", "Slate", "SlateCore", "CommonUI"

// Add this as a new line below the existing PrivateDependencyModuleNames line. Do not change that line (AssetRegistry stays):
PrivateDependencyModuleNames.Add("MoviePlayer");
```

In `TheAwaken.uproject`, enable the plugin: `{ "Name": "CommonUI", "Enabled": true }`. If the linker later asks for `FUIInputConfig`, add the `CommonInput` module as well.

Common UI also needs its standard project setup before an activatable widget gets input: in Project Settings, Engine, General Settings, set the Game Viewport Client Class to `CommonGameViewportClient`, and assign the Common Input Settings data (the default input actions). B17 will own this setup; until B17 exists, do it by hand so the cover can be tested. *Verify* the exact setting names against UE 5.8.

**Check:** regenerate project files and build. Nothing else has changed, so it must still compile.

### Step 2. Declare the tags

Create the two tag files. The first ten tags are in the tag registry. `Loading.Reason.BootToMenu` and `Loading.Reason.WorldToMenu` are in the registry today and must be removed from it (B16 no longer has them). `CharacterRestored` is named in B16 3.3 but is missing from the registry, the four `Loading.FailReason.*` tags are new, and so are `Loading.Reason.StartAgain` (open item 14) and the four message channels `Loading.Finished`, `Loading.Failed`, `Loading.RetryRequested` and `Loading.ReturnToMenuRequested` (open item 11). Add all ten to the registry as PROPOSED (Doc02 section 2).

`Public/LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Reasons (B16 3.1)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Reason_MenuToWorld);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Reason_ReloadSave);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Reason_JoinSession);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Reason_SubLevelEntry);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Reason_StartAgain);   // PROPOSED, B17 3.15 and B20 3.12 (open item 14)

// Gates (B16 3.3)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_MapLoaded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_SaveRestored);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_PawnReady);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_CharacterRestored);   // PROPOSED name, missing from the registry
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_GroundReady);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_WorldStateReceived);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_SleepSkipDone);

// Fail reasons (PROPOSED, Doc02 section 6: a failure is explained by a tag)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_FailReason_GateTimeout);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_FailReason_MapLoadFailed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_FailReason_SaveInvalid);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_FailReason_SaveAndBackupRefused);

// Message channels (PROPOSED, Doc02 11): the four events, local to each machine. Payload FS_LoadingMessage.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Finished);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Failed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_RetryRequested);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_ReturnToMenuRequested);
```

`Private/LoadingScreenFramework/02Tags/T_LoadingScreenFramework.cpp`

```cpp
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Loading_Reason_MenuToWorld, "Loading.Reason.MenuToWorld");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_Reason_ReloadSave, "Loading.Reason.ReloadSave");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_Reason_JoinSession, "Loading.Reason.JoinSession");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_Reason_SubLevelEntry, "Loading.Reason.SubLevelEntry");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_Reason_StartAgain, "Loading.Reason.StartAgain");

UE_DEFINE_GAMEPLAY_TAG(T_Loading_Gate_MapLoaded, "Loading.Gate.MapLoaded");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_Gate_SaveRestored, "Loading.Gate.SaveRestored");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_Gate_PawnReady, "Loading.Gate.PawnReady");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_Gate_CharacterRestored, "Loading.Gate.CharacterRestored");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_Gate_GroundReady, "Loading.Gate.GroundReady");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_Gate_WorldStateReceived, "Loading.Gate.WorldStateReceived");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_Gate_SleepSkipDone, "Loading.Gate.SleepSkipDone");

UE_DEFINE_GAMEPLAY_TAG(T_Loading_FailReason_GateTimeout, "Loading.FailReason.GateTimeout");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_FailReason_MapLoadFailed, "Loading.FailReason.MapLoadFailed");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_FailReason_SaveInvalid, "Loading.FailReason.SaveInvalid");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_FailReason_SaveAndBackupRefused, "Loading.FailReason.SaveAndBackupRefused");

UE_DEFINE_GAMEPLAY_TAG(T_Loading_Finished, "Loading.Finished");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_Failed, "Loading.Failed");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_RetryRequested, "Loading.RetryRequested");
UE_DEFINE_GAMEPLAY_TAG(T_Loading_ReturnToMenuRequested, "Loading.ReturnToMenuRequested");
```

### Step 3. Enums and structs

`Public/LoadingScreenFramework/00Enums/E_LoadingScreenFramework.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "E_LoadingScreenFramework.generated.h"

/** The cover's life. Hidden means no cover; Failed means the cover is up and the failure dialogue is showing. */
UENUM(BlueprintType)
enum class E_LoadingPhase : uint8{
    Hidden,
    Showing,
    Lifting,
    Failed
};

/** The two buttons of the failure dialogue (B16 3.6). */
UENUM(BlueprintType)
enum class E_LoadingFailChoice : uint8{
    TryAgain,
    ReturnToMainMenu
};
```

`Public/LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "GameplayTagContainer.h"
#include "LoadingScreenFramework/00Enums/E_LoadingScreenFramework.h"
#include "S_LoadingScreenFramework.generated.h"

/** B16 3.4. One row of DT_LoadingScreen is one screen: a background image and the reasons that use it. The row name is the ScreenID. */
USTRUCT(BlueprintType)
struct FS_LoadingScreenRow : public FTableRowBase{
    GENERATED_BODY()

    /** The reasons that use this screen. A row with an empty list is the fallback for any reason that has no row of its own. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTagContainer reasonTags;

    /** The one background image of this screen. A soft reference (Doc02 19.8). Empty means the plain black cover with the game name. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UTexture2D> backgroundImage;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", Units = "s"))
    float minimumShowSeconds = 2.0f;
};

/** B16 3.1 and 3.3 as data: whether a reason gets a cover, which gates it waits for and how long it may wait. */
USTRUCT(BlueprintType)
struct FS_LoadingReasonRule{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag reasonTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool showsCover = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTagContainer requiredGates;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", Units = "s"))
    float timeoutSeconds = 60.0f;

    /** True only for StartAgain: the world is already loaded when the cover is asked for, so no map load will follow and MapLoaded opens at once. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool mapAlreadyLoaded = false;
};

/** What the cover widget is told to show. Built when the cover goes up. */
USTRUCT(BlueprintType)
struct FS_LoadingPresentation{
    GENERATED_BODY()

    /** Loaded before the map switch so the engine-level bridge widget can draw it without touching the asset system. */
    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<UTexture2D> background = nullptr;

    UPROPERTY(BlueprintReadOnly)
    FText title;
};

/** The payload of the four loading messages (Doc02 11). failCode is set only on Loading.Failed. */
USTRUCT(BlueprintType)
struct FS_LoadingMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag reason;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag failCode;
};

/** B16 section 4. Runtime only, never saved. */
USTRUCT(BlueprintType)
struct FS_LoadingState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_LoadingPhase phase = E_LoadingPhase::Hidden;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag reason;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTagContainer requiredGates;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTagContainer openGates;

    UPROPERTY(BlueprintReadOnly)
    FName screenId;

    /** Real seconds (FPlatformTime::Seconds). Real time, not game time: no world exists during a map switch (Doc02 19.4). */
    UPROPERTY(BlueprintReadOnly)
    double startTime = 0.0;

    UPROPERTY(BlueprintReadOnly)
    float timeoutSeconds = 60.0f;

    UPROPERTY(BlueprintReadOnly)
    float minimumShowSeconds = 0.0f;
};
```

**Check:** build. The generated headers confirm the file names match.

### Step 4. The settings class (rules and tuning as data)

B16 says timeouts, the ground radius and the required gates are tuning data. This class holds them and is edited under Project Settings, Awaken, Loading Screen. The default rules are built on first use rather than in the constructor, because native tags may not be registered yet when the settings object is constructed.

`Public/LoadingScreenFramework/AwakenLoadingSettings.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h"
#include "AwakenLoadingSettings.generated.h"

class UDataTable;
class ULoadingCoverWidget;
class ULoadingBridgeWidget;
class ULoadingFailureWidget;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Loading Screen"))
class THEAWAKEN_API UAwakenLoadingSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UAwakenLoadingSettings();

    static const UAwakenLoadingSettings* get();

    /** QUERY. Designer overrides first, then the built-in B16 table. Null means the reason is unknown. */
    const FS_LoadingReasonRule* findRule(FGameplayTag reasonTag) const;

    /** QUERY. The ground-ready radius never exceeds the fixed streaming range (B16 3.3, PROPOSED). */
    float getEffectiveGroundRadius() const;

    /** DT_LoadingScreen, rows of FS_LoadingScreenRow. Empty means the plain black cover with the game name. */
    UPROPERTY(Config, EditAnywhere, Category = "Assets", meta = (RequiredAssetDataTags = "RowStructure=/Script/TheAwaken.S_LoadingScreenRow"))
    TSoftObjectPtr<UDataTable> screenTable;

    /** W_LoadingScreen, a Blueprint child of ULoadingCoverWidget. */
    UPROPERTY(Config, EditAnywhere, Category = "Assets")
    TSoftClassPtr<ULoadingCoverWidget> coverWidgetClass;

    /** W_LoadingScreenBridge, a Blueprint child of ULoadingBridgeWidget. Shown by the engine while the map switches. */
    UPROPERTY(Config, EditAnywhere, Category = "Assets")
    TSoftClassPtr<ULoadingBridgeWidget> bridgeWidgetClass;

    /** W_LoadingFailure, a Blueprint child of ULoadingFailureWidget. The failure dialogue of B16 3.6. */
    UPROPERTY(Config, EditAnywhere, Category = "Assets")
    TSoftClassPtr<ULoadingFailureWidget> failureWidgetClass;

    /** Overrides of the built-in rules. A rule here replaces the default for the same reason tag. */
    UPROPERTY(Config, EditAnywhere, Category = "Rules")
    TArray<FS_LoadingReasonRule> reasonRules;

    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "0", Units = "s"))
    float fadeSeconds = 0.4f;

    /** How often the short-lived check runs while a cover is up (timeouts, ground, sleep skip, minimum time). */
    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "0.05", Units = "s"))
    float tickIntervalSeconds = 0.25f;

    UPROPERTY(Config, EditAnywhere, Category = "Ground", meta = (ClampMin = "0", Units = "cm"))
    float groundReadyRadiusCm = 5000.0f;

    /** PLACEHOLDER. The fixed streaming range of decision D1 lives in data elsewhere once that exists; point this at it then. */
    UPROPERTY(Config, EditAnywhere, Category = "Ground", meta = (ClampMin = "0", Units = "cm"))
    float streamingRangeCm = 20000.0f;

    UPROPERTY(Config, EditAnywhere, Category = "Ground", meta = (ClampMin = "0", Units = "cm"))
    float groundTraceUpCm = 200.0f;

    UPROPERTY(Config, EditAnywhere, Category = "Ground", meta = (ClampMin = "0", Units = "cm"))
    float groundTraceDownCm = 2000.0f;

    /** The ground must pass this many checks in a row, so one lucky frame does not lift the cover. */
    UPROPERTY(Config, EditAnywhere, Category = "Ground", meta = (ClampMin = "1"))
    int32 groundStableChecks = 2;

    /** Z order used only while no Common UI layer host exists (the interim path of step 7). */
    UPROPERTY(Config, EditAnywhere, Category = "Interim")
    int32 interimViewportZOrder = 10000;

    /** Text keys (Doc R10). PROPOSED names; add them to ST_UI in step 10. */
    UPROPERTY(Config, EditAnywhere, Category = "Text")
    FName gameNameKey = TEXT("UI.Loading.GameName");

    UPROPERTY(Config, EditAnywhere, Category = "Text")
    FName previousSaveNoticeKey = TEXT("UI.Loading.PreviousSaveLoaded");

    UPROPERTY(Config, EditAnywhere, Category = "Text")
    FName tryAgainKey = TEXT("UI.Loading.TryAgain");

    UPROPERTY(Config, EditAnywhere, Category = "Text")
    FName returnToMenuKey = TEXT("UI.Loading.ReturnToMenu");

private:
    static const TArray<FS_LoadingReasonRule>& defaultRules();
};
```

`Private/LoadingScreenFramework/AwakenLoadingSettings.cpp`

```cpp
#include "LoadingScreenFramework/AwakenLoadingSettings.h"
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"

namespace{

    FS_LoadingReasonRule makeRule(FGameplayTag reason, bool showsCover, float timeoutSeconds, bool mapAlreadyLoaded, std::initializer_list<FGameplayTag> gates){
        FS_LoadingReasonRule rule;
        rule.reasonTag = reason;
        rule.showsCover = showsCover;
        rule.timeoutSeconds = timeoutSeconds;
        rule.mapAlreadyLoaded = mapAlreadyLoaded;
        for(const FGameplayTag& gate : gates){
            rule.requiredGates.AddTag(gate);
        }
        return rule;
    }

}

UAwakenLoadingSettings::UAwakenLoadingSettings(){
    CategoryName = TEXT("Awaken");
    SectionName = TEXT("Loading Screen");
}

const UAwakenLoadingSettings* UAwakenLoadingSettings::get(){
    return GetDefault<UAwakenLoadingSettings>();
}

const TArray<FS_LoadingReasonRule>& UAwakenLoadingSettings::defaultRules(){
    static TArray<FS_LoadingReasonRule> rules;
    if(rules.Num() > 0){
        return rules;
    }
    const FGameplayTag mapLoaded = T_Loading_Gate_MapLoaded;
    const FGameplayTag saveRestored = T_Loading_Gate_SaveRestored;
    const FGameplayTag pawnReady = T_Loading_Gate_PawnReady;
    const FGameplayTag characterRestored = T_Loading_Gate_CharacterRestored;
    const FGameplayTag groundReady = T_Loading_Gate_GroundReady;

    rules.Add(makeRule(T_Loading_Reason_MenuToWorld, true, 60.0f, false, {mapLoaded, saveRestored, pawnReady, characterRestored, groundReady}));
    rules.Add(makeRule(T_Loading_Reason_ReloadSave, true, 60.0f, false, {mapLoaded, saveRestored, pawnReady, characterRestored, groundReady}));
    rules.Add(makeRule(T_Loading_Reason_JoinSession, true, 90.0f, false, {mapLoaded, pawnReady, characterRestored, groundReady, T_Loading_Gate_WorldStateReceived, T_Loading_Gate_SleepSkipDone}));
    rules.Add(makeRule(T_Loading_Reason_SubLevelEntry, false, 0.0f, false, {}));
    rules.Add(makeRule(T_Loading_Reason_StartAgain, true, 60.0f, true, {mapLoaded, pawnReady, characterRestored, groundReady}));   // PROPOSED: no map load, no save read, no world state (open item 14)
    return rules;
}

const FS_LoadingReasonRule* UAwakenLoadingSettings::findRule(FGameplayTag reasonTag) const{
    for(const FS_LoadingReasonRule& rule : reasonRules){
        if(rule.reasonTag == reasonTag){
            return &rule;
        }
    }
    for(const FS_LoadingReasonRule& rule : defaultRules()){
        if(rule.reasonTag == reasonTag){
            return &rule;
        }
    }
    return nullptr;
}

float UAwakenLoadingSettings::getEffectiveGroundRadius() const{
    return FMath::Min(groundReadyRadiusCm, streamingRangeCm);
}
```

**Check:** do not build yet. The settings class names `ULoadingCoverWidget`, `ULoadingBridgeWidget` and `ULoadingFailureWidget`, which step 5 creates, and the header tool cannot resolve a class that no header declares. The first build after this is at the end of step 8, where you also open Project Settings and confirm *Awaken, Loading Screen* appears.

The settings class is the one place the table of B16 3.3 lives. A designer who needs a different gate list for a reason edits `reasonRules` in `DefaultGame.ini` instead of changing code.

### Step 5. The layer hook and the three widget base classes

B16 says the cover is a Common UI widget on its own top-most layer. B17 owns the layer container (B17 3.2), but its layer table gives the cover and its failure dialogue to B16, so this framework builds both widgets and B17 only hosts them. B17 is empty, and Doc00 4.2 forbids a hard class reference to a framework that may not exist. So this framework defines a small interface, and B17's local UI manager will implement it later. This interface is an addition to B16, not part of the spec.

`Public/LoadingScreenFramework/03Interfaces/BPI_LoadingLayerHost.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_LoadingLayerHost.generated.h"

class ULoadingCoverWidget;
class ULoadingFailureWidget;

UINTERFACE(BlueprintType)
class UBPI_LoadingLayerHost : public UInterface{
    GENERATED_BODY()
};

/** Implemented by the B17 local UI manager. B17 owns the layer container; this interface lets B16 put its two widgets (cover and failure dialogue) on the Loading layer, the top-most Common UI stack. */
class IBPI_LoadingLayerHost{
    GENERATED_BODY()

public:
    /** Creates the cover on the Loading layer and returns it. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    ULoadingCoverWidget* pushLoadingCover(TSubclassOf<ULoadingCoverWidget> coverClass);

    /** Removes the cover. The widget may already be gone after a map change, so the host must accept an invalid pointer. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    void popLoadingCover(ULoadingCoverWidget* cover);

    /** Creates the failure dialogue on the Loading layer, above the cover, and returns it. Its buttons call ULoadingScreenSubsystem::chooseFailureAction. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    ULoadingFailureWidget* pushLoadingFailure(TSubclassOf<ULoadingFailureWidget> failureClass);

    /** Removes the dialogue. Accept an invalid pointer, as for the cover. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    void popLoadingFailure(ULoadingFailureWidget* failure);
};
```

`Public/LoadingScreenFramework/LoadingCoverWidget.h` and its `.cpp`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h"
#include "LoadingCoverWidget.generated.h"

/** C++ base of W_LoadingScreen. The Blueprint child draws; the subsystem only sends it these three events.
 *  The looping symbol is part of the Blueprint child and runs by itself from Construct. Nothing here drives it: there is no progress value. */
UCLASS(Abstract)
class THEAWAKEN_API ULoadingCoverWidget : public UCommonActivatableWidget{
    GENERATED_BODY()

public:
    ULoadingCoverWidget(const FObjectInitializer& objectInitializer);

    /** The Loading input mode. B17 3.3 says this mode is set by its owner, B16, and wins over the screen stack: game input blocked, cursor hidden. The pause key is not read because no game mapping context is active in this mode. */
    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;   // *Verify* the return type against 5.8

    UFUNCTION(BlueprintImplementableEvent, Category = "Loading")
    void showScreen(const FS_LoadingPresentation& presentation);

    UFUNCTION(BlueprintImplementableEvent, Category = "Loading")
    void showNotice(const FText& notice);

    /** Play the fade out over this many seconds. The subsystem removes the widget when the time is up. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loading")
    void beginLift(float fadeSeconds);
};
```

```cpp
#include "LoadingScreenFramework/LoadingCoverWidget.h"

ULoadingCoverWidget::ULoadingCoverWidget(const FObjectInitializer& objectInitializer) : Super(objectInitializer){
    SetVisibility(ESlateVisibility::Visible);   // a visible widget eats clicks, so nothing under the cover can be pressed
}

TOptional<FUIInputConfig> ULoadingCoverWidget::GetDesiredInputConfig() const{
    // UI-only input blocks the game; permanent capture with the hide flag hides the cursor. *Verify* the constructor overload against 5.8.
    return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::CapturePermanently, EMouseLockMode::DoNotLock, true);
}
```

`Public/LoadingScreenFramework/LoadingBridgeWidget.h` (its `.cpp` only includes the header)

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h"
#include "LoadingBridgeWidget.generated.h"

/** C++ base of W_LoadingScreenBridge, the widget the engine shows while the map switches (B16 3.7). It is a plain UUserWidget, not an activatable one:
 *  it lives outside every Common UI layer and has no local player. Keep it light: no bindings, no world access, and no UMG animation tracks,
 *  because the game thread is blocked while the map loads and a UMG animation freezes. The looping symbol is a Circular Throbber widget,
 *  which animates in Slate and not in UMG (step 9 and step 10). */
UCLASS(Abstract)
class THEAWAKEN_API ULoadingBridgeWidget : public UUserWidget{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintImplementableEvent, Category = "Loading")
    void showScreen(const FS_LoadingPresentation& presentation);
};
```

`Public/LoadingScreenFramework/LoadingFailureWidget.h` (header only for now)

B16 3.6 gives the player one dialogue with a plain message and two choices. This base class is the C++ side of it. The Blueprint child `W_LoadingFailure` draws the message and two buttons, and each button calls one function below. Both functions end in `ULoadingScreenSubsystem::chooseFailureAction`. The `.cpp` that does this calls the subsystem, whose header does not exist until step 6, so **write `LoadingFailureWidget.cpp` in step 8**, not now.

```cpp
#pragma once
#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "LoadingFailureWidget.generated.h"

/** C++ base of W_LoadingFailure (B16 3.6). It sits on the same Loading layer as the cover, above it. */
UCLASS(Abstract)
class THEAWAKEN_API ULoadingFailureWidget : public UCommonActivatableWidget{
    GENERATED_BODY()

public:
    ULoadingFailureWidget(const FObjectInitializer& objectInitializer);

    /** The dialogue has buttons, so it takes the cursor (B17 3.3, overlay with buttons). */
    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;   // *Verify* the return type against 5.8

    /** The message and both button labels arrive as finished text, never as keys. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loading")
    void showFailure(const FText& message, const FText& tryAgainLabel, const FText& returnToMenuLabel);

    UFUNCTION(BlueprintCallable, Category = "Loading")
    void pressTryAgain();

    UFUNCTION(BlueprintCallable, Category = "Loading")
    void pressReturnToMenu();
};
```

**Check:** do not build yet. The header above declares a constructor and three functions whose bodies come in step 8, so a build now would fail to link. The interface needs no implementer yet, because steps 7 and 8 fall back to a plain viewport layer when none is found.

### Step 6. The subsystem header

ULoadingScreenSubsystem is a game-instance subsystem, because the game instance survives a map change and the cover must stay up across it (B16 section 2). It never asks a gameplay framework for anything except one read in step 8.

`Public/LoadingScreenFramework/LoadingScreenSubsystem.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "Containers/Ticker.h"
#include "LoadingScreenFramework/00Enums/E_LoadingScreenFramework.h"
#include "LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h"
#include "LoadingScreenSubsystem.generated.h"

class ULoadingCoverWidget;
class ULoadingFailureWidget;
class UWorld;

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenLoading, Log, All);   // Doc B22 3.6 names the category LogAwakenLoading

UCLASS()
class THEAWAKEN_API ULoadingScreenSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;

    // ---- Commands (B16 3.2) ----
    /** COMMAND. Puts the cover up on this machine. A cover already up is kept and only its reason changes. A reason with no cover does nothing. */
    UFUNCTION(BlueprintCallable, Category = "Loading")
    void showLoading(FGameplayTag reasonTag);

    /** COMMAND. A framework says its gate is ready. Ignored when no cover is up. When every required gate is open the cover begins to lift. */
    UFUNCTION(BlueprintCallable, Category = "Loading")
    void openGate(FGameplayTag gateTag);

    /** COMMAND. A gate timed out, the map failed to load, or a save failed validation. Shows the failure dialogue (B16 3.6). */
    UFUNCTION(BlueprintCallable, Category = "Loading")
    void failLoading(FGameplayTag reasonTag, FGameplayTag failCode);

    /** COMMAND. The failure dialogue (step 5) calls it when a button is pressed. */
    UFUNCTION(BlueprintCallable, Category = "Loading")
    void chooseFailureAction(E_LoadingFailChoice choice);

    /** COMMAND. A one-time line on the cover, for example that the previous save was loaded (B16 3.6). */
    UFUNCTION(BlueprintCallable, Category = "Loading")
    void showLoadingNotice(FName textKey);

    // ---- Queries (never mutate) ----
    /** QUERY. True while a cover is up, lifting, or showing the failure dialogue. */
    UFUNCTION(BlueprintPure, Category = "Loading")
    bool isLoading() const;

    UFUNCTION(BlueprintPure, Category = "Loading")
    bool isGateOpen(FGameplayTag gateTag) const;

    UFUNCTION(BlueprintPure, Category = "Loading")
    FS_LoadingState getState() const;

    UFUNCTION(BlueprintPure, Category = "Loading")
    FS_LoadingPresentation getPresentation() const;

    /** QUERY. What the engine-level bridge screen draws. The cover's own screen while a cover is up; the main screen when none is (quit to the Main Menu). Never changes any state. */
    UFUNCTION(BlueprintPure, Category = "Loading")
    FS_LoadingPresentation getBridgePresentation() const;

    // ---- Events: four local Gameplay Messages, no delegates (Doc02 11 and 19.2) ----
    // Loading.Finished, Loading.Failed, Loading.RetryRequested and Loading.ReturnToMenuRequested.
    // The payload is FS_LoadingMessage. Listeners register on the Gameplay Message Subsystem (see steps 8, 9 and 11).

private:
    void chooseScreen(FGameplayTag reasonTag);
    FS_LoadingPresentation buildPresentation(FGameplayTag reasonTag, FName& outScreenId, float& outMinimumShowSeconds) const;
    void createCover();
    void removeCover();
    void createFailureWidget(const FText& message);
    void removeFailureWidget();
    UObject* findLayerHost() const;
    bool allRequiredOpen() const;
    void evaluate();
    void beginLift();
    void finishLoading();
    void sendMessage(FGameplayTag channel, FGameplayTag reasonTag, FGameplayTag failCode = FGameplayTag());
    void checkGroundReady();
    void checkSleepSkipDone();
    void startTicker();
    void stopTicker();
    bool onLoadingTick(float deltaSeconds);
    void onPostLoadMap(UWorld* loadedWorld);
    void onTravelFailure(UWorld* world, ETravelFailure::Type failureType, const FString& errorString);

    UPROPERTY(Transient)
    FS_LoadingState loadingState;

    UPROPERTY(Transient)
    FS_LoadingPresentation currentPresentation;

    UPROPERTY(Transient)
    TObjectPtr<ULoadingCoverWidget> cover;

    UPROPERTY(Transient)
    TObjectPtr<ULoadingFailureWidget> failureWidget;

    FText pendingNotice;
    double liftEndTime = 0.0;
    int32 groundStableCount = 0;
    bool coverClassMissing = false;

    FTSTicker::FDelegateHandle tickerHandle;
    FDelegateHandle postLoadMapHandle;
    FDelegateHandle travelFailureHandle;
};
```

**Check:** do not build yet. The header tool generates a call to every function marked BlueprintCallable or BlueprintPure, and the three overrides are needed for the class itself, so a `.cpp` without those bodies fails to link whether or not anything calls them. The first full build is after step 8.

### Step 7. The subsystem: show, gates, lift

This is the core. One short-lived ticker runs only while a cover is up (Doc02 section 5). It handles the minimum show time, the timeout, and the two gates this framework opens itself. Time is real seconds, because no world or game clock exists during a map switch.

`Private/LoadingScreenFramework/LoadingScreenSubsystem.cpp`, part 1

```cpp
#include "LoadingScreenFramework/LoadingScreenSubsystem.h"
#include "LoadingScreenFramework/AwakenLoadingSettings.h"
#include "LoadingScreenFramework/LoadingCoverWidget.h"
#include "LoadingScreenFramework/LoadingFailureWidget.h"
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"
#include "LoadingScreenFramework/03Interfaces/BPI_LoadingLayerHost.h"
#include "LocalizationFramework/LocalizationService.h"
#include "Blueprint/UserWidget.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Subsystems/LocalPlayerSubsystem.h"

DEFINE_LOG_CATEGORY(LogAwakenLoading);

void ULoadingScreenSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<ULocalizationService>();   // the game name and the failure text: it exists before this one
    collection.InitializeDependency<UGameplayMessageSubsystem>();   // the four events are messages (Doc02 11)
    postLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ULoadingScreenSubsystem::onPostLoadMap);
    if(GEngine != nullptr){
        travelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &ULoadingScreenSubsystem::onTravelFailure);   // *Verify* against 5.8
    }
}

void ULoadingScreenSubsystem::Deinitialize(){
    stopTicker();
    FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(postLoadMapHandle);
    if(GEngine != nullptr){
        GEngine->OnTravelFailure().Remove(travelFailureHandle);
    }
    Super::Deinitialize();
}

bool ULoadingScreenSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(outer);   // a dedicated server has no screen
}

// ---- Queries ----
bool ULoadingScreenSubsystem::isLoading() const{
    return loadingState.phase != E_LoadingPhase::Hidden;
}

bool ULoadingScreenSubsystem::isGateOpen(FGameplayTag gateTag) const{
    return loadingState.openGates.HasTagExact(gateTag);
}

FS_LoadingState ULoadingScreenSubsystem::getState() const{
    return loadingState;
}

FS_LoadingPresentation ULoadingScreenSubsystem::getPresentation() const{
    return currentPresentation;
}

bool ULoadingScreenSubsystem::allRequiredOpen() const{
    for(const FGameplayTag& gate : loadingState.requiredGates){
        if(!loadingState.openGates.HasTagExact(gate)){
            return false;
        }
    }
    return true;
}

// ---- showLoading ----
void ULoadingScreenSubsystem::showLoading(FGameplayTag reasonTag){
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    const FS_LoadingReasonRule* rule = settings->findRule(reasonTag);
    if(rule == nullptr){
        UE_LOG(LogAwakenLoading, Warning, TEXT("showLoading: unknown reason %s, no cover"), *reasonTag.ToString());
        return;
    }
    if(!rule->showsCover){
        UE_LOG(LogAwakenLoading, Log, TEXT("showLoading: %s has no cover"), *reasonTag.ToString());
        return;
    }

    if(isLoading()){
        // B16 3.2: keep the current cover and update the reason. Open gates stay open.
        const bool wasLifting = loadingState.phase == E_LoadingPhase::Lifting;
        removeFailureWidget();   // a showLoading call while the dialogue is up (for example from a console command) closes it
        loadingState.reason = reasonTag;
        loadingState.requiredGates = rule->requiredGates;
        loadingState.timeoutSeconds = rule->timeoutSeconds;
        loadingState.startTime = FPlatformTime::Seconds();   // the new reason gets its own timeout
        loadingState.phase = E_LoadingPhase::Showing;
        if(rule->mapAlreadyLoaded){
            loadingState.openGates.AddTag(T_Loading_Gate_MapLoaded);   // no map load will follow for this reason
        }
        if(wasLifting){
            createCover();   // a lift in progress is cancelled: the widget was already fading, so it is built again at full strength
        }
        UE_LOG(LogAwakenLoading, Log, TEXT("showLoading: cover already up, reason is now %s"), *reasonTag.ToString());
        startTicker();
        evaluate();
        return;
    }

    loadingState = FS_LoadingState();
    loadingState.phase = E_LoadingPhase::Showing;
    loadingState.reason = reasonTag;
    loadingState.requiredGates = rule->requiredGates;
    loadingState.timeoutSeconds = rule->timeoutSeconds;
    loadingState.startTime = FPlatformTime::Seconds();
    if(rule->mapAlreadyLoaded){
        loadingState.openGates.AddTag(T_Loading_Gate_MapLoaded);
    }
    groundStableCount = 0;
    coverClassMissing = false;
    chooseScreen(reasonTag);
    createCover();
    startTicker();
    UE_LOG(LogAwakenLoading, Log, TEXT("showLoading: %s, screen %s, %d gates required"), *reasonTag.ToString(), *loadingState.screenId.ToString(), loadingState.requiredGates.Num());
}

// ---- Screen choice (B16 3.4) ----
// One fixed screen per reason, never random. The row whose reasonTags list the reason wins; a row with no tags is the fallback.
// The function changes nothing in the subsystem, so the bridge can ask for a presentation without a cover being up.
FS_LoadingPresentation ULoadingScreenSubsystem::buildPresentation(FGameplayTag reasonTag, FName& outScreenId, float& outMinimumShowSeconds) const{
    FS_LoadingPresentation presentation;
    outScreenId = NAME_None;
    outMinimumShowSeconds = 0.0f;
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    const ULocalizationService* localization = GetGameInstance()->GetSubsystem<ULocalizationService>();
    presentation.title = localization != nullptr ? localization->getText(settings->gameNameKey) : FText::FromString(TEXT("The Awaken"));

    UDataTable* table = settings->screenTable.LoadSynchronous();
    const FS_LoadingScreenRow* chosen = nullptr;
    FName chosenId = NAME_None;
    if(table != nullptr){
        TArray<FName> rowNames = table->GetRowNames();
        rowNames.Sort([](const FName& left, const FName& right){ return left.LexicalLess(right); });   // the same row wins every time
        for(const FName& rowName : rowNames){
            const FS_LoadingScreenRow* candidate = table->FindRow<FS_LoadingScreenRow>(rowName, TEXT("ULoadingScreenSubsystem::buildPresentation"));
            if(candidate == nullptr){
                continue;
            }
            if(candidate->reasonTags.HasTagExact(reasonTag)){
                chosen = candidate;
                chosenId = rowName;
                break;   // a row that names the reason always beats the fallback
            }
            if(chosen == nullptr && candidate->reasonTags.IsEmpty()){
                chosen = candidate;
                chosenId = rowName;
            }
        }
    }

    // Missing art never fails a load: a plain cover with the game name is shown instead.
    if(chosen == nullptr){
        UE_LOG(LogAwakenLoading, Warning, TEXT("No loading screen row for %s. Showing the plain cover."), *reasonTag.ToString());
        return presentation;
    }
    outScreenId = chosenId;
    outMinimumShowSeconds = chosen->minimumShowSeconds;
    // Loaded now, before the map switch, so the engine-level bridge widget can draw it (step 9).
    presentation.background = chosen->backgroundImage.LoadSynchronous();
    return presentation;
}

void ULoadingScreenSubsystem::chooseScreen(FGameplayTag reasonTag){
    currentPresentation = buildPresentation(reasonTag, loadingState.screenId, loadingState.minimumShowSeconds);
}

FS_LoadingPresentation ULoadingScreenSubsystem::getBridgePresentation() const{
    if(isLoading()){
        return currentPresentation;
    }
    FName screenId;
    float minimumShowSeconds = 0.0f;
    return buildPresentation(T_Loading_Reason_MenuToWorld, screenId, minimumShowSeconds);   // no cover is up: the main screen
}

// ---- The cover widget ----
UObject* ULoadingScreenSubsystem::findLayerHost() const{
    const UGameInstance* gameInstance = GetGameInstance();
    if(gameInstance == nullptr){
        return nullptr;
    }
    for(ULocalPlayer* localPlayer : gameInstance->GetLocalPlayers()){
        if(localPlayer == nullptr){
            continue;
        }
        for(ULocalPlayerSubsystem* subsystem : localPlayer->GetSubsystemArray<ULocalPlayerSubsystem>()){
            if(subsystem != nullptr && subsystem->GetClass()->ImplementsInterface(UBPI_LoadingLayerHost::StaticClass())){
                return subsystem;
            }
        }
    }
    return nullptr;
}

void ULoadingScreenSubsystem::createCover(){
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    TSubclassOf<ULoadingCoverWidget> coverClass = settings->coverWidgetClass.LoadSynchronous();
    if(coverClass == nullptr){
        coverClassMissing = true;
        UE_LOG(LogAwakenLoading, Error, TEXT("coverWidgetClass is not set in Project Settings, Awaken, Loading Screen. The gates still run but nothing is drawn."));
        return;
    }
    removeCover();

    UObject* host = findLayerHost();
    if(host != nullptr){
        cover = IBPI_LoadingLayerHost::Execute_pushLoadingCover(host, coverClass);
    }else{
        // Interim path until B17 exists: a plain top-most viewport layer. The game instance is the owner, never the subsystem (B16 3.7).
        cover = CreateWidget<ULoadingCoverWidget>(GetGameInstance(), coverClass);
        if(cover != nullptr){
            cover->AddToViewport(settings->interimViewportZOrder);
            cover->ActivateWidget();
        }
    }
    if(cover != nullptr){
        cover->showScreen(currentPresentation);
        if(!pendingNotice.IsEmpty()){
            cover->showNotice(pendingNotice);
        }
    }
}

void ULoadingScreenSubsystem::removeCover(){
    if(cover == nullptr){
        return;
    }
    UObject* host = findLayerHost();
    if(host != nullptr){
        IBPI_LoadingLayerHost::Execute_popLoadingCover(host, cover);
    }else if(IsValid(cover)){
        cover->DeactivateWidget();
        cover->RemoveFromParent();
    }
    cover = nullptr;
}

// ---- Gates and lifting ----
void ULoadingScreenSubsystem::openGate(FGameplayTag gateTag){
    if(loadingState.phase != E_LoadingPhase::Showing && loadingState.phase != E_LoadingPhase::Lifting){
        UE_LOG(LogAwakenLoading, Verbose, TEXT("openGate %s ignored: no cover is up"), *gateTag.ToString());
        return;
    }
    if(loadingState.openGates.HasTagExact(gateTag)){
        return;
    }
    loadingState.openGates.AddTag(gateTag);
    UE_LOG(LogAwakenLoading, Log, TEXT("Gate open: %s after %.2f s"), *gateTag.ToString(), FPlatformTime::Seconds() - loadingState.startTime);
    evaluate();
}

void ULoadingScreenSubsystem::evaluate(){
    if(loadingState.phase != E_LoadingPhase::Showing || !allRequiredOpen()){
        return;
    }
    const double elapsed = FPlatformTime::Seconds() - loadingState.startTime;
    if(elapsed < loadingState.minimumShowSeconds){
        return;   // the screen does not flash: the ticker evaluates again
    }
    beginLift();
}

void ULoadingScreenSubsystem::beginLift(){
    const float fadeSeconds = UAwakenLoadingSettings::get()->fadeSeconds;
    loadingState.phase = E_LoadingPhase::Lifting;
    liftEndTime = FPlatformTime::Seconds() + fadeSeconds;
    if(IsValid(cover)){
        cover->beginLift(fadeSeconds);
    }
    UE_LOG(LogAwakenLoading, Log, TEXT("Lifting after %.2f s"), FPlatformTime::Seconds() - loadingState.startTime);
}

void ULoadingScreenSubsystem::finishLoading(){
    removeCover();
    const FGameplayTag reason = loadingState.reason;
    loadingState = FS_LoadingState();
    currentPresentation = FS_LoadingPresentation();
    pendingNotice = FText();
    UE_LOG(LogAwakenLoading, Log, TEXT("Finished: %s"), *reason.ToString());
    sendMessage(T_Loading_Finished, reason);   // Loading.Finished, after the cover is fully gone (B16 3.2)
}

// ---- The short-lived ticker (Doc02 section 5) ----
void ULoadingScreenSubsystem::startTicker(){
    stopTicker();
    tickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ULoadingScreenSubsystem::onLoadingTick), UAwakenLoadingSettings::get()->tickIntervalSeconds);
}

void ULoadingScreenSubsystem::stopTicker(){
    if(tickerHandle.IsValid()){
        FTSTicker::GetCoreTicker().RemoveTicker(tickerHandle);
        tickerHandle.Reset();
    }
}

bool ULoadingScreenSubsystem::onLoadingTick(float deltaSeconds){
    const double now = FPlatformTime::Seconds();
    if(loadingState.phase == E_LoadingPhase::Lifting){
        if(now >= liftEndTime){
            finishLoading();
            return false;
        }
        return true;
    }
    if(loadingState.phase != E_LoadingPhase::Showing){
        return false;
    }

    if(!IsValid(cover) && !coverClassMissing && isGateOpen(T_Loading_Gate_MapLoaded)){
        createCover();   // the layer host may have appeared after the map loaded
    }
    checkGroundReady();
    checkSleepSkipDone();

    const double elapsed = now - loadingState.startTime;
    if(loadingState.timeoutSeconds > 0.0f && elapsed > loadingState.timeoutSeconds){
        FString missing;
        for(const FGameplayTag& gate : loadingState.requiredGates){
            if(!loadingState.openGates.HasTagExact(gate)){
                missing += gate.ToString() + TEXT(" ");
            }
        }
        UE_LOG(LogAwakenLoading, Warning, TEXT("Gate timeout after %.1f s. Still closed: %s"), elapsed, *missing);
        failLoading(loadingState.reason, T_Loading_FailReason_GateTimeout);
        return false;
    }
    evaluate();
    return true;
}
```

**Check:** it will not link until the rest of part 2 is written. Continue to step 8, then build.

### Step 8. The subsystem: ground, sleep skip, failure, map events

This step has two parts of code and ends with the first build since step 3.

**First, the failure widget's `.cpp`.** It was held back from step 5 because it includes the subsystem header, which now has content.

`Private/LoadingScreenFramework/LoadingFailureWidget.cpp`

```cpp
#include "LoadingScreenFramework/LoadingFailureWidget.h"
#include "LoadingScreenFramework/LoadingScreenSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace{

    ULoadingScreenSubsystem* getLoadingSubsystem(const UWorld* world){
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        return gameInstance != nullptr ? gameInstance->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
    }

}

ULoadingFailureWidget::ULoadingFailureWidget(const FObjectInitializer& objectInitializer) : Super(objectInitializer){
    SetVisibility(ESlateVisibility::Visible);   // eats clicks so nothing under the dialogue can be pressed
}

TOptional<FUIInputConfig> ULoadingFailureWidget::GetDesiredInputConfig() const{
    return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
}

void ULoadingFailureWidget::pressTryAgain(){
    ULoadingScreenSubsystem* loading = getLoadingSubsystem(GetWorld());
    if(loading != nullptr){
        loading->chooseFailureAction(E_LoadingFailChoice::TryAgain);
    }
}

void ULoadingFailureWidget::pressReturnToMenu(){
    ULoadingScreenSubsystem* loading = getLoadingSubsystem(GetWorld());
    if(loading != nullptr){
        loading->chooseFailureAction(E_LoadingFailChoice::ReturnToMainMenu);
    }
}
```

**Then, the subsystem `.cpp`, part 2.**

`Private/LoadingScreenFramework/LoadingScreenSubsystem.cpp`, part 2. Add these includes at the top of the file first: `Engine/World.h`, `GameFramework/PlayerController.h`, `GameFramework/Pawn.h`, `WorldPartition/WorldPartitionSubsystem.h` and `TimeFramework/TimeSubsystem.h`.

```cpp
namespace{

    /** World Partition ground check (B16 3.3): every cell within the radius is loaded. A map that is not partitioned, such as the menu, has nothing to wait for. */
    bool isStreamingReadyAround(UWorld* world, const FVector& location, float radiusCm){
        if(!world->IsPartitionedWorld()){
            return true;
        }
        UWorldPartitionSubsystem* partition = UWorld::GetSubsystem<UWorldPartitionSubsystem>(world);
        if(partition == nullptr){
            return true;
        }
        FWorldPartitionStreamingQuerySource source;   // *Verify* this struct and IsStreamingCompleted against 5.8
        source.bSpatialQuery = true;
        source.Location = location;
        source.Radius = radiusCm;
        source.bUseGridLoadingRange = false;
        return partition->IsStreamingCompleted(EWorldPartitionRuntimeCellState::Activated, {source}, true);
    }

    /** The ground below the pawn has collision on this machine. Use the channel your terrain blocks; WorldStatic is the starting guess. */
    bool hasGroundBelow(UWorld* world, const APawn* pawn, const UAwakenLoadingSettings* settings){
        const FVector location = pawn->GetActorLocation();
        const FVector start = location + FVector(0.0, 0.0, settings->groundTraceUpCm);
        const FVector end = location - FVector(0.0, 0.0, settings->groundTraceDownCm);
        FCollisionQueryParams params(SCENE_QUERY_STAT(LoadingGroundCheck), false, pawn);
        FHitResult hit;
        return world->LineTraceSingleByChannel(hit, start, end, ECC_WorldStatic, params);
    }

}

void ULoadingScreenSubsystem::checkGroundReady(){
    if(!loadingState.requiredGates.HasTagExact(T_Loading_Gate_GroundReady) || loadingState.openGates.HasTagExact(T_Loading_Gate_GroundReady)){
        return;
    }
    if(!loadingState.openGates.HasTagExact(T_Loading_Gate_PawnReady)){
        groundStableCount = 0;   // no pawn yet: the saved position becomes a streaming source when it spawns (B06 step P3)
        return;
    }
    UGameInstance* gameInstance = GetGameInstance();
    UWorld* world = gameInstance != nullptr ? gameInstance->GetWorld() : nullptr;
    APlayerController* controller = world != nullptr ? gameInstance->GetFirstLocalPlayerController(world) : nullptr;
    APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
    if(pawn == nullptr){
        groundStableCount = 0;
        return;
    }
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    if(!isStreamingReadyAround(world, pawn->GetActorLocation(), settings->getEffectiveGroundRadius()) || !hasGroundBelow(world, pawn, settings)){
        groundStableCount = 0;
        return;
    }
    groundStableCount++;
    if(groundStableCount >= settings->groundStableChecks){
        openGate(T_Loading_Gate_GroundReady);
    }
}

/** The one place this framework reads another framework (B16 3.3 and the amendment of Doc R12 3.7). B16 2 says this framework never asks another one, so this read is a named exception: one query, kept in this one function, with the include in this .cpp only (open item 10). */
void ULoadingScreenSubsystem::checkSleepSkipDone(){
    if(!loadingState.requiredGates.HasTagExact(T_Loading_Gate_SleepSkipDone) || loadingState.openGates.HasTagExact(T_Loading_Gate_SleepSkipDone)){
        return;
    }
    // The skip state replicates with the world state. Before that arrives it reads as "no skip", so wait for WorldStateReceived first.
    if(!loadingState.openGates.HasTagExact(T_Loading_Gate_WorldStateReceived)){
        return;
    }
    UGameInstance* gameInstance = GetGameInstance();
    UWorld* world = gameInstance != nullptr ? gameInstance->GetWorld() : nullptr;
    const UTimeSubsystem* time = world != nullptr ? UWorld::GetSubsystem<UTimeSubsystem>(world) : nullptr;
    if(time != nullptr && !time->isGroupSleepSkipRunning()){
        openGate(T_Loading_Gate_SleepSkipDone);
    }
}

// ---- Events: local Gameplay Messages (Doc02 11 and 19.2) ----
void ULoadingScreenSubsystem::sendMessage(FGameplayTag channel, FGameplayTag reasonTag, FGameplayTag failCode){
    UGameInstance* gameInstance = GetGameInstance();
    UGameplayMessageSubsystem* messages = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
    if(messages == nullptr){
        return;
    }
    FS_LoadingMessage payload;
    payload.reason = reasonTag;
    payload.failCode = failCode;
    messages->BroadcastMessage(channel, payload);   // *Verify* the call against the plugin in 5.8, as in SaveSubsystem.cpp
}

// ---- Failure (B16 3.6) ----
void ULoadingScreenSubsystem::failLoading(FGameplayTag reasonTag, FGameplayTag failCode){
    if(loadingState.phase == E_LoadingPhase::Failed){
        return;   // the dialogue is already up: a second failure (for example a travel failure after a timeout) adds nothing
    }
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    if(loadingState.phase == E_LoadingPhase::Hidden){
        // No cover yet (for example the map failed before showLoading): put one up so the dialogue has a place.
        // The reason's own rule is copied, otherwise the gate list is empty and the cover would lift as soon as Try Again is pressed.
        loadingState = FS_LoadingState();
        loadingState.reason = reasonTag;
        const FS_LoadingReasonRule* rule = settings->findRule(reasonTag);
        if(rule != nullptr){
            loadingState.requiredGates = rule->requiredGates;
            loadingState.timeoutSeconds = rule->timeoutSeconds;
        }
        loadingState.startTime = FPlatformTime::Seconds();
        chooseScreen(reasonTag);
        createCover();
    }
    stopTicker();
    loadingState.phase = E_LoadingPhase::Failed;

    const ULocalizationService* localization = GetGameInstance()->GetSubsystem<ULocalizationService>();
    const FText message = localization != nullptr ? localization->getReasonText(failCode) : FText::FromName(failCode.GetTagName());
    UE_LOG(LogAwakenLoading, Warning, TEXT("Load failed: reason %s, code %s"), *reasonTag.ToString(), *failCode.ToString());

    createFailureWidget(message);
    sendMessage(T_Loading_Failed, reasonTag, failCode);
}

void ULoadingScreenSubsystem::chooseFailureAction(E_LoadingFailChoice choice){
    if(loadingState.phase != E_LoadingPhase::Failed){
        return;
    }
    removeFailureWidget();
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    // Back to Showing with every gate closed: the repeated load must pass all of them again. A failed load never writes a save (B16 3.6).
    loadingState.phase = E_LoadingPhase::Showing;
    loadingState.openGates.Reset();
    loadingState.startTime = FPlatformTime::Seconds();
    groundStableCount = 0;
    if(choice == E_LoadingFailChoice::ReturnToMainMenu){
        // The gates of the failed load can never open now. The Main Menu has no reason of its own (it needs no cover), so wait only for the
        // menu map to load. That keeps the failed world hidden until the menu is up, and a handler that is slow does not leave the cover waiting.
        loadingState.requiredGates.Reset();
        loadingState.requiredGates.AddTag(T_Loading_Gate_MapLoaded);
    }else{
        const FS_LoadingReasonRule* rule = settings->findRule(loadingState.reason);
        if(rule != nullptr && rule->mapAlreadyLoaded){
            loadingState.openGates.AddTag(T_Loading_Gate_MapLoaded);   // no map load will follow for this reason
        }
    }
    const FGameplayTag reason = loadingState.reason;
    startTicker();
    if(choice == E_LoadingFailChoice::TryAgain){
        UE_LOG(LogAwakenLoading, Log, TEXT("Try again: %s"), *reason.ToString());
        sendMessage(T_Loading_RetryRequested, reason);          // Loading.RetryRequested: Game Flow repeats the same reason and calls showLoading again
    }else{
        UE_LOG(LogAwakenLoading, Log, TEXT("Return to main menu requested"));
        sendMessage(T_Loading_ReturnToMenuRequested, reason);   // Loading.ReturnToMenuRequested: Game Flow ends any session and opens the Main Menu map. The cover stays until that map has loaded
    }
}

// ---- The failure dialogue (B16 3.6) ----
void ULoadingScreenSubsystem::createFailureWidget(const FText& message){
    removeFailureWidget();
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    TSubclassOf<ULoadingFailureWidget> failureClass = settings->failureWidgetClass.LoadSynchronous();
    if(failureClass == nullptr){
        UE_LOG(LogAwakenLoading, Error, TEXT("failureWidgetClass is not set in Project Settings, Awaken, Loading Screen. Use Awaken.Loading.Choose to continue."));
        if(IsValid(cover)){
            cover->showNotice(message);   // no dialogue class: the message goes on the cover so it is not lost
        }
        return;
    }

    UObject* host = findLayerHost();
    if(host != nullptr){
        failureWidget = IBPI_LoadingLayerHost::Execute_pushLoadingFailure(host, failureClass);
    }else{
        // Interim path until B17 exists, one layer above the cover. The game instance is the owner, never the subsystem (B16 3.7).
        failureWidget = CreateWidget<ULoadingFailureWidget>(GetGameInstance(), failureClass);
        if(failureWidget != nullptr){
            failureWidget->AddToViewport(settings->interimViewportZOrder + 1);
            failureWidget->ActivateWidget();
        }
    }
    if(failureWidget != nullptr){
        const ULocalizationService* localization = GetGameInstance()->GetSubsystem<ULocalizationService>();
        const FText tryAgainLabel = localization != nullptr ? localization->getText(settings->tryAgainKey) : FText::FromName(settings->tryAgainKey);
        const FText returnToMenuLabel = localization != nullptr ? localization->getText(settings->returnToMenuKey) : FText::FromName(settings->returnToMenuKey);
        failureWidget->showFailure(message, tryAgainLabel, returnToMenuLabel);
    }
}

void ULoadingScreenSubsystem::removeFailureWidget(){
    if(failureWidget == nullptr){
        return;
    }
    UObject* host = findLayerHost();
    if(host != nullptr){
        IBPI_LoadingLayerHost::Execute_popLoadingFailure(host, failureWidget);
    }else if(IsValid(failureWidget)){
        failureWidget->DeactivateWidget();
        failureWidget->RemoveFromParent();
    }
    failureWidget = nullptr;
}

void ULoadingScreenSubsystem::showLoadingNotice(FName textKey){
    const ULocalizationService* localization = GetGameInstance()->GetSubsystem<ULocalizationService>();
    pendingNotice = localization != nullptr ? localization->getText(textKey) : FText::FromName(textKey);
    if(IsValid(cover)){
        cover->showNotice(pendingNotice);
    }
}

// ---- Engine events ----
void ULoadingScreenSubsystem::onPostLoadMap(UWorld* loadedWorld){
    if(loadingState.phase != E_LoadingPhase::Showing && loadingState.phase != E_LoadingPhase::Lifting){
        return;
    }
    createCover();                          // widgets die with the old map (B06 3.2): build the cover again on the new one
    openGate(T_Loading_Gate_MapLoaded);
}

void ULoadingScreenSubsystem::onTravelFailure(UWorld* world, ETravelFailure::Type failureType, const FString& errorString){
    if(!isLoading()){
        return;
    }
    UE_LOG(LogAwakenLoading, Warning, TEXT("Travel failure: %s"), *errorString);
    failLoading(loadingState.reason, T_Loading_FailReason_MapLoadFailed);
}
```

**Check:** build and run. This is the first build since step 3, and the first that links the settings class, the widgets and the subsystem. If it fails here, the cause is in steps 4 to 8, so read the first error only. Then open Project Settings and confirm *Awaken, Loading Screen* appears; fix the `RequiredAssetDataTags` row-structure path in the settings class if the editor reports the struct name differently (the editor shows `S_` for `FS_`). With no content assets yet, call `showLoading` from a test (step 12) and read the log. You should see the plain-cover warning and then gate lines.

Two edge cases the spec does not mention, handled above. First, StartAgain is asked for while the world is already loaded, so the post-load-map event would never arrive. The rule's `mapAlreadyLoaded` flag opens MapLoaded at once. Second, a guest's skip state reads as "no skip" until the world state arrives, so SleepSkipDone waits for WorldStateReceived.

Two things this step does not do. Both are settled as open items 12 and 13 below: B06 and B05 own them, not this framework.

- **The host side of a join (open item 13, approved).** B16 3.3 also wants the host to have the guest's area loaded. `checkGroundReady` only reads this machine's streaming, so a guest could pass its own check before the host has streamed the guest's cells. The host streams around every connected player (Doc02 18.1), so the normal case is covered. No new gate is added. B05's host-side protection (the list under step 11) also holds the guest's pawn still until the guest's "cover lifted" message arrives, the guest disconnects, or the JoinSession timeout (90 s) plus a margin has passed, so a late cell cannot drop the guest through the ground.
- **Holding the pawn (open item 12, approved).** B16 3.5 says that in single player the world has not started ticking yet. After a map load the world does tick, so a pawn spawned at P3 can fall while GroundReady is still closed unless something holds it still. This framework cannot do that itself: it never calls a gameplay framework. B06 owns it: from P3 it keeps the pawn still (movement mode none) and invulnerable, and releases it when the `Loading.Finished` message arrives. B06 P3 also adds the saved position as a streaming source and waits for the cells around it (the radius of `getEffectiveGroundRadius`) before its ground trace, falling back to the nearest Save Point on timeout. The ground check here reads the pawn's current position, so it works because the pawn stays where it spawned.

### Step 9. The MoviePlayer bridge

When the engine switches maps it tears down the game widgets, so a separate engine-level screen covers that gap (B16 3.7). Three rules from the spec drive the code. The widget is created with the game instance as owner, because a subsystem has no world and passing it silently fails. The engine screen is left to complete by itself, and the Common UI cover from step 7 takes over. A brief black flash at the hand-off is accepted.

**The bridge covers every map switch, not only the ones that have a cover.** Quitting to the Main Menu has no cover (it needs no gates), so the engine-level screen is the only thing the player sees while the menu map loads. When a cover is up, the bridge shows that cover's own screen, so a reload shows the reload image and never flashes the main one first. When no cover is up it shows the main screen. The first map load of the process is the game starting, which the engine's own startup screen already covers, so the bridge skips it (PROPOSED, a playtest item).

`Public/LoadingScreenFramework/MoviePlayerBridgeSubsystem.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h"
#include "MoviePlayerBridgeSubsystem.generated.h"

class ULoadingBridgeWidget;
class UWorld;

UCLASS()
class THEAWAKEN_API UMoviePlayerBridgeSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;

private:
    void onPreLoadMap(const FString& mapName);
    void onPostLoadMap(UWorld* loadedWorld);

    /** Listener for the Loading.Finished message. */
    void onLoadingFinished(FGameplayTag channel, const FS_LoadingMessage& message);

    /** Held so the garbage collector keeps it alive while the engine screen shows it. With no cover, nothing releases it until the next map switch replaces it. */
    UPROPERTY(Transient)
    TObjectPtr<ULoadingBridgeWidget> bridgeWidget;

    /** False until the first map load of the process has passed. That load is the game starting and gets no bridge. */
    bool firstMapSeen = false;

    FDelegateHandle preLoadMapHandle;
    FDelegateHandle postLoadMapHandle;
    FGameplayMessageListenerHandle finishedHandle;
};
```

`Private/LoadingScreenFramework/MoviePlayerBridgeSubsystem.cpp`

```cpp
#include "LoadingScreenFramework/MoviePlayerBridgeSubsystem.h"
#include "LoadingScreenFramework/AwakenLoadingSettings.h"
#include "LoadingScreenFramework/LoadingBridgeWidget.h"
#include "LoadingScreenFramework/LoadingScreenSubsystem.h"
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "MoviePlayer.h"

bool UMoviePlayerBridgeSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    return !IsRunningDedicatedServer() && !IsRunningCommandlet() && Super::ShouldCreateSubsystem(outer);
}

void UMoviePlayerBridgeSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<ULoadingScreenSubsystem>();   // the cover subsystem exists first
    collection.InitializeDependency<UGameplayMessageSubsystem>();
    UGameplayMessageSubsystem* messages = GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>();
    if(messages != nullptr){
        finishedHandle = messages->RegisterListener(T_Loading_Finished, this, &UMoviePlayerBridgeSubsystem::onLoadingFinished);   // *Verify* the listener signature against the plugin in 5.8
    }
    preLoadMapHandle = FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &UMoviePlayerBridgeSubsystem::onPreLoadMap);
    postLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UMoviePlayerBridgeSubsystem::onPostLoadMap);
}

void UMoviePlayerBridgeSubsystem::Deinitialize(){
    FCoreUObjectDelegates::PreLoadMap.Remove(preLoadMapHandle);
    FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(postLoadMapHandle);
    finishedHandle.Unregister();
    Super::Deinitialize();
}

void UMoviePlayerBridgeSubsystem::onPreLoadMap(const FString& mapName){
    if(!firstMapSeen){
        firstMapSeen = true;   // the game is starting: the engine's own startup screen covers this load
        return;
    }
    if(!IsMoviePlayerEnabled() || GetMoviePlayer() == nullptr){
        return;   // the engine screen is off in editor play sessions. Test this step in a standalone game.
    }
    ULoadingScreenSubsystem* loading = GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>();
    if(loading == nullptr){
        return;
    }
    TSubclassOf<ULoadingBridgeWidget> widgetClass = UAwakenLoadingSettings::get()->bridgeWidgetClass.LoadSynchronous();
    if(widgetClass == nullptr){
        UE_LOG(LogAwakenLoading, Warning, TEXT("bridgeWidgetClass is not set: the map switch shows the engine default"));
        return;
    }

    // The game instance is the owner. A subsystem has no world, and CreateWidget fails silently with one (B16 3.7).
    bridgeWidget = CreateWidget<ULoadingBridgeWidget>(GetGameInstance(), widgetClass);
    if(bridgeWidget == nullptr){
        return;
    }
    bridgeWidget->showScreen(loading->getBridgePresentation());   // the cover's own screen, or the main screen when no cover is up

    FLoadingScreenAttributes attributes;   // *Verify* the member names against 5.8
    attributes.bAutoCompleteWhenLoadingCompletes = true;   // the engine screen ends by itself; the cover takes over
    attributes.bMoviesAreSkippable = false;
    attributes.bWaitForManualStop = false;
    attributes.WidgetLoadingScreen = bridgeWidget->TakeWidget();
    GetMoviePlayer()->SetupLoadingScreen(attributes);
    UE_LOG(LogAwakenLoading, Log, TEXT("Engine loading screen set up for %s"), *mapName);
}

void UMoviePlayerBridgeSubsystem::onPostLoadMap(UWorld* loadedWorld){
    UE_LOG(LogAwakenLoading, Verbose, TEXT("PostLoadMap: the engine screen completes on its own"));
}

void UMoviePlayerBridgeSubsystem::onLoadingFinished(FGameplayTag channel, const FS_LoadingMessage& message){
    bridgeWidget = nullptr;   // the cover is gone for good, so release the bridge widget
}
```

**Check:** build. The engine screen does not run inside the editor's Play In Editor. Launch a standalone game (`-game`) or a packaged build for step 12.

The bridge widget draws a texture that was loaded before the switch (step 7). The engine screen runs while the asset system is busy, so the widget must not load anything. Set the background textures to *Never Stream* and a small size.

**The looping symbol on the bridge.** The game thread is blocked while a map loads, so a UMG animation track on the bridge widget freezes. The engine screen runs on its own thread and draws Slate, so the symbol must be a widget that animates in Slate: the UMG **Circular Throbber** (a ring of dots that chase each other) or the **Throbber** (three dots that rise and fall), not an animated image. *Verify* in a standalone build on 5.8 that it keeps turning for the whole map switch. One report says Slate puts the engine screen to sleep once the map has loaded, unless an active timer is running on the widget. If the symbol stops before the cover takes over, the fix is a small C++ Slate widget that registers an active timer and holds the throbber (open item 16).

### Step 10. Content, settings and text

**Widgets.**

- `W_LoadingScreen`: reparent your existing loading widget to `ULoadingCoverWidget` (B16 section 7 says the designer's finished widget is reused). Implement `showScreen` (set the background and title, draw plain black when `background` is empty, which is the missing-art fallback of B16 3.4), `showNotice` and `beginLift` (play the fade over `fadeSeconds`). Add the looping symbol: a Circular Throbber widget (the same one as on the bridge, so the two screens look the same), or, if you want a custom shape such as a half circle turning around itself, an Image with a looping rotation animation that plays on Construct. The cover is a normal game widget on a running game thread, so a UMG animation works here. There is no progress bar, no percent and nothing to update: the symbol only shows that the game is working.
- `W_LoadingScreenBridge`: a new Blueprint child of `ULoadingBridgeWidget`. One image, one title text and the looping symbol, placed and sized like the cover's. The symbol is a Circular Throbber (see step 9), never a UMG animation. It implements only `showScreen`.
- `W_LoadingFailure`: a new Blueprint child of `ULoadingFailureWidget`. One message text and two buttons. It implements `showFailure` (set the message and the two button labels) and each button calls `pressTryAgain` or `pressReturnToMenu`. B16 3.6 names the existing Common UI confirmation widget: if you already have one, reparent it to `ULoadingFailureWidget` instead of making a new one.

**DT\_LoadingScreen.** Row struct `S_LoadingScreenRow`. A starting set:

| Row | reasonTags | backgroundImage | minimumShowSeconds |
| --- | --- | --- | --- |
| LS\_Main | MenuToWorld, JoinSession, StartAgain | the main image | 3.0 |
| LS\_Reload | ReloadSave | the reload image | 3.0 |

That is the whole table: two rows, one image each, no random choice. The bridge shows `LS_Main` when no cover is up (quit to the Main Menu). If you ever want a third look, add a row and name its reasons.

**Project settings.** In `Config/DefaultGame.ini` (or through Project Settings, Awaken, Loading Screen). Adjust the folder to yours.

```ini
[/Script/TheAwaken.AwakenLoadingSettings]
screenTable=/Game/Awaken/Loading/DT_LoadingScreen.DT_LoadingScreen
coverWidgetClass=/Game/Awaken/Loading/W_LoadingScreen.W_LoadingScreen_C
bridgeWidgetClass=/Game/Awaken/Loading/W_LoadingScreenBridge.W_LoadingScreenBridge_C
failureWidgetClass=/Game/Awaken/Loading/W_LoadingFailure.W_LoadingFailure_C
```

Because these are soft references, add the folder to *Additional Asset Directories to Cook* so a packaged build contains them.

**Text keys (Doc R10).** These key names are PROPOSED. The English texts need the designer's approval, as the key lists in Doc R10 already say for other new keys. Key names follow R10 3.3: screen text is `UI.Screen.Element`, a refusal reason is `Reason.Domain.Name`.

| Where | Key | English text |
| --- | --- | --- |
| ST\_UI | UI.Loading.GameName | The Awaken |
| ST\_UI | UI.Loading.PreviousSaveLoaded | The previous save was loaded. |
| ST\_UI | UI.Loading.TryAgain | Try Again |
| ST\_UI | UI.Loading.ReturnToMenu | Return To Main Menu |
| ST\_Reasons | Reason.Loading.GateTimeout | Loading took too long. |
| ST\_Reasons | Reason.Loading.MapLoadFailed | The world could not be loaded. |
| ST\_Reasons | Reason.Loading.SaveInvalid | The save could not be read. |
| ST\_Reasons | Reason.Loading.SaveAndBackupRefused | The save and its backup could not be read. |

Each failure tag also gets one DT\_ReasonText row that maps the tag to its key, for example `Loading.FailReason.GateTimeout` to `Reason.Loading.GateTimeout` (R10 3.9). The row layout is in Doc R10 3.9. A new reason tag is a new row there, not new code. R10 3.4 lists only `GetText` and `FormatText`; this guide's `getReasonText` is the lookup through DT\_ReasonText that your finished Localization code is said to have. If its name differs, change the one call in `failLoading`.

**Check:** open Project Settings and confirm the four assets resolve. Run a standalone game and call `Awaken.Loading.Show MenuToWorld` (step 12). You should see the main art with the symbol turning, and the cover staying up until the timeout. Call `Awaken.Loading.Show ReloadSave` too: it shows the reload art. Then the failure dialogue appears with its two buttons. Press Try Again once and Return To Main Menu once: with no caller written yet, the cover waits again after each press.

## Integration with The Awaken

Nothing in the project calls the framework yet, because the callers (B06, B17, B20) are empty files. This section is the exact list of calls to add as each of them is written. Every call is local to the machine that makes it (Doc02 19.2).

### Step 11. Wire the callers

| Framework | When | Call |
| --- | --- | --- |
| Game Flow (B06) | New Game or Continue, step 3 of 3.4, before the level opens | `showLoading(T_Loading_Reason_MenuToWorld)` |
| Game Flow (B06) | `RequestReloadCurrentSlot()` after a single-player death (B02) | `showLoading(T_Loading_Reason_ReloadSave)` |
| Exit entry of the tablet's Settings page (B20 3.12; was: the pause menu) | **No call.** Quitting to the Main Menu has no cover (open item 14). B06 has no quit function; B20 3.12 owns the pause-menu entries and opens the menu level. The engine-level screen of step 9 hides the map switch | none |
| Game Flow (B06) | When step 13 of 3.6 is reached, inside `onWorldRestoreFinished`, before the held players are released (the same moment `GameFlow.WorldRestored` is raised), or at once after the new-game setup | `openGate(T_Loading_Gate_SaveRestored)` |
| Game Flow (B06) | Pawn possessed and bag reconciled (3.6 step P4) | `openGate(T_Loading_Gate_PawnReady)` |
| Game Flow (B06) | Per-player state restored (3.6 step P5) | `openGate(T_Loading_Gate_CharacterRestored)` |
| Game Flow (B06) | Save fails validation and no backup exists | `failLoading(reason, T_Loading_FailReason_SaveInvalid)` |
| Game Flow (B06) | World file and backup both refused (Doc R13 3.11 reports the slot as unreadable, with `T_Save_FailReason_SlotUnreadable`) | `failLoading(reason, T_Loading_FailReason_SaveAndBackupRefused)` |
| Game Flow (B06) | The backup was loaded instead | `showLoadingNotice(previousSaveNoticeKey)` |
| Session/Lobby (B20) | Guest starts joining (3.4 step 6), before the client travel | `showLoading(T_Loading_Reason_JoinSession)` |
| Session/Lobby (B20) | Guest has the world state (3.4 step 7) | `openGate(T_Loading_Gate_WorldStateReceived)` |
| Session/Lobby (B20) | `Session.Ended` received by a guest | **No call.** The guest returns to the Main Menu, covered by the engine-level screen only |
| Session/Lobby (B20) | Leave Server pressed on the reconnecting message | **No call.** Same as above |
| Guest character restore (B05, B06 P4 and P5) | Same two gates as the host path | `openGate(PawnReady)`, `openGate(CharacterRestored)` |
| Save (R13) | A Save Point is used while the host is loading | refuse while `isLoading()` and the SaveRestored gate is closed |
| Session/Lobby (B20) and Game Flow (B06) | **DORMANT (Dec 2026):** Start Again is removed from the UI. If it returns: confirmed (B20 3.12), for the host and for a guest, before the new character or the server reset starts | showLoading(T\_Loading\_Reason\_StartAgain) |
| Game Flow (B06) | **DORMANT (Dec 2026).** The new pawn after Start Again. No save is read and no world state arrives, so only these gates are used | openGate(PawnReady), openGate(CharacterRestored) |
| Game Flow (B06) | Player restore step P3, when the pawn spawns (open item 12) | hold the pawn still and invulnerable; release it on the Loading.Finished message |

GroundReady and SleepSkipDone are opened by this framework (step 8). No other framework calls for them.

One snippet shows the pattern. Everything else is the same one-line call.

```cpp
// GameFlowSubsystem.cpp, in beginLevelTransition(), before the level opens (B06 3.3 and 3.4 step 3)
ULoadingScreenSubsystem* loading = GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>();
if(loading != nullptr){
    loading->showLoading(isReload ? FGameplayTag(T_Loading_Reason_ReloadSave) : FGameplayTag(T_Loading_Reason_MenuToWorld));
    // Retry and Return To Main Menu arrive as messages. B06 registers for them once, in its own Initialize(), not on every transition:
    //   UGameplayMessageSubsystem* messages = GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>();
    //   retryHandle = messages->RegisterListener(T_Loading_RetryRequested, this, &UGameFlowSubsystem::onLoadRetryRequested);
    //   returnHandle = messages->RegisterListener(T_Loading_ReturnToMenuRequested, this, &UGameFlowSubsystem::onLoadReturnToMenuRequested);
    // Both handlers take (FGameplayTag channel, const FS_LoadingMessage& message). Unregister both in Deinitialize().
}
```

The Save Point check needs care. The gate list is cleared when the cover goes away, so a plain `isGateOpen(SaveRestored)` is false during normal play. Write it as the pair below.

```cpp
const bool hostIsLoading = loading != nullptr && loading->isLoading() && !loading->isGateOpen(T_Loading_Gate_SaveRestored);
if(hostIsLoading){
    return refuse(T_Save_FailReason_RestoreNotFinished);   // this tag already exists in T_SaveFramework.h; Doc R13 and the Tag Registry do not list it yet (open item 7)
}
```

### What the Continue flow looks like when all of this is wired

1. Continue: Game Flow calls `showLoading(MenuToWorld)`. The cover is up, the screen is chosen, the 60 second timeout starts.
2. The level opens. The bridge shows the engine screen with the same background. The post-load-map event opens MapLoaded and the cover is rebuilt.
3. The restore order finishes and Game Flow opens SaveRestored. The pawn spawns at the saved position, which also becomes a streaming source (B06 P3).
4. Game Flow opens PawnReady (P4) and CharacterRestored (P5).
5. The ground check passes twice in a row and this framework opens GroundReady.
6. The minimum show time has passed, so the cover fades and the `Loading.Finished` message is sent. B06 releases the held pawn on it. The HUD is pushed on `GameFlow.ReadyForGameplay`, the only HUD trigger (open item 11). The HUD sits under the top-most Loading layer, so it appears as the cover fades.

### What B17 must provide when it is written

- A local-player subsystem that implements `IBPI_LoadingLayerHost` and hosts the top-most Loading stack: `pushLoadingCover` and `popLoadingCover` for the cover, `pushLoadingFailure` and `popLoadingFailure` for the failure dialogue, which must sit above the cover. Once it exists, the interim viewport path of steps 7 and 8 is never used.
- The Enhanced Input mapping context for the Loading mode of B17 3.3: while `isLoading()` is true, switch to it (game input blocked, pause key not read). The cover already asks Common UI for UI-only input with a hidden cursor (step 5). B17 owns the mapping contexts; B16 sets the mode.
- The Loading mode wins over the Screen stack (B17 3.3), including over the failure dialogue, which takes the cursor while it shows.

### What B05 and B20 must provide when they are written

These follow from the three approved decisions.

- **B20:** call `openGate(T_Loading_Gate_WorldStateReceived)` when the guest has the host's world state (3.4 step 7), and raise `GameFlow.WorldRestored` at the same point.
- **B05, host side:** when a guest's pawn spawns, mark it protected and untargetable by AI, and hold it still (movement mode none) so it cannot fall while the host's cells stream in (open item 13). Use a new protection tag on the mechanism Doc R03 already has for a player in a dialogue. The tag name is for Doc R03 to choose. End the protection and the hold when the guest's "cover lifted" message arrives, when the guest disconnects, or after the JoinSession timeout (90 s) plus a margin.
- **B05, guest side:** on the `Loading.Finished` message, when its `reason` is the JoinSession reason, send one "cover lifted" message to the host through the guest's PlayerController. The loading framework itself sends nothing over the network.
- **B16 3.3 and the Tag Registry:** correct the opener of WorldStateReceived to Doc B20.

## Open items and spec conflicts

These came up while reading the docs against the code, and again when this guide was reviewed against Framework\_v12. None blocks steps 1 to 10. Items 2 to 4 and 10 to 14 are resolved: the designer approved the recommendations. Items 10 to 15 were added by the review: items 10 to 14 were approved as recommended, and item 15 lists the spec text that has to change. Items 16 to 18 were added with the single-screen simplification (designer decision: no tips, no progress bar, no random choice, no cover for starting the game or quitting to the Main Menu).

1. **The callers do not exist.** B06, B17 and B20 are empty files, so the full flow cannot be tested end to end yet. Steps 7 and 8 contain one interim path, a plain viewport layer instead of B17's Loading stack, used for both the cover and the failure dialogue. It disappears once B17 implements the interface.
2. **Who opens WorldStateReceived?** RESOLVED (approved as recommended): Doc B20 opens it, at the same point where it raises GameFlow.WorldRestored. B16 3.3 should be corrected to name Doc B20. Earlier wording: B16 3.3 said Doc B05, Doc B20 3.4 step 7 said the join sequence, and Doc B05 (note B21-IG-6) said it does not.
3. **Guest invulnerability during the join cover cannot live in this framework.** The cover is local to the guest and the host cannot see it, but the invulnerability must hold on the host. RESOLVED (approved as recommended): Doc B05 owns it on the host. It marks the guest's pawn protected when the pawn spawns, with a new protection tag on the mechanism Doc R03 already uses for players in a dialogue, and AI treats a protected pawn as untargetable. The protection also ends on disconnect, or after the JoinSession timeout plus a margin if the message is lost. The guest sends one "cover lifted" message to the host through its PlayerController, driven by the `Loading.Finished` message.
4. **"Try Again repeats the same reason once."** RESOLVED (approved as recommended): each press repeats the load once, and Return To Main Menu is always offered, so no retry counter is added. If a single retry is ever wanted, add a counter to `chooseFailureAction`. B16 3.6 in Framework\_v12 still says "once"; change that sentence to match.
5. **Timeouts count from `showLoading`, not from the map load.** So they include map loading time. One value is not in the spec (60 s for StartAgain) and is marked proposed. It is data in `reasonRules`.
6. **The streaming range of decision D1 is not in the code.** No such value exists yet, so `streamingRangeCm` is a placeholder (step 4). Point it at the real value when it exists, so the ground radius cannot exceed it.
7. **Registry and text additions (decided).** `Loading.Gate.CharacterRestored` is missing from the Tag Registry. The four `Loading.FailReason.*` tags, the text keys (including the two button keys) and the English texts of step 10 are new and need the designer's approval. The two Save tags used in step 11, `T_Save_FailReason_RestoreNotFinished` (Save Point refused while the restore is not finished) and `T_Save_FailReason_SlotUnreadable`, already exist in `T_SaveFramework.h` and stay as they are. Add both to Doc R13 and the Tag Registry, which name neither in Framework\_v12.
8. **Engine calls marked *Verify*.** `OnTravelFailure`, `FWorldPartitionStreamingQuerySource` with `IsStreamingCompleted`, `FLoadingScreenAttributes`, the return type of `GetDesiredInputConfig` and the `FUIInputConfig` constructor overload (step 5), the Common UI project setting names (step 1), and `FTSTicker::Tick` in the tests. Check them against UE 5.8 when you first build; the fix, if any, is a one-line change each.
9. **Blocking versus asynchronous map loading** stays an open playtest item carried from B06. The default is blocking with the cover, and this framework works either way.
10. **The Time read (RESOLVED, approved as recommended).** B16 2 says this framework never asks another framework, and its manifest lists Time as Soft. B16 3.3 and R12 3.7 define SleepSkipDone as a read of `IsGroupSleepSkipRunning`. The guide follows 3.3 and keeps the read in one function with the include in the `.cpp` only. Spec edit (listed in item 15): B16 2 and the manifest say Time is a read-only dependency with one query. An interface was considered and not added: it would need a change to the finished Time code and would make R12 depend on B16, the reverse of R12's own manifest. A message does not work either, because when no skip is running there is no event to open the gate.
11. **Events and the HUD trigger (RESOLVED, approved as recommended).** The four events are local Gameplay Messages (Doc02 11), not delegates: there are no `FD_` types and no `D_LoadingScreenFramework.h`. New PROPOSED channel tags: `Loading.Finished`, `Loading.Failed`, `Loading.RetryRequested`, `Loading.ReturnToMenuRequested`, delivered Local on every machine (Doc02 19.2). The payload is `FS_LoadingMessage` (`reason`, and `failCode` on Failed only). Listeners register on the Gameplay Message Subsystem: the MoviePlayer bridge in step 9, B06 and B05 in step 11. HUD trigger: `GameFlow.ReadyForGameplay` is the only one. The cover is driven by the gates alone, so the Loading Screen widget stops listening to B06's `LoadStarted` and `LoadCompleted` (`LoadStarted` stays for Audio). The spec edit is in item 15. This choice also removes a header that held only delegate macros, which UHT would have ignored and the build would have failed to link.
12. **The pawn between spawn and GroundReady (RESOLVED, approved as recommended; B06 and the GameMode).** B06 holds the pawn still (movement mode none, invulnerable) from P3 and releases it on the `Loading.Finished` message. B06 P3 also adds the saved position as a streaming source and waits for the cells around it (the radius of step 8) before its ground trace, so it cannot move a player who did nothing wrong; on timeout it falls back to the nearest Save Point. The spec edit is in item 15.
13. **The host side of a join (RESOLVED, approved as recommended).** No new gate. B05's host-side protection also holds the guest's pawn still until the guest's "cover lifted" message arrives, the guest disconnects, or the JoinSession timeout (90 s) plus a margin passes. The host already streams around every connected player (Doc02 18.1). This is a proposal that B05 and B20 must accept: B05 gets one more line in its host-side behavior.
14. **Callers B16 3.1 does not cover (RESOLVED, approved as recommended).** B20 3.12 owns the pause-menu Exit Server entry. Quitting to the Main Menu has no cover any more (designer decision): the entry just opens the menu level and the engine-level screen covers the switch. In single player the same entry returns to the Main Menu. Exit Game closes the app and needs no cover. For Start Again (B17 3.15, B20 3.12) there is a new PROPOSED reason `Loading.Reason.StartAgain`, a small B16 3.1 edit (item 15), with gates MapLoaded (opened at once, because the map is already loaded), PawnReady, CharacterRestored and GroundReady, and a 60 s timeout. ReloadSave and JoinSession are not reused: they would wait for gates that never open (SaveRestored, WorldStateReceived).
15. **Spec text that has to change.** B16 2 and the manifest (Time, item 10). B16 3.3 (WorldStateReceived is opened by B20, item 2). B16 3.6 (retry is not limited to once, item 4; the failure dialogue is built by B16 and hosted by B17). B06 message table (`LoadStarted` and `LoadCompleted` as the dismiss trigger for the Loading Screen widget, item 11; LoadStarted stays for Audio). B16 3.2 (the four events are Gameplay Messages on the four Loading.\* channel tags, item 11). B16 3.1 (the new Loading.Reason.StartAgain, item 14). B06 P3 (hold the pawn and wait for streaming before the ground trace, item 12). B05 host side (hold the guest pawn until the cover-lifted message, item 13). B20 3.12 (owns the Exit Server and Start Again calls, item 14). B17 3.3 and its layer table (the layer container is B17's, the contents are B16's; the Loading input mode is set by B16 and B17 only switches the mapping contexts). R10 key list (the new keys of step 10). Doc R13 and the Tag Registry (the two existing Save fail-reason tags and the ten new Loading tags: CharacterRestored, four FailReason, StartAgain and four message channels, item 7; and remove Loading.Reason.BootToMenu and Loading.Reason.WorldToMenu). The single-screen changes: B16 3.1 (BootToMenu and WorldToMenu removed), B16 3.4 (one fixed screen per reason, no random image, no tips), B16 3.5 (a looping symbol, no progress bar), B16 3.7 (the bridge covers every map switch) and B16 5 (the guest's quit-to-menu cover). R10 key list: no tip keys. B02, B05, B06 and B20: no call for BootToMenu or WorldToMenu.

16. **The looping symbol on the bridge screen (PROPOSED, needs a test).** A UMG animation freezes while a map loads, so the bridge uses a Circular Throbber or Throbber, which animates in Slate (step 9). Test in a standalone build that it keeps turning for the whole switch. If it stops once the map has loaded, add a small C++ Slate widget that registers an active timer and holds the throbber.
17. **The bridge skips the first map load of the process (PROPOSED, a playtest item).** The game starting is covered by the engine's own startup screen. If the engine's startup screen turns out too plain, the bridge can show the main image there too: delete the `firstMapSeen` check in `onPreLoadMap`.
18. **Quitting to the Main Menu and starting the game have no cover (designer decision).** The engine-level screen covers the menu switch and shows the main image. If it ever needs gates (for example a slow save on quit), add a WorldToMenu tag and rule back: the failure path in `chooseFailureAction` already waits for MapLoaded only and needs no change.

**Based on:** the project zip (the empty Loading Screen files, `TheAwaken.Build.cs`, and the finished Session Handshake, Localization, Time, Save and Equipment code), and the framework documents B16, B06, B17, B20, B22, R10, R12, R13, Doc00, Doc02 and the Tag Registry.

## Dev Tools and Testing

This is the closing section that Doc B22 3.10 requires of every implementation guide. It is step 12.

### Console commands

B22 lists only `Awaken.Loading.Show`. The other four are proposed additions to its table. They run in non-shipping builds and write one line to the log with the result.

| Command | What it does |
| --- | --- |
| `Awaken.Loading.Show <reason>` | Shows the cover for a reason such as `MenuToWorld`. Use it to check the art and the looping symbol. `ReloadSave` shows the other image |
| `Awaken.Loading.OpenGate <gate>` | Opens one gate, such as `PawnReady`, to step through a lift by hand |
| `Awaken.Loading.Fail <failReason>` | Fails the load with a code such as `GateTimeout`. This is the situation most likely to break: it needs the failure widget and the retry path |
| `Awaken.Loading.Choose <TryAgain or ReturnToMainMenu>` | Presses a dialogue button without the widget, for tests and for when `W_LoadingFailure` is not built yet |
| `Awaken.Loading.Status` | Prints the reason, open gates, missing gates and elapsed seconds to the log |

`Private/LoadingScreenFramework/DevTools/LoadingDevCommands.cpp`, following the pattern of `EquipmentDevCommands.cpp`.

B22 routes dev commands through one cheat-manager extension per framework. B22's own table marks `Awaken.Loading.Show` as Local, so these five commands run on the machine that types them and need none of the host forwarding the cheat manager adds. They are registered as plain console commands (`FAutoConsoleCommandWithWorldAndArgs`), the same pattern as `EquipmentDevCommands.cpp`.

```cpp
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameplayTagsManager.h"
#include "LoadingScreenFramework/LoadingScreenSubsystem.h"

#if !UE_BUILD_SHIPPING

namespace{

    ULoadingScreenSubsystem* findLoading(UWorld* world){
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        return gameInstance != nullptr ? gameInstance->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
    }

    /** Accepts the short name (MenuToWorld) or the full tag string. */
    FGameplayTag makeTag(const TCHAR* root, const FString& text){
        const FString full = text.StartsWith(TEXT("Loading.")) ? text : FString(root) + text;
        return UGameplayTagsManager::Get().RequestGameplayTag(FName(*full), false);
    }

    void showCommand(const TArray<FString>& arguments, UWorld* world){
        ULoadingScreenSubsystem* loading = findLoading(world);
        const FGameplayTag reason = arguments.Num() > 0 ? makeTag(TEXT("Loading.Reason."), arguments[0]) : FGameplayTag();
        if(loading == nullptr || !reason.IsValid()){
            UE_LOG(LogAwakenLoading, Warning, TEXT("Awaken.Loading.Show <reason>, for example MenuToWorld"));
            return;
        }
        loading->showLoading(reason);
    }

    void openGateCommand(const TArray<FString>& arguments, UWorld* world){
        ULoadingScreenSubsystem* loading = findLoading(world);
        const FGameplayTag gate = arguments.Num() > 0 ? makeTag(TEXT("Loading.Gate."), arguments[0]) : FGameplayTag();
        if(loading == nullptr || !gate.IsValid()){
            UE_LOG(LogAwakenLoading, Warning, TEXT("Awaken.Loading.OpenGate <gate>, for example PawnReady"));
            return;
        }
        loading->openGate(gate);
    }

    void failCommand(const TArray<FString>& arguments, UWorld* world){
        ULoadingScreenSubsystem* loading = findLoading(world);
        const FGameplayTag code = arguments.Num() > 0 ? makeTag(TEXT("Loading.FailReason."), arguments[0]) : FGameplayTag();
        if(loading == nullptr || !code.IsValid()){
            UE_LOG(LogAwakenLoading, Warning, TEXT("Awaken.Loading.Fail <failReason>, for example GateTimeout"));
            return;
        }
        loading->failLoading(loading->getState().reason, code);
    }

    void chooseCommand(const TArray<FString>& arguments, UWorld* world){
        ULoadingScreenSubsystem* loading = findLoading(world);
        if(loading == nullptr || arguments.Num() < 1){
            return;
        }
        loading->chooseFailureAction(arguments[0].Equals(TEXT("TryAgain"), ESearchCase::IgnoreCase) ? E_LoadingFailChoice::TryAgain : E_LoadingFailChoice::ReturnToMainMenu);
    }

    void statusCommand(const TArray<FString>& arguments, UWorld* world){
        ULoadingScreenSubsystem* loading = findLoading(world);
        if(loading == nullptr || !loading->isLoading()){
            UE_LOG(LogAwakenLoading, Log, TEXT("Status: no cover is up"));
            return;
        }
        const FS_LoadingState state = loading->getState();
        FString missing;
        for(const FGameplayTag& gate : state.requiredGates){
            if(!state.openGates.HasTagExact(gate)){
                missing += gate.ToString() + TEXT(" ");
            }
        }
        UE_LOG(LogAwakenLoading, Log, TEXT("Status: %s, screen %s, %.2f s, closed: %s"), *state.reason.ToString(), *state.screenId.ToString(), FPlatformTime::Seconds() - state.startTime, *missing);
    }

    FAutoConsoleCommandWithWorldAndArgs cmdShow(TEXT("Awaken.Loading.Show"), TEXT("<reason>: show the loading cover"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&showCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdOpenGate(TEXT("Awaken.Loading.OpenGate"), TEXT("<gate>: open one gate"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&openGateCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdFail(TEXT("Awaken.Loading.Fail"), TEXT("<failReason>: fail the current load"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&failCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdChoose(TEXT("Awaken.Loading.Choose"), TEXT("<TryAgain|ReturnToMainMenu>: press a failure button"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&chooseCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdStatus(TEXT("Awaken.Loading.Status"), TEXT("print the loading state to the log"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&statusCommand));

}

#endif
```

### Debug view and log category

**Debug view:** none on screen. The cover is the top-most layer and would hide any on-screen text, so `Awaken.Loading.Status` prints to the log instead.

**Log category:** `LogAwakenLoading`. Step 7 and 8 already write a Log-level line for each state change: show, each gate opening, lifting, finished, failure, retry and return to menu. A gate timeout writes a Warning that names the gates still closed.

### Automated tests

Six tests. Tests 1 to 4 are written below, in `Private/LoadingScreenFramework/Tests/LoadingScreenTest.cpp`. Tests 5 and 6 are described and are built with the test map (Doc B22 3.7).

Tests 1 to 4 need no map, so by the definition of Doc B22 3.7 they are all tier 1 (logic only, no level). B22 3.10 wants at least one test that is not tier 1, and B22 3.7 wants a multiplayer test for every framework with a Networking section, which B16 has. Tests 5 and 6 are those two.

| Test | Tier | Sets up | Checks |
| --- | --- | --- | --- |
| Awaken.Loading.Rules | 1 | Nothing: reads the settings | MenuToWorld and ReloadSave need five gates. JoinSession needs WorldStateReceived and SleepSkipDone and not SaveRestored. Timeouts are 60, 60 and 90. SubLevelEntry has no cover. An unknown reason has no rule |
| Awaken.Loading.GatesLift | 1 | A game instance, fade 0, no screen table (so the minimum show time is 0) | The cover stays up until the last required gate opens. Then the phase is Lifting, and one ticker step later nothing is loading |
| Awaken.Loading.Timeout | 1 | A rule with a 0.05 s timeout | After 0.1 s and a ticker step the phase is Failed. Try Again returns to Showing with every gate closed and the same reason. Return To Main Menu returns to Showing, waiting for the MapLoaded gate only. Opening MapLoaded then ends the load |
| Awaken.Loading.CoverKept | 1 | A game instance, fade 0, no screen table | `openGate` with no cover is ignored. SubLevelEntry never puts a cover up. A second `showLoading` keeps the cover, changes the reason and keeps the open gates |
| Awaken.Loading.GroundReady | 2 | Test map `L_LoadingGround`: a pawn above a floor that appears 3 seconds after BeginPlay; every gate except GroundReady is opened by script | The cover stays up while there is no collision under the pawn. GroundReady opens only after the configured number of consecutive passes. The cover then lifts |
| Awaken.Loading.GuestCover | 3 | Listen server plus one client | The client calls `showLoading(JoinSession)` and opens its gates one by one. The host's `isLoading()` is false the whole time and the host's pawn is never interrupted. The client lifts only after its own sixth gate |

The tests share one helper that saves the settings a test changes and restores them when the test ends, even when it fails halfway. All four tests finish with the cover gone, so no ticker is left running. `Shutdown()` is not called on the test game instance, because its behaviour on a standalone instance is not verified.

```cpp
#include "Misc/AutomationTest.h"
#include "HAL/PlatformProcess.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"
#include "LoadingScreenFramework/AwakenLoadingSettings.h"
#include "LoadingScreenFramework/LoadingScreenSubsystem.h"
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"

namespace{

    /** Sets fade 0 and no screen table, so a test never waits and the minimum show time is 0. Restores everything it touched when it goes out of scope. */
    struct FS_LoadingTestSettingsGuard{
        UAwakenLoadingSettings* settings = GetMutableDefault<UAwakenLoadingSettings>();
        float savedFade = settings->fadeSeconds;
        TSoftObjectPtr<UDataTable> savedTable = settings->screenTable;
        TArray<FS_LoadingReasonRule> savedRules = settings->reasonRules;

        FS_LoadingTestSettingsGuard(){
            settings->fadeSeconds = 0.0f;
            settings->screenTable = nullptr;
        }

        ~FS_LoadingTestSettingsGuard(){
            settings->fadeSeconds = savedFade;
            settings->screenTable = savedTable;
            settings->reasonRules = savedRules;
        }
    };

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLoadingRulesTest, "Awaken.Loading.Rules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLoadingRulesTest::RunTest(const FString& parameters){
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();

    const FS_LoadingReasonRule* menuToWorld = settings->findRule(T_Loading_Reason_MenuToWorld);
    if(!TestNotNull(TEXT("MenuToWorld has a rule"), menuToWorld)){
        return false;
    }
    TestEqual(TEXT("MenuToWorld waits for five gates"), menuToWorld->requiredGates.Num(), 5);
    TestTrue(TEXT("MenuToWorld waits for the ground"), menuToWorld->requiredGates.HasTagExact(T_Loading_Gate_GroundReady));

    const FS_LoadingReasonRule* join = settings->findRule(T_Loading_Reason_JoinSession);
    if(!TestNotNull(TEXT("JoinSession has a rule"), join)){
        return false;
    }
    TestFalse(TEXT("a guest does not wait for SaveRestored"), join->requiredGates.HasTagExact(T_Loading_Gate_SaveRestored));
    TestTrue(TEXT("a guest waits for the world state"), join->requiredGates.HasTagExact(T_Loading_Gate_WorldStateReceived));
    TestTrue(TEXT("a guest waits for a sleep skip to end"), join->requiredGates.HasTagExact(T_Loading_Gate_SleepSkipDone));
    TestEqual(TEXT("a join may wait 90 seconds"), join->timeoutSeconds, 90.0f);

    const FS_LoadingReasonRule* subLevel = settings->findRule(T_Loading_Reason_SubLevelEntry);
    if(TestNotNull(TEXT("SubLevelEntry has a rule"), subLevel)){
        TestFalse(TEXT("dungeon entry has no cover"), subLevel->showsCover);
    }
    TestNull(TEXT("an unknown reason has no rule"), settings->findRule(FGameplayTag()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLoadingGatesLiftTest, "Awaken.Loading.GatesLift", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLoadingGatesLiftTest::RunTest(const FString& parameters){
    AddExpectedError(TEXT("coverWidgetClass is not set"), EAutomationExpectedErrorFlags::Contains, 0);
    FS_LoadingTestSettingsGuard guard;

    TStrongObjectPtr<UGameInstance> gameInstance(NewObject<UGameInstance>(GEngine));
    gameInstance->InitializeStandalone();
    ULoadingScreenSubsystem* loading = gameInstance->GetSubsystem<ULoadingScreenSubsystem>();
    if(!TestNotNull(TEXT("the subsystem exists"), loading)){
        return false;
    }

    loading->showLoading(T_Loading_Reason_MenuToWorld);
    const FGameplayTag gates[] = {T_Loading_Gate_MapLoaded, T_Loading_Gate_SaveRestored, T_Loading_Gate_PawnReady, T_Loading_Gate_CharacterRestored, T_Loading_Gate_GroundReady};
    for(const FGameplayTag& gate : gates){
        TestTrue(TEXT("the cover stays up before the last gate"), loading->isLoading());
        loading->openGate(gate);
    }
    TestTrue(TEXT("the last gate starts the lift"), loading->getState().phase == E_LoadingPhase::Lifting);

    FTSTicker::GetCoreTicker().Tick(1.0f);   // *Verify* that Tick is public in 5.8; otherwise run this as a latent command
    TestFalse(TEXT("the cover is gone after the fade"), loading->isLoading());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLoadingTimeoutTest, "Awaken.Loading.Timeout", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLoadingTimeoutTest::RunTest(const FString& parameters){
    AddExpectedError(TEXT("coverWidgetClass is not set"), EAutomationExpectedErrorFlags::Contains, 0);
    AddExpectedError(TEXT("failureWidgetClass is not set"), EAutomationExpectedErrorFlags::Contains, 0);
    FS_LoadingTestSettingsGuard guard;

    // A rule that waits for one gate and gives up after 0.05 seconds. Settings added by the test are removed again by the guard.
    FS_LoadingReasonRule shortRule;
    shortRule.reasonTag = T_Loading_Reason_MenuToWorld;
    shortRule.showsCover = true;
    shortRule.timeoutSeconds = 0.05f;
    shortRule.requiredGates.AddTag(T_Loading_Gate_MapLoaded);
    guard.settings->reasonRules.Add(shortRule);

    TStrongObjectPtr<UGameInstance> gameInstance(NewObject<UGameInstance>(GEngine));
    gameInstance->InitializeStandalone();
    ULoadingScreenSubsystem* loading = gameInstance->GetSubsystem<ULoadingScreenSubsystem>();
    if(!TestNotNull(TEXT("the subsystem exists"), loading)){
        return false;
    }

    loading->showLoading(T_Loading_Reason_MenuToWorld);
    FPlatformProcess::Sleep(0.1f);               // real time: the timeout counts real seconds
    FTSTicker::GetCoreTicker().Tick(1.0f);
    TestTrue(TEXT("a gate that stays closed past the timeout fails the load"), loading->getState().phase == E_LoadingPhase::Failed);

    loading->chooseFailureAction(E_LoadingFailChoice::TryAgain);
    TestTrue(TEXT("Try Again shows the cover again"), loading->getState().phase == E_LoadingPhase::Showing);
    TestEqual(TEXT("Try Again closes every gate"), loading->getState().openGates.Num(), 0);
    TestTrue(TEXT("Try Again keeps the same reason"), loading->getState().reason == FGameplayTag(T_Loading_Reason_MenuToWorld));

    loading->failLoading(loading->getState().reason, T_Loading_FailReason_GateTimeout);
    loading->chooseFailureAction(E_LoadingFailChoice::ReturnToMainMenu);
    TestTrue(TEXT("Return To Main Menu shows the cover again"), loading->getState().phase == E_LoadingPhase::Showing);
    TestEqual(TEXT("Return To Main Menu waits for one gate only"), loading->getState().requiredGates.Num(), 1);
    TestTrue(TEXT("Return To Main Menu waits only for the menu map"), loading->getState().requiredGates.HasTagExact(T_Loading_Gate_MapLoaded));

    loading->openGate(T_Loading_Gate_MapLoaded);   // finish cleanly, so no ticker is left running
    FTSTicker::GetCoreTicker().Tick(1.0f);
    TestFalse(TEXT("the cover is gone at the end"), loading->isLoading());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLoadingCoverKeptTest, "Awaken.Loading.CoverKept", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLoadingCoverKeptTest::RunTest(const FString& parameters){
    AddExpectedError(TEXT("coverWidgetClass is not set"), EAutomationExpectedErrorFlags::Contains, 0);
    FS_LoadingTestSettingsGuard guard;

    TStrongObjectPtr<UGameInstance> gameInstance(NewObject<UGameInstance>(GEngine));
    gameInstance->InitializeStandalone();
    ULoadingScreenSubsystem* loading = gameInstance->GetSubsystem<ULoadingScreenSubsystem>();
    if(!TestNotNull(TEXT("the subsystem exists"), loading)){
        return false;
    }

    loading->openGate(T_Loading_Gate_PawnReady);
    TestFalse(TEXT("openGate with no cover is ignored"), loading->isGateOpen(T_Loading_Gate_PawnReady));
    loading->showLoading(T_Loading_Reason_SubLevelEntry);
    TestFalse(TEXT("dungeon entry never puts a cover up"), loading->isLoading());

    loading->showLoading(T_Loading_Reason_MenuToWorld);
    loading->openGate(T_Loading_Gate_MapLoaded);
    loading->showLoading(T_Loading_Reason_ReloadSave);
    TestTrue(TEXT("a second showLoading keeps the cover"), loading->isLoading());
    TestTrue(TEXT("a second showLoading changes the reason"), loading->getState().reason == FGameplayTag(T_Loading_Reason_ReloadSave));
    TestTrue(TEXT("open gates stay open"), loading->isGateOpen(T_Loading_Gate_MapLoaded));

    const FGameplayTag rest[] = {T_Loading_Gate_SaveRestored, T_Loading_Gate_PawnReady, T_Loading_Gate_CharacterRestored, T_Loading_Gate_GroundReady};
    for(const FGameplayTag& gate : rest){
        loading->openGate(gate);   // finish cleanly, so no ticker is left running
    }
    FTSTicker::GetCoreTicker().Tick(1.0f);
    TestFalse(TEXT("the cover is gone at the end"), loading->isLoading());
    return true;
}
```

If `getReasonText` logs an Error for a tag that has no DT\_ReasonText row yet, the Timeout test fails on that line; add an `AddExpectedError` for the text it prints, or add the rows of step 10 first.

### Two-player check

Run a listen server plus one client (Doc B22 3.8), in standalone games. B22 3.8 says Play In Editor; this check does not use it, because the engine loading screen of step 9 does not run in Play In Editor (the cover and the gates themselves do).

**Part A, now.** B06 and B20 are still empty, so everything here uses the console commands of this step.

1. Host: `Awaken.Loading.Show MenuToWorld`, then `Awaken.Loading.OpenGate` for each of the five gates. `Awaken.Loading.Status` between gates lists the closed ones. The cover lifts only after the fifth.
2. Client, while the host is in play: `Awaken.Loading.Show JoinSession`, then open its gates one by one. **The host sees no cover and play is not interrupted.** The client lifts only after its sixth gate.
3. Start a group sleep skip on the host. On the client, show JoinSession and open WorldStateReceived by command. SleepSkipDone must stay closed until the skip ends, because the framework opens that gate itself.
4. Client: `Awaken.Loading.Fail GateTimeout`. The failure dialogue appears on the client only. Try Again and Return To Main Menu each put the cover back with every gate closed.
5. `Awaken.Loading.Show MenuToWorld`, then `Awaken.Loading.Show ReloadSave` on a fresh start. The two covers show different images, the same every time, and the symbol turns on both. `JoinSession` and `StartAgain` show the main image.

**Part B, when B06 and B20 exist.**

1. Host: Continue a save. The host sees the cover. It lifts only after the ground is under the pawn.
2. Client: join. The client sees a JoinSession cover. The host sees no cover and play is not interrupted.
3. On the client, run `Awaken.Loading.Status` while joining. Gates open one by one, and the client cover lifts only after its own pawn is ready.
4. Repeat with a group sleep skip running on the host. The client cover must stay up until the skip ends.
5. Repeat with a client save far from the host. The client must land on solid ground, never fall through unloaded terrain.
6. Host: quit to the Main Menu. The client sees no cover, only the engine-level screen with the main image and the turning symbol, and then the menu. The same happens on the host.

### Done when

The five commands run and print what the table says, tests 1 to 4 pass, tests 5 and 6 have been run once at a milestone, and part A of the two-player check has been done. Once B06 and B20 exist, part B is done once as well, with no fall-through and no host-side cover.

# Appendix X — As built, Dec 18, 2026: the preload and the shaders gate

### X.1 `AwakenPreloadSubsystem.h`

```cpp
// Public/LoadingScreenFramework/AwakenPreloadSubsystem.h
// FIX-7 (OPT-CLS-002, OPT-CMB-001, OPT-ABL-001, OPT-HRV-002, OPT-TRN-002, OPT-BLD-004, OPT-SPN-001, OPT-AI-006, OPT-ANI-004, OPT-VFX-001,
// OPT-UI-001, OPT-UI-002). A soft reference resolved with LoadSynchronous the first time something appears in play stalls the game thread
// (FlushAsyncLoading) outside any cover. The project's data already names everything that can appear, so this subsystem loads all of it
// behind the loading cover and keeps it loaded for the session. A LoadSynchronous on an asset that is already loaded returns at once, so the
// use sites need no change. Phase 1 loads every primary data asset of the module and the soft references of the module's settings; phase 2
// loads the soft references those data assets hold. The cover's ShadersReady gate (FIX-6) waits for isPreloadComplete().
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/StreamableManager.h"
#include "AwakenPreloadSubsystem.generated.h"

UCLASS()
class THEAWAKEN_API UAwakenPreloadSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()
public:
    virtual void Deinitialize() override;

    /** Starts the preload (once per session; later calls do nothing). B16 calls it when a cover goes up. */
    void beginPreload();
    /** Both phases have finished (or there was nothing to load). */
    bool isPreloadComplete() const{
        return preloadComplete;
    }
    int32 getPreloadedCount() const{
        return preloadedCount;
    }

    static UAwakenPreloadSubsystem* get(const UObject* worldContext);
    /** The soft object and soft class paths one object's properties name (structs, arrays, sets and maps are walked). Public for tests. */
    static void collectSoftPaths(const UObject* object, TArray<FSoftObjectPath>& outPaths);

private:
    void onPhaseOneLoaded();
    void onPhaseTwoLoaded();

    bool preloadStarted = false;
    bool preloadComplete = false;
    int32 preloadedCount = 0;
    TArray<FSoftObjectPath> phaseOnePaths;
    TSharedPtr<FStreamableHandle> phaseOneHandle;   // holding the handles keeps every loaded asset alive for the session
    TSharedPtr<FStreamableHandle> phaseTwoHandle;
};
```

### X.2 The setting

`Public/LoadingScreenFramework/AwakenLoadingSettings.h`

```cpp
    /** D10 (FIX-6): the ShadersReady gate opens when PSO precaching and the asset preload are done, or after this many seconds from the cover
     *  going up, whichever comes first. It never fails the load. The value is set by testing (10 s is the analysis's example). Keep it well
     *  below the reasons' timeouts so the gate always opens on its own. */
    UPROPERTY(Config, EditAnywhere, Category = "Shaders", meta = (ClampMin = "0", Units = "s"))
    float shadersReadyTimeoutSeconds = 10.0f;
```

### X.3 `ULoadingScreenSubsystem::checkShadersReady`

`Private/LoadingScreenFramework/LoadingScreenSubsystem.cpp`

```cpp
/** FIX-6 (D10, OPT-LDS-001): the cover waits while the GPU pipeline states are built and the FIX-7 preload runs, so the first frames after the
 *  lift do not compile them. A soft gate: it opens after shadersReadyTimeoutSeconds whatever the counters say, and never fails the load.
 *  The counters are engine internals (PipelineStateCache::NumActivePrecacheRequests, FShaderPipelineCache::NumPrecompilesRemaining: VERIFY
 *  their meaning after an engine update). Each machine builds its own PSOs, so the host and every guest wait for their own. */
void ULoadingScreenSubsystem::checkShadersReady(){
    if(!loadingState.requiredGates.HasTagExact(T_Loading_Gate_ShadersReady) || loadingState.openGates.HasTagExact(T_Loading_Gate_ShadersReady)){
        return;
    }
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    const double elapsed = FPlatformTime::Seconds() - loadingState.startTime;
    if(elapsed >= settings->shadersReadyTimeoutSeconds){
        UE_LOG(LogAwakenLoading, Log, TEXT("ShadersReady: time limit (%.1f s) reached, the cover may lift anyway"), settings->shadersReadyTimeoutSeconds);
        openGate(T_Loading_Gate_ShadersReady);
        return;
    }
    // Precaching starts with the map's components: before the map and the pawn exist there is nothing meaningful to wait for yet.
    if(!loadingState.openGates.HasTagExact(T_Loading_Gate_MapLoaded) || !loadingState.openGates.HasTagExact(T_Loading_Gate_PawnReady)){
        return;
    }
    const UAwakenPreloadSubsystem* preload = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UAwakenPreloadSubsystem>() : nullptr;
    const bool preloadDone = preload == nullptr || preload->isPreloadComplete();
    const uint32 precaching = PipelineStateCache::NumActivePrecacheRequests();
    const uint32 bundled = FShaderPipelineCache::NumPrecompilesRemaining();
    if(preloadDone && precaching == 0 && bundled == 0){
        UE_LOG(LogAwakenLoading, Log, TEXT("ShadersReady after %.1f s"), elapsed);
        openGate(T_Loading_Gate_ShadersReady);
    }
}
```

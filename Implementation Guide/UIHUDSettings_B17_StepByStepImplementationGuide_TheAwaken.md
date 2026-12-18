# The Awaken — UI, HUD and Settings Framework (Doc B17)
# Step-by-Step Implementation Guide (UE 5.8, C++ module TheAwaken)

**Guide version:** v3.1 (v3 plus the correction that **keeps the Reference Project's proven settings code and Blueprints as built**: `ProjectGameUserSettings.cpp` ported line by line, the Graphics, Audio and Controls Blueprint panels wired node by node, the real preset values; every change is listed in `UI_HUD_Settings_Guide_v1_to_v2_ChangeReport.md`, `UI_HUD_Settings_Guide_v2_to_v3_ChangeReport.md` and `UI_HUD_Settings_Guide_v3_to_v3.1_ChangeReport.md`, project rule: every change to a guide goes in a separate change report)
**Written from:** `TheAwaken_DocB17_UIHUDSettingsFramework_ImplementationSpec.docx` (all amendments through Index A115 and the Doc R12 guide-review amendment), read together with Doc00 (Constitution), Doc02 (Conventions, section 20 code style), Docs B16, B18, B19, B20, B22, R10, R12 and the Tag Registry from `Framework_v9.zip`.
**Status of this guide:** everything the spec marks PROPOSED stays PROPOSED here and is labelled so. Where this guide adds an implementation choice that the spec does not state, it is labelled **GUIDE CHOICE (PROPOSED)** and listed in Appendix D for the designer to approve or change. Nothing is decided silently (Doc00 2.6, 2.8).

---

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `UITests.cpp` | The test local player is `NewObject<ULocalPlayer>(GEngine)`, with the manager inside it. | SIM-UI-002 |
| Config | The viewport uses `CommonGameViewportClient`; `GameUserSettingsClassName` = `AwakenGameUserSettings` (`DefaultEngine.ini`). | Common UI setup |

---

## READ THIS FIRST — REFERENCE PROJECT NOTICE (mandatory for every agent who uses this guide)

The designer has a **second project** (the "Reference Project") that already contains:

1. **Its settings screens: Graphics, Audio and Display** (the Blueprint/UMG assets, their data tables and enums, and the way the rows are built; a Controls panel exists there as Blueprints only), and
2. **Its C++ source code** (the game-user-settings class, the UI helper classes, the module build file, and whatever else the settings and UI need).

That project **compiled and built successfully**, so its logic is proven. Doc B17 section 3.13 already says that the Options screen and its graphics, audio and other settings are **built outside this framework** because the designer already has that code. The Reference Project is that code. It may also contain better solutions than this guide for parts of the UI itself (layers, the confirm/discard dialog, option rows, base option panel, loading cover wiring, Common UI input handling).

### What the agent MUST do

**A. Ask before starting.** Before Phase 1 of this guide, and again before Phase 13 (the settings seam), the agent must ask the designer for **both** of the following, and must not guess their content:

| # | Ask for | Why |
|---|---|---|
| R1 | The Reference Project's **settings assets**: the Graphics, Audio and Display option screens (exported as `.t3d` text or screenshots plus the asset list), their DataTables (as CSV), their enums and structs, and the base option panel and row widgets they reuse | The Options screen is built outside this framework (B17 3.13). The agent must see what already exists so the seam (Phase 13) fits it |
| R2 | The Reference Project's **C++ source**: the whole module folder (zip), at least the game-user-settings class, any UI manager or subsystem, any modal or confirm dialog class, and the `*.Build.cs` and `.uproject` | It is compiled code that works on UE 5.8. Its engine API calls, module dependencies and plugin list are verified. The agent uses it to avoid compile errors and to reuse proven logic |
| R3 | The **engine version, plugin list and any notes on what failed and was fixed** while that project was built | Saves repeated compile errors |

If the designer cannot supply them yet, the agent records "reference material not supplied, designer chose to proceed" in the Reference Review (Appendix E) and goes on. The agent asks again at Phase 13. The designer's answer decides; the agent never stalls the whole build on it.

**B. Treat it as a read-only reference.** The agent reads it and reports what it found. It does not paste its files into The Awaken unchanged.

**C. Review and report.** After reading, the agent fills the **Reference Review** (Appendix E): what the Reference Project has, what this guide has, where the Reference Project is **better**, where it conflicts with Doc B17, and a recommendation for each point.

**D. The framework may change.** If the Reference Project's code is better than something in this guide or in Doc B17, the agent **proposes** the change. A proposal is a separate `.md` change report with the old text and the new text (project rule: every change to a guide goes in a separate change report), marked PROPOSED. The designer approves it **before** the guide or Doc B17 is edited. Doc B17's designer-confirmed decisions (Appendix A) never change without the designer's word.

**E. Port, do not copy.** Anything taken from the Reference Project is rewritten to **The Awaken's rules** before it is used:
- Doc02 section 20 code style (camelCase variables and functions, no `b` prefix on booleans, `FS_`, `E_`, `FD_`, `T_` prefixes, braces as in 20.4, the `00Enums` to `04Delegates` folder layout).
- Doc00 and Doc02 rules (messages through the Gameplay Message Subsystem only, text through localization keys, tuning in data, presentation listens and is never called).
- **The Awaken's project files must never mention the Reference Project by name, its document numbers, or compare against it** (standing project rule). No class, tag, asset, folder, code comment, log line, text key or change report that ships in The Awaken may name it. In this guide and in chat it is called only "the Reference Project".

**F. Re-ask when something changes.** If the designer later adds more settings or fixes the Reference Project, the agent asks for the updated settings and C++ again. (v3 status: the designer supplied the Graphics, Audio, Controls and Display material and the C++ on 2026-11-07; Appendix E.1 lists what is still missing.)

### Where this guide points at the Reference Project

Steps that depend on it carry the tag **REFERENCE POINT**. At each one the agent reads the matching Reference Project code first and says in one line what it found. The list of reference points is in Appendix E.

---

## How to use this guide

- Work **one phase at a time**. Each phase ends with a **Checkpoint** (compile, then an editor check). Do not start the next phase until the Checkpoint passes and the designer has seen the result.
- **STOP** boxes mean: ask the designer, or wait for a missing framework. Do not invent an answer.
- Code in this guide follows Doc02 section 20 exactly. It was written from the specification and **has not been compiled**. Engine and plugin API names (Common UI, Enhanced Input, Gameplay Message Router) must be confirmed against the UE 5.8 headers while building. If a call differs, **change the call, not the design**, and add a row to the *Verified Engine API* table in Appendix F. The Reference Project's working calls win over this guide's calls.
- Names marked PROPOSED in the spec (class names, tag names, text keys) can be renamed by the designer. Rename in one place (the tag file or the class) and fix the table in Appendix C.
- Art is the designer's. This guide builds the **structure and behaviour**; widgets are created as Blueprint children of the C++ base classes so the designer's existing UMG designs can be dropped in.
- Everything is local. **No widget, subsystem or class in this framework replicates** (B17 section 6).

---

## 0. What this framework is, in ten lines

1. The UI belongs to the **local player**. One `ULocalUIManager` (a local-player subsystem) per machine and per local player owns the layers, the input mode and the notice queue.
2. Screens live on five layers: **Loading** (top), **Menu**, **HUD**, **Screen**, **Overlay**. Every screen is registered by a **tag** in `DA_UIScreenRegistry`. Other frameworks ask for a screen by tag through a message, never by class.
3. A screen **asks**, it never decides. The owning framework checks on the host and answers with a reason tag that the screen turns into text.
4. The UI **listens**; no framework ever holds a widget pointer or calls into the UI (Doc00 4.3).
5. **No polling.** Widgets refresh from a Gameplay Message or from replicated state raised as a local message (Doc02 19.1, 19.2). A message sent on the host is never received on a client, so screens read state, not host-side messages.
6. **Nothing pauses** except the single-player pause menu.
7. Every string is a **text key** resolved by Doc R10. Only a chat message a player typed and a player's platform name are shown as received.
8. Every number on screen comes from its owning framework. A widget never calculates a limit or a cost.
9. The always-there HUD shows **only** health, stamina, hunger, thirst and external armor, bottom right, hideable in settings. The hotbar and the notifications are not on the HUD.
10. Settings live in their own framework folder (Phase 13, built from the Reference Project) and are **local to the machine**. This UI framework reaches them (pause menu, Main Menu), hosts the Options screen and the confirm overlay, reads the Hide HUD value, and listens to `Settings.Changed`.

---

## Phase 0 — Preflight (no code)

### Step 0.1 — Reference request (gate)

Do the Reference Project request of the notice above. Record the answer in Appendix E, "Supply status" (E.1 lists what the designer has supplied and what is still missing). Continue only when the designer has supplied the material or said to proceed without it.

> **STOP 0.1** The designer must answer: reference material supplied / not supplied yet, proceed anyway.

### Step 0.2 — Take stock of the current project

Ask for the current `TheAwaken.zip` (or read the project folder you are given) and fill this table. The UI is built so it works **before** most owners exist: every HUD element and screen has a development feed (Phase 7, Step 7.6) so you can see it without the owner framework.

| Needed by the UI | Owner doc | Check in the source | If missing |
|---|---|---|---|
| `UGameplayMessageSubsystem` plugin (Gameplay Message Router) | Doc02 11 | Plugin enabled in `.uproject`; module `GameplayMessageRuntime` in `Build.cs` | Enable it in Phase 1 |
| Common UI plugin | Doc02 1, 16 | Plugin enabled; Game Viewport Client class set | Phase 1 |
| Enhanced Input and the input action assets | Doc02 18 (D7), Doc B18 3.4 | `IA_*` and `IMC_*` assets, `IA_OpenMap`, `IA_Chat` | Create the placeholders of Step 5.2 |
| `ULocalizationService`, `ST_UI`, `ST_Reasons`, `DT_ReasonText` | Doc R10 | Class and tables exist | Use a temporary key-to-text stub (Step 6.1) and mark it |
| `ULoadingScreenSubsystem` | Doc B16 | Class exists | Build the layout layers only; B16 pushes into them later |
| `UGameFlowSubsystem`, `GameFlow.*` messages | Doc B06 | Class and tags exist | Menu layer works with a dev button |
| `UInteractionComponent`, `FS_InteractionPrompt` | Doc B18 | Struct exists | Dev feed for the prompt |
| Stats, Survival, Equipment, Checkpoint, Time, Progression, Save, Session, Cinematic, Dialogue, Difficulty messages | R08, B03, R05, B02, R12, R06, R13, B20, R17, R11, B13 | Tags and payload structs exist | Dev feeds |
| `AAwakenPlayerController` (or the project's PlayerController) | Doc B19 3.4 | Class exists | Create a minimal one (Step 3.6) |

> **STOP 0.2** If a payload struct is not in the source yet, do not invent its shape. Use the spec's field list (given in Appendix B) and mark it PROPOSED until the owner's code exists.

### Step 0.3 — Open decisions to settle first

The designer answers these in one batch (Appendix D has the full list; these four block code):

| # | Question | Recommended default |
|---|---|---|
| D-1 | Are the layer enum `E_UILayer`, the HUD rule enum `E_HUDVisibilityRule` and the notice enum `E_UINoticeKind` accepted (small, closed enums, Doc02 3)? | Yes |
| D-2 | `DA_UIConfig` (a Primary Data Asset holding every UI tuning number) reached from a Project Settings page **Awaken > UI**, like the other frameworks' settings pages? | Yes |
| D-3 | Does `Settings.Changed` carry a payload (which setting changed)? R10 says "None". | No payload; listeners re-read what they need |
| D-4 | Where do the five HUD elements and the notice line live relative to the Common UI stacks (Step 3.2 explains the HUD and Overlay "free layers")? | As written in Step 3.2 |

---

## Phase 1 — Project setup

**Goal:** the module builds with Common UI, Enhanced Input and the Gameplay Message Subsystem, and the framework has its folder, log category and settings page.

### Step 1.1 — Plugins

Enable in the `.uproject` (or Edit > Plugins), if not already enabled:

- **Common UI** (`CommonUI`)
- **Enhanced Input** (engine built-in, normally already on)
- The **Gameplay Message Subsystem plugin** the project already uses for messaging (Doc02 11). Use the same plugin and module the other frameworks use; do not add a second one.
- For the settings (Phase 13, all at launch): the **NVIDIA DLSS** plugin, the **NVIDIA DLSS Frame Generation (Streamline)** plugin, the **NVIDIA Image Scaling (NIS)** plugin and the **AMD FidelityFX Super Resolution (FSR)** plugin. Copy the exact plugin names from the Reference Project's `.uproject` (the `.uproject` was **not** supplied in v3; ask for it, Appendix E.1). A PC without an RTX card still runs: the DLSS entries are hidden at run time, not removed from the build.
- Enhanced Input needs **Project Settings > Engine > Enhanced Input > Enable User Settings** on (Step 13.9) so the player's rebindings can be saved.

> **REFERENCE POINT R2** Open the Reference Project's `.uproject` and `*.Build.cs`. Copy its exact plugin names and module names for Common UI, Enhanced Input and messaging. They are proven on UE 5.8.

### Step 1.2 — Build file

Add the modules below to the module's `TheAwaken.Build.cs` (only the ones not already there). If the Reference Project's `Build.cs` lists a different module name for the same job, the Reference Project's name wins and goes in Appendix F.

```csharp
PublicDependencyModuleNames.AddRange(new string[]{
    "Core",
    "CoreUObject",
    "Engine",
    "InputCore",
    "EnhancedInput",
    "GameplayTags",
    "GameplayMessageRuntime",
    "DeveloperSettings",
    "UMG",
    "Slate",
    "SlateCore",
    "CommonUI",
    "CommonInput",
    "ApplicationCore",
    "DLSSBlueprint",
    "StreamlineDLSSGBlueprint",
    "AudioMixer"
});
```

The last four are used by the settings framework (Phase 13): `ApplicationCore` for the monitor list (`FDisplayMetrics`), `DLSSBlueprint` and `StreamlineDLSSGBlueprint` for the DLSS and frame-generation capability checks, and `AudioMixer` for the output device subsystem (Step 13.8, v3.1). The first three are the names the Reference Project's `Build.cs` uses; `AudioMixer` is new (the Reference Project did the device swap in Blueprints), so confirm the module that holds `UAudioMixerBlueprintLibrary` and `UAudioDeviceNotificationSubsystem` (Appendix F.1). The NIS plugin and the AMD FidelityFX FSR plugin are **plugins**, not modules: enable them in the `.uproject` (Step 1.1).

### Step 1.3 — Project settings Common UI needs

1. **Project Settings > Engine > General Settings > Game Viewport Client Class** = `CommonGameViewportClient` (Common UI does not route input without it).
2. **Project Settings > Game > Common Input Settings**: set the **Input Data** (a Blueprint child of `CommonUIInputData` with the default Click and Back actions, rows of a `CommonInputActionDataBase` table). Set **Enable Enhanced Input Support** on, so Back and the toggle actions are Enhanced Input actions. **Pause and UI Back are fixed and never rebindable** (Escape; Start; B or Circle; Step 13.9, D-25). Only the actions the player may rebind are marked player-mappable (Step 13.9). Also add the gamepad controller data (Common UI controller data for Xbox, PlayStation and generic) so a button prompt shows the right glyph (Step 5.8).
3. **Project Settings > Input > Default Classes**: Default Player Input Class = `EnhancedPlayerInput`, Default Input Component Class = `EnhancedInputComponent`.

> **REFERENCE POINT R2** The Reference Project already solved the Back action and Click action wiring. Read its Common Input Settings and its Back/Close handling in its widgets before building yours. Reuse the approach, ported to Doc02 section 20.

### Step 1.4 — Folders

Create exactly this layout (Doc02 20.3). One file per category, never more than three.

```
Source/TheAwaken/Public/UIFramework/
    00Enums/E_UIFramework.h
    01Structs/S_UIFramework.h
    02Tags/T_UIFramework.h
    03Interfaces/            (none: reserved, left empty on purpose)
    04Delegates/D_UIFramework.h
    AwakenUILog.h
    LocalUIManager.h
    GameLayoutWidget.h
    ScreenBaseWidget.h
    HUDRootWidget.h
    HUDElementWidget.h
    DA_UIScreenRegistry.h
    DA_HUDElement.h
    DA_UIConfig.h
    AwakenUISettings.h
    BagOpenCheck.h
    BagBlockVolume.h
    BagAllowVolume.h
Source/TheAwaken/Private/UIFramework/
    02Tags/T_UIFramework.cpp
    AwakenUILog.cpp
    LocalUIManager.cpp
    GameLayoutWidget.cpp
    ScreenBaseWidget.cpp
    HUDRootWidget.cpp
    HUDElementWidget.cpp
    AwakenUISettings.cpp
    BagOpenCheck.cpp
    BagBlockVolume.cpp
    BagAllowVolume.cpp
    UIDebugCommands.cpp      (non-shipping only, Phase 14)
Content/UI/
    Layout/WBP_GameLayout
    HUD/            (the five element widgets and the root)
    Screens/        (one widget per screen of Phase 10 to 12)
    Overlays/
    Data/           DA_UIConfig, DA_UIScreenRegistry, DA_HUDElement_* (one per element)
    Input/          IMC_* and IA_* placeholders (Step 5.2)
```

> **v3:** the settings code is a second framework folder, `Source/TheAwaken/Public/SettingsFramework` (and `Private/SettingsFramework`), laid out the same way (Step 13.3, D-26). It holds `UAwakenGameUserSettings`, the display-grade, audio-output-device and controls subsystems and their enums, structs and delegates; the confirm overlay and the Options widgets stay in `UIFramework` (Appendix F.2).

> The folder names under `Content/UI` are a GUIDE CHOICE. If the designer's existing UMG files already sit in a different structure, keep theirs and note it in Appendix F.

### Step 1.5 — Log category

`Public/UIFramework/AwakenUILog.h`

```cpp
#pragma once

#include "CoreMinimal.h"

class UWorld;

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenUI, Log, All);

FString getUIRoleName(const UWorld* world);
```

`Private/UIFramework/AwakenUILog.cpp`

```cpp
#include "UIFramework/AwakenUILog.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY(LogAwakenUI);

FString getUIRoleName(const UWorld* world){
    if(world == nullptr || world->GetNetMode() == NM_Standalone){
        return FString(TEXT("Offline"));
    }
    if(world->GetNetMode() == NM_Client){
        return FString(TEXT("Client"));
    }
    return FString(TEXT("Host"));
}
```

`LogAwakenUI` is the category Doc B22 3.6 fixes for this framework. Every state change this framework makes writes one `Log` line (Phase 14 lists them). Doc B22 3.6 also says that **every log line names the role of the machine** (Host, Client or Offline) and that **a refusal logs the same reason tag the UI would show**. `getUIRoleName` gives the role; every `UE_LOG` of this guide starts with `[%s]` for it, and the refusal lines of Step 3.7 print the reason tag. `NM_Standalone` is "Offline" here for the same reason it is "single player" in Step 5.6 (D-12).

### Checkpoint 1

- The project compiles with the new `Build.cs` (no new source yet except the log files).
- In the editor, **Project Settings** shows Common Input Settings with Enhanced Input support on.
- Report to the designer: plugin names used, module names used, any difference from the Reference Project.

---

## Phase 2 — Types, tags, data assets and the settings page

**Goal:** every enum, struct, tag, delegate and data asset class of the framework exists and compiles. No behaviour yet.

### Step 2.1 — Enums (`00Enums/E_UIFramework.h`)

Small, closed, ordinal sets that drive code branching (Doc02 3). Enum values are PascalCase (Doc02 20.1).

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_UIFramework.generated.h"

UENUM(BlueprintType)
enum class E_UILayer : uint8{
    Loading,
    Menu,
    Hud,
    Screen,
    Overlay
};

UENUM(BlueprintType)
enum class E_UIInputMode : uint8{
    Gameplay,
    Build,
    Screen,
    Dialogue,
    Menu,
    Scene,
    Loading
};

UENUM(BlueprintType)
enum class E_HUDVisibilityRule : uint8{
    Always,
    WhenChanged,
    WhenBelowFull,
    WhileActive
};

UENUM(BlueprintType)
enum class E_UINoticeKind : uint8{
    SaveFailed,
    Refusal,
    WorldOlderThanCharacter,
    ItemDidNotFit,
    Unlocked,
    SaveSucceeded
};
```

Notes:
- `E_UIInputMode` is the spec's list (B17 4). `E_UILayer`, `E_HUDVisibilityRule` and `E_UINoticeKind` are **GUIDE CHOICE (PROPOSED)** (decision D-1). The spec says the HUD visibility rule "is data" and names the four values; an enum is the closed form of that list.
- `E_UINoticeKind` lists exactly the four notice events of B17 3.8 (save succeeded or failed, item did not fit, something unlocked, the world is older than the character) plus **Refusal** (a refusal reason line). The values are listed in the default display order so that the fallback of Step 6.3 (the ordinal) gives the same order as the data. The real display order is still a data number per kind (`noticeOrderByKind`, Step 2.5).

### Step 2.2 — Structs (`01Structs/S_UIFramework.h`)

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Misc/Guid.h"
#include "UObject/SoftObjectPtr.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "S_UIFramework.generated.h"

class UCommonActivatableWidget;
class UInputMappingContext;

USTRUCT(BlueprintType)
struct FS_UIScreenEntry{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag screenTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftClassPtr<UCommonActivatableWidget> widgetClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_UILayer layer = E_UILayer::Screen;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_UIInputMode inputMode = E_UIInputMode::Screen;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool allowedWhileIncapacitated = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool takesInput = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool hostOnly = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool isPauseFamily = false;
};

USTRUCT(BlueprintType)
struct FS_UIOpenScreenMessage{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag screenTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGuid subjectId;
};

USTRUCT(BlueprintType)
struct FS_UICloseScreenMessage{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag screenTag;
};

USTRUCT(BlueprintType)
struct FS_UIShowRefusalMessage{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag reasonTag;
};

USTRUCT(BlueprintType)
struct FS_SettingsChangedMessage{
    GENERATED_BODY()
};

USTRUCT(BlueprintType)
struct FS_UINoticeRequest{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_UINoticeKind kind = E_UINoticeKind::Refusal;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName textKey;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag reasonTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 count = 1;
};

USTRUCT(BlueprintType)
struct FS_UIModeContexts{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<TSoftObjectPtr<UInputMappingContext>> contexts;
};
```

Notes:
- `FS_UIModeContexts` is the list of Enhanced Input mapping contexts of one input mode; `DA_UIConfig` (Step 2.5) holds one per mode. It lives **here**, not in the data asset header, because Doc02 20.3 keeps every struct of a framework in `S_UIFramework.h`.
- `FS_UIScreenEntry` is one row of `DA_UIScreenRegistry`. The columns are exactly those of B17 3.14: widget class (soft), layer, input mode, allowed while Downed/Restrained, takes input, host only. `isPauseFamily` is **GUIDE CHOICE (PROPOSED)**: it marks the pause menu and the screens opened from it, so "close every screen except the pause menu and the screens opened from it" (B17 3.2) is data, not code.
- `FS_UIOpenScreenMessage.subjectId` is **GUIDE CHOICE (PROPOSED)**. The container screen (Doc B11) and the station screen (Doc B10) need to know **which** container or station. Stable ids are GUIDs (Doc02 19.3). A zero GUID means "no subject".
- `FS_UIShowRefusalMessage` and the tag `UI.Request.ShowRefusal` are **GUIDE CHOICE (PROPOSED)** and fill a **gap in the spec**: B17 3.1 says a refusal "comes back as a reason tag the screen turns into text", and B18 3.3 says a short reason line appears when the player presses the key anyway, but **no message carries that reason to the UI** (it is not in B17 section 5 or B18's contract). A request message follows the same pattern as open and close (a framework asks the UI by tag, never by class). The owning framework's client-side code broadcasts it with the reason tag. This is listed in Appendix D (D-5) for the designer.
- `FS_SettingsChangedMessage` is empty on purpose (R10 lists `Settings.Changed` with no payload; decision D-3). If the designer wants a payload later, add one field here and nowhere else.
- `FS_UINoticeRequest` is **not** the old `S_UINotification` of earlier drafts (B17 3.8 says that structure is not built). It is the small internal request the notice queue takes: a kind, a text key or a reason tag, and a count so that "several unlocks" become one line.

### Step 2.3 — Tags (`02Tags/T_UIFramework.h` and `.cpp`)

Extend the existing roots (Doc02 2). The `UI.*` root (with `UI.HUD.*`, `UI.Screen.*`, `UI.Request.OpenScreen` and `UI.Request.CloseScreen`) is registered to B17 in the Tag Registry. **`Settings.Changed` is not in the Tag Registry**: it is named in B17 section 4 and in R09 and R10 only, so it is added to the registry through the change report (owner B17). Declare as native tags (Doc02 20.2). v3 adds `UI.Request.ShowConfirm`, `UI.Confirm.Answered` and `UI.Screen.Confirm` for the generic confirm overlay (Step 13.7); the key-reserved reason tag of the Controls tab is declared with the settings framework (Step 13.9):

`Public/UIFramework/02Tags/T_UIFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Request_OpenScreen);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Request_CloseScreen);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Request_ShowRefusal);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Request_ShowConfirm);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Confirm_Answered);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Settings_Changed);

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_MainMenu);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_SlotSelection);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_NewGameSetup);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_JoinAndHost);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_JoinFailed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_ServerLobby);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_ServerInGame);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Pause);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_StartAgainConfirm);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_SavesPendingPrompt);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Options);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Confirm);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Difficulty);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Bag);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Container);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_BuildMenu);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_KnownBlueprints);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Station);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Dialogue);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Map);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_ChatEntry);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Reconnecting);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_HandoverConfirm);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_DeathScreen);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_DownedOverlay);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_RestrainedPrompt);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_SleepCounter);

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Health);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Stamina);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Hunger);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Thirst);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_ExternalArmor);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_InteractionPrompt);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_PlayerName);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_ChatBox);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_BuildFeedback);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_NoticeLine);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Subtitles);

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Inventory_FailReason_CannotOpenHere);
```

`Private/UIFramework/02Tags/T_UIFramework.cpp` defines **every** declared tag (one line per tag; the string is the tag name, the C++ name with the underscores after `T_` turned into dots):

```cpp
#include "UIFramework/02Tags/T_UIFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_UI_Request_OpenScreen, "UI.Request.OpenScreen");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Request_CloseScreen, "UI.Request.CloseScreen");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Request_ShowRefusal, "UI.Request.ShowRefusal");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Request_ShowConfirm, "UI.Request.ShowConfirm");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Confirm_Answered, "UI.Confirm.Answered");
UE_DEFINE_GAMEPLAY_TAG(T_Settings_Changed, "Settings.Changed");

UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_MainMenu, "UI.Screen.MainMenu");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_SlotSelection, "UI.Screen.SlotSelection");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_NewGameSetup, "UI.Screen.NewGameSetup");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_JoinAndHost, "UI.Screen.JoinAndHost");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_JoinFailed, "UI.Screen.JoinFailed");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_ServerLobby, "UI.Screen.ServerLobby");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_ServerInGame, "UI.Screen.ServerInGame");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Pause, "UI.Screen.Pause");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_StartAgainConfirm, "UI.Screen.StartAgainConfirm");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_SavesPendingPrompt, "UI.Screen.SavesPendingPrompt");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Options, "UI.Screen.Options");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Confirm, "UI.Screen.Confirm");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Difficulty, "UI.Screen.Difficulty");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Bag, "UI.Screen.Bag");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Container, "UI.Screen.Container");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_BuildMenu, "UI.Screen.BuildMenu");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_KnownBlueprints, "UI.Screen.KnownBlueprints");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Station, "UI.Screen.Station");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Dialogue, "UI.Screen.Dialogue");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Map, "UI.Screen.Map");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_ChatEntry, "UI.Screen.ChatEntry");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Reconnecting, "UI.Screen.Reconnecting");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_HandoverConfirm, "UI.Screen.HandoverConfirm");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_DeathScreen, "UI.Screen.DeathScreen");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_DownedOverlay, "UI.Screen.DownedOverlay");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_RestrainedPrompt, "UI.Screen.RestrainedPrompt");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_SleepCounter, "UI.Screen.SleepCounter");

UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_Health, "UI.HUD.Health");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_Stamina, "UI.HUD.Stamina");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_Hunger, "UI.HUD.Hunger");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_Thirst, "UI.HUD.Thirst");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_ExternalArmor, "UI.HUD.ExternalArmor");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_InteractionPrompt, "UI.HUD.InteractionPrompt");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_PlayerName, "UI.HUD.PlayerName");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_ChatBox, "UI.HUD.ChatBox");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_BuildFeedback, "UI.HUD.BuildFeedback");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_NoticeLine, "UI.HUD.NoticeLine");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_Subtitles, "UI.HUD.Subtitles");

UE_DEFINE_GAMEPLAY_TAG(T_Inventory_FailReason_CannotOpenHere, "Inventory.FailReason.CannotOpenHere");
```

Notes:
- **`UI.Screen.*` and `UI.HUD.*` leaf names are GUIDE CHOICE (PROPOSED).** The spec fixes only the roots and the screen list (B17 3.5, 3.4). Add the new tags to Appendix C and to the Tag Registry through the change report.
- `Inventory.FailReason.CannotOpenHere` is the spec's PROPOSED name (B17 3.6). It maps to the text key `Reason.Inventory.CannotOpenHere` (R10).
- If another framework already declares any of these tags natively, **do not declare them twice** (duplicate definition error). Search the source for the tag string first and reuse the existing variable.

### Step 2.4 — Delegates (`04Delegates/D_UIFramework.h`)

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "D_UIFramework.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_UITopScreenChanged, FGameplayTag, topScreenTag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_UIInputModeChanged, E_UIInputMode, newMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_UINoticeShown, FText, lineText);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FD_UINoticeCleared);
```

These are for **widgets of this framework** to follow the manager (for example the HUD hiding itself while a screen is open). They are not a second event system for gameplay (Doc02 11): gameplay frameworks still use only Gameplay Messages.

### Step 2.5 — Data asset classes

Data assets are Primary Data Assets with a `PrimaryAssetId` (Doc02 19.8). The class names follow Doc02 20.2 (`UDA_...`); the content instances are named `DA_...`.

`Public/UIFramework/DA_UIScreenRegistry.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UIFramework/01Structs/S_UIFramework.h"
#include "DA_UIScreenRegistry.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_UIScreenRegistry : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FS_UIScreenEntry> screens;

    const FS_UIScreenEntry* findScreen(const FGameplayTag& screenTag) const;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
```

`Private` source (put it in `LocalUIManager.cpp` or its own file; one small function each):

```cpp
const FS_UIScreenEntry* UDA_UIScreenRegistry::findScreen(const FGameplayTag& screenTag) const{
    for(int32 index = 0; index < screens.Num(); index++){
        if(screens[index].screenTag == screenTag){
            return &screens[index];
        }
    }
    return nullptr;
}

FPrimaryAssetId UDA_UIScreenRegistry::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType("UIScreenRegistry"), GetFName());
}
```

`UDA_HUDElement` and `UDA_UIConfig` below each get the same one-line `GetPrimaryAssetId` (asset types `UIHUDElement` and `UIConfig`).

`Public/UIFramework/DA_HUDElement.h` (one asset per HUD element, B17 3.14)

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "DA_HUDElement.generated.h"

class UHUDElementWidget;

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_HUDElement : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag elementTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftClassPtr<UHUDElementWidget> widgetClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag feedMessageTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_HUDVisibilityRule visibilityRule = E_HUDVisibilityRule::Always;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 priority = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool hiddenByHideHudSetting = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag hideWhenMeterOffTag;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
```

`feedMessageTag` is the "message tag or query that feeds it" of B17 3.14 (a query-fed element leaves it empty and the widget class reads the query). `hideWhenMeterOffTag` is **GUIDE CHOICE (PROPOSED)**: it is how Hunger and Thirst "hide when a Peaceful switch turns the meter off" (B17 3.4, Doc B13) without code in the widget.

`Public/UIFramework/DA_UIConfig.h` (every UI tuning number; "Numbers are data")

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "UIFramework/01Structs/S_UIFramework.h"
#include "DA_UIConfig.generated.h"

class UGameLayoutWidget;
class UHUDRootWidget;
class UInputMappingContext;
class UInputAction;

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_UIConfig : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftClassPtr<UGameLayoutWidget> layoutClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftClassPtr<UHUDRootWidget> hudRootClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TMap<E_UIInputMode, FS_UIModeContexts> contextsByMode;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<TSoftObjectPtr<UInputMappingContext>> alwaysOnContexts;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 mappingContextPriority = 10;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UInputAction> pauseAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UInputAction> openBagAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UInputAction> openMapAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UInputAction> chatAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 noticeQueueLength = 8;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float noticeSeconds = 2.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float noticeMergeWindowSeconds = 0.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TMap<E_UINoticeKind, int32> noticeOrderByKind;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float nameVisibleDistanceCentimeters = 5000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float chatBoxFadeSeconds = 6.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float screenEffectIntensityMinimum = 0.25f;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
```

Notes on the numbers (all are **starting data, tuned later**; none is architecture, Doc00 2.7):
- `nameVisibleDistanceCentimeters = 5000` is the confirmed 50 m (B17 3.4).
- `noticeQueueLength`, `noticeSeconds`, `noticeMergeWindowSeconds`, `chatBoxFadeSeconds` are PROPOSED numbers; the spec says only that they are data.
- `noticeOrderByKind` default (set in the asset): SaveFailed 0, Refusal 1, WorldOlderThanCharacter 2, ItemDidNotFit 3, Unlocked 4, SaveSucceeded 5. The spec's order is "failures first (save failed, refusal reason, item did not fit, unlocked, save succeeded)". Where the world-older notice sits is **not stated**; position 2 is a GUIDE CHOICE (PROPOSED).
- `screenEffectIntensityMinimum` (above zero) is the lower limit of the screen effect intensity setting (B17 3.13, S7-F27, D12). It lives here so the settings seam (Phase 13) reads it from data.
- `contextsByMode`, `alwaysOnContexts` and the four action pointers hold the Enhanced Input assets of Step 5.2. `IA_OpenMap` and `IA_Chat` are owned by Doc B18 (rebindable data); the pause and bag actions are placeholders until their owners exist.

### Step 2.6 — Settings page (Project Settings > Awaken > UI)

`Public/UIFramework/AwakenUISettings.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AwakenUISettings.generated.h"

class UDA_UIConfig;
class UDA_UIScreenRegistry;
class UDA_SettingsConfig;

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="UI"))
class THEAWAKEN_API UAwakenUISettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Config, Category="UI")
    TSoftObjectPtr<UDA_UIConfig> config;

    UPROPERTY(EditAnywhere, Config, Category="UI")
    TSoftObjectPtr<UDA_UIScreenRegistry> screenRegistry;

    // Phase 13: the data asset of the settings framework (option rows, presets, upscalers, ranges).
    UPROPERTY(EditAnywhere, Config, Category="UI")
    TSoftObjectPtr<UDA_SettingsConfig> settingsConfig;

    virtual FName GetCategoryName() const override;
};
```

`Private/UIFramework/AwakenUISettings.cpp`

```cpp
#include "UIFramework/AwakenUISettings.h"

FName UAwakenUISettings::GetCategoryName() const{
    return FName("Awaken");
}
```

This is **GUIDE CHOICE (PROPOSED)** (decision D-2), matching the "Awaken > ..." settings pages the other frameworks use (for example Awaken > Session Handshake). `settingsConfig` is empty until Phase 13 (Step 13.3 creates the asset); until then the settings code is not compiled in or returns defaults.

### Step 2.7 — Register the asset types

**Project Settings > Game > Asset Manager > Primary Asset Types to Scan**: add `UIScreenRegistry`, `UIConfig` and `UIHUDElement` (base classes `DA_UIScreenRegistry`, `DA_UIConfig`, `DA_HUDElement`, directory `/Game/UI/Data`). Doc02 19.8 requires every content definition that points at heavy assets to be registered with the Asset Manager.

### Checkpoint 2

- Compile. No warnings about missing includes or duplicate tags.
- In the editor, create `DA_UIConfig` and `DA_UIScreenRegistry` under `Content/UI/Data` (right-click > Miscellaneous > Data Asset) and set them in **Project Settings > Awaken > UI**. Open the tag picker and confirm all `UI.Screen.*` and `UI.HUD.*` tags appear.
- Report: list of tags created, any tag that already existed elsewhere.

---

## Phase 3 — The layout widget, the screen base and the local UI manager

**Goal:** a game layout with five layers appears on screen, the manager opens and closes screens by tag, and the stack rules work. Screens are still empty placeholders.

### Step 3.1 — Understand the layer problem before coding

Common UI's `UCommonActivatableWidgetStack` shows **only its top widget**. B17 3.2 needs **several** elements at once on the HUD layer and on the Overlay layer (a sleep counter and the notice line, for example). So:

- **Loading, Menu and Screen** are real Common UI stacks.
- **HUD and Overlay** are *free layers* (a plain `UOverlay` that can hold several children). The HUD layer holds one `UHUDRootWidget` that itself holds the five elements. The Overlay layer holds each overlay as its own child widget, and the notice line is one permanent child of it.

This is a **GUIDE CHOICE (PROPOSED)** (decision D-4). It keeps every rule of B17 3.2 (not modal, no focus, several at once, drawn above the Screen stack). An overlay with buttons is an activatable widget that activates itself and takes Common UI input while it shows.

> **REFERENCE POINT R2** If the Reference Project already built a layered layout (a base widget with named layers, a push function, and layers that hold more than one widget), read it first. If it is cleaner, adopt its shape and record the change in Appendix D as a proposal.

### Step 3.2 — The layout widget

`Public/UIFramework/GameLayoutWidget.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "GameLayoutWidget.generated.h"

class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;
class UOverlay;

UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UGameLayoutWidget : public UCommonUserWidget{
    GENERATED_BODY()

public:
    UCommonActivatableWidget* pushToLayer(E_UILayer layer, TSubclassOf<UCommonActivatableWidget> widgetClass);
    void removeFromLayer(E_UILayer layer, UCommonActivatableWidget* widget);
    UCommonActivatableWidget* getTopOfLayer(E_UILayer layer) const;
    UCommonActivatableWidgetStack* getStack(E_UILayer layer) const;

protected:
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UCommonActivatableWidgetStack> loadingStack;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UCommonActivatableWidgetStack> menuStack;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UCommonActivatableWidgetStack> screenStack;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UOverlay> hudLayer;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UOverlay> overlayLayer;
};
```

`Private/UIFramework/GameLayoutWidget.cpp`

```cpp
#include "UIFramework/GameLayoutWidget.h"
#include "CommonActivatableWidget.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "Components/Overlay.h"
#include "UIFramework/AwakenUILog.h"

UCommonActivatableWidgetStack* UGameLayoutWidget::getStack(E_UILayer layer) const{
    if(layer == E_UILayer::Loading){
        return loadingStack;
    }
    if(layer == E_UILayer::Menu){
        return menuStack;
    }
    if(layer == E_UILayer::Screen){
        return screenStack;
    }
    return nullptr;
}

UCommonActivatableWidget* UGameLayoutWidget::pushToLayer(E_UILayer layer, TSubclassOf<UCommonActivatableWidget> widgetClass){
    if(widgetClass == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] pushToLayer called with an empty widget class"), *getUIRoleName(GetWorld()));
        return nullptr;
    }

    UCommonActivatableWidgetStack* stack = getStack(layer);
    if(stack != nullptr){
        return stack->AddWidget(widgetClass);
    }

    UOverlay* freeLayer = nullptr;
    if(layer == E_UILayer::Hud){
        freeLayer = hudLayer;
    }else if(layer == E_UILayer::Overlay){
        freeLayer = overlayLayer;
    }
    if(freeLayer == nullptr){
        return nullptr;
    }

    UCommonActivatableWidget* widget = CreateWidget<UCommonActivatableWidget>(GetOwningPlayer(), widgetClass);
    if(widget == nullptr){
        return nullptr;
    }
    freeLayer->AddChild(widget);
    widget->ActivateWidget();
    return widget;
}

void UGameLayoutWidget::removeFromLayer(E_UILayer layer, UCommonActivatableWidget* widget){
    if(widget == nullptr){
        return;
    }

    UCommonActivatableWidgetStack* stack = getStack(layer);
    if(stack != nullptr){
        stack->RemoveWidget(*widget);
        return;
    }

    widget->DeactivateWidget();
    widget->RemoveFromParent();
}

UCommonActivatableWidget* UGameLayoutWidget::getTopOfLayer(E_UILayer layer) const{
    UCommonActivatableWidgetStack* stack = getStack(layer);
    if(stack != nullptr){
        return stack->GetActiveWidget();
    }
    return nullptr;
}
```

Names Unreal defines and this code uses as defined (Doc02 20.5): `AddWidget`, `RemoveWidget`, `GetActiveWidget`, `ActivateWidget`, `DeactivateWidget`, `AddChild`, `CreateWidget`, `GetOwningPlayer`, `RemoveFromParent`.

**Blueprint:** create `WBP_GameLayout` as a child of `UGameLayoutWidget`. The widget names must be **exactly** `loadingStack`, `menuStack`, `screenStack` (type *Common Activatable Widget Stack*), `hudLayer`, `overlayLayer` (type *Overlay*). Draw order, bottom to top: `menuStack`, `hudLayer`, `screenStack`, `overlayLayer`, `loadingStack` (later children draw on top). Every child fills the whole screen. Set `hudLayer` and `overlayLayer` to **Self Hit Test Invisible** so the HUD never takes the mouse.

### Step 3.3 — The screen base widget

Every screen of Phase 10 to 12 is a Blueprint child of this class. It carries its own tag and gives Common UI its input config.

`Public/UIFramework/ScreenBaseWidget.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "GameplayTagContainer.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "ScreenBaseWidget.generated.h"

UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UScreenBaseWidget : public UCommonActivatableWidget{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Screen")
    FGameplayTag screenTag;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Screen")
    E_UIInputMode inputMode = E_UIInputMode::Screen;

    UFUNCTION(BlueprintCallable, Category="Screen")
    void requestClose();

    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
};
```

`Private/UIFramework/ScreenBaseWidget.cpp`

```cpp
#include "UIFramework/ScreenBaseWidget.h"
#include "UIFramework/LocalUIManager.h"

TOptional<FUIInputConfig> UScreenBaseWidget::GetDesiredInputConfig() const{
    if(inputMode == E_UIInputMode::Menu || inputMode == E_UIInputMode::Dialogue){
        return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
    }
    if(inputMode == E_UIInputMode::Screen){
        return FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::NoCapture);
    }
    return TOptional<FUIInputConfig>();
}

void UScreenBaseWidget::requestClose(){
    ULocalPlayer* localPlayer = GetOwningLocalPlayer();
    if(localPlayer == nullptr){
        return;
    }
    ULocalUIManager* manager = localPlayer->GetSubsystem<ULocalUIManager>();
    if(manager != nullptr){
        manager->closeScreen(screenTag);
    }
}
```

Mapping used here (GUIDE CHOICE, PROPOSED; confirm in the editor): **Menu and Dialogue** screens give Common UI the *Menu* input mode (cursor shown, nothing reaches the world; Dialogue's advance, choose and Back are UI actions). **Screen** screens give *All* (cursor shown, game input still flows, and which game actions flow is decided by the mapping contexts of Step 5.2, so look is off and interaction is not read). `Gameplay`, `Build`, `Scene` and `Loading` have no activatable screen on top, so Common UI falls back to its game mode and the **mapping contexts** do the blocking.

Engine names used as defined: `GetDesiredInputConfig`, `FUIInputConfig`, `ECommonInputMode`, `EMouseCaptureMode`, `GetOwningLocalPlayer`, `GetSubsystem`.

> **REFERENCE POINT R2** If the Reference Project already has an activatable base with a Back/Close handler and an input config, compare it here and keep the better one.

### Step 3.4 — The local UI manager (header)

`Public/UIFramework/LocalUIManager.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "UIFramework/01Structs/S_UIFramework.h"
#include "UIFramework/04Delegates/D_UIFramework.h"
#include "LocalUIManager.generated.h"

class UGameLayoutWidget;
class UCommonActivatableWidget;
class UDA_UIConfig;
class UDA_UIScreenRegistry;
class APlayerController;

UCLASS()
class THEAWAKEN_API ULocalUIManager : public ULocalPlayerSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category="UI")
    void attachToController(APlayerController* controller);

    UFUNCTION(BlueprintCallable, Category="UI")
    bool openScreen(FGameplayTag screenTag, FGuid subjectId, FGameplayTag& refusalReason);

    UFUNCTION(BlueprintCallable, Category="UI")
    void closeScreen(FGameplayTag screenTag);

    UFUNCTION(BlueprintCallable, Category="UI")
    void closeTopScreen();

    UFUNCTION(BlueprintPure, Category="UI")
    FGameplayTag getTopScreenTag() const;

    UFUNCTION(BlueprintPure, Category="UI")
    bool isScreenOpen(FGameplayTag screenTag) const;

    UFUNCTION(BlueprintPure, Category="UI")
    E_UIInputMode getInputMode() const;

    UCommonActivatableWidget* pushToLayer(E_UILayer layer, TSubclassOf<UCommonActivatableWidget> widgetClass);

    UPROPERTY(BlueprintAssignable)
    FD_UITopScreenChanged onTopScreenChanged;

    UPROPERTY(BlueprintAssignable)
    FD_UIInputModeChanged onInputModeChanged;

private:
    void registerMessageListeners();
    void unregisterMessageListeners();
    void handleOpenRequest(FGameplayTag channel, const FS_UIOpenScreenMessage& message);
    void handleCloseRequest(FGameplayTag channel, const FS_UICloseScreenMessage& message);
    void handleRefusalRequest(FGameplayTag channel, const FS_UIShowRefusalMessage& message);

    void refreshTop();
    E_UIInputMode computeMode() const;
    void applyMode(E_UIInputMode newMode);
    void closeScreensForIncapacitation();
    bool isPauseOpen() const;
    bool isLocalHost() const;
    FString getRoleName() const;

    const UDA_UIConfig* getConfig() const;
    const UDA_UIScreenRegistry* getRegistry() const;

    TWeakObjectPtr<UGameLayoutWidget> layout;
    TMap<FGameplayTag, TWeakObjectPtr<UCommonActivatableWidget>> openWidgets;

    TArray<FGameplayTag> screenOrder;
    TArray<FGameplayMessageListenerHandle> listenerHandles;

    FGameplayTag topScreenTag;
    E_UIInputMode currentMode = E_UIInputMode::Gameplay;

    bool loadingActive = false;
    bool sceneActive = false;
    bool dialogueActive = false;
    bool buildToolActive = false;
    bool incapacitated = false;
    bool singlePlayerPaused = false;
};
```

Why each member exists:
- `layout` is a **weak** pointer (no `UPROPERTY`: a weak pointer needs no garbage-collection tracking). Common UI widgets are destroyed when the map changes (Doc B06 3.2 amendment); the manager survives and attaches a new layout to the next controller.
- `openWidgets` and `screenOrder` are the manager's **own bookkeeping** of what is open and in which order. The rules of B17 3.2 (the pause family, "the open key of a screen that is not on top does nothing") need the order, and the widget list of a Common UI stack should not be trusted for it.
- `loadingActive`, `sceneActive`, `dialogueActive`, `buildToolActive`, `incapacitated` are the owner states that the manager follows (Phase 5). They are set only from messages and state reads, never by a gameplay framework calling in.

### Step 3.5 — The local UI manager (core functions)

`Private/UIFramework/LocalUIManager.cpp` (first part; the rest comes in Phases 5, 6 and 9)

```cpp
#include "UIFramework/LocalUIManager.h"
#include "UIFramework/AwakenUILog.h"
#include "UIFramework/AwakenUISettings.h"
#include "UIFramework/DA_UIConfig.h"
#include "UIFramework/DA_UIScreenRegistry.h"
#include "UIFramework/GameLayoutWidget.h"
#include "UIFramework/02Tags/T_UIFramework.h"
#include "CommonActivatableWidget.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"

void ULocalUIManager::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    registerMessageListeners();
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] ULocalUIManager initialized"), *getRoleName());
}

void ULocalUIManager::Deinitialize(){
    unregisterMessageListeners();
    Super::Deinitialize();
}

const UDA_UIConfig* ULocalUIManager::getConfig() const{
    const UAwakenUISettings* settings = GetDefault<UAwakenUISettings>();
    if(settings == nullptr){
        return nullptr;
    }
    return settings->config.LoadSynchronous();
}

const UDA_UIScreenRegistry* ULocalUIManager::getRegistry() const{
    const UAwakenUISettings* settings = GetDefault<UAwakenUISettings>();
    if(settings == nullptr){
        return nullptr;
    }
    return settings->screenRegistry.LoadSynchronous();
}

void ULocalUIManager::registerMessageListeners(){
    ULocalPlayer* localPlayer = GetLocalPlayer();
    if(localPlayer == nullptr || localPlayer->GetGameInstance() == nullptr){
        return;
    }
    UGameplayMessageSubsystem* router = localPlayer->GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>();
    if(router == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] Gameplay Message Subsystem not found: the UI cannot listen"), *getRoleName());
        return;
    }

    listenerHandles.Add(router->RegisterListener(T_UI_Request_OpenScreen, this, &ULocalUIManager::handleOpenRequest));
    listenerHandles.Add(router->RegisterListener(T_UI_Request_CloseScreen, this, &ULocalUIManager::handleCloseRequest));
    listenerHandles.Add(router->RegisterListener(T_UI_Request_ShowRefusal, this, &ULocalUIManager::handleRefusalRequest));
}

void ULocalUIManager::unregisterMessageListeners(){
    for(int32 index = 0; index < listenerHandles.Num(); index++){
        listenerHandles[index].Unregister();
    }
    listenerHandles.Reset();
}

void ULocalUIManager::attachToController(APlayerController* controller){
    if(controller == nullptr || !controller->IsLocalController()){
        return;
    }

    const UDA_UIConfig* config = getConfig();
    if(config == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] No DA_UIConfig set in Project Settings > Awaken > UI"), *getRoleName());
        return;
    }

    TSubclassOf<UGameLayoutWidget> layoutClass = config->layoutClass.LoadSynchronous();
    if(layoutClass == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] DA_UIConfig has no layout class"), *getRoleName());
        return;
    }

    openWidgets.Reset();
    screenOrder.Reset();
    topScreenTag = FGameplayTag();

    UGameLayoutWidget* newLayout = CreateWidget<UGameLayoutWidget>(controller, layoutClass);
    if(newLayout == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] Could not create the game layout widget"), *getRoleName());
        return;
    }
    newLayout->AddToPlayerScreen(0);
    layout = newLayout;

    applyMode(computeMode());
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Layout attached to controller %s"), *getRoleName(), *controller->GetName());
}

UCommonActivatableWidget* ULocalUIManager::pushToLayer(E_UILayer layerToUse, TSubclassOf<UCommonActivatableWidget> widgetClass){
    if(!layout.IsValid()){
        return nullptr;
    }
    return layout->pushToLayer(layerToUse, widgetClass);
}
```

> **Engine API to confirm:** `RegisterListener(Channel, this, &Member)` deduces the payload struct from the member function's second parameter; the member function must be `void f(FGameplayTag, const FPayload&)`. Confirm the header path `GameFramework/GameplayMessageSubsystem.h` and the module name in the source (Appendix F). In the manager the layer parameter of `pushToLayer` is called `layerToUse` only because the member `layout` already exists; any non-clashing camelCase name is fine.

### Step 3.6 — Hook the PlayerController

A controller exists for every local player in the game level, and also in the Main Menu level. Attach the layout when a **local** controller begins play (B17 section 2). In the project's PlayerController class (create a minimal `AAwakenPlayerController` if none exists yet; Doc B19 3.4):

```cpp
void AAwakenPlayerController::BeginPlay(){
    Super::BeginPlay();

    if(IsLocalController()){
        ULocalPlayer* localPlayer = GetLocalPlayer();
        if(localPlayer != nullptr){
            ULocalUIManager* manager = localPlayer->GetSubsystem<ULocalUIManager>();
            if(manager != nullptr){
                manager->attachToController(this);
            }
        }
    }
}
```

`BeginPlay`, `IsLocalController`, `GetLocalPlayer` are engine names (Doc02 20.5). Set this PlayerController as the default in the Game Mode of both the Main Menu level and the game level.

### Step 3.7 — Open and close (the stack rules)

Add to `LocalUIManager.cpp`. Read B17 3.2 and 3.5 beside this code; each rule below is one sentence there.

```cpp
bool ULocalUIManager::isLocalHost() const{
    ULocalPlayer* localPlayer = GetLocalPlayer();
    if(localPlayer == nullptr || localPlayer->GetWorld() == nullptr){
        return true;
    }
    return localPlayer->GetWorld()->GetNetMode() != NM_Client;
}

FString ULocalUIManager::getRoleName() const{
    ULocalPlayer* localPlayer = GetLocalPlayer();
    return getUIRoleName((localPlayer != nullptr) ? localPlayer->GetWorld() : nullptr);
}

bool ULocalUIManager::isPauseOpen() const{
    return screenOrder.Contains(T_UI_Screen_Pause);
}

bool ULocalUIManager::openScreen(FGameplayTag screenTag, FGuid subjectId, FGameplayTag& refusalReason){
    refusalReason = FGameplayTag();

    const UDA_UIScreenRegistry* registry = getRegistry();
    if(registry == nullptr){
        return false;
    }

    const FS_UIScreenEntry* entry = registry->findScreen(screenTag);
    if(entry == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] openScreen: %s is not in DA_UIScreenRegistry"), *getRoleName(), *screenTag.ToString());
        return false;
    }

    if(entry->hostOnly && !isLocalHost()){
        refusalReason = FGameplayTag::RequestGameplayTag(FName("Interaction.FailReason.HostOnly"), false);
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] openScreen: %s refused, reason %s"), *getRoleName(), *screenTag.ToString(), *refusalReason.ToString());
        return false;
    }

    if(entry->layer == E_UILayer::Screen && incapacitated && !entry->allowedWhileIncapacitated){
        refusalReason = FGameplayTag::RequestGameplayTag(FName("Interaction.FailReason.NotAllowedInState"), false);
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] openScreen: %s refused, reason %s"), *getRoleName(), *screenTag.ToString(), *refusalReason.ToString());
        return false;
    }

    if(screenOrder.Contains(screenTag)){
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] openScreen: %s already open, nothing to do"), *getRoleName(), *screenTag.ToString());
        return false;
    }

    TSubclassOf<UCommonActivatableWidget> widgetClass = entry->widgetClass.LoadSynchronous();
    UCommonActivatableWidget* widget = pushToLayer(entry->layer, widgetClass);
    if(widget == nullptr){
        return false;
    }

    openWidgets.Add(screenTag, widget);
    if(entry->layer == E_UILayer::Screen || entry->layer == E_UILayer::Menu){
        screenOrder.Add(screenTag);
    }
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Screen opened: %s"), *getRoleName(), *screenTag.ToString());
    refreshTop();
    return true;
}

void ULocalUIManager::closeScreen(FGameplayTag screenTag){
    TWeakObjectPtr<UCommonActivatableWidget>* found = openWidgets.Find(screenTag);
    if(found == nullptr){
        return;
    }
    UCommonActivatableWidget* widget = found->Get();
    openWidgets.Remove(screenTag);

    const UDA_UIScreenRegistry* registry = getRegistry();
    const FS_UIScreenEntry* entry = (registry != nullptr) ? registry->findScreen(screenTag) : nullptr;
    if(entry != nullptr && layout.IsValid() && widget != nullptr){
        layout->removeFromLayer(entry->layer, widget);
    }

    screenOrder.Remove(screenTag);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Screen closed: %s"), *getRoleName(), *screenTag.ToString());
    refreshTop();
}

void ULocalUIManager::closeTopScreen(){
    if(screenOrder.Num() > 0){
        closeScreen(screenOrder.Last());
    }
}

FGameplayTag ULocalUIManager::getTopScreenTag() const{
    return topScreenTag;
}

bool ULocalUIManager::isScreenOpen(FGameplayTag screenTag) const{
    return openWidgets.Contains(screenTag);
}

E_UIInputMode ULocalUIManager::getInputMode() const{
    return currentMode;
}

void ULocalUIManager::refreshTop(){
    FGameplayTag newTop = (screenOrder.Num() > 0) ? screenOrder.Last() : FGameplayTag();
    if(newTop != topScreenTag){
        topScreenTag = newTop;
        onTopScreenChanged.Broadcast(topScreenTag);
    }
    applyMode(computeMode());
}

void ULocalUIManager::handleOpenRequest(FGameplayTag channel, const FS_UIOpenScreenMessage& message){
    FGameplayTag refusal;
    openScreen(message.screenTag, message.subjectId, refusal);
}

void ULocalUIManager::handleCloseRequest(FGameplayTag channel, const FS_UICloseScreenMessage& message){
    closeScreen(message.screenTag);
}
```

Temporary stubs so Phase 3 links (Phase 5 replaces the first two, Step 9.1 replaces the third, Step 6.4 replaces the fourth; delete these bodies when you write the real ones):

```cpp
E_UIInputMode ULocalUIManager::computeMode() const{
    return E_UIInputMode::Gameplay;
}

void ULocalUIManager::applyMode(E_UIInputMode newMode){
    currentMode = newMode;
}

void ULocalUIManager::closeScreensForIncapacitation(){
}

void ULocalUIManager::handleRefusalRequest(FGameplayTag channel, const FS_UIShowRefusalMessage& message){
}
```

Rules this code already enforces: one entry per tag; a Screen-stack entry refused for a state returns a **reason tag** (Phase 6 turns it into the refusal line). The "allowed while Downed or Restrained" flag is read **only for Screen-layer entries** (B17 3.14: it is the Screen-stack entry whose flag is false that closes), so the death screen, the Downed overlay, the Restrained prompt and the session overlays can open while the player is incapacitated, and the Main Menu can open after a death. Host-only screens do not open for a guest and return `Interaction.FailReason.HostOnly`. Every refusal logs the reason tag (Doc B22 3.6). The manager keeps the order itself. Rules still to add in later phases: the Back key pops only the top (Step 5.4), the open key of a screen that is not on top does nothing (Step 5.4), incapacitation closing (Step 9.1), scene and cover closing (Step 9.2).

Notes:
- `isLocalHost()` is a **local convenience check only**. The real host check is the owning framework's (Doc02 19.6; B17 section 6). `USessionSubsystem::IsHost()` (Doc B20) may replace it once that class exists.
- `FGameplayTag::RequestGameplayTag(..., false)` avoids an error if the tag is not registered yet. Replace the literals `Interaction.FailReason.NotAllowedInState` and `Interaction.FailReason.HostOnly` with the owner's native tag variables (`T_Interaction_FailReason_NotAllowedInState`, `T_Interaction_FailReason_HostOnly`) as soon as Doc B18 is in the source.
- `LoadSynchronous` on first open is the simple start. The spec says widgets are loaded when first opened and released when closed (B17 3.14). If the bag opens with a visible hitch, switch to an async load in Phase 11.

### Step 3.8 — A first visible test

1. Create `WBP_GameLayout` (Step 3.2).
2. Create `WBP_TestScreen`, a child of `UScreenBaseWidget` with a text block and a Close button calling `requestClose`. Set its `screenTag` to `UI.Screen.Pause` and its `inputMode` to `Menu`.
3. In `DA_UIConfig` set `layoutClass = WBP_GameLayout`. In `DA_UIScreenRegistry` add one row: tag `UI.Screen.Pause`, widget class `WBP_TestScreen`, layer `Screen`, input mode `Menu`, `allowedWhileIncapacitated` true, `isPauseFamily` true.
4. Temporary: in the PlayerController, on a key press call `openScreen(T_UI_Screen_Pause, FGuid(), refusal)`.

### Checkpoint 3

- Compile clean.
- Play in editor: the layout attaches (Output Log shows `Layout attached to controller ...`), the test screen opens and closes, the mouse cursor shows while it is open, and the log lines `Screen opened` / `Screen closed` appear.
- Travel to another map (or stop and play again): the layout attaches again to the new controller.
- Report to the designer with the log lines. Remove the temporary key press once Phase 5 gives the real pause key.

---

## Phase 4 — The screen registry rows and the request path

**Goal:** every screen of B17 3.5 has a row in `DA_UIScreenRegistry`, and any framework can open or close one by sending a message.

### Step 4.1 — Fill `DA_UIScreenRegistry`

One row per screen tag. Values come from B17 3.5 (layer, who opens, who closes) and the input table at the end of 3.3 (mode). The widget class column stays empty until the screen exists (Phases 9 to 12); an empty class is allowed and logs a warning when opened.

| Tag | Layer | Mode | Allowed while Downed / Restrained | Takes input | Host only | Pause family |
|---|---|---|---|---|---|---|
| `UI.Screen.MainMenu` | Menu | Menu | n/a (no world) | no | no | no |
| `UI.Screen.SlotSelection` | Menu | Menu | n/a | no | no | no |
| `UI.Screen.NewGameSetup` | Menu | Menu | n/a | no | no | no |
| `UI.Screen.JoinAndHost` | Menu | Menu | n/a | no | no | no |
| `UI.Screen.JoinFailed` | Menu | Menu | n/a | no | no | no |
| `UI.Screen.ServerLobby` | Menu | Menu | n/a | no | yes | no |
| `UI.Screen.Pause` | Screen | Menu | **yes** | no | no | **yes** |
| `UI.Screen.Options` | Screen | Menu | **yes** | no | no | **yes** |
| `UI.Screen.Difficulty` | Screen | Menu | **yes** | no | no (a guest sees it read-only) | **yes** |
| `UI.Screen.ServerInGame` | Screen | Screen (see note 1) | **yes** | no | yes | **yes** |
| `UI.Screen.KnownBlueprints` | Screen | Menu | **yes** (only when opened from the pause menu) | no | no | **yes** |
| `UI.Screen.Bag` | Screen | Menu (UI only) | no | no | no | no |
| `UI.Screen.Container` | Screen | Screen | no | no | no | no |
| `UI.Screen.BuildMenu` | Screen | Screen | no | no | no | no |
| `UI.Screen.Station` | Screen | Screen | no | no | no | no |
| `UI.Screen.Dialogue` | Screen | Dialogue | no | no | no | no |
| `UI.Screen.Map` | Screen | Screen (PROPOSED, B17 3.12) | no | no | no | no |
| `UI.Screen.ChatEntry` | Screen | Menu | **yes** (designer-confirmed, D5) | no | no | no |
| `UI.Screen.Confirm` (the generic confirm overlay, Step 13.7, v3) | Overlay | Screen | **yes** | **yes** | no | no |
| `UI.Screen.StartAgainConfirm` | Overlay | Screen | **yes** | **yes** | no | no |
| `UI.Screen.SavesPendingPrompt` | Overlay | Screen | **yes** | **yes** | no | no |
| `UI.Screen.Reconnecting` | Overlay | Screen | n/a | **yes** | no | no |
| `UI.Screen.HandoverConfirm` | Overlay | Screen | n/a | **yes** | no | no |
| `UI.Screen.DeathScreen` | Overlay | Screen | n/a | **yes** | no | no |
| `UI.Screen.DownedOverlay` | Overlay | Gameplay | n/a | no | no | no |
| `UI.Screen.RestrainedPrompt` | Overlay | Gameplay | n/a | no | no | no |
| `UI.Screen.SleepCounter` | Overlay | Gameplay | n/a | no | no | no |

Notes:
1. **Open point for the designer.** B17 3.3 lists the in-game server widget as *Screen* mode (movement and combat stay), yet it is reached from the pause menu, which is *Menu* mode and in single player paused. If movement keys move the player behind the server widget, ask the designer whether it should be *Menu*. The row above follows the spec as written. Listed as Appendix D, D-6.
2. The **Map** mode is the spec's PROPOSED value (3.12).
3. The **Options** screen uses layer *Screen* for both the pause menu and the Main Menu, so one widget class serves both. B17 3.5 says "Screen or Menu"; this is a **GUIDE CHOICE (PROPOSED)**. Close it before the Menu layer is removed on `GameFlow.ReadyForGameplay` (Step 12.4).
4. **Dialogue, the Downed overlay, the Restrained prompt and the sleep counter** are driven by their owners' states (Phases 5 and 9). Their rows exist so the screens are registered in one place and so a request by tag works.
5. **Station** is a *processing station* screen (Doc B10). A **crafting** station opens the **bag** (B17 3.5 as amended in Index A115), not this screen.
6. Overlay rows with *Takes input = yes* are the "overlay with buttons" of B17 3.2: they show the cursor and turn look off while they are open.
7. **Intentionally not in the table:** the HUD (it has no tag, it is created by the manager, Step 7.2), the loading cover (Doc B16 pushes its own widget, Step 12.1) and the Scene (no widget; it is a mode).
8. The column **Allowed while Downed / Restrained** is read **only for Screen-layer rows** (B17 3.14). For Menu and Overlay rows "n/a" means the flag is ignored, so leave it false: the death screen, the Downed overlay, the Restrained prompt, the Reconnecting and Handover overlays open while the player is incapacitated, which is the whole point of them.

### Step 4.2 — The three request messages

Another framework asks for a screen by sending one of these through the Gameplay Message Subsystem on the local machine (Doc02 11, B17 section 4):

| Message | Payload | Example sender |
|---|---|---|
| `UI.Request.OpenScreen` | `FS_UIOpenScreenMessage` (screenTag, subjectId) | Doc B11 opens `UI.Screen.Container` with the container's stable id (on `Interaction.Container`) |
| `UI.Request.CloseScreen` | `FS_UICloseScreenMessage` (screenTag) | Doc R11 closes `UI.Screen.Dialogue` |
| `UI.Request.ShowRefusal` | `FS_UIShowRefusalMessage` (reasonTag) | Doc B18 client code, when the player presses the key on a refused object |

The sender uses the **same struct and tag**; it never includes a widget header. The request is local. The owning framework still validates on the host (Doc02 19.6; B17 section 6).

The code that receives them is already in the manager (Step 3.5 and 3.7). `handleRefusalRequest` gets its body in Step 6.4.

### Checkpoint 4

- With the Phase 3 test screen, send an `UI.Request.OpenScreen` message from a temporary Blueprint (or a console command, Step 14.2) and see the screen open. Send `UI.Request.CloseScreen` and see it close.
- Output Log shows `Screen opened` / `Screen closed` lines.
- Report: the filled table with the widget classes you already have.

---

## Phase 5 — Input modes, keys, Back and the single-player pause

**Goal:** the manager owns one input mode, switches Enhanced Input mapping contexts with it, the pause / bag / map / chat keys toggle their screens by the rules of B17 3.2, and the pause menu pauses the world in single player only.

### Step 5.1 — The mode rules (what must be true)

B17 3.3 in one table. "Contexts" means the Enhanced Input mapping contexts the manager adds. Names of contexts are PROPOSED (Step 5.2).

| Mode | Cursor / look | What reaches the world | Contexts added by the manager |
|---|---|---|---|
| Gameplay | hidden, look on | everything; interaction is read | `IMC_UIGlobal`, `IMC_GameplayCore`, `IMC_Look`, `IMC_Interaction` |
| Build | hidden, look on | gameplay plus build | the Gameplay set plus `IMC_Build` |
| Screen | shown, look off | movement and combat; interaction **not** read | `IMC_UIGlobal`, `IMC_GameplayCore` |
| Dialogue | shown, look off | advance, choose and Back only; no item use | `IMC_UIGlobal`, `IMC_Dialogue` |
| Menu | shown | nothing | `IMC_UIGlobal` |
| Scene | hidden | nothing; the camera belongs to the scene | none (the pause, map and chat keys are not read) |
| Loading | hidden | nothing; the pause key is not read | none |

Every context carries **keyboard and mouse keys and gamepad keys of the same actions** (a gamepad is supported at launch, D-24; Step 5.8). There is no separate "gamepad context".

Priority when several apply (B17 3.3): **Loading, then Scene, then the Chat entry (an exception: it takes Menu mode even in a dialogue), then Dialogue, then an overlay with buttons (Screen), then the top of the Screen stack, then Build or Gameplay.** The mode is never set by a gameplay framework directly; owners raise their state and the manager follows it.

### Step 5.2 — Create the input assets (placeholders are fine)

In `Content/UI/Input`, create (right-click > Input):

- Input Actions: `IA_Pause`, `IA_OpenBag`, and the UI actions `IA_UIBack`, `IA_UIConfirm`, `IA_UINavigate`. (`IA_OpenMap` and `IA_Chat` are Doc B18's; reuse them if they exist, create placeholders if not.)
- Mapping Contexts: `IMC_UIGlobal`, `IMC_GameplayCore`, `IMC_Look`, `IMC_Interaction` (Interact = E, confirmed in Doc B18), `IMC_Build`, `IMC_Dialogue`.

**What is fixed and what is rebindable (v3, designer-confirmed, D-25):**

| Action | Keyboard / mouse | Gamepad (PROPOSED) | Player may rebind? |
|---|---|---|---|
| `IA_Pause` | Escape | Start | **No, fixed** |
| `IA_UIBack` | Escape | B (Circle) | **No, fixed** |
| `IA_UIConfirm`, `IA_UINavigate` | Enter, left click, arrows | A (Cross), D-pad and left stick | **No, fixed** |
| `IA_OpenBag` | I | Y (Triangle) | Yes (data) |
| `IA_OpenMap` | M | View (Touchpad) | Yes (data) |
| `IA_Chat` | Enter | none: **chat entry is keyboard-only on PC** | Yes (keyboard only) |

The fixed actions sit in `IMC_UIGlobal` as plain mappings **without** the player-mappable setting, so the Controls tab never lists them (Step 13.9). The rebindable defaults are **PROPOSED** and are the designer's to change; B17 3.3 said "Keys are not fixed here" and that stays true for them. Doc B17 3.3 says "everything else is a data mapping that the player may rebind" (the guide's v1 and v2 also listed Pause = Escape as a rebindable default): Pause and Back become two named exceptions to that sentence (D-25). E for interaction is the only confirmed default; other gameplay gamepad defaults belong to Doc B18 and the other owners. If the project already has its gameplay mapping contexts (Doc R04), **split or reuse them**; do not duplicate actions.

Then fill `DA_UIConfig`: `contextsByMode` (the table above), `alwaysOnContexts` empty (the global context is already in each mode's list), `mappingContextPriority`, and the four action pointers.

> **REFERENCE POINT R2** The Reference Project already switches input between menu and gameplay. Read how it adds and removes mapping contexts and how it sets the Common UI input mode; port what works.

### Step 5.3 — Header additions

Add to `LocalUIManager.h` (forward declare `class UInputMappingContext;`):

```cpp
public:
    void pauseKeyPressed();
    void bagKeyPressed();
    void mapKeyPressed();
    void chatKeyPressed();
    void setSceneActive(bool active);
    void setLoadingActive(bool active);
    void setDialogueActive(bool active);
    void setBuildToolActive(bool active);
    void setIncapacitated(bool active);
    void setSleepSkipActive(bool active);

private:
    void toggleByKey(FGameplayTag screenTag);
    void updatePause();

    TArray<FGameplayTag> inputOverlayOrder;
    TArray<TWeakObjectPtr<UInputMappingContext>> appliedContexts;
    bool sleepSkipActive = false;
```

### Step 5.4 — Replace the stubs and the refresh function

In `LocalUIManager.cpp`, delete the two Phase 3 stubs and write:

```cpp
E_UIInputMode ULocalUIManager::computeMode() const{
    if(loadingActive){
        return E_UIInputMode::Loading;
    }
    if(sceneActive){
        return E_UIInputMode::Scene;
    }
    if(screenOrder.Contains(T_UI_Screen_ChatEntry)){
        return E_UIInputMode::Menu;
    }
    if(dialogueActive){
        return E_UIInputMode::Dialogue;
    }
    if(inputOverlayOrder.Num() > 0){
        return E_UIInputMode::Screen;
    }
    if(topScreenTag.IsValid()){
        const UDA_UIScreenRegistry* registry = getRegistry();
        const FS_UIScreenEntry* entry = (registry != nullptr) ? registry->findScreen(topScreenTag) : nullptr;
        if(entry != nullptr){
            return entry->inputMode;
        }
    }
    return buildToolActive ? E_UIInputMode::Build : E_UIInputMode::Gameplay;
}

void ULocalUIManager::applyMode(E_UIInputMode newMode){
    if(newMode == currentMode && appliedContexts.Num() > 0){
        return;
    }

    const UDA_UIConfig* config = getConfig();
    ULocalPlayer* localPlayer = GetLocalPlayer();
    UEnhancedInputLocalPlayerSubsystem* input = (localPlayer != nullptr) ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(localPlayer) : nullptr;
    if(config == nullptr || input == nullptr){
        currentMode = newMode;
        return;
    }

    for(int32 index = 0; index < appliedContexts.Num(); index++){
        if(appliedContexts[index].IsValid()){
            input->RemoveMappingContext(appliedContexts[index].Get());
        }
    }
    appliedContexts.Reset();

    if(newMode != E_UIInputMode::Scene && newMode != E_UIInputMode::Loading){
        for(int32 index = 0; index < config->alwaysOnContexts.Num(); index++){
            UInputMappingContext* context = config->alwaysOnContexts[index].LoadSynchronous();
            if(context != nullptr){
                input->AddMappingContext(context, config->mappingContextPriority);
                appliedContexts.Add(context);
            }
        }
    }

    const FS_UIModeContexts* set = config->contextsByMode.Find(newMode);
    if(set != nullptr){
        for(int32 index = 0; index < set->contexts.Num(); index++){
            UInputMappingContext* context = set->contexts[index].LoadSynchronous();
            if(context != nullptr){
                input->AddMappingContext(context, config->mappingContextPriority);
                appliedContexts.Add(context);
            }
        }
    }

    if(newMode != currentMode){
        currentMode = newMode;
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] Input mode changed to %d"), *getRoleName(), static_cast<int32>(newMode));
        onInputModeChanged.Broadcast(newMode);
    }
}
```

Replace `refreshTop` (it now also drops entries whose widget has gone, for example after a level change) and extend `openScreen` / `closeScreen`:

```cpp
void ULocalUIManager::refreshTop(){
    for(int32 index = screenOrder.Num() - 1; index >= 0; index--){
        TWeakObjectPtr<UCommonActivatableWidget>* found = openWidgets.Find(screenOrder[index]);
        if(found == nullptr || !found->IsValid()){
            openWidgets.Remove(screenOrder[index]);
            screenOrder.RemoveAt(index);
        }
    }
    for(int32 index = inputOverlayOrder.Num() - 1; index >= 0; index--){
        TWeakObjectPtr<UCommonActivatableWidget>* found = openWidgets.Find(inputOverlayOrder[index]);
        if(found == nullptr || !found->IsValid()){
            inputOverlayOrder.RemoveAt(index);
        }
    }

    FGameplayTag newTop = (screenOrder.Num() > 0) ? screenOrder.Last() : FGameplayTag();
    if(newTop != topScreenTag){
        topScreenTag = newTop;
        onTopScreenChanged.Broadcast(topScreenTag);
    }
    updatePause();
    applyMode(computeMode());
}
```

In `openScreen`, after `openWidgets.Add(...)`, add:

```cpp
    if(entry->layer == E_UILayer::Overlay && entry->takesInput){
        inputOverlayOrder.Add(screenTag);
    }
```

In `closeScreen`, next to `screenOrder.Remove(screenTag);`, add `inputOverlayOrder.Remove(screenTag);`.

Why the extra `appliedContexts.Num() > 0` test in `applyMode`: the first call after a new layout is attached must still add the contexts even when the mode did not change. If you see held keys stick after a mode change, switch to adding and removing only the difference between the old and new sets.

### Step 5.5 — The keys

`toggleByKey` is the one rule of B17 3.2: "The open key of a screen that is not on top does nothing, and Back pops only the top." Keys are not read in a scene or a loading cover (B17 3.3). The pause key is also not read during the sleep fade (B17 3.9, designer-confirmed D11).

```cpp
void ULocalUIManager::toggleByKey(FGameplayTag screenTag){
    if(loadingActive || sceneActive){
        return;
    }

    if(isScreenOpen(screenTag)){
        if(topScreenTag == screenTag){
            closeScreen(screenTag);
        }
        return;
    }

    FGameplayTag refusal;
    if(!openScreen(screenTag, FGuid(), refusal) && refusal.IsValid()){
        FS_UINoticeRequest request;
        request.kind = E_UINoticeKind::Refusal;
        request.reasonTag = refusal;
        queueNotice(request);
    }
}

void ULocalUIManager::pauseKeyPressed(){
    if(sleepSkipActive){
        return;
    }
    toggleByKey(T_UI_Screen_Pause);
}

void ULocalUIManager::bagKeyPressed(){
    toggleByKey(T_UI_Screen_Bag);
}

void ULocalUIManager::mapKeyPressed(){
    toggleByKey(T_UI_Screen_Map);
}

void ULocalUIManager::chatKeyPressed(){
    toggleByKey(T_UI_Screen_ChatEntry);
}
```

`queueNotice` is written in Step 6.3; until then comment that call out. **Two checks are added later:** the bag key gets `canOpenBag` (Phase 11) and the map key gets its own conditions (Step 10.5). The state setters are plain one-liners that store the flag and call `refreshTop()`:

```cpp
void ULocalUIManager::setSceneActive(bool active){
    sceneActive = active;
    refreshTop();
}
```

Write the same body for `setLoadingActive`, `setDialogueActive`, `setBuildToolActive`, `setSleepSkipActive` (this one does not need `refreshTop`, it only stores the flag). `setIncapacitated` is written in Step 9.1.

Bind the four keys in the PlayerController (the Enhanced Input component belongs to it). The action assets come from `DA_UIConfig`:

```cpp
void AAwakenPlayerController::SetupInputComponent(){
    Super::SetupInputComponent();

    UEnhancedInputComponent* enhanced = Cast<UEnhancedInputComponent>(InputComponent);
    ULocalPlayer* localPlayer = GetLocalPlayer();
    if(enhanced == nullptr || localPlayer == nullptr){
        return;
    }
    ULocalUIManager* manager = localPlayer->GetSubsystem<ULocalUIManager>();
    const UDA_UIConfig* config = GetDefault<UAwakenUISettings>()->config.LoadSynchronous();
    if(manager == nullptr || config == nullptr){
        return;
    }

    UInputAction* pause = config->pauseAction.LoadSynchronous();
    if(pause != nullptr){
        enhanced->BindAction(pause, ETriggerEvent::Started, manager, &ULocalUIManager::pauseKeyPressed);
    }
    UInputAction* bag = config->openBagAction.LoadSynchronous();
    if(bag != nullptr){
        enhanced->BindAction(bag, ETriggerEvent::Started, manager, &ULocalUIManager::bagKeyPressed);
    }
    UInputAction* map = config->openMapAction.LoadSynchronous();
    if(map != nullptr){
        enhanced->BindAction(map, ETriggerEvent::Started, manager, &ULocalUIManager::mapKeyPressed);
    }
    UInputAction* chat = config->chatAction.LoadSynchronous();
    if(chat != nullptr){
        enhanced->BindAction(chat, ETriggerEvent::Started, manager, &ULocalUIManager::chatKeyPressed);
    }
}
```

`SetupInputComponent`, `BindAction`, `ETriggerEvent` are engine names (Doc02 20.5).

**Closing with the same key while a Menu-mode screen is open.** In Menu mode (bag, pause) game input does not reach the player controller, so the open key cannot also be the close key through the code above. Two parts handle it in the screen base (`ScreenBaseWidget`): the **Back** action (Common UI's back handler) and an optional **close action** that is the same Enhanced Input action as the open key, bound through Common UI. Replace `ScreenBaseWidget` with this version:

Header: add these two lines under the existing includes and above `UCLASS`:

```cpp
#include "Input/UIActionBindingHandle.h"

class UInputAction;
```

Header additions (inside the class):

```cpp
public:
    UScreenBaseWidget(const FObjectInitializer& objectInitializer);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Screen")
    bool backCloses = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Screen")
    TObjectPtr<UInputAction> closeAction;

protected:
    virtual bool NativeOnHandleBackAction() override;
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;

private:
    FUIActionBindingHandle closeBindingHandle;
```

Source: add these includes under the existing ones:

```cpp
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "Input/CommonUIInputTypes.h"
```

Source additions:

```cpp
UScreenBaseWidget::UScreenBaseWidget(const FObjectInitializer& objectInitializer) : Super(objectInitializer){
    bIsBackHandler = true;
}

bool UScreenBaseWidget::NativeOnHandleBackAction(){
    if(backCloses){
        requestClose();
    }
    return true;
}

void UScreenBaseWidget::NativeOnActivated(){
    Super::NativeOnActivated();
    if(closeAction != nullptr){
        FBindUIActionArgs args(closeAction, FSimpleDelegate::CreateUObject(this, &UScreenBaseWidget::requestClose));
        closeBindingHandle = RegisterUIActionBinding(args);
    }
}

void UScreenBaseWidget::NativeOnDeactivated(){
    closeBindingHandle.Unregister();
    Super::NativeOnDeactivated();
}
```

> **Engine API to confirm in 5.8 (and in the Reference Project):** the `FBindUIActionArgs` constructor that takes an Enhanced Input action, the property name `bIsBackHandler`, and the signature of `NativeOnHandleBackAction`. If any differs, change the call, not the behaviour: *Back closes the top screen; the open key closes its own screen when that screen is on top.* Screens that must not close with Back (the death screen) set `backCloses` to false in their Blueprint defaults. Dialogue's Back asks Doc R11 to end the conversation instead (Step 10.8).

### Step 5.6 — The single-player pause

B17 3.5: "In single player it pauses the world (the only pause); in co-op the world keeps running." Add `updatePause()`:

```cpp
void ULocalUIManager::updatePause(){
    ULocalPlayer* localPlayer = GetLocalPlayer();
    UWorld* world = (localPlayer != nullptr) ? localPlayer->GetWorld() : nullptr;
    if(world == nullptr){
        return;
    }

    const bool shouldPause = isPauseOpen() && world->GetNetMode() == NM_Standalone;
    if(shouldPause != singlePlayerPaused){
        singlePlayerPaused = shouldPause;
        UGameplayStatics::SetGamePaused(world, shouldPause);
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] World paused: %d"), *getRoleName(), shouldPause ? 1 : 0);
    }
}
```

Include `Kismet/GameplayStatics.h`. In `attachToController` add `singlePlayerPaused = false;` (a new world starts unpaused).

Notes:
- `NM_Standalone` as "single player" is a **GUIDE CHOICE (PROPOSED)**: the designer chooses offline or co-op before the server starts (B17 3.5, B20), and offline runs as a standalone game. Doc B20 has no "is offline" query (offline means no session object, B20 3.1), so if offline later runs as a listen server, replace the test with the query the B20 owner adds (Appendix D, D-12).
- The HUD is hidden while the pause menu is open (B17 3.5): Step 7.4 does that.
- A Downed or Restrained player keeps the pause menu (it is `allowedWhileIncapacitated`).

### Step 5.7 — Following the owners' states (template)

The mode of Dialogue, Scene and Loading is set by their owners (B17 3.3). The manager follows **messages that already exist**, with the **owner's payload struct**. You cannot name a struct that is not in your source yet. The pattern is always the same; here it is for the scene. Add the handler declaration to the header, then one registration and one body:

```cpp
// in registerMessageListeners()
listenerHandles.Add(router->RegisterListener(T_Cinematic_SceneStarted, this, &ULocalUIManager::handleSceneStarted));
listenerHandles.Add(router->RegisterListener(T_Cinematic_SceneEnded, this, &ULocalUIManager::handleSceneEnded));

void ULocalUIManager::handleSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    setSceneActive(true);
    closeAllScreensForScene();
}

void ULocalUIManager::handleSceneEnded(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    setSceneActive(false);
}
```

`FS_CinematicSceneMessage` and `T_Cinematic_SceneStarted` are **illustrative names**: use the real struct and tag variable from Doc R17's code. `closeAllScreensForScene` is written in Step 9.2.

Do the same for each row (the spec's field lists are in Appendix B):

| State | Messages that set it | Calls |
|---|---|---|
| Scene | `Cinematic.SceneStarted`, `Cinematic.SceneEnded` (R17) | `setSceneActive` |
| Loading | `GameFlow.LoadStarted`, `GameFlow.LoadCompleted` and Doc B16's cover (the cover lives in the Loading layer) | `setLoadingActive` |
| Dialogue | `Dialogue.NodeReached`, `Dialogue.Completed` (R11), or the state tag `Dialogue.State.Active` | `setDialogueActive` |
| Build | the Building tool in/out message of Doc B01 (read B01's code for the name) | `setBuildToolActive` |
| Sleep skip | `Time.SkipStarted`, `Time.SkipEnded` (R12) | `setSleepSkipActive` |

> **STOP 5.7** If an owner framework is not in the source yet, leave its row out and add the line when it appears. Use the dev command of Step 14.2 (`Awaken.UI.Mode`) to test each mode meanwhile.

### Step 5.8 — Gamepad and focus (new in v3, PROPOSED)

A gamepad is supported at launch (designer's decision, D-24): it serves players who use a controller on a PC and is the base for a console version later. B17 3.3 and Decision D7 said "no gamepad at launch"; the designer reversed that for v3. This step adds only what the UI needs; the owners of look, movement and interaction add their own gamepad keys to the contexts of Step 5.2.

1. **One focus target per screen.** Common UI moves focus with the D-pad and left stick. Every `UScreenBaseWidget` child overrides `GetDesiredFocusTarget()` and returns its first usable widget (the first slot or button). The Options panels return their first row (Step 13.11). The confirm overlay returns its **safe** button (Step 13.7).
2. **The cursor follows the device.** While the last input was a gamepad the cursor is hidden and the focused widget shows a focus ring; a mouse move shows the cursor again. Do this from the Common UI input-type change event (`UCommonInputSubsystem`, "input method changed"), **not** by polling each frame. There is **no virtual cursor**: the designer chose focus-based navigation (D-33 explains how the bag works with it).
3. **Button glyphs.** A prompt that names a key (Step 8.1) shows the glyph of the **current device**: use Common UI's action widget bound to the action asset, so Xbox, PlayStation and keyboard glyphs come from the controller data of Step 1.3, and the label follows a rebound key. The hold ring is the same for both devices.
4. **Hold actions** (Save, Sleep, Escape, Harvest) work on a gamepad button the same way. "Press once instead of hold" (Step 13.10) applies to both devices.
5. **Chat entry is keyboard-only** on PC. A gamepad player still **sees** the chat; typing needs a keyboard (a platform on-screen keyboard is console-version work, outside this guide).
6. **Look, deadzone, invert Y and vibration** are settings (Step 13.10): the look values are read by Doc B04, the deadzone by the input setup, vibration by whoever plays force feedback.

> **Engine API to confirm in 5.8 (F.1):** `UCommonInputSubsystem::GetCurrentInputType` and its input-method-changed delegate, `UCommonActivatableWidget::GetDesiredFocusTarget`, the Common UI action widget and its controller data classes.

### Checkpoint 5

- Compile.
- In the editor: Escape opens and closes the test pause screen; the cursor shows in Menu mode and hides again; in single player (Standalone) the world stops while the pause screen is open, and in a listen-server session (Play as Listen Server) it does not.
- `Awaken.UI.Mode Scene` (Step 14.2) removes movement and look; `Awaken.UI.Mode Gameplay` restores them.
- Press the open key of a screen twice: the second press closes it only when it is on top.
- Report with the Output Log lines (`Input mode changed to ...`).
- Pause and Back work from the keyboard **and** from a gamepad (Start; B). The screens of Step 5.8 take focus on a gamepad.

---

## Phase 6 — Text, refusal reasons and notices

**Goal:** every string on screen is a text key; the one notice line shows the four notice events and refusal reasons, queued, merged and ordered; nothing else is shown as a notification.

### Step 6.1 — Text access

Text comes only from Doc R10 (`ULocalizationService`, a game-instance subsystem; B17 section 1, R10 3.9). The UI never holds text. Add two small helpers to the manager; until the service exists, they return a visible marker so a missing text is never silent:

```cpp
FText ULocalUIManager::resolveText(FName textKey) const{
    return FText::FromString(FString::Printf(TEXT("[%s]"), *textKey.ToString()));
}

FText ULocalUIManager::resolveReason(FGameplayTag reasonTag) const{
    return FText::FromString(FString::Printf(TEXT("[%s]"), *reasonTag.ToString()));
}
```

Declare both in the **public** section of the header (`FText resolveText(FName textKey) const;` `FText resolveReason(FGameplayTag reasonTag) const;`, both `UFUNCTION(BlueprintPure)`); the HUD root of Step 8.1 and the screens call them. **When `ULocalizationService` exists**, replace the two bodies:

- `resolveText` calls the service's text lookup for the key (R10 lists `GetText`, `FormatText`; use the casing the real code has).
- `resolveReason` looks the reason tag up in `DT_ReasonText` (one table from a reason tag to a key, B17 3.14, R10 3.9) and then calls `resolveText` with the key found. A missing row returns the marker and writes a `Warning` line.

Every screen Blueprint shows text through these two functions (or through the service directly), **never** a literal string. Rebuild cached text on `Localization.CultureChanged` (R10 3.5): widgets bound to text objects refresh by themselves; a screen that builds its text once listens to that message and rebuilds. The language switch itself is part of the settings (Phase 13).

### Step 6.2 — The text keys this framework needs

All keys live in `ST_UI` (screen titles, buttons, notices) or `ST_Reasons` (refusals), owned by Doc R10. Confirmed or listed by R10 already: `UI.SlotList.NeverSaved`, `UI.Coop.SaveNote` (with the argument Minutes), `Reason.Interaction.BagFull`, `UI.Crafting.DropHere`, `UI.Crafting.NeedsStation`, `UI.Inventory.Page.Weapons`, `.Tools`, `.Consumables`, `.Materials`, `.Others`, `UI.Inventory.Hover.Specs`, `UI.Inventory.Hover.Durability`, `Reason.Inventory.CannotOpenHere`, and the four sleep reasons `Reason.Time.WindowClosed`, `NotCounted`, `InScene`, `SkipRunning`.

**GUIDE CHOICE (PROPOSED), the keys for the notice lines** (R10 names none; the wording is the designer's): `UI.Notice.SaveSucceeded`, `UI.Notice.SaveFailed`, `UI.Notice.ItemDidNotFit`, `UI.Notice.ItemsDidNotFit` (plural, with `{Count}`), `UI.Notice.Unlocked`, `UI.Notice.UnlockedMany` (with `{Count}`), `UI.Notice.WorldOlderThanCharacter`. Plural keys are owned by R10 (B17 3.8). Ask the designer for the English wording and have it added to `ST_UI`; never write the text into code.

Also needed and not yet keyed: the pause menu entries, the Start Again confirmation, the saves-still-writing prompt (Cancel / Leave anyway), the death screen and the lobby texts. Collect them as the screens are built (Phases 9 to 12) and send the list to the R10 owner as one batch.

### Step 6.3 — The notice queue

Rules (B17 3.8, all numbers are data in `DA_UIConfig`):
- One place, one line at a time.
- Order: failures first. The order number per kind is `noticeOrderByKind`.
- Events that arrive together (inside `noticeMergeWindowSeconds`) with the same kind and key make **one line with a count**.
- A **failed-save line is never dropped or hidden** behind a later line.
- When the queue is full, drop the waiting line with the highest order number that is not a failed save.
- A message about an unreadable save file is **not** a notice (it is shown on the loading cover, Doc B16).
- No Save in progress refusal exists (saves queue, R13 3.11).

Header additions:

```cpp
public:
    void queueNotice(const FS_UINoticeRequest& request);

    UFUNCTION(BlueprintCallable, Category="UI")
    void showRefusal(FGameplayTag reasonTag);

    UPROPERTY(BlueprintAssignable)
    FD_UINoticeShown onNoticeShown;

    UPROPERTY(BlueprintAssignable)
    FD_UINoticeCleared onNoticeCleared;

private:
    void showNextNotice();
    int32 getNoticeOrder(E_UINoticeKind kind) const;
    FText buildNoticeText(const FS_UINoticeRequest& request) const;

    TArray<FS_UINoticeRequest> noticeQueue;
    FS_UINoticeRequest currentNotice;
    bool noticeShowing = false;
    double currentNoticeShownAt = 0.0;
    FTimerHandle noticeTimerHandle;
```

Source:

```cpp
int32 ULocalUIManager::getNoticeOrder(E_UINoticeKind kind) const{
    const UDA_UIConfig* config = getConfig();
    if(config != nullptr){
        const int32* found = config->noticeOrderByKind.Find(kind);
        if(found != nullptr){
            return *found;
        }
    }
    return static_cast<int32>(kind);
}

void ULocalUIManager::showRefusal(FGameplayTag reasonTag){
    FS_UINoticeRequest request;
    request.kind = E_UINoticeKind::Refusal;
    request.reasonTag = reasonTag;
    queueNotice(request);
}

void ULocalUIManager::queueNotice(const FS_UINoticeRequest& request){
    const UDA_UIConfig* config = getConfig();
    const int32 maxLength = (config != nullptr) ? config->noticeQueueLength : 8;
    const double mergeWindow = (config != nullptr) ? config->noticeMergeWindowSeconds : 0.5;

    if(noticeShowing && currentNotice.kind == request.kind && currentNotice.textKey == request.textKey && currentNotice.reasonTag == request.reasonTag){
        if(FPlatformTime::Seconds() - currentNoticeShownAt <= mergeWindow){
            currentNotice.count += request.count;
            onNoticeShown.Broadcast(buildNoticeText(currentNotice));
            return;
        }
    }

    for(int32 index = 0; index < noticeQueue.Num(); index++){
        FS_UINoticeRequest& waiting = noticeQueue[index];
        if(waiting.kind == request.kind && waiting.textKey == request.textKey && waiting.reasonTag == request.reasonTag){
            waiting.count += request.count;
            return;
        }
    }

    int32 insertAt = noticeQueue.Num();
    for(int32 index = 0; index < noticeQueue.Num(); index++){
        if(getNoticeOrder(request.kind) < getNoticeOrder(noticeQueue[index].kind)){
            insertAt = index;
            break;
        }
    }
    noticeQueue.Insert(request, insertAt);

    while(noticeQueue.Num() > maxLength){
        int32 dropIndex = -1;
        int32 dropOrder = -1;
        for(int32 index = 0; index < noticeQueue.Num(); index++){
            if(noticeQueue[index].kind == E_UINoticeKind::SaveFailed){
                continue;
            }
            const int32 order = getNoticeOrder(noticeQueue[index].kind);
            if(order >= dropOrder){
                dropOrder = order;
                dropIndex = index;
            }
        }
        if(dropIndex < 0){
            break;
        }
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] Notice dropped: kind %d, queue full"), *getRoleName(), static_cast<int32>(noticeQueue[dropIndex].kind));
        noticeQueue.RemoveAt(dropIndex);
    }

    if(!noticeShowing){
        showNextNotice();
    }
}

FText ULocalUIManager::buildNoticeText(const FS_UINoticeRequest& request) const{
    if(request.kind == E_UINoticeKind::Refusal){
        return resolveReason(request.reasonTag);
    }
    return resolveText(request.textKey);
}

void ULocalUIManager::showNextNotice(){
    ULocalPlayer* localPlayer = GetLocalPlayer();
    UGameInstance* gameInstance = (localPlayer != nullptr) ? localPlayer->GetGameInstance() : nullptr;
    if(gameInstance == nullptr){
        return;
    }

    if(noticeQueue.Num() == 0){
        noticeShowing = false;
        onNoticeCleared.Broadcast();
        return;
    }

    currentNotice = noticeQueue[0];
    noticeQueue.RemoveAt(0);
    noticeShowing = true;
    currentNoticeShownAt = FPlatformTime::Seconds();
    onNoticeShown.Broadcast(buildNoticeText(currentNotice));
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Notice shown: kind %d, key %s, reason %s"), *getRoleName(), static_cast<int32>(currentNotice.kind), *currentNotice.textKey.ToString(), *currentNotice.reasonTag.ToString());

    const UDA_UIConfig* config = getConfig();
    const float seconds = (config != nullptr) ? config->noticeSeconds : 2.5f;
    gameInstance->GetTimerManager().SetTimer(noticeTimerHandle, this, &ULocalUIManager::showNextNotice, seconds, false);
}
```

Notes:
- The timer is on the **game instance**, not on a world, so it survives a map change (the manager does too).
- The plural text for a merged line (count above 1) is chosen by `resolveText` through the plural key of R10. Until R10's plural helper exists the line shows the single key; that is acceptable for the first test.
- The merge test uses the real clock (`FPlatformTime::Seconds`) on purpose: a notice is presentation, not a game timer (Doc02 19.4).
- Include `TimerManager.h`, `Engine/GameInstance.h`, `HAL/PlatformTime.h`.

### Step 6.4 — The refusal body and the notice events

Replace the empty `handleRefusalRequest` stub:

```cpp
void ULocalUIManager::handleRefusalRequest(FGameplayTag channel, const FS_UIShowRefusalMessage& message){
    showRefusal(message.reasonTag);
}
```

Now follow the **four notice events** (B17 3.8, 9). Each is a listener in `registerMessageListeners()` with the owner's payload, plus a small handler. **Read the owner's struct from the source.** The fields the spec lists:

| Message | Owner | Payload fields (spec) | Notice |
|---|---|---|---|
| `Save.Completed` | R13 | scope, player | `SaveSucceeded`, key `UI.Notice.SaveSucceeded` |
| `Save.Failed` | R13 | scope, player | `SaveFailed`, key `UI.Notice.SaveFailed` (never dropped) |
| `Inventory.GrantDropped` | R01 | player, item id, quantity | `ItemDidNotFit`, key `UI.Notice.ItemDidNotFit`; several together merge into one line with a count |
| `Progression.UnlockGranted` | R06 | (the unlock tag) | `Unlocked`, key `UI.Notice.Unlocked`; the "New Blueprint Learned" notification **ignores story tags** (R06 guide review) |
| `Save.WorldOlderThanCharacter` (PROPOSED) | R13 | none | `WorldOlderThanCharacter`, once at join |

`Save.Started` shows **nothing** (B17: no Save in progress line). Every other notification of earlier drafts (weapon broke, station ready, harvest popup, critical-meter warning) stays **hidden** unless the designer decides otherwise (B17 3.8, section 9): do not add listeners for them.

Delivery check (Doc02 19.2): `Inventory.GrantDropped` is "Server only, then local to the owning player" and `Save.*` is "Server, then local to the owning player": raise the notice **only** for the local owner's own events (compare the payload's player with the local player), so a listen-server host does not see a guest's notices.

### Checkpoint 6

- Compile.
- `Awaken.UI.Notice SaveFailed` then `Awaken.UI.Notice SaveSucceeded` (Step 14.2) while the first still shows: the failed line shows first, the succeeded line waits, each shows for `noticeSeconds`, and nothing overlaps.
- Send the same notice three times within the merge window: one line, count 3.
- Send nine different notices at once: the queue keeps at most `noticeQueueLength`, and a failed-save line is never the one dropped.
- A `UI.Request.ShowRefusal` message with a reason tag shows one line (the marker text until R10 exists).
- Report to the designer with the key list for R10.

---

## Phase 7 — The always-there HUD

**Goal:** the five HUD elements show in the bottom right, fed by their owners' messages, hideable by a setting, hidden while the pause menu or a scene is up. Nothing else is on the HUD all the time.

### Step 7.1 — The element widget base

`Public/UIFramework/HUDElementWidget.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "GameplayTagContainer.h"
#include "HUDElementWidget.generated.h"

UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UHUDElementWidget : public UCommonUserWidget{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly, Category="HUD")
    FGameplayTag elementTag;

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onNumbersChanged(float current, float maximum);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onTierChanged(int32 tier);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onArmorChanged(bool equipped, float wearFraction);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onPromptChanged(const FText& verbText, const FText& objectName, const FText& keyText, bool isHold);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onPromptCleared();

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onHoldStarted(float durationSeconds);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onHoldCancelled(const FText& reasonText);
};
```

The base declares **events only**; the designer's UMG draws the bar, the icon or the ring. One Blueprint child per element: `WBP_HUD_Health`, `WBP_HUD_Stamina`, `WBP_HUD_Hunger`, `WBP_HUD_Thirst`, `WBP_HUD_ExternalArmor`, and later `WBP_HUD_InteractionPrompt`. The `.cpp` file only needs the class to exist (an empty translation unit with `#include "UIFramework/HUDElementWidget.h"`).

The hold ring is **time-based** (a start time and a duration), not a per-frame value (Doc02 8: cosmetic progress is computed from a start time plus a duration): `onHoldStarted` hands over the duration, the widget animates itself, and `onHoldCancelled` resets it.

### Step 7.2 — The HUD root widget

It creates the elements from the `DA_HUDElement` assets, lives on the HUD layer for the session (B17 3.14), and never takes input focus.

`Public/UIFramework/HUDRootWidget.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "GameplayTagContainer.h"
#include "HUDRootWidget.generated.h"

class UPanelWidget;
class UHUDElementWidget;
class UDA_HUDElement;

UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UHUDRootWidget : public UCommonActivatableWidget{
    GENERATED_BODY()

public:
    void feedNumbers(const FGameplayTag& elementTag, float current, float maximum);
    void feedTier(const FGameplayTag& elementTag, int32 tier);
    void feedArmor(bool equipped, float wearFraction);
    void setElementActive(const FGameplayTag& elementTag, bool active);
    void setMeterOff(const FGameplayTag& meterTag, bool isOff);
    void setHiddenBySetting(bool hidden);
    void setHiddenByContext(bool hidden);
    UHUDElementWidget* findElement(const FGameplayTag& elementTag) const;

protected:
    virtual void NativeOnActivated() override;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UPanelWidget> elementPanel;

private:
    void buildElements();
    void refreshElement(const FGameplayTag& elementTag);
    void refreshAll();

    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UHUDElementWidget>> elements;

    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UDA_HUDElement>> definitions;

    TMap<FGameplayTag, bool> ruleStateByElement;
    TSet<FGameplayTag> metersOff;
    bool hiddenBySetting = false;
    bool hiddenByContext = false;
};
```

`Private/UIFramework/HUDRootWidget.cpp`

```cpp
#include "UIFramework/HUDRootWidget.h"
#include "UIFramework/HUDElementWidget.h"
#include "UIFramework/DA_HUDElement.h"
#include "UIFramework/AwakenUILog.h"
#include "Components/PanelWidget.h"
#include "Engine/AssetManager.h"

void UHUDRootWidget::NativeOnActivated(){
    Super::NativeOnActivated();
    if(elements.Num() == 0){
        buildElements();
    }
    refreshAll();
}

void UHUDRootWidget::buildElements(){
    if(elementPanel == nullptr){
        return;
    }

    UAssetManager& manager = UAssetManager::Get();
    TArray<FPrimaryAssetId> ids;
    manager.GetPrimaryAssetIdList(FPrimaryAssetType("UIHUDElement"), ids);

    TArray<UDA_HUDElement*> sorted;
    for(int32 index = 0; index < ids.Num(); index++){
        UDA_HUDElement* definition = Cast<UDA_HUDElement>(manager.GetPrimaryAssetPath(ids[index]).TryLoad());
        if(definition == nullptr){
            continue;
        }
        int32 insertAt = sorted.Num();
        for(int32 position = 0; position < sorted.Num(); position++){
            if(definition->priority < sorted[position]->priority){
                insertAt = position;
                break;
            }
        }
        sorted.Insert(definition, insertAt);
    }

    for(int32 index = 0; index < sorted.Num(); index++){
        UDA_HUDElement* definition = sorted[index];
        TSubclassOf<UHUDElementWidget> widgetClass = definition->widgetClass.LoadSynchronous();
        if(widgetClass == nullptr){
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] HUD element %s has no widget class"), *getUIRoleName(GetWorld()), *definition->elementTag.ToString());
            continue;
        }
        UHUDElementWidget* element = CreateWidget<UHUDElementWidget>(GetOwningPlayer(), widgetClass);
        if(element == nullptr){
            continue;
        }
        element->elementTag = definition->elementTag;
        elementPanel->AddChild(element);
        elements.Add(definition->elementTag, element);
        definitions.Add(definition->elementTag, definition);
        ruleStateByElement.Add(definition->elementTag, definition->visibilityRule == E_HUDVisibilityRule::WhileActive ? false : true);
        if(definition->visibilityRule == E_HUDVisibilityRule::WhenChanged){
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] HUD element %s uses WhenChanged, which is not implemented (all five launch elements use Always)"), *getUIRoleName(GetWorld()), *definition->elementTag.ToString());
        }
    }
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] HUD built with %d elements"), *getUIRoleName(GetWorld()), elements.Num());
}

UHUDElementWidget* UHUDRootWidget::findElement(const FGameplayTag& elementTag) const{
    const TObjectPtr<UHUDElementWidget>* found = elements.Find(elementTag);
    return (found != nullptr) ? found->Get() : nullptr;
}

void UHUDRootWidget::feedNumbers(const FGameplayTag& elementTag, float current, float maximum){
    UHUDElementWidget* element = findElement(elementTag);
    if(element == nullptr){
        return;
    }
    element->onNumbersChanged(current, maximum);

    const TObjectPtr<UDA_HUDElement>* definition = definitions.Find(elementTag);
    if(definition != nullptr && definition->Get()->visibilityRule == E_HUDVisibilityRule::WhenBelowFull){
        ruleStateByElement.Add(elementTag, current < maximum);
    }
    refreshElement(elementTag);
}

void UHUDRootWidget::feedTier(const FGameplayTag& elementTag, int32 tier){
    UHUDElementWidget* element = findElement(elementTag);
    if(element != nullptr){
        element->onTierChanged(tier);
    }
}

void UHUDRootWidget::feedArmor(bool equipped, float wearFraction){
    UHUDElementWidget* element = findElement(T_UI_HUD_ExternalArmor);
    if(element != nullptr){
        element->onArmorChanged(equipped, wearFraction);
    }
}

void UHUDRootWidget::setElementActive(const FGameplayTag& elementTag, bool active){
    ruleStateByElement.Add(elementTag, active);
    refreshElement(elementTag);
}

void UHUDRootWidget::setMeterOff(const FGameplayTag& meterTag, bool isOff){
    if(isOff){
        metersOff.Add(meterTag);
    }else{
        metersOff.Remove(meterTag);
    }
    refreshAll();
}

void UHUDRootWidget::setHiddenBySetting(bool hidden){
    hiddenBySetting = hidden;
    refreshAll();
}

void UHUDRootWidget::setHiddenByContext(bool hidden){
    hiddenByContext = hidden;
    SetVisibility(hidden ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
}

void UHUDRootWidget::refreshElement(const FGameplayTag& elementTag){
    UHUDElementWidget* element = findElement(elementTag);
    const TObjectPtr<UDA_HUDElement>* definition = definitions.Find(elementTag);
    if(element == nullptr || definition == nullptr){
        return;
    }

    bool show = true;
    if(definition->Get()->hiddenByHideHudSetting && hiddenBySetting){
        show = false;
    }
    if(definition->Get()->hideWhenMeterOffTag.IsValid() && metersOff.Contains(definition->Get()->hideWhenMeterOffTag)){
        show = false;
    }
    const bool* ruleState = ruleStateByElement.Find(elementTag);
    if(ruleState != nullptr && !*ruleState){
        show = false;
    }
    element->SetVisibility(show ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UHUDRootWidget::refreshAll(){
    for(const TPair<FGameplayTag, TObjectPtr<UHUDElementWidget>>& pair : elements){
        refreshElement(pair.Key);
    }
}
```

(The range-for loop at the end is the one place the file uses the engine's container iteration; its braces follow Doc02 20.4. `T_UI_HUD_ExternalArmor` needs `#include "UIFramework/02Tags/T_UIFramework.h"`.)

Rules this code gives (B17 3.4, 3.14): each element is data; the visibility rule is data (`Always`, `WhenBelowFull` and `WhileActive` are implemented; `WhenChanged` is **not used at launch** and logs a warning if a data asset picks it, a GUIDE CHOICE listed as D-7); `hiddenByHideHudSetting` and the Peaceful meter switch are data on the element.

**Blueprint:** create `WBP_HUDRoot` as a child of `UHUDRootWidget`. Put a vertical box named `elementPanel` anchored **bottom right** (designer-confirmed, Index A87). Set the root's visibility to *Self Hit Test Invisible* so it never takes the mouse.

### Step 7.3 — The five element data assets

Create five `DA_HUDElement` assets in `Content/UI/Data` (one per element) with these values. All use `Always` (designer-confirmed, Index A87, item 93).

| Asset | `elementTag` | `feedMessageTag` | `visibilityRule` | `hideWhenMeterOffTag` | `hiddenByHideHudSetting` |
|---|---|---|---|---|---|
| `DA_HUDElement_Health` | `UI.HUD.Health` | `Stats.HPChanged` | Always | none | yes |
| `DA_HUDElement_Stamina` | `UI.HUD.Stamina` | `Stats.StaminaChanged` | Always | none | yes |
| `DA_HUDElement_Hunger` | `UI.HUD.Hunger` | `Survival.Meter.TierChanged` | Always | the Hunger meter tag (Doc B03) | yes |
| `DA_HUDElement_Thirst` | `UI.HUD.Thirst` | `Survival.Meter.TierChanged` | Always | the Thirst meter tag (Doc B03) | yes |
| `DA_HUDElement_ExternalArmor` | `UI.HUD.ExternalArmor` | `Equipment.ArmorEquipped` (and `ArmorUnequipped`) | Always | none | yes |

Shows (B17 3.4): health = current out of the fixed 100; stamina = current and maximum; hunger and thirst = the meter **by tier**; external armor = the armor worn and its wear, **no clothes**. Nothing else is added: **no hotbar, no illness/fatigue/low-health icons, no blood indicator, no carry or ammo display, no boss bar, no damage numbers, no hit markers, no clock, no minimap** (B17 3.4, "Not shown at all").

The five element widgets and the five assets go in the `Primary Asset Types to Scan` of Step 2.7 (directory `/Game/UI/Data`).

### Step 7.4 — Show and hide rules

Add to the manager (`TWeakObjectPtr<UHUDRootWidget> hudRoot;`, forward declare the class):

```cpp
public:
    void showHud();
    void hideHudForContext(bool hidden);

void ULocalUIManager::showHud(){
    if(hudRoot.IsValid()){
        return;
    }
    const UDA_UIConfig* config = getConfig();
    if(config == nullptr){
        return;
    }
    TSubclassOf<UHUDRootWidget> hudClass = config->hudRootClass.LoadSynchronous();
    UCommonActivatableWidget* widget = pushToLayer(E_UILayer::Hud, hudClass);
    hudRoot = Cast<UHUDRootWidget>(widget);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] HUD shown"), *getRoleName());
}
```

Set `hudRootClass` in `DA_UIConfig` (already declared in Step 2.5) to `WBP_HUDRoot`.

When the HUD appears: on `GameFlow.ReadyForGameplay` (B06, local) **after** the cover has fully gone (`OnLoadingFinished`, B16: "HUD may start its first update"). On `GameFlow.ReadyForGameplay` also remove the Menu layer (Step 12.4).

When the HUD is hidden (the whole root, `setHiddenByContext`): while the **pause menu** is open (B17 3.5), while a **scene** plays (B17 3.9), and while the loading cover is up. Call it from `refreshTop()`:

```cpp
    if(hudRoot.IsValid()){
        hudRoot->setHiddenByContext(isPauseOpen() || sceneActive || loadingActive);
    }
```

The **Hide HUD setting** (B17 3.4: "the player can hide them in the game settings, a local setting kept per machine") is read through one function in the manager, `bool readHideHudSetting() const`, which returns false until the settings framework exists (Phase 13, Step 13.12 replaces it with a read of the local settings). The HUD calls `setHiddenBySetting(readHideHudSetting())` when it appears and again on `Settings.Changed` (Step 13.12). The setting hides **only these five elements**, not the prompt, overlays or chat.

For Hunger and Thirst, read once when the HUD appears whether the Peaceful options switched each meter off (Doc B13, stored in the world and carried by the Difficulty carrier, read as state): call `setMeterOff(meterTag, true)` for a switched-off meter. They are fixed before the server is created, so they do not change during a session; if the designer's Peaceful options can change later, also follow `Difficulty.Changed`.

### Step 7.5 — Feeding an element (worked example: health)

Every feed follows the same rule: **read the current state once when the HUD appears** (a client that joins late, a respawn or a reload has missed earlier messages), **then follow the message**. The message is raised on the owning player's machine only (R08 delivery), so no player check is needed for health and stamina.

In `UHUDRootWidget` add (header: the handler declaration and `TArray<FGameplayMessageListenerHandle> feedHandles;`; source: register in `NativeOnActivated`, unregister in a new `NativeOnDeactivated`):

```cpp
// registration, after buildElements()
UGameInstance* gameInstance = GetGameInstance();
UGameplayMessageSubsystem* router = (gameInstance != nullptr) ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
if(router != nullptr){
    feedHandles.Add(router->RegisterListener(T_Stats_HPChanged, this, &UHUDRootWidget::handleHealthChanged));
}

void UHUDRootWidget::handleHealthChanged(FGameplayTag channel, const FS_StatChangedMessage& message){
    feedNumbers(T_UI_HUD_Health, message.newValue, message.maxValue);
}
```

`FS_StatChangedMessage`, `T_Stats_HPChanged` and the field names `newValue`, `maxValue` are **illustrative**: Doc R08 lists the payload as `NewValue, MaxValue, SourceTag, PlayerId`; use the real struct, tag variable and field names from the R08 code. Then the initial read: call the Stats owner's public query for current and maximum health and pass it to `feedNumbers`.

The other four elements, same pattern:

| Element | Message(s) | Fields (spec) | Call |
|---|---|---|---|
| Stamina | `Stats.StaminaChanged` (R08) | NewValue, MaxValue, PlayerId | `feedNumbers(T_UI_HUD_Stamina, ...)` |
| Hunger / Thirst | `Survival.Meter.TierChanged` (B03) | MeterType, OldTier, NewTier | `feedTier(T_UI_HUD_Hunger or T_UI_HUD_Thirst, newTier)` chosen by `meterType` |
| External armor | `Equipment.ArmorEquipped` / `ArmorUnequipped` (R05) | StackIndex, ItemInstanceID | read the wear from the equipment query, then `feedArmor(equipped, wearFraction)` |

External armor shows the wear, which the message does not carry (only the stack index and the instance id): read the wear from Doc R05's query when the message arrives. The armor stack cap is 14 and the last stacked absorbs first (designer ruling); the HUD shows what the owner reports, it never works that out.

### Step 7.6 — A development feed

So the HUD is testable before the owners exist, each feed function (`feedNumbers`, `feedTier`, `feedArmor`, `setElementActive`) is public. The console commands of Step 14.2 call them directly (`Awaken.UI.Feed health 70 100`). Use it for the first on-screen check.

### Checkpoint 7

- Compile.
- Play: the HUD appears bottom right after the cover lifts. `Awaken.UI.Feed health 40 100`, `Awaken.UI.Feed stamina 10 100` move the bars. `Awaken.UI.Feed hunger 2` changes the tier.
- Open the test pause screen: the HUD hides; close it: the HUD returns.
- `Awaken.UI.Mode Scene` hides the HUD (once Step 5.7's scene flag is the real one, a real scene does too).
- With the setting stub changed to true, the five elements hide and nothing else does.
- Report with a screenshot of the HUD in the designer's own UMG.

---

## Phase 8 — Contextual HUD items

**Goal:** the interaction prompt, the names above other players, the chat box and the build feedback appear only when needed. Subtitles stay off.

### Step 8.1 — The interaction prompt

Rules (B17 3.4, 3.7, all designer-confirmed unless marked PROPOSED):
- One prompt at a time, for the one focused object. It follows `Interaction.FocusChanged` and disappears when focus is lost.
- It appears **only when the player can interact** (`blockedReason` empty). A refused object shows **no prompt**. If the player presses the key anyway, a short reason line appears for a moment (through `UI.Request.ShowRefusal`, Step 4.2).
- It shows the verb, the object name and the key, for example "Press E to interact, climb or take loot". Verb and object are **text keys** resolved by the UI; the key is the bound key, so a rebound key shows correctly. **On a gamepad it shows the button glyph of the current device** instead of a key name (Step 5.8, point 3).
- A hold shows a ring that fills over the hold duration (`Interaction.HoldStarted`) and resets on `Interaction.HoldCancelled`; the cancel reason may show briefly (PROPOSED).
- It hides while a screen is open and while a scene plays.

Steps:
1. Create `DA_HUDElement_InteractionPrompt`: tag `UI.HUD.InteractionPrompt`, rule **WhileActive**, feed `Interaction.FocusChanged`, `hiddenByHideHudSetting` **no**.
2. Create `WBP_HUD_InteractionPrompt` (child of `UHUDElementWidget`) implementing `onPromptChanged`, `onPromptCleared`, `onHoldStarted`, `onHoldCancelled`.
3. In `UHUDRootWidget` register `Interaction.FocusChanged`, `Interaction.HoldStarted`, `Interaction.HoldCancelled` (payloads from Doc B18; the prompt data is `S_InteractionPrompt`: verb text key, object name key, key, hold flag, hold progress, blocked reason).
4. In the focus handler:

```cpp
void UHUDRootWidget::handleFocusChanged(FGameplayTag channel, const FS_InteractionPromptMessage& message){
    UHUDElementWidget* element = findElement(T_UI_HUD_InteractionPrompt);
    if(element == nullptr){
        return;
    }

    const FS_InteractionPrompt& prompt = message.prompt;
    if(!message.hasFocus || prompt.blockedReason.IsValid()){
        setElementActive(T_UI_HUD_InteractionPrompt, false);
        element->onPromptCleared();
        return;
    }

    ULocalUIManager* manager = GetOwningLocalPlayer()->GetSubsystem<ULocalUIManager>();
    element->onPromptChanged(manager->resolveText(prompt.verbText), manager->resolveText(prompt.objectName), prompt.key.GetDisplayName(), prompt.isHold);
    setElementActive(T_UI_HUD_InteractionPrompt, !promptSuppressed);
}
```

`FS_InteractionPromptMessage`, `message.hasFocus` and `message.prompt` are **illustrative**: Doc B18 only fixes the fields of `S_InteractionPrompt` (VerbText, ObjectName, Key, bHold, HoldProgress, BlockedReason; the guide-style names are `verbText`, `objectName`, `key`, `isHold`, `holdProgress`, `blockedReason`). Read how B18's code sends focus and its loss, and adapt. `FKey::GetDisplayName()` is an engine call.

5. `promptSuppressed` (a bool on the root with `setPromptSuppressed(bool)`) is set by the manager from `refreshTop()`: true while **any Screen-stack screen is open or a scene plays**; it hides the prompt and the ring without touching other elements.

### Step 8.2 — Names above other players (co-op)

Rules: every **other** player's name shows above them within **50 m** (data, `nameVisibleDistanceCentimeters`) and hides beyond it; the name is the **platform name** written to the PlayerState at join (Doc B05); the player list is Doc B20's (`Session.PlayerJoined`, `PlayerLeft`, the engine's PlayerArray); there is **no name entry** widget; offline there are none.

This is local presentation with no replication. A **GUIDE CHOICE (PROPOSED)** way:
1. `WBP_PlayerNameTag` (a small widget showing text).
2. A tracker in the HUD root that exists only while other players exist: a **short, repeating low-rate timer** (a data value, for example 0.1 s; Doc02 5 allows short timers that run only while something is active) that, for each other player, projects the head position to the screen (`UGameplayStatics::ProjectWorldToScreen`), shows the tag when the distance is within `nameVisibleDistanceCentimeters` and the player is in front of the camera, and hides it otherwise. The timer is cleared when no other player remains.
3. Create and destroy tags on `Session.PlayerJoined` / `Session.PlayerLeft`.
4. The text is the PlayerState's player name, shown **as received** (one of the two allowed exceptions to "every text is a key", B17 3.1). When two names are identical, add the short identity suffix B20 describes.

If the designer prefers a widget component on each other character, that is an equal alternative; record the choice in Appendix F.

### Step 8.3 — The chat box (display only)

Rules (B17 3.4, 3.11; B20 3.13): a short chat box appears when a message arrives **or** when the player opens the chat, then **fades**; no muting for now; the message length and rate are data (checked on the host); offline there is **no chat**. Typing is a Screen-stack entry (Step 10.9); this box only shows messages.

1. `DA_HUDElement_ChatBox` (tag `UI.HUD.ChatBox`, rule **WhileActive**, `hiddenByHideHudSetting` no).
2. `WBP_HUD_ChatBox` with a scrolling list of lines (sender name, text), both shown **as received**.
3. The root listens to `Session.Chat.Message` (B20: sender, text; "server, then local on every machine"), appends the line, calls `setElementActive(T_UI_HUD_ChatBox, true)` and starts a timer of `chatBoxFadeSeconds`; the timer end calls `setElementActive(..., false)`. Opening the chat entry also activates the box.
4. Do not store a history for a late joiner (B20: none).

### Step 8.4 — Build feedback

Rules (B17 3.4, 3.10): shown **only in Build mode**: the red preview and its reason (`Building.Placement.Rejected`), the next requirement of a prebuilt blueprint (`GetBlueprintNextRequirement`, advances on `Building.Blueprint.StepAdvanced`), piece health (`Building.Piece.DurabilityChanged`) and the total materials for **unfinished blueprints** (`GetTotalRemainingMaterials`). There is **no snapping**. A Bagless player cannot enter Build mode, so none of this shows. The build menu itself is a screen (Step 10.7).

1. `DA_HUDElement_BuildFeedback` (`UI.HUD.BuildFeedback`, **WhileActive**).
2. The manager's `onInputModeChanged` activates it when the mode becomes `Build` and deactivates it otherwise.
3. Wire the Doc B01 messages when Doc B01 exists. Until then use `Awaken.UI.Feed` style dev feeds.

### Step 8.5 — Subtitles: do nothing yet

B17 3.4: subtitles are **on hold until the audio and dialogue update**. Create the tag `UI.HUD.Subtitles` (done in Step 2.3) and **no widget, no listener, no data asset**. Do not wire `Audio.Voice.Started` now.

### Checkpoint 8

- Compile.
- With a dev feed for the prompt (Step 14.2, `Awaken.UI.Prompt`): the prompt appears with verb, object and key; a blocked prompt shows nothing; the ring fills and resets.
- Open the test pause screen: the prompt hides.
- In a listen-server test with a second client: names appear above the other player within 50 m and hide beyond it; chat lines appear in the box and fade.
- Report with screenshots.

---

## Phase 9 — Player state on screen: Downed, Restrained, death, sleep, reconnect

**Goal:** the manager follows the local player's life state, closes the right screens when it changes, and shows the overlays of B17 3.9. The UI **follows** replicated state; it never decides it.

### Step 9.1 — Closing screens when the player is incapacitated

B17 3.2: when the player becomes **Downed, Restrained, Arriving (Doc B02 3.6) or dead**, every Screen-stack entry closes **except the pause menu and the screens opened from it** (Options, Difficulty, Server widget, Known blueprints; designer-confirmed Q3, Index A109 S7-F04, D4). An open **chat entry stays open** (designer-confirmed, D5). A refused open shows the same short refusal line (done by `openScreen` + `toggleByKey`, Steps 3.7 and 5.5).

Write the real body (replacing the Phase 3 stub) and `setIncapacitated`:

```cpp
void ULocalUIManager::setIncapacitated(bool active){
    if(incapacitated == active){
        return;
    }
    incapacitated = active;
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Incapacitated: %d"), *getRoleName(), active ? 1 : 0);
    if(active){
        closeScreensForIncapacitation();
    }
    refreshTop();
}

void ULocalUIManager::closeScreensForIncapacitation(){
    const UDA_UIScreenRegistry* registry = getRegistry();
    if(registry == nullptr){
        return;
    }

    bool pauseBelow = false;
    TArray<FGameplayTag> toClose;
    for(int32 index = 0; index < screenOrder.Num(); index++){
        const FGameplayTag tag = screenOrder[index];
        if(tag == T_UI_Screen_Pause){
            pauseBelow = true;
            continue;
        }
        const FS_UIScreenEntry* entry = registry->findScreen(tag);
        const bool keep = (entry != nullptr) && entry->allowedWhileIncapacitated && (pauseBelow || !entry->isPauseFamily);
        if(!keep){
            toClose.Add(tag);
        }
    }

    for(int32 index = 0; index < toClose.Num(); index++){
        closeScreen(toClose[index]);
    }
}
```

Meaning of the test: a screen stays if the registry allows it while incapacitated **and** (the pause menu is below it, **or** it is not a pause-family screen, such as the chat entry). Known blueprints opened from the bag has the pause menu **not** below it, so it closes with the bag.

**Where the flag comes from.** `setIncapacitated(true)` for `Downed`, `Restrained`, `Arriving` and `Dead` of `E_PlayerLifeState` (Doc B02 5: Healthy, Downed, Restrained, Arriving, Dead); `false` for `Healthy`. Follow the messages `Checkpoint.PlayerDowned`, `PlayerRevived`, `PlayerRestrained`, `EscapeCompleted`, `Checkpoint.RespawnResolved` (all "local on every machine, raised from replicated state", so **compare the payload's character with the local player's pawn** and ignore the others). B17 section 5 names **no message for Arriving**: read the state (`E_PlayerLifeState` replicates `COND_None`, B02) when the pawn is possessed and on each change. Doc B02 also grants the replicated loose tag `Player.State.Incapacitated` (PROPOSED name, in the Tag Registry, Doc B02 and R04 3.3) for Downed, Restrained and Arriving; a scene lock grants it too (Doc R03, R17). It does not cover Dead. It is a second state read for the same flag. Ask the Doc B02 owner for the local message or the state read; do not poll. Listed as Appendix D, D-10.

**Read the state once at attach.** A machine that reconnects while the player is Dead must show the death screen (designer-approved, Index A114, S7-Q1), and a joining client may start Downed. At the end of `attachToController`, read the local player's current life state and call the same handlers.

### Step 9.2 — A scene or a loading cover closes everything

B17 3.2: a **scene start or a loading cover** also closes the pause menu and its screens, **and** the open chat entry; the pause key and the menu are not read there. Screens closed by a scene are **not reopened** afterwards.

```cpp
void ULocalUIManager::closeAllScreensForScene(){
    TArray<FGameplayTag> toClose = screenOrder;
    for(int32 index = toClose.Num() - 1; index >= 0; index--){
        closeScreen(toClose[index]);
    }
}
```

Declare it. Call it from `handleSceneStarted` (Step 5.7) and from `setLoadingActive` when `active` is true (add the call to that setter). Overlay-layer entries are **not** closed here: only the Screen stack and Menu stack entries tracked in `screenOrder`. A Downed or Restrained overlay stays until its state ends.

### Step 9.3 — Downed overlay

B17 3.9: while Downed, an overlay shows the **bleed-out countdown**; a nearby teammate sees a marker and the same countdown so they can revive (PROPOSED). A Downed player cannot move (Doc B02). Downed only exists in co-op.

1. `WBP_DownedOverlay` (a child of `UCommonActivatableWidget`, so it can be a free-layer overlay) with a countdown text. Registry row `UI.Screen.DownedOverlay` (Step 4.1).
2. On `Checkpoint.PlayerDowned` for the **local** character: `openScreen(T_UI_Screen_DownedOverlay)`. On `PlayerRevived` or when the life state leaves Downed: `closeScreen`.
3. The countdown: ask Doc B02's `GetBleedOutTimeRemaining()` **once** when the overlay opens (and once more on a reconnect) and let the widget count down on its own with a UMG animation or a short widget timer. **No polling of the query** (Doc02 5; the bleed-out is a short real-time timer, Doc02 19.4). The text is a key (`UI.Downed.*`, PROPOSED).
4. Teammate marker: reuse the screen-position tracker of Step 8.2 for a **Downed teammate within range** and show the same countdown. The query backs the countdown "for both the Downed player and any nearby teammate" (B02).

### Step 9.4 — Restrained prompt

B17 3.9: an escape prompt: **hold the interact key** (a 3-second tuning value on the checkpoint's data). Nothing can hurt the player and the meters are frozen (that is Doc B02's job, not the UI's).

1. `WBP_RestrainedPrompt` (overlay, no input). Row `UI.Screen.RestrainedPrompt`.
2. Open on `Checkpoint.PlayerRestrained` for the local character; close on `EscapeCompleted`.
3. The hold ring reuses the interaction hold events (`Interaction.HoldStarted` with the escape duration, `HoldCancelled`) that Step 8.1 already forwards. The accessibility option "press once instead of holding" (B17 3.13) applies here too and is supported by the interaction framework (Doc B18 3.6).

### Step 9.5 — Death screen

B17 3.5, 3.9: on `Checkpoint.RespawnResolved` an overlay shows **where the player will wake and the way to continue**, or the **choice of a fresh start instead of respawning** (designer answer A47). It **takes input** (overlay with buttons; the death screen takes focus). In single player a death reload uses the loading cover (Doc B16).

1. `WBP_DeathScreen` as a child of `UScreenBaseWidget` with `backCloses = false`. Row `UI.Screen.DeathScreen` (layer Overlay, takes input).
2. Content comes from the payload (`DeadCharacter`, `S_DeathResolutionResult`): read its fields from Doc B02's code. The screen **asks** for the choice (Continue, or fresh start) by calling the Doc B02 function that takes it; B02 validates on the host.
3. It follows the **replicated Dead state**, so a machine that reconnects while Dead shows it too (Index A114): open it from the attach-time state read (Step 9.1) as well as from the message.
4. It closes when control returns (`E_PlayerLifeState` back to Healthy or the cover takes over).

### Step 9.6 — Sleep counter and the sleep fade

B17 3.9, as amended (S3-F05): while players are **only registered and waiting**, the screen shows the counter **n of N** and nothing else; the player keeps moving freely and the pause key still works. The **fade starts only when the group skip runs**.

1. `WBP_SleepCounter` (overlay, no input, row `UI.Screen.SleepCounter`). Listen to `Time.SleepWaitingForGroup` (`WaitingCount`, `RequiredCount`, local on every machine). Open the overlay when waiting starts, update the numbers, close it when the waiting set is empty or the skip starts. Example text "6/7" from a key with two arguments (R10).
2. `WBP_SleepFade` (a full-screen black widget with a fade animation, on the overlay layer, no input). On `Time.SkipStarted` (payload `FadeOutSeconds`, R12 3.7): start the fade-out over those seconds so the screen is dark when the clock jumps. On `Time.SkipEnded`: fade in.
3. Call `setSleepSkipActive(true)` on `Time.SkipStarted` and `false` on `Time.SkipEnded`. While it is true the **pause key is not read** (Step 5.5).
4. The skipped span is not shown as text unless the designer asks (B17 3.9).
5. Screen effects (blur, vignette, blood) are **not** drawn by this framework (Doc B04).
6. **Read the skip state once at attach.** A machine that joins or reconnects while the group skip runs has missed `Time.SkipStarted`. Read Doc R12's `IsGroupSleepSkipRunning()` (true on every machine from the moment the group is complete until `Time.SkipEnded`, R12 3.7) when the layout attaches and set `setSleepSkipActive` from it, so the pause key stays off. No fade is needed for that machine: a guest joining during a skip is held under the loading cover by the gate `Loading.Gate.SleepSkipDone` (B16, R12 3.7).

### Step 9.7 — Session overlays: reconnecting and host handover

1. **Reconnecting** (`UI.Screen.Reconnecting`, overlay, takes input): opens on `Session.Reconnecting` (payload: attempt number, local on the guest who lost connection). It shows the attempt number. After 2 to 3 failed tries (`Session.ReconnectFailed`, B20 3.8) it shows "connection failed" and **one button, Leave Server**, which calls `USessionSubsystem::LeaveSession()` (Doc B20) and returns to the Main Menu behind a `WorldToMenu` cover (B16). Closes on reconnect.
2. **Host handover confirmation** (`UI.Screen.HandoverConfirm`, overlay, takes input): opens on `Session.HandoverRequested`. **Accept** / **Decline** call `RespondToHandover(true/false)` (B20 3.10). The UI only asks.
3. Texts are keys. A button on an overlay uses the generic confirm overlay of Step 13.7 (see the next note).

> **REFERENCE POINT R2 (corrected in v3).** The Reference Project **designed** a generic confirm-or-discard dialog (a text, up to three buttons, an optional countdown and a default button) but **never built it**, so there is no code to port. B16 also calls for "the existing Common UI confirmation widget". Build the **one** generic confirm overlay of Step 13.7 (`UI.Screen.Confirm`, request `UI.Request.ShowConfirm`, answer `UI.Confirm.Answered`) and make `UI.Screen.StartAgainConfirm`, `SavesPendingPrompt` and `HandoverConfirm` **configurations of it** (a message key, the button keys, no timeout) instead of separate widgets. `Reconnecting` stays its own screen because it has a changing state and one button. The wording of the Reference Project's notes is the starting design; the rest is new, PROPOSED (D-32).

### Checkpoint 9

- Compile.
- `Awaken.UI.Life Downed`, `Restrained`, `Dead`, `Healthy` (Step 14.2) set the manager's incapacitated flag **and** drive the overlays: open the bag, then set `Downed`: the bag closes; the pause menu and its screens do not; an open chat entry stays.
- Set `Scene`: the pause menu closes, the HUD hides, and nothing reopens afterwards.
- Dev-send `Time.SleepWaitingForGroup` 3/5: the counter shows; dev-send `Time.SkipStarted` 2 s: the screen fades to black over 2 s; the pause key does nothing until `Time.SkipEnded`.
- Report with the Output Log.

---

## Phase 10 — The Screen-stack screens

**Goal:** each screen of B17 3.5 exists as a Blueprint child of `UScreenBaseWidget`, is registered (Step 4.1), opens and closes by the rules, and **asks** instead of deciding. Art is the designer's; content is owned by the framework named in each step.

Common rules for every screen below:
- Text is keys only. Numbers come from the owner. A refusal arrives as a reason tag and is shown through `showRefusal`.
- A screen never changes the world itself. A button calls the **owner's public function** (a command), which validates on the host (Doc02 19.6).
- No screen pauses the world (except the single-player pause menu).
- A screen whose object disappears closes (Step 10.6).

### Step 10.1 — Pause menu (`UI.Screen.Pause`)

Entries confirmed by the designer: **Continue, Start Again, Options, Exit Game, Exit Server** (B17 3.5, B20 3.12). The HUD is hidden while it is open. **There is no save button** (confirmed). In single player the world is paused (Step 5.6).

| Entry | Does |
|---|---|
| Continue | `requestClose` |
| Start Again | opens `UI.Screen.StartAgainConfirm` (Step 10.2) |
| Options | opens `UI.Screen.Options` (Phase 13) |
| Exit Game | closes the application. A host who does this ends the server like Exit Server (B20 3.12). If saves are still being written, show the prompt of Step 10.2 first |
| Exit Server | a guest leaves and returns to the Main Menu; the host ends the server for everyone (`Session.EndReason.HostQuit`); in single player the same entry returns to the Main Menu and **its label is data** (B20 3.12). Same pending-saves rule |

Also in co-op: one plain line, the key `UI.Coop.SaveNote` with the argument Minutes from the 15-minute data value (designer-approved, Index A98 and A100). The lobby widget shows the same line (Step 12.3).

**Open point for the designer (D-8).** The spec lists exactly five confirmed entries, yet three more screens are "reached from the pause menu": **Difficulty** (B17 3.5), **Known blueprints** (PROPOSED) and the host-only **Server widget** (PROPOSED, B20 3.12). Where those buttons sit (extra pause entries, or inside Options) is a layout decision for the designer. Build the five, add the three as clearly marked extra buttons, and ask.

A Downed or Restrained player may open **only** this menu and the screens inside it (Options, Difficulty, Server widget, Known blueprints). Start Again stays available while Downed (Index A110).

### Step 10.2 — Start Again, and "a save is still being written"

B17 3.15:
- **Confirmation first** (`UI.Screen.StartAgainConfirm`, overlay with buttons). It is **a confirmation because it destroys a character, or the whole server for the host**. For the host the text says every player's character is replaced and the world starts again; players who are away get a new character when they return. Guests get **no** separate warning (accepted limit, S7-F07): they see the loading cover.
- On confirm the UI **requests** the path owned by Doc B06 and Doc B20 3.12 (a new path, PROPOSED). **The UI writes no save and changes no file**: saved files stay as they were until the next manual save.
- **Pending saves:** if the host chooses Start Again, Exit Server, Exit Game or Change Host while save requests are pending, `UI.Screen.SavesPendingPrompt` says a save is still being written and offers **Cancel** or **Leave anyway** (designer-approved, ST-07). *Leave anyway* drops the waiting requests, never the write already running (Doc R13 3.11). The pending state is read from Doc R13's query, not guessed. **There is no warning about unsaved progress** (confirmed).
- Single player also asks for a confirmation (PROPOSED, XQ-S1-06).
- If the player is Downed or Restrained when they confirm, the old body is removed with the old character (Doc B02); the UI does nothing special.

### Step 10.3 — Difficulty menu (`UI.Screen.Difficulty`)

Host only can change it; **Peaceful is locked in both directions** (B13). A guest sees the current value **read-only** (PROPOSED). The label is the host's value read from the replicated Difficulty carrier (Doc B19 3.1), **not** from a host-side message. A change calls `RequestChangeDifficulty(newDifficulty)` on Doc B13's subsystem; B13 rejects Peaceful switches and any non-host. Show the owner's refusal tag as a line. Follow `Difficulty.Changed` (local on every machine) to refresh the label. Peaceful options are **not** changeable here (they are chosen before the server is created).

### Step 10.4 — Server widget in game (`UI.Screen.ServerInGame`, host only)

Invite (shows the link), Remove, Ban and Change Host. Guests do not see it (hostOnly in the registry; the pause menu also hides its button). Every button calls `USessionSubsystem` (`GetInviteLink`, `RemovePlayer`, `BanPlayer`, `RequestHostHandover`). When two players share a display name show the short identity suffix; the actions use the **identity**, never the name (B20 3.4, Index A105 Q-S1-01). The lobby widget (Step 12.3) is the same content before the server starts, without Change Host.

### Step 10.5 — Map (`UI.Screen.Map`)

B17 3.12: a **very simple local map** centred on the player. It shows where the player is and the **kind of ground around**: grass, mountain, lake, river, sea. **No markers, no routes, no other players, no compass, no minimap, no objective marker.** There are no tutorials.

- The map is an **item in the bag** (a permanent item like the Axe), so a Bagless player cannot open it (designer-approved, Index A98).
- PROPOSED conditions (B17 3.12): not while swimming; not while Downed, Restrained, in a dialogue, a scene or a loading cover (already covered by the manager); allowed in normal play, in build mode and while carrying.
- Data: a terrain-type layer of the world (the kind of ground at each point), owned by Doc B21 (Index A92, item 92b). The screen only **draws** what the query returns.
- Key: `IA_OpenMap` (M by default, rebindable data, Doc B18). Add the checks to `mapKeyPressed()` before `toggleByKey` (map in the bag via Doc R01's query, not swimming via Doc R07's state) and use the same refusal line.

### Step 10.6 — Container (`UI.Screen.Container`) and Station (`UI.Screen.Station`)

- **Container** opens on `Interaction.Container` (Doc B11) with the container's stable id in `subjectId`. It closes when the player closes it, goes **too far away** (PROPOSED), or the container is **destroyed or its area unloads** (designer-confirmed, S7-F04, D4). Content is Doc R01's. Some containers have no screen and give a quick take or store (Doc R01): those never send the open request. The same chest can be viewed by two players at once (B18).
- **Station** (processing, Doc B10) has no design yet in any document (review B10-04). PROPOSED: reuse the container screen with an input slot, an output slot and the job state. Implement it **last**, after the designer decides.
- Closing-on-distance and closing-on-destroy need a **message**, not a poll: Doc B18 3.7 releases the lock when the player moves out of range or the piece is destroyed; when that raises a local message, close the screen from it. If no such message exists, ask the Doc B18 owner (Appendix D, D-11).

### Step 10.7 — Build menu (`UI.Screen.BuildMenu`)

Opens when **entering Build mode**; closes when the player chooses a piece or leaves Build mode. It lists **only what the player has unlocked**, filtered by `Building.Category.*` and by unlocked blueprint tier, and never a piece the player cannot use (B17 3.10). A **Bagless** player cannot open it (short reason line). The data is Doc B01's; the unlock test is Doc R06's `IsUnlocked`.

### Step 10.8 — Dialogue (`UI.Screen.Dialogue`) and Known blueprints (`UI.Screen.KnownBlueprints`)

- **Dialogue** opens on the Talk hand-off (Doc R16 to R11) and closes on `Dialogue.Completed`. Input mode `Dialogue`: advance, choose and **Back only**; no item use. **Back closes it at any time**: make the screen's `NativeOnHandleBackAction` ask Doc R11 to end the conversation (not just close the widget), then close. The pause menu stays available. Nothing pauses (B17 3.1). While a dialogue is open the player is protected and cannot fight (Doc R11). Lines are `Dialogue.NodeReached` content (keys, R10).
- **Known blueprints and recipes** lists `GetAllUnlocked` of Doc R06 (read-only). Opened from the pause menu (stays when Downed) or from the bag (PROPOSED; closes with the bag).

### Step 10.9 — Chat entry (`UI.Screen.ChatEntry`)

B17 3.11, designer-confirmed: typing a message is a **Screen-stack entry opened by its own key** (`IA_Chat`), in **Menu mode**; closed by **Send** or **Back**. It is allowed in every state **except a scene and a loading cover**, including when Downed, Restrained or Arriving; it takes Menu mode even while a dialogue is open (already in `computeMode`). **Offline there is no chat** (the key is not read, add a check to `chatKeyPressed`). Send calls `USessionSubsystem::SendChat(text)` (B20 3.13: the host checks length and rate, both data). The text is the one other place (besides the platform name) shown **as typed**. The chat box on the HUD (Step 8.3) shows messages.

### Checkpoint 10

- Compile.
- Open and close each screen with its key or request. In a listen-server test, a guest does not see host-only entries.
- Check the rules: only the top closes with Back; the open key of a screen not on top does nothing; Downed keeps only the pause family and chat.
- Report with screenshots in the designer's UMG, and the open points D-8, D-11.

---

## Phase 11 — The bag screen (inventory and crafting) and where it can open

**Goal:** the bag screen, `CanOpenBag`, the two level volumes and the local-only presentation. This is the largest screen. **It depends on Docs R01 (items, bag) and R02 (crafting)**; build the structure and rules now and fill the data as those exist. Rules are in B17 3.6 (as amended in Index A115).

> **STOP 11** Before building the bag, confirm that Doc R01 and R02 exist in the source (item definitions, the bag inventory, `Crafting.*` messages). If they do not, build only Steps 11.2 to 11.4 now (they have no dependency) and leave 11.5 to 11.9 for later.

### Step 11.1 — What the bag is (rules to keep in mind)

- **One screen**, opened by the inventory key: the bag on the left, the crafting side on the right. One entry in the Screen stack. Never opens while Bagless.
- **Input mode: UI only** (registry mode `Menu`): no movement, look, hotbar, attack or interaction; the cursor is shown. **The world keeps running**, so the player can still be hurt, and a hit changes nothing but health (Doc R02 3.8).
- **Five pages** (Weapons, Tools, Consumables, Materials, Others), **no All page**. The page of an item comes from its `CategoryTag` through the mapping of Doc R01 3.1a. Switch pages by clicking a tab. Nothing scrolls inside a page, nothing needs sorting.
- **Fixed slots, 3D piles.** Every item has **one fixed slot** on its page and nothing moves. A slot shows its item as small low-poly 3D objects, one per unit, a pile that grows unit by unit up to the end of the stack layout (Doc R01 3.1a). Slots are always drawn, empty ones included, **with no silhouette**. The exact number shows **only on hover**; **no number is drawn beside a pile**. PROPOSED: at the per-type limit (data) the hover number changes colour. While items are staged, the bag shows the **available** quantity (held minus reserved, Doc R01 3.6).
- **Variants:** spoiled and fresh food share one slot (two piles, the spoiled one tinted; PROPOSED: the pocket split in two halves), and so do clean and unclean water. A weapon, armor or container type shows its copies as one pile (two spears show as two spears).
- **Hover card:** a weapon shows type, attack, attack speed, damage, armor penetration percent and durability; with several copies, each copy's durability and a mark on the copy used next. Armor shows protection and wear; clothes show protection and warmth. Hover buttons: assign to hotbar (existing), discard one stack, wear (clothes). **Display only.**
- **Armor and clothes** are shown on the **Others** page; clothes are worn from a hover button (the HUD still shows no clothes).
- **No dragging to reposition.** Dragging exists **only** from the bag into the crafting area; **Alt + click** also stages. One drag or Alt+click stages **one unit**; **Shift** stages the whole stack. **On a gamepad there is no drag:** a focused slot plus a button does the same as Alt+click (Step 11.8, PROPOSED, D-33).
- **Staged widget:** a separate panel (own frame and background) at the bottom of the crafting side, showing what is staged as small 3D piles in their own premade slots, organised by category; **only the staged items of the open page's category** show. PROPOSED: a small mark on every page tab that holds staged items. Clicking a staged item returns one unit, Shift+click the whole staged stack.
- **Crafting area:** a dashed empty drop zone; it does **not** show the result. The crafted item goes to its own slot in the bag. Empty state: a plus sign and the key `UI.Crafting.DropHere`.
- **Craft buttons** (a list instead of a recipe menu): green (nothing missing), red (something missing, an ingredient quantity or the station). An item type in the area that the recipe does not use does not matter: it stays staged and is not consumed (Doc R02, changed 2026-12-17: the white state was removed). **A second cue** (a check mark on green, a lock on red) so colour is not the only cue. Only green is pressable and crafts one recipe's worth. At most **15** entries (data); green always listed, red fills the rest; the list scrolls if the greens alone exceed the cap; order: green, then red with the fewest missing first; a locked blueprint is never listed; a station recipe is red away from the station.
- **Recipe hover card:** the result's name and its ingredient icons with count badges; for red the missing ingredients are highlighted. PROPOSED: the card names the category of the missing item; the station line uses `UI.Crafting.NeedsStation`.
- **Crafting session:** exists only from the first staged ingredient until the bag closes; **closing returns every staged item** (Doc R02 3.8). The screen shows the result on `Crafting.ItemCrafted`.
- **Local presentation only.** Opening the bag is **not replicated**: no state, no montage, no network message. Other players see the character as it was. The held item is hidden locally while the bag is open, and the server still treats the player as holding it.

All numbers (15 entries, the pile layouts) are data. The screen **never calculates** a limit, a cost or whether a recipe can be made: the colour comes from Doc R02's answer (Doc R02 3.4, 3.5), not from the widget.

### Step 11.2 — `CanOpenBag`

`Public/UIFramework/BagOpenCheck.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTagContainer.h"
#include "BagOpenCheck.generated.h"

class ACharacter;

UCLASS()
class THEAWAKEN_API UBagOpenCheck : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category="UI|Bag")
    static bool canOpenBag(ACharacter* character, bool fromStation, FGameplayTag& refusalReason);
};
```

Add to `DA_UIConfig` (all **PROPOSED starting values, tuned later**; the spec says the distances, the depth and the state list are data): `TArray<float> bagWaterProbeForwardCentimeters = {0, 60, 120}`, `float bagDropAheadDistanceCentimeters = 120`, `float bagDropDepthCentimeters = 200`, and the list of blocked locomotion states.

`Private/UIFramework/BagOpenCheck.cpp` follows the order of B17 3.6. It runs **once, at the key press, before any animation**; because the player cannot move while the bag is open there is **no continuous check**.

```cpp
#include "UIFramework/BagOpenCheck.h"
#include "UIFramework/AwakenUILog.h"
#include "UIFramework/AwakenUISettings.h"
#include "UIFramework/DA_UIConfig.h"
#include "UIFramework/BagBlockVolume.h"
#include "UIFramework/BagAllowVolume.h"
#include "UIFramework/02Tags/T_UIFramework.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"

static bool ownerIsBagless(ACharacter* character){
    UE_LOG(LogAwakenUI, Warning, TEXT("[%s] canOpenBag: Bagless query not wired yet (Doc R01 HasBag)"), *getUIRoleName(character->GetWorld()));
    return false;
}

static bool ownerIsCarryingHeavy(ACharacter* character){
    UE_LOG(LogAwakenUI, Warning, TEXT("[%s] canOpenBag: carry query not wired yet (Doc B07)"), *getUIRoleName(character->GetWorld()));
    return false;
}

static bool ownerIsInBlockedState(ACharacter* character){
    UE_LOG(LogAwakenUI, Warning, TEXT("[%s] canOpenBag: locomotion state query not wired yet (Doc R07)"), *getUIRoleName(character->GetWorld()));
    return false;
}

static bool ownerIsWaterAt(UWorld* world, const FVector& location){
    UE_LOG(LogAwakenUI, Warning, TEXT("[%s] canOpenBag: IsLocationInWater not wired yet (Doc B21)"), *getUIRoleName(world));
    return false;
}

static bool ownerIsDropAhead(ACharacter* character){
    UE_LOG(LogAwakenUI, Warning, TEXT("[%s] canOpenBag: IsDropAhead not wired yet (Doc R07, PROPOSED)"), *getUIRoleName(character->GetWorld()));
    return false;
}

bool UBagOpenCheck::canOpenBag(ACharacter* character, bool fromStation, FGameplayTag& refusalReason){
    refusalReason = FGameplayTag();
    if(character == nullptr){
        return false;
    }

    const UDA_UIConfig* config = GetDefault<UAwakenUISettings>()->config.LoadSynchronous();
    UWorld* world = character->GetWorld();

    if(ownerIsBagless(character)){
        refusalReason = FGameplayTag::RequestGameplayTag(FName("Interaction.FailReason.Bagless"), false);
        return false;
    }

    if(ownerIsCarryingHeavy(character)){
        refusalReason = FGameplayTag::RequestGameplayTag(FName("Interaction.FailReason.HandsFull"), false);
        return false;
    }

    if(fromStation){
        return true;
    }

    const FVector location = character->GetActorLocation();
    const FVector forward = character->GetActorForwardVector();

    bool automaticBlock = ownerIsInBlockedState(character) || ownerIsDropAhead(character);
    if(!automaticBlock && config != nullptr){
        for(int32 index = 0; index < config->bagWaterProbeForwardCentimeters.Num(); index++){
            const FVector probe = location + forward * config->bagWaterProbeForwardCentimeters[index];
            if(ownerIsWaterAt(world, probe)){
                automaticBlock = true;
                break;
            }
        }
    }

    bool insideAllow = false;
    bool insideBlock = false;
    TArray<AActor*> volumes;
    UGameplayStatics::GetAllActorsOfClass(world, ABagAllowVolume::StaticClass(), volumes);
    for(int32 index = 0; index < volumes.Num(); index++){
        if(Cast<ABagAllowVolume>(volumes[index])->EncompassesPoint(location)){
            insideAllow = true;
        }
    }
    volumes.Reset();
    UGameplayStatics::GetAllActorsOfClass(world, ABagBlockVolume::StaticClass(), volumes);
    for(int32 index = 0; index < volumes.Num(); index++){
        if(Cast<ABagBlockVolume>(volumes[index])->EncompassesPoint(location)){
            insideBlock = true;
        }
    }

    if(insideAllow){
        automaticBlock = false;
    }
    if(insideBlock || automaticBlock){
        refusalReason = T_Inventory_FailReason_CannotOpenHere;
        return false;
    }
    return true;
}
```

The five `ownerIs...` helpers are **deliberate stubs**: each returns the safe default and logs a warning until you replace its body with the owner's real query (R01 `HasBag`, B07's carry state, R07's `E_LocomotionState` list from the data plus "airborne jump", B21's `IsLocationInWater`, R07's `IsDropAhead`). Replace them one by one; the Output Log tells you which are still stubs.

Notes:
- Refusal reasons: a **Bagless** player gets `Interaction.FailReason.Bagless` (already in the Tag Registry, owner R13, PROPOSED; Doc R10 needs a row for it in `DT_ReasonText` and a key such as `Reason.Interaction.Bagless`, because R10 3.9 lists none). A **blocked place** uses `Inventory.FailReason.CannotOpenHere` (text key `Reason.Inventory.CannotOpenHere`, the wording is the designer's): "You can't open your bag here" is the wrong line for a player who has no bag. A heavy item uses the **existing** `Interaction.FailReason.HandsFull`. For Downed or Restrained, `openScreen` already returns `NotAllowedInState`. Whether Bagless and blocked place should be one tag is open (Appendix D, D-9); B17 only says "a short reason, not a silent nothing".
- This is a **client-side convenience, not a server security rule**: opening is local, a cheater gains nothing (B17 3.6, S12b-D10).
- `AVolume::EncompassesPoint` is an engine call; confirm it in 5.8. Looking up all volumes once per key press is fine because the check runs once per press, not per frame.

### Step 11.3 — The two level volumes

PROPOSED names (B17 4). Level content, **not saved**, placed like the climbable surfaces of Doc R07 3.7. Whether both kinds are needed is settled when the first level is built (B17 3.6).

`Public/UIFramework/BagBlockVolume.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "BagBlockVolume.generated.h"

UCLASS()
class THEAWAKEN_API ABagBlockVolume : public AVolume{
    GENERATED_BODY()
};
```

`BagAllowVolume.h` is identical with `ABagAllowVolume`. Each `.cpp` contains only its `#include`. Neither volume replicates and neither holds state.

### Step 11.4 — Wire the key

In `ULocalUIManager::bagKeyPressed()` run the check **before** `toggleByKey` when the bag is being **opened**:

```cpp
void ULocalUIManager::bagKeyPressed(){
    if(loadingActive || sceneActive){
        return;
    }
    if(isScreenOpen(T_UI_Screen_Bag)){
        toggleByKey(T_UI_Screen_Bag);
        return;
    }

    ULocalPlayer* localPlayer = GetLocalPlayer();
    APlayerController* controller = (localPlayer != nullptr) ? localPlayer->GetPlayerController(localPlayer->GetWorld()) : nullptr;
    ACharacter* character = (controller != nullptr) ? controller->GetCharacter() : nullptr;
    FGameplayTag reason;
    if(!UBagOpenCheck::canOpenBag(character, false, reason)){
        showRefusal(reason);
        return;
    }
    toggleByKey(T_UI_Screen_Bag);
}
```

No animation plays and nothing opens when blocked; the player gets the short message and a sound (the sound is Doc R09's through the refusal; the UI only shows the line). **A crafting station** opens the bag by sending `UI.Request.OpenScreen` with `UI.Screen.Bag`; that path calls `canOpenBag(character, true, reason)` so **only the place checks are skipped**: a Bagless player, or one carrying a heavy item, still cannot open it. Add that branch to `handleOpenRequest` for the bag tag. Include `UIFramework/BagOpenCheck.h` and `GameFramework/Character.h` in `LocalUIManager.cpp`.

The open animation and camera pose are Doc B04 and Doc R07 3.13 (local montage, never replicated). **Do not** start any montage from this framework.

### Step 11.5 — The bag widget structure

Create (all Blueprint children of `UScreenBaseWidget` or `UCommonUserWidget`):

| Widget | Job |
|---|---|
| `WBP_Bag` (screen, `UI.Screen.Bag`, mode `Menu`, `closeAction` = the open-bag action) | The frame: the page tabs, the bag side, the crafting side |
| `WBP_BagPageTab` | One tab (name key `UI.Inventory.Page.*`), a staged-items mark |
| `WBP_BagSlot` | One fixed slot: the 3D pile, the hover card, the hover buttons |
| `WBP_StagedPanel` | The separate staging widget |
| `WBP_CraftButtonList`, `WBP_CraftButton` | The list of craft buttons with the colour and the second cue |
| `WBP_RecipeHoverCard` | The recipe card |
| `WBP_ItemHoverCard` | The item card |

Data flow: **read** the bag's contents from Doc R01's inventory query, **follow** `Hotbar.Changed`, `Crafting.SessionOpened`, `SessionClosed`, `ItemCrafted` (and R01's inventory change message), and **send requests** (assign to hotbar, discard stack, wear, stage one, stage stack, unstage, craft) to R01 and R02. Every one is validated on the host. A refused request returns a reason tag shown as a line (for example `Reason.Interaction.BagFull`).

### Step 11.6 — 3D piles (implementation hint, PROPOSED)

The cost of a menu with many 3D objects is mostly the number of separate draws. B17's hint: draw **all slots of the open page in one shared 3D scene** and show **one live, rotating model** only for the slot under the pointer. If the performance test shows live 3D is too heavy, the **same slots show pictures made from the same models**. This is a **measured task**, not a test with a pass mark (Doc B22 3.7): record the frame time of opening the bag with a full page on the test machine (8 GB video memory, 16 GB memory, RTX 3060-class). Keep the pile **layout** as data: unit *n* of a pile is always at the same place and rotation, adding a unit moves no other unit, and a count above the layout length shows a full pile (Doc R01 3.1a).

> **REFERENCE POINT R1/R2** If the Reference Project has an inventory or option screen that draws 3D previews, a render-target preview or a pooled scene capture, read it before building your own.

### Step 11.7 — Page loading

First open may hitch because of `LoadSynchronous` (Step 3.7). If the bag opens with a visible hitch, switch the registry load to an **async** load: request the widget class with the Asset Manager's streamable manager when the bag key is pressed, and push when ready. Release the class when the screen closes (B17 3.14: widgets are loaded when first opened and released when closed).

### Step 11.8 — Gamepad crafting and the bag (new in v3, PROPOSED, D-33)

The bag and the crafting side must work **with a gamepad alone** (designer's decision). The designer chose **focus-based navigation, not a virtual cursor**: the focus moves from slot to slot with the D-pad or left stick, and a button does what Alt+click does with a mouse. Doc R02 3.3 and B17 3.3 already have a way to stage that is not a drag (Alt+click for one unit, Shift for the whole stack), and B17 says a gamepad would need "a second way to stage"; this is that second way, so no new rule is invented.

| Action | Mouse and keyboard (unchanged) | Gamepad (PROPOSED) |
|---|---|---|
| Move over the slots, the staged panel and the craft buttons | pointer | D-pad or left stick moves the focus |
| Stage one unit | drag to the crafting area, or Alt+click | focus the slot, press **X** (Square) |
| Stage the whole stack | Shift+drag or Shift+click | hold the **modifier** (left trigger), press **X** |
| Return one staged unit | click the staged item | focus the staged item, press **X** |
| Return the whole staged stack | Shift+click the staged item | modifier + **X** on the staged item |
| Craft | click a green button | focus a green button, **A** |
| Page left and right | click a tab | **LB** and **RB** |
| Hover card | pointer over a slot | the card shows for the **focused** slot |
| Hover buttons (assign to hotbar, discard stack, wear) | click the button | **A** on a focused slot opens its action row; **B** closes the row |
| Close the bag | the open key or Back | the bag button again, or **B** |

The widget raises the **same requests** as the mouse (stage one, stage stack, unstage, craft, Step 11.5): the host validates and Doc R01 and R02 behave exactly as before. A mouse drag still works. The modifier and the page buttons are **PROPOSED**; the designer may move them, and they are data of the input setup (not hard-coded in the widget).

**Changes owned by other documents (go in the v2 to v3 change report, the owners approve):**
- **Doc B17 3.3** (line that says a gamepad would need a second way to stage) is replaced by the table above.
- **Doc R02 3.3** gets one added sentence: "On a gamepad, a focused item plus a button stages one unit and the modifier plus the button stages the whole stack."

### Checkpoint 11

- Compile.
- With the five `ownerIs...` stubs replaced where the owner exists: the bag key is **refused with no animation and the message shown** in each blocked state, with water at the feet or ahead, with a drop ahead, and inside a block box; it is **allowed inside an allow box that overlaps an automatic block**; and opening through a crafting station skips **only** the place checks.
- While the bag is open: no movement, look, hotbar, attack or interact reach the world, the cursor is visible, and an enemy can still hit the player.
- Opening and closing the bag sends **no replicated state and no network message**; a remote client sees no change in the character.
- With a gamepad only (no mouse): move the focus over the slots, stage one unit and a whole stack, return both, craft a green recipe and close the bag, with the hover card following the focus.
- Report with screenshots, the measured open time, and which `ownerIs...` helpers are still stubs.

---

## Phase 12 — The Menu layer, the loading cover and the HUD hand-over

**Goal:** the Main Menu flow works on the Menu layer, the Loading layer takes the cover, and on `GameFlow.ReadyForGameplay` the Menu layer goes away and the HUD appears.

### Step 12.1 — The Loading layer

Doc B16 owns the cover and its gates. The UI gives it the **top-most layer** (`E_UILayer::Loading`) and nothing more. Doc B16 only says that the cover is a Common UI widget on its own top-most layer; it does not say how the widget gets there. This guide proposes (**GUIDE CHOICE, PROPOSED**, D-23) that `ULoadingScreenSubsystem` pushes its widget with `ULocalUIManager::pushToLayer(E_UILayer::Loading, ...)`. Because **Common UI widgets are destroyed when the map changes** (Doc B06 3.2), the cover is created again after the engine post-load-map event and the engine hand-off (the MoviePlayer bridge, B16 3.7) covers the gap; that is B16's work. The UI's part:
- Call `setLoadingActive(true)` when the cover shows and `false` after `OnLoadingFinished` (B16, a local event after the cover is fully gone). This gives the `Loading` input mode and closes every screen (Step 9.2).
- The layout is attached again to the new controller (Step 3.6), so the Loading layer exists in the new world before B16 asks for it.
- A failed load shows **one dialogue** (the existing confirmation widget) with **Try Again** and **Return To Main Menu** (B16 3.6). The UI hosts it; the choices call B16.

### Step 12.2 — Main Menu and slot selection

- **Main Menu** (`UI.Screen.MainMenu`) opens on boot (`Loading.Reason.BootToMenu`), closes on Start, Continue or Join. Content is Doc B06's. The designer already has **finished** designs for the slot selection screen; reuse them.
- **Slot selection** (`UI.Screen.SlotSelection`): picking a slot calls `SelectSaveSlot` (Doc B06); committing is a later step. **A slot never saved has no files and shows the text key `UI.SlotList.NeverSaved` ("New, not saved")**; Continue on it starts the opening state. **New Game is offered only on an empty slot**; an occupied slot offers **Delete Slot** with a confirmation that names the slot, then New Game (B06 3.4, S1-F06). When the latest save could not be read and the previous save was loaded, the **loading cover** shows a one-time notice, **not** the notice line (PROPOSED, S1-F10). A slot that cannot be loaded offers **try again, delete this slot (with confirmation) or start a new game in this slot** (ST-08).
- The designer's existing widgets (slot selection, loading, confirmation) are **not in the package**; B17 assumes they can be reused where it says so and replaces nothing. Ask for them (Step 0.2 and the Reference request).

### Step 12.3 — New game, join and host, join failed, lobby

- **New game setup** (`UI.Screen.NewGameSetup`): New Game, choose the mode (offline or co-op) and the difficulty, then Start Server. Co-op adds visibility (Open, Locked for friends only, Hidden for link only), an optional password and the player limit (8). **Difficulty and the Peaceful options come from Doc B13; the Peaceful options are chosen here, before the server is created.**
- **Join and host** (`UI.Screen.JoinAndHost`): a list of open servers, an invitation link and a password prompt. **No name entry**: the platform name is used (Doc B05).
- **Join failed** (`UI.Screen.JoinFailed`, Menu layer): opens on `Session.PeerJoinRejected` (payload PeerId and FailReasonTag, on the joining machine). It shows the reason through `DT_ReasonText`: ownership unverified, version mismatch (a **different build number or content hash**, mods included), timeout, SessionFull, WrongPassword, Banned, NotFriend. Dismiss closes.
- **Server lobby before start** (`UI.Screen.ServerLobby`, host): Invite (shows the link), the players who joined, Remove and Ban, then Start Server. It shows the co-op line `UI.Coop.SaveNote` (Step 10.1).
- Every text is a key; every button calls Doc B05 or B20.

### Step 12.4 — Hand-over on `GameFlow.ReadyForGameplay`

On `GameFlow.ReadyForGameplay` (B06, local on every machine) **after** the cover is gone (`OnLoadingFinished`):

1. Close every Menu-layer screen and any Options screen opened from the menu (`closeScreen` each tag in the Menu set).
2. Call `showHud()` (Step 7.4), then set the Hide HUD setting and the Peaceful meter-off flags.
3. Apply the input mode (`refreshTop()` does it).
4. Release the **Menu-only art**: reference it only from the Menu layer, so it is released on the transition (Doc B06 3.7, B17 3.14). Use a streamable handle per Menu screen and release it in `closeScreen` for Menu-layer tags.

The HUD lives for the session and goes away on quit to the menu or on reload (B17 3.5). On `GameFlow.LoadStarted` with `isReload` or a quit to the menu, remove the HUD root and clear `hudRoot`.

### Checkpoint 12

- Compile.
- Boot into the Main Menu: the menu shows, the cursor is visible, the input mode is `Menu`.
- Start a new game: the cover shows, the menu closes, the HUD appears after the cover lifts, input returns to `Gameplay`.
- Quit to the menu and start again: the layout re-attaches and the HUD appears again.
- Report with the Output Log.

---

## Phase 13 — The settings (built from the Reference Project, ported to The Awaken)

**Goal:** the Options screen is reached from the pause menu and the Main Menu; every setting (Graphics, Display, Audio, Controls, Language, comfort and gamepad values) works at launch, is **local**, saves to one local file (Controls to the engine's own input-settings file), and tells the other frameworks through `Settings.Changed`.

**What changed in v3.** In v1 and v2 this phase only reached the settings, because B17 3.13 says the Options screen is built outside the framework. The designer supplied the Reference Project's settings (Blueprint dumps of Graphics, Audio and Controls, the settings C++ class, the Graphics Options design notes, the Display Options design notes and the documentation) and decided that **every setting ships at launch**. The settings code therefore lives in The Awaken and this phase builds it. B17 3.13 still holds for everything it fixes (local, never saved with a world or character, never replicated, never changes a gameplay result). The Appendix D rows D-24 to D-36 list what this changes in B17 and in neighbouring documents; they go to the designer as a change report.

**What changed in v3.1 (read this before Steps 13.3 to 13.5).** v3 kept the Reference Project's *ideas* but rewrote its *code and widgets*: a data-driven option table, C++ widget classes for the rows, index-based rows. The designer pointed out that the Reference Project's Blueprints and the settings class (above all the DLSS, Streamline frame generation, NIS and FSR code, which took days of reading NVIDIA's and AMD's documentation to get right) are **proven and must not be re-researched or reinvented**. v3.1 therefore:
- **ports `ProjectGameUserSettings.cpp` line by line** (Steps 13.4 and 13.5; every console variable, mapping table, call order and research comment kept);
- **keeps the Reference Project's Blueprint panels** and writes down their exact wiring, node by node, from the decompiled graphs (Steps 13.15 to 13.21);
- keeps the two data tables the Reference Project already had (`DT_GraphicsOptions`, `DT_GraphicsPresets`) with their real values (Step 13.3);
- removes v3's C++ widget classes, `DT_SettingsOptions`, upscaler data tables and index-based rows (D-34).
Only what the Awaken's rules force is changed, and each change is marked `AWAKEN` or "Awaken change" at the place it happens (text keys instead of enum names, volumes in the settings class, no Account tab, `Settings.Changed`, Keep or Discard, gamepad focus).

> **What the Reference Project really contains (read before porting).** The Graphics settings class, the benchmark and the preset table were built and compiled; the Graphics panel was built and its graphs are in Steps 13.15 and 13.16 (Appendix E.3 lists what was and was not verified). **Display Options (screen mode, resolution, monitor, HDR, brightness, saturation, contrast) and the confirm-or-discard dialog were designed but never built**, and the Monitor Select C++ was never tested. The Controls panel exists as Blueprints only, and the audio volume code and the output-device list callback were not supplied. For those parts this phase is a **new, PROPOSED design that uses the Reference Project's notes**, not a port of working code. Each step says which it is.

> **STOP 13 — ASK THE DESIGNER (Reference Project notice, rule A).** If the agent does not have the Reference Project's settings material and C++ (R1, R2) for this phase, ask for it **now**. Do not design the settings screens from scratch.

### Step 13.1 — What B17 requires of settings (the fixed part)

These come from B17 3.13, 3.4 and the confirmed decisions, and do **not** change with the Reference Project:

- The Options screen is reachable from the **pause menu and the Main Menu**.
- Settings are **local to the machine**: never saved with a world or a character, **never replicated**, never sent to the host, and they **never change a gameplay result**.
- They are a **separate local file** that is not a save slot and is not touched by saving, loading or a fresh character. The Controls part is kept by the engine's own input-settings file (Step 13.9), also local and also not a save slot.
- `Settings.Changed` (a local message, no payload, D-3) tells the others to read a new value: **Doc R09** reads the volumes, **Doc R10** the language, **Doc B21** the graphics quality, **Doc B04** the comfort scales and the gamepad look values.
- The lower limit of the **screen effect intensity** setting is a data value **above zero** (`screenEffectIntensityMinimum` in `DA_UIConfig`), because these effects are the only warning for illness, tiredness and low health (designer-confirmed, S7-F27, D12). **Camera shake and head bob scale may be set to zero.**
- **Hold actions** (Save, Sleep, Escape, Harvest) have an accessibility option: press once instead of holding (confirmed). The interaction framework (Doc B18 3.6) must support it; this phase stores the value.
- **Hide HUD** hides the five HUD elements (Step 7.4).
- **Language** uses `SetCulture` (Doc R10) and takes effect with no restart.
- **Draw distance** is a graphics option and is **visual only**; the streaming and simulation range is **never** a setting (D1).
- All input goes through Enhanced Input (D7), so rebinding is a setting. **A gamepad is supported at launch** (designer's decision for v3; it replaces "no gamepad at launch", see D-24). The controls are explained **in the settings only**: there are no tutorials.

### Step 13.2 — Decisions this phase is built on (designer-confirmed in the review of v2)

| # | Decision | Where it is built |
|---|---|---|
| 1 | Everything the Reference Project had ships at launch: the DLSS, Streamline frame generation and NIS upscalers (and FSR), the benchmark, audio output device selection. There is no "settings update after launch" | 13.4, 13.5, 13.8 |
| 2 | One settings class holds Graphics, Display, audio volumes, comfort and gamepad values in one local file. The audio volumes are **owned by that class; Doc R09 applies them** | 13.4, 13.8 |
| 3 | Rows apply **immediately** (no Apply button). Only **Screen Mode, Resolution, Monitor and HDR** apply and then ask Keep or Discard (a confirm-or-discard overlay with a 10 second default timeout, reverting on Discard or timeout) | 13.6, 13.7, 13.19 |
| 4 | Controls is its own subsystem on **Enhanced Input user settings**; the settings class does not manage key mappings. Controls therefore has a second local file | 13.9, 13.20 |
| 5 | **Pause and UI Back are fixed** (Escape; Start and B or Circle on a gamepad) and never appear in the Controls tab. A key already used by a fixed action cannot be given to another action | 13.9 |
| 6 | **Gamepad is supported at launch** (and is the base for console later). Gamepad-only settings: stick deadzone, look sensitivity, invert Y, vibration | 13.9, 13.10, Step 5.8 |
| 7 | Sliders **apply live** while dragged and **save on release** | 13.18, 13.19 |
| 8 | Every row label and every choice text is a **text key**, never an enum name or a plain text | 13.3, 13.15, 13.16 |
| 9 | The Account tab is **dropped** | 13.17 |
| 10 | Display extras (Brightness, Saturation, Contrast, HDR) are **designed here** (PROPOSED) because the Reference Project never built them | 13.6, 13.19 |
| 11 (v3.1) | The Reference Project's proven code and Blueprints are **kept as built** (ported, not redesigned); only Awaken-forced changes are made and each is marked | 13.3 to 13.5, 13.15 to 13.21 |

### Step 13.3 — Folder, types and data

**GUIDE CHOICE (PROPOSED), D-26:** the settings code is its own framework folder, because B17 3.13 says it is built outside the UI framework, but it is part of this guide and uses the same Doc02 20.3 layout.

> **v3.1 — how this step differs from v3.** v3 turned the Reference Project's hard-coded setters into a data-driven table (`DT_SettingsOptions`, `FS_UpscalerDefinition`, a cvar list per choice). That removed the exact code the designer spent days researching (DLSS, Streamline frame generation, NIS and FSR). **v3.1 reverses it (D-34): the apply code is the Reference Project's own, line by line, in C++** (Step 13.5). Only what the Reference Project already kept in data stays in data: the option list (`DT_GraphicsOptions`) and the preset table (`DT_GraphicsPresets`). Nothing the Reference Project hard-coded in C++ is moved to data, so there is nothing to re-research and nothing to re-test.

```
Source/TheAwaken/Public/SettingsFramework/
    00Enums/E_SettingsFramework.h
    01Structs/S_SettingsFramework.h
    02Tags/T_SettingsFramework.h
    04Delegates/D_SettingsFramework.h
    AwakenGameUserSettings.h
    DA_SettingsConfig.h
    AudioOutputDeviceSubsystem.h
    ControlsSettingsSubsystem.h
    DisplayGradeSubsystem.h
Source/TheAwaken/Private/SettingsFramework/
    02Tags/T_SettingsFramework.cpp
    AwakenGameUserSettings.cpp
    AudioOutputDeviceSubsystem.cpp
    ControlsSettingsSubsystem.cpp
    DisplayGradeSubsystem.cpp
    Tests/SettingsTests.cpp
```

`Public/SettingsFramework/00Enums/E_SettingsFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_SettingsFramework.generated.h"

// The order and the numbers are the fixed option numbers (0 to 20). The Blueprint
// rows pass these values and the preset table is read in this order, so NEVER reorder or insert;
// add new values after FoliageFadeOut and before Count.
// A native enum: C++ and Blueprints use the same type (no uint8).
UENUM(BlueprintType)
enum class E_SettingsOption : uint8{
    Overall                 = 0,
    GlobalIllumination      = 1,
    Shadow                  = 2,
    AntiAliasing            = 3  UMETA(DisplayName = "Anti-Aliasing"),
    ViewDistance            = 4,
    TextureQuality          = 5,
    Effects                 = 6,
    Reflections             = 7,
    PostProcessing          = 8,
    LodBias                 = 9  UMETA(DisplayName = "LOD Bias"),
    AnisotropicFiltering    = 10,
    VolumetricFog           = 11,
    AmbientOcclusion        = 12,
    Bloom                   = 13,
    Upscaling               = 14,
    UpscalingQuality        = 15 UMETA(DisplayName = "Super Resolution"),
    FrameGeneration         = 16,
    Sharpening              = 17,
    RayTracing              = 18,
    MotionBlur              = 19,
    FoliageFadeOut          = 20 UMETA(DisplayName = "Foliage Fade-Out"),
    Count                   UMETA(Hidden)
};

// 0 Off, 1 TSR, 2 FSR, 3 DLSS. These numbers are the "Upscaling" row values and the preset
// table values, so keep the order. The FSR console variables are r.FidelityFX.FSR.*, not .FSR3.*.
UENUM(BlueprintType)
enum class E_UpscalingMethod : uint8{
    None    UMETA(DisplayName = "Off"),
    Tsr     UMETA(DisplayName = "TSR"),
    Fsr     UMETA(DisplayName = "FSR"),
    Dlss    UMETA(DisplayName = "DLSS")
};

// Values stored as one number each (bools are 0 or 1): volumes, grade, comfort, gamepad.
// One array in the settings class and one range table in data. New values go before Count.
UENUM(BlueprintType)
enum class E_SettingsValue : uint8{
    VolumeMaster,
    VolumeMusic,
    VolumeEffects,
    VolumeVoice,
    VolumeAmbient,
    Brightness,
    Saturation,
    Contrast,
    HideHud,
    ScreenEffectIntensity,
    CameraShakeScale,
    HeadBobScale,
    FieldOfView,
    PressOnceInsteadOfHold,
    SubtitlesEnabled,
    StickDeadzone,
    LookSensitivityGamepad,
    InvertLookY,
    VibrationEnabled,
    Count UMETA(Hidden)
};

// The rows whose change can leave the window unreachable (Step 13.6).
UENUM(BlueprintType)
enum class E_RiskyChange : uint8{
    None,
    ScreenMode,
    Resolution,
    Monitor,
    Hdr
};
```

`Public/SettingsFramework/01Structs/S_SettingsFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "InputCoreTypes.h"
#include "SettingsFramework/00Enums/E_SettingsFramework.h"
#include "S_SettingsFramework.generated.h"

// One row of DT_GraphicsOptions. One row per option,
// 21 rows, in the on-screen order. The Blueprint panel reads this table; C++ never does.
USTRUCT(BlueprintType)
struct FS_GraphicsOptionRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_SettingsOption optionType = E_SettingsOption::Overall;

    // Text key of the row label (R10). Never an enum name: enum names cannot be translated.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName labelKey;

    // Option value -> text key of the choice. The keys of this map are 0..N-1 with NO gaps:
    // the value IS the position in the list (Step 13.15). Upscaling: 0 Off, 1 TSR, 2 FSR, 3 DLSS
    // (DLSS must stay last, the panel removes key 3 when DLSS is not supported). The Overall
    // row has 0..3 for Low to Ultra and 4 for Custom.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TMap<int32, FName> option;

    // Used by the panel only when GetOptionsValue returns a value that is not in the map
    // (a fallback only; C++ always returns a value, so it is rarely used).
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 defaultValue = 0;
};

// One row of DT_GraphicsPresets. 8 rows: each tier with and without DLSS. Native struct, so ApplyPreset reads
// it directly. One named column per option, so the table reads like a spreadsheet.
USTRUCT(BlueprintType)
struct FS_GraphicsPresetRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 tier = 0;                 // 0 Low .. 3 Ultra

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool dlssVariant = false;       // true: the row used when DLSS is supported

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 globalIllumination = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 shadow = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 antiAliasing = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 viewDistance = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 textureQuality = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 effects = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 reflections = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 postProcessing = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 lodBias = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 anisotropicFiltering = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 volumetricFog = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 ambientOcclusion = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 bloom = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 upscaling = 0;            // 0 Off, 1 TSR, 2 FSR, 3 DLSS
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 upscalingQuality = 2;     // 0 Ultra Performance .. 4 Native
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 frameGeneration = 0;      // 0 Off, 1 On
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 sharpening = 0;           // 0 Off .. 3 High
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 rayTracing = 0;           // 0 Off, 1 On
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 motionBlur = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 foliageFadeOut = 0;
};

USTRUCT(BlueprintType)
struct FS_SettingsValueRange{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_SettingsValue value = E_SettingsValue::VolumeMaster;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float minimum = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float maximum = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float defaultValue = 1.0f;

    // Text key of the row label (R10).
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName labelKey;
};

// The pending change of a risky row, so Discard can put it back.
USTRUCT()
struct FS_PendingRiskyChange{
    GENERATED_BODY()

    E_RiskyChange kind = E_RiskyChange::None;
    int32 previousMonitorIndex = -1;
    bool previousHdr = false;
};

// Messages of the generic confirm overlay (Step 13.7).
USTRUCT(BlueprintType)
struct FS_UIShowConfirmMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    int32 requestId = 0;

    UPROPERTY(BlueprintReadWrite)
    FName messageKey;

    // One to three button text keys.
    UPROPERTY(BlueprintReadWrite)
    TArray<FName> buttonKeys;

    // 0 means no timeout.
    UPROPERTY(BlueprintReadWrite)
    float timeoutSeconds = 0.0f;

    // Index of the button that "answers" when the timeout runs out.
    UPROPERTY(BlueprintReadWrite)
    int32 defaultButtonIndex = 0;
};

USTRUCT(BlueprintType)
struct FS_UIConfirmAnsweredMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    int32 requestId = 0;

    UPROPERTY(BlueprintReadWrite)
    int32 buttonIndex = 0;

    UPROPERTY(BlueprintReadWrite)
    bool timedOut = false;
};

// One row of the Controls tab (Step 13.9).
USTRUCT(BlueprintType)
struct FS_ControlsRow{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FName mappingName;

    UPROPERTY(BlueprintReadOnly)
    FName category;

    UPROPERTY(BlueprintReadOnly)
    FName labelKey;

    UPROPERTY(BlueprintReadOnly)
    FKey keyboardKey;

    UPROPERTY(BlueprintReadOnly)
    FKey gamepadKey;
};
```

`FS_SettingsChangedMessage` stays in `S_UIFramework.h` (Step 2.2); it is the payload of `Settings.Changed` and is empty (D-3).

`Public/SettingsFramework/DA_SettingsConfig.h`: one Primary Data Asset for what is **not** the Reference Project's hard-coded graphics logic. It is reached from the **Awaken > UI** page (add `TSoftObjectPtr<UDA_SettingsConfig> settingsConfig` to `UAwakenUISettings`, Step 2.6; it is the same page, so there is still one settings page, D-2).

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "SettingsFramework/01Structs/S_SettingsFramework.h"
#include "DA_SettingsConfig.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_SettingsConfig : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    // FS_GraphicsPresetRow. A data reference (not a fixed asset path in the C++), so that
    // moving the asset cannot break applyPreset (GUIDE CHOICE).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UDataTable> graphicsPresets;

    // The preset applied when the benchmark failed (Medium = 1).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 fallbackTier = 1;

    // The benchmark stops retrying after 2 attempts.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 maximumBenchmarkAttempts = 2;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FS_SettingsValueRange> valueRanges;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 confirmTimeoutSeconds = 10;

    // The post-process material of the display grade (Step 13.6): Brightness, Saturation, Contrast.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UMaterialInterface> displayGradeMaterial;

    // Action name to text key, for the Controls tab labels (Step 13.9).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TMap<FName, FName> actionTextKeys;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<float> hdrNitsSteps;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

    const FS_SettingsValueRange* findRange(E_SettingsValue value) const;
};
```

Register the type `SettingsConfig` in the Asset Manager (Step 2.7). Create in the editor: `DT_GraphicsOptions` (row struct `FS_GraphicsOptionRow`, **21 rows**), `DT_GraphicsPresets` (row struct `FS_GraphicsPresetRow`, **8 rows**) and `DA_SettingsConfig` (fill `graphicsPresets`, the value ranges, the confirm timeout, the grade material, the action text keys and the HDR nits steps).

#### The option scales (`DT_GraphicsOptions`, from the Reference Project's Part 4)

The value is the position in the list, so each row's keys run 0 to N-1. Choice text keys are listed in Appendix C; the same key can be used in several rows (a text must be unique **inside one row**, Step 13.15).

| # | Option (row) | Choices, value 0, 1, 2 ... |
|---|---|---|
| 0 | Overall | Low, Medium, High, Ultra, **Custom** (4: shown by the panel, never applied) |
| 1 | Global Illumination | Low, Medium, High, Ultra |
| 2 | Shadow | Low, Medium, High, Ultra |
| 3 | Anti-Aliasing | Low, Medium, High, Ultra |
| 4 | View Distance | Low, Medium, High, Ultra |
| 5 | Texture Quality | Low, Medium, High, Ultra |
| 6 | Effects | Low, Medium, High, Ultra |
| 7 | Reflections | Low, Medium, High, Ultra |
| 8 | Post Processing | Low, Medium, High, Ultra |
| 9 | LOD Bias | Low, Medium, High, Ultra |
| 10 | Anisotropic Filtering | **Off**, Low, Medium, High, Ultra |
| 11 | Volumetric Fog | **Off**, Low, Medium, High |
| 12 | Ambient Occlusion | **Off**, Low, Medium, High |
| 13 | Bloom | the Reference Project's list, 0 to 5 (the C++ clamps to 0..5 for `r.BloomQuality`; give each value a key) |
| 14 | Upscaling | Off, TSR, FSR, **DLSS** (last) |
| 15 | Super Resolution (UpscalingQuality) | Ultra Performance, Performance, Balanced, Quality, Native |
| 16 | Frame Generation | Off, On |
| 17 | Sharpening | Off, Low, Medium, High |
| 18 | Ray Tracing | Off, On |
| 19 | Motion Blur | **Off**, Low, Medium, High, Ultra |
| 20 | Foliage Fade-Out | Low, Medium, High, Ultra |

**Row order and the locked rows.** The panel builds rows in the **row order of this table**; the Reference Project's `InitializeOptions` depends on it: rows 0 to 16 (index 0 to 16, "the first 17") are plain rows, rows 17 to 20 (index 17 to 20) are the Upscaling group, in this order: Upscaling, Super Resolution, Frame Generation, Sharpening, and the table has **the group last, contiguous**. The table row order is therefore: Overall, Global Illumination, Shadow, Anti-Aliasing, View Distance, Texture Quality, Effects, Reflections, Post Processing, LOD Bias, Anisotropic Filtering, Volumetric Fog, Ambient Occlusion, Bloom, **Ray Tracing, Motion Blur, Foliage Fade-Out**, then **Upscaling, Super Resolution, Frame Generation, Sharpening**. That is also why the option numbers (the `E_SettingsOption` values, 14 to 17 for the group) and the **table position** (17 to 20) are different things: never compute one from the other. The team rule of the Reference Project stays: **new options are added as a new group below the Upscaling group, behind its own separator, never among the first 17 and never inside the group.** If the table order and the intended order ever differ, add a `sortOrder` column then (the Reference Project's own note).

The Reference Project's `Default` column was filled for all 20 non-Overall rows with the scales above; it is only the panel's fallback (see Step 13.16, `InitializeOptions`). Use the C++ member defaults of Step 13.4 as the values: Low-to-Ultra rows 2 (High), Anisotropic Filtering 2, Bloom 2, Volumetric Fog 2, Ambient Occlusion 2, Motion Blur 2, Foliage 2, LOD Bias 2, Ray Tracing 0, Upscaling 1 (TSR), Super Resolution 2, Frame Generation 0, Sharpening 0. These are **not verified** against the Reference Project's table (its CSV was not supplied); they are only the fallback.

#### The preset table (`DT_GraphicsPresets`, verified row by row in the Reference Project)

Eight rows. **Name the rows exactly** `Low_NoDLSS`, `Medium_NoDLSS`, `High_NoDLSS`, `Ultra_NoDLSS`, `Low_DLSS`, `Medium_DLSS`, `High_DLSS`, `Ultra_DLSS`: the Blueprint `RefreshOverall` (Step 13.16) reads the table **by these names**, while the C++ `applyPreset` finds its row by `tier` and `dlssVariant`. Both must agree.

Every column that follows the tier (Global Illumination, Shadow, Anti-Aliasing, View Distance, Texture Quality, Effects, Reflections, Post Processing, LOD Bias, Anisotropic Filtering, Volumetric Fog, Ambient Occlusion, Bloom, Motion Blur, Foliage Fade-Out) holds **the tier number** (0, 1, 2, 3). For the rows with a different scale that means the same number, not the same label: tier Low gives Off and tier Ultra gives High for Anisotropic Filtering, Volumetric Fog, Ambient Occlusion and Motion Blur. The other columns:

| Row name | `tier` | `dlssVariant` | Upscaling | Super Resolution | Frame Gen | Sharpening | Ray Tracing |
|---|---|---|---|---|---|---|---|
| `Low_NoDLSS` | 0 | false | 0 Off | 2 Balanced | 0 | 0 | 0 |
| `Medium_NoDLSS` | 1 | false | 0 Off | 2 Balanced | 0 | 0 | 0 |
| `High_NoDLSS` | 2 | false | 2 FSR | 2 Balanced | 0 | 0 | 1 |
| `Ultra_NoDLSS` | 3 | false | 2 FSR | 3 Quality | 0 | 0 | 1 |
| `Low_DLSS` | 0 | true | 0 Off | 2 Balanced | 0 | 0 | 0 |
| `Medium_DLSS` | 1 | true | 0 Off | 2 Balanced | 0 | 0 | 0 |
| `High_DLSS` | 2 | true | 3 DLSS | 2 Balanced | 0 | 1 Low | 1 |
| `Ultra_DLSS` | 3 | true | 3 DLSS | 3 Quality | 1 | 2 Medium | 1 |

TSR is never chosen by a preset (it stays available by hand). The High and Ultra DLSS and FSR values come from the Reference Project's own logic, which was built on NVIDIA's documentation. **Correction to v3:** v3 called these preset values placeholders. They are not: the Reference Project's Part 4 records them as checked against the live table. What is still marked TODO in the Reference Project's C++ is the **stepped values** of LOD Bias, Anisotropic Filtering and Ambient Occlusion (Step 13.5), which are balance values to tune in the editor.

> **Text keys, not enum names.** The Reference Project built its row labels from enum names and its choices from plain Text, and its own notes say this cannot be translated. Here every `labelKey` and every key in `option` is a key resolved by Doc R10 (rule R10). The keys are listed in Appendix C.

### Step 13.4 — The settings class (`UAwakenGameUserSettings`)

**PORT, line by line, of the Reference Project's game-user-settings class** (it compiled on UE 5.8 and the editor opened with it). Same members, same setters, same order, same research comments. Only these things change: names follow Doc02 20 (camelCase functions, no `b` prefix, `E_` and `FS_` types), the option numbers are a native enum (`E_SettingsOption`), the presets table is reached through `DA_SettingsConfig`, and the Awaken additions are in their own, marked sections (values, risky changes, `Settings.Changed`).

1. **Project Settings > Engine > General Settings > Game User Settings Class** = `AwakenGameUserSettings`.
2. **One local file.** Everything below that is a `UPROPERTY(Config)` is written by the engine to `GameUserSettings.ini` (the local per-machine file). It is not a save slot and the Save framework never touches it (B17 section 7, B17 3.13). This is also where the Reference Project already keeps its graphics, display and language values; **the audio volumes, which it kept in a game-instance SaveGame, move here** (D-27).
3. Do not add a second settings object or a SaveGame for settings.
4. Add the module dependencies of Step 1.2 first (`DLSSBlueprint`, `StreamlineDLSSGBlueprint`, `ApplicationCore`), and enable the plugins (DLSS, Streamline DLSS-G, NIS and the AMD FidelityFX FSR plugin) in the `.uproject` (Step 1.1). Without them this class does not compile or the upscalers do nothing.

`Public/SettingsFramework/AwakenGameUserSettings.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "SettingsFramework/00Enums/E_SettingsFramework.h"
#include "SettingsFramework/01Structs/S_SettingsFramework.h"
#include "AwakenGameUserSettings.generated.h"

class UDA_SettingsConfig;

/**
 * Project-specific settings class. Holds every row that is NOT one of the engine's own
 * bucketed quality settings: each is a thin get/set pair that reads or writes a console
 * variable and persists through UPROPERTY(Config). Plus the Display rows that need C++
 * (Monitor Select), the single-number values (volumes, grade, comfort, gamepad) and the
 * pending-change logic of the risky rows.
 */
UCLASS(BlueprintType)
class THEAWAKEN_API UAwakenGameUserSettings : public UGameUserSettings{
    GENERATED_BODY()

public:
    UAwakenGameUserSettings();

    static UAwakenGameUserSettings* get();

    // ================= Graphics: console-variable rows, presets, benchmark =================

    // The one entry point the options menu uses to read a row by option. Bool and enum rows are
    // folded to int32 so the menu's int-based rows treat every row the same way.
    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getOptionsValue(E_SettingsOption optionType) const;

    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void applyOptionValue(E_SettingsOption optionType, int32 value);

    // Re-applies every stored value to its console variable. Call once after settings load
    // (the game instance Init, Step 13.5).
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    virtual void applyNonNativeSettings();

    // Applies one full preset: the DT_GraphicsPresets row of this tier and of the current
    // isDlssSupported() result, plus Overall itself. The single source of truth for "make every
    // option match tier N": first launch, the Overall row and Reset all call this and never touch
    // options directly. Saves once at the end.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void applyPreset(int32 tier);

    // The preset of the benchmark tier, or of the fallback tier (Medium) when no tier is stored.
    // This is the whole of the Graphics panel's Reset button (Step 13.16).
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void applyRecommendedGraphics();

    // True when a fresh benchmark should run: no tier stored yet, and fewer than 2 attempts made.
    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    bool shouldRunInitialBenchmark() const;

    // True once a benchmark has produced a usable tier.
    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    bool hasRunInitialBenchmark() const{ return benchmarkTier >= 0; }

    // The stored tier, or -1 if none has been recorded yet.
    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getBenchmarkTier() const{ return benchmarkTier; }

    // Dev only (the Awaken.Settings.ResetBenchmark command, Step 14.2): tier back to -1, attempts to 0.
    void resetBenchmarkState();

    // Runs the hardware benchmark once. On a valid CPU and GPU result it derives a tier (0..3),
    // stores it and resets benchmarkAttempts to 0. On an invalid result benchmarkTier is left
    // untouched (-1). It does NOT call ApplyHardwareBenchmarkResults(): applyPreset is the only
    // thing allowed to set option values from a benchmark.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void runBenchmark(int32 workScale = 10, float cpuMultiplier = 1.0f, float gpuMultiplier = 1.0f);

    // Call once, early (the loading cover, first launch, gated by shouldRunInitialBenchmark()).
    // Increments and saves benchmarkAttempts, runs runBenchmark(), then applyPreset(): Medium (1)
    // if the benchmark failed.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void runFirstLaunchSetup(int32 workScale = 10, float cpuMultiplier = 1.0f, float gpuMultiplier = 1.0f);

    // ---------------- LOD Bias ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setLodBias(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getLodBias() const{ return lodBias; }

    // ---------------- Anisotropic Filtering ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setAnisotropicFiltering(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getAnisotropicFiltering() const{ return anisotropicFiltering; }

    // ---------------- Bloom ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setBloomQuality(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getBloomQuality() const{ return bloomQuality; }

    // ---------------- Volumetric Fog ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setVolumetricFogQuality(int32 inValue);  // 0 = off, 1+ = quality tier

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getVolumetricFogQuality() const{ return volumetricFogQuality; }

    // ---------------- Ambient Occlusion (Lumen ExtraAO) ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setAmbientOcclusion(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getAmbientOcclusion() const{ return ambientOcclusion; }

    // ---------------- Motion Blur ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setMotionBlurQuality(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getMotionBlurQuality() const{ return motionBlurQuality; }

    // ---------------- Foliage Fade-Out ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setFoliageFadeOut(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getFoliageFadeOut() const{ return foliageFadeOut; }

    // ---------------- Ray Tracing ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setRayTracingEnabled(bool enabled);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    bool getRayTracingEnabled() const{ return rayTracingEnabled; }

    // ---------------- Upscaling family ----------------
    // Enables the chosen method's console variables or plugin and explicitly disables the other two.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options|Upscaling")
    void setUpscalingMethod(E_UpscalingMethod newMethod);

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    E_UpscalingMethod getUpscalingMethod() const{ return upscalingMethod; }

    // Branches on the active method and writes to its quality console variable. newValue is a
    // CANONICAL index, 0..4, meaning 0 Ultra Performance, 1 Performance, 2 Balanced, 3 Quality,
    // 4 Native, whichever backend is active. Each branch remaps it to that backend's own ordering
    // (TSR, FSR and DLSS all order their quality tiers differently).
    UFUNCTION(BlueprintCallable, Category = "Graphics Options|Upscaling")
    void setUpscalingQuality(int32 newValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    int32 getUpscalingQuality() const{ return upscalingQuality; }

    // DLSS only. The panel only calls this while Upscaling == DLSS.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options|Upscaling")
    void setFrameGeneration(bool enabled);

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    bool getFrameGeneration() const{ return frameGenerationEnabled; }

    // DLSS only. The panel only calls this while Upscaling == DLSS.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options|Upscaling")
    void setSharpening(int32 newValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    int32 getSharpening() const{ return sharpeningValue; }

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    bool isDlssSupported() const;

    // DLSS Frame Generation needs an RTX 40 series or newer on top of plain DLSS support
    // (isDlssSupported() alone is also true for RTX 20 and 30 series, where it is NOT available).
    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    bool isFrameGenerationSupported() const;

    // Forwards to UGameUserSettings::IsGlobalIlluminationAllowed (UE 5.8). The real engine
    // signature takes a world context object (confirmed with a compiler error against the 5.8
    // header): pass any object with a world, for example the options widget.
    UFUNCTION(BlueprintPure, Category = "Graphics Options", meta = (WorldContext = "worldContextObject"))
    bool isGIAllowed(UObject* worldContextObject) const;

    // ================= Display: monitor select and the risky rows =================

    // Friendly names of all connected monitors, in FDisplayMetrics order. The index into this
    // array is the index setActiveMonitor expects.
    UFUNCTION(BlueprintCallable, Category = "Display Options|Monitor")
    TArray<FString> getMonitorNames() const;

    // Selects which monitor the window or fullscreen output targets. Re-read the resolution list
    // afterwards (it is per monitor). UNVERIFIED, see the .cpp.
    UFUNCTION(BlueprintCallable, Category = "Display Options|Monitor")
    void setActiveMonitor(int32 monitorIndex);

    // Index of the active monitor (UGameUserSettings::GetDisplayIndex()), -1 if none set yet.
    UFUNCTION(BlueprintPure, Category = "Display Options|Monitor")
    int32 getActiveMonitorIndex() const;

    // The supported resolutions of the active monitor (wraps GetSupportedFullscreenResolutions).
    UFUNCTION(BlueprintPure, Category = "Display Options")
    TArray<FIntPoint> getSupportedResolutionList() const;

    // Risky rows (Step 13.6): store the previous value, apply the new one. The panel then sends
    // the confirm request (Step 13.7) and calls keep or discard from the answer.
    UFUNCTION(BlueprintCallable, Category = "Display Options")
    void beginRiskyChange(E_RiskyChange kind, int32 newValue);

    UFUNCTION(BlueprintCallable, Category = "Display Options")
    void keepRiskyChange();

    UFUNCTION(BlueprintCallable, Category = "Display Options")
    void discardRiskyChange();

    UFUNCTION(BlueprintPure, Category = "Display Options")
    bool hasPendingRiskyChange() const{ return pendingRisky.kind != E_RiskyChange::None; }

    // ================= Awaken additions: single-number values =================
    // Volumes, display grade, comfort and gamepad values (D-27). The range and the default of
    // each are in DA_SettingsConfig.valueRanges.

    UFUNCTION(BlueprintPure, Category = "Settings")
    float getValue(E_SettingsValue value) const;

    // Stores the value (clamped to the data range). commit == false: raises Settings.Changed
    // only (a slider being dragged). commit == true: also saves, which raises Settings.Changed
    // through SaveSettings (a slider released, a toggle).
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void setValue(E_SettingsValue value, float newValue, bool commit);

    UFUNCTION(BlueprintCallable, Category = "Settings")
    void resetValue(E_SettingsValue value);

    UFUNCTION(BlueprintPure, Category = "Settings")
    FString getOutputDeviceId() const{ return outputDeviceId; }

    UFUNCTION(BlueprintCallable, Category = "Settings")
    void setOutputDeviceId(const FString& deviceId);

    UFUNCTION(BlueprintPure, Category = "Settings")
    FString getCultureName() const{ return cultureName; }

    UFUNCTION(BlueprintCallable, Category = "Settings")
    void setCultureName(const FString& culture);

    // Every save raises Settings.Changed once (no payload, D-3), so the panels,
    // which already call SaveSettings after each change, need no extra node (D-35).
    virtual void SaveSettings() override;

    const UDA_SettingsConfig* getConfig() const;

    // Raises Settings.Changed on the local game instance.
    void broadcastChanged() const;

protected:
    // ---- Graphics config members ----
    UPROPERTY(Config)
    int32 lodBias = 2;

    UPROPERTY(Config)
    int32 anisotropicFiltering = 2;

    UPROPERTY(Config)
    int32 bloomQuality = 2;

    UPROPERTY(Config)
    int32 volumetricFogQuality = 2;

    UPROPERTY(Config)
    int32 ambientOcclusion = 2;

    UPROPERTY(Config)
    int32 motionBlurQuality = 2;

    UPROPERTY(Config)
    int32 foliageFadeOut = 2;

    UPROPERTY(Config)
    bool rayTracingEnabled = false;

    UPROPERTY(Config)
    E_UpscalingMethod upscalingMethod = E_UpscalingMethod::Tsr;

    // Canonical: 0 Ultra Performance .. 4 Native, 2 Balanced default.
    UPROPERTY(Config)
    int32 upscalingQuality = 2;

    UPROPERTY(Config)
    bool frameGenerationEnabled = false;

    UPROPERTY(Config)
    int32 sharpeningValue = 0;

    // -1 = not yet run.
    UPROPERTY(Config)
    int32 benchmarkTier = -1;

    UPROPERTY(Config)
    int32 benchmarkAttempts = 0;

    // ---- Awaken additions ----
    UPROPERTY(Config)
    TArray<float> numberValues;

    UPROPERTY(Config)
    FString outputDeviceId;

    UPROPERTY(Config)
    FString cultureName;

    UPROPERTY()
    FS_PendingRiskyChange pendingRisky;

private:
    void ensureStorage();
    const FS_GraphicsPresetRow* findPreset(int32 tier, bool dlssVariant) const;
    static void setCvarInt(const TCHAR* cvarName, int32 value);
    static void setCvarFloat(const TCHAR* cvarName, float value);
};
```

Notes:
- **What is not ported.** `ApplyOverallTier` (the Reference Project's own header says it was superseded by `ApplyPreset` and "kept only until every caller moved over"; nothing here calls it) and the Reference Project's `CheckAndRunInitialBenchmark` and `bHasRunInitialBenchmark` (replaced by `runFirstLaunchSetup` and `shouldRunInitialBenchmark`, Part 1). `UProjectGameUserSettings` becomes `UAwakenGameUserSettings`.
- `ensureStorage()` makes `numberValues` hold `E_SettingsValue::Count` entries (filling missing ones with the data defaults), so an old file with fewer entries still loads.
- **Two functions the Reference Project's Blueprints call by node name** are still there under the same meaning: `getOptionsValue` (was `GetOptionsValue`) and `applyOptionValue` (was `ApplyOptionValue`); the `uint8 OptionType` pin became `E_SettingsOption`.

### Step 13.5 — The settings class, the code (`AwakenGameUserSettings.cpp`)

**PORT of the Reference Project's `ProjectGameUserSettings.cpp`, complete.** Every console variable name, every mapping table, every order of calls and every research comment is the Reference Project's. **Do not "improve" the upscaling code**: it is the result of reading NVIDIA's and AMD's documentation, and each odd-looking line (the `r.NIS.Upscaling` write, the VSync write, the quality maps) fixes a real problem that the comments describe. The few lines that are new in The Awaken are marked `// AWAKEN:`; they are listed at the end of the step so they can be reviewed in one place.

```cpp
#include "SettingsFramework/AwakenGameUserSettings.h"
#include "SettingsFramework/DA_SettingsConfig.h"
#include "UIFramework/AwakenUISettings.h"
#include "UIFramework/AwakenUILog.h"
#include "HAL/IConsoleManager.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "DLSSLibrary.h"
// NVIDIA's own guide names the class UStreamlineLibraryDLSSG::IsDLSSGSupported(). This header
// name was a guess that compiled, so it is right: keep it.
#include "StreamlineLibraryDLSSG.h"
// Monitor Select. FDisplayMetrics and FMonitorInfo live in the ApplicationCore module
// (Build.cs, Step 1.2).
#include "GenericPlatform/GenericApplication.h"

UAwakenGameUserSettings::UAwakenGameUserSettings(){
}

UAwakenGameUserSettings* UAwakenGameUserSettings::get(){
    return Cast<UAwakenGameUserSettings>(GEngine->GetGameUserSettings());
}

const UDA_SettingsConfig* UAwakenGameUserSettings::getConfig() const{
    return GetDefault<UAwakenUISettings>()->settingsConfig.LoadSynchronous();
}

// ---------------------------------------------------------------------
// Small helpers: every row below is "map the dropdown index to a value and write it to a
// console variable". These two functions are the only place that touches IConsoleManager.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setCvarInt(const TCHAR* cvarName, int32 value){
    if(IConsoleVariable* cvar = IConsoleManager::Get().FindConsoleVariable(cvarName)){
        cvar->Set(value, ECVF_SetByGameSetting);
    }else{
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: console variable '%s' not found"), *getUIRoleName(nullptr), cvarName);
    }
}

void UAwakenGameUserSettings::setCvarFloat(const TCHAR* cvarName, float value){
    if(IConsoleVariable* cvar = IConsoleManager::Get().FindConsoleVariable(cvarName)){
        cvar->Set(value, ECVF_SetByGameSetting);
    }else{
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: console variable '%s' not found"), *getUIRoleName(nullptr), cvarName);
    }
}
```

`getUIRoleName` is the helper of Step 1.5. With `nullptr` it returns "Offline", which is right at startup before any world exists (settings are local and the log line only names the machine). **A missing console variable only writes a warning**: if FSR does nothing, the first thing to read is the log (see "Console variable names to confirm" below).

```cpp
// ---------------------------------------------------------------------
// LOD Bias: two console variables driven by one dropdown.
// TODO: tune the stepped values below in the editor before shipping.
// They are placeholders, not confirmed numbers.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setLodBias(int32 inValue){
    lodBias = inValue;
    static const float staticMeshScale[] = { 2.0f, 1.5f, 1.0f, 0.5f }; // Low..Ultra, higher = cheaper
    static const int32 skeletalBias[] = { 2, 1, 0, -1 };
    const int32 index = FMath::Clamp(inValue, 0, 3);
    setCvarFloat(TEXT("r.StaticMeshLODDistanceScale"), staticMeshScale[index]);
    setCvarInt(TEXT("r.SkeletalMeshLODBias"), skeletalBias[index]);
}

// Anisotropic Filtering. TODO: confirm the stepped values.
void UAwakenGameUserSettings::setAnisotropicFiltering(int32 inValue){
    anisotropicFiltering = inValue;
    static const int32 steps[] = { 0, 2, 4, 8, 16 }; // Off/Low/Medium/High/Ultra
    const int32 index = FMath::Clamp(inValue, 0, 4);
    setCvarInt(TEXT("r.MaxAnisotropy"), steps[index]);
}

// Bloom
void UAwakenGameUserSettings::setBloomQuality(int32 inValue){
    bloomQuality = inValue;
    setCvarInt(TEXT("r.BloomQuality"), FMath::Clamp(inValue, 0, 5));
}

// Volumetric Fog: an on/off variable plus a quality variable.
// The GridSizeZ steps are a starting point; verify cost and quality on the target GPU before locking.
void UAwakenGameUserSettings::setVolumetricFogQuality(int32 inValue){
    volumetricFogQuality = inValue;
    if(inValue <= 0){
        setCvarInt(TEXT("r.VolumetricFog"), 0);
        return;
    }
    setCvarInt(TEXT("r.VolumetricFog"), 1);
    static const int32 gridSizeZSteps[] = { 32, 64, 128 }; // Low/Medium/High, index 1..3
    const int32 index = FMath::Clamp(inValue - 1, 0, 2);
    setCvarInt(TEXT("r.VolumetricFog.GridSizeZ"), gridSizeZSteps[index]);
}

// Ambient Occlusion -> Lumen ExtraAmbientOcclusion.
// TODO: confirm the High-tier top value in the editor. 1.5 was the
// spec's suggestion, not an Epic-documented hard number.
void UAwakenGameUserSettings::setAmbientOcclusion(int32 inValue){
    ambientOcclusion = inValue;
    static const float steps[] = { 0.0f, 0.5f, 1.0f, 1.5f }; // Off/Low/Medium/High
    const int32 index = FMath::Clamp(inValue, 0, 3);
    setCvarFloat(TEXT("r.Lumen.ScreenProbeGather.ExtraAmbientOcclusion"), steps[index]);
}

// Motion Blur
void UAwakenGameUserSettings::setMotionBlurQuality(int32 inValue){
    motionBlurQuality = inValue; // 0 = off
    setCvarInt(TEXT("r.MotionBlurQuality"), FMath::Clamp(inValue, 0, 4));
}

// Foliage Fade-Out -> foliage.LODDistanceScale.
// This is a MULTIPLIER on each instance's authored fade distance, not an absolute distance.
void UAwakenGameUserSettings::setFoliageFadeOut(int32 inValue){
    foliageFadeOut = inValue;
    static const float steps[] = { 0.5f, 0.75f, 1.0f, 1.5f }; // Low/Medium/High/Ultra
    const int32 index = FMath::Clamp(inValue, 0, 3);
    setCvarFloat(TEXT("foliage.LODDistanceScale"), steps[index]);
}

// Ray Tracing: simple on/off. Gating Reflections and Shadow Quality on it is deferred.
void UAwakenGameUserSettings::setRayTracingEnabled(bool enabled){
    rayTracingEnabled = enabled;
    setCvarInt(TEXT("r.RayTracing.Enable"), enabled ? 1 : 0);
}
```

**The upscaling family (the part that took the Reference Project days — copy it exactly).**

```cpp
void UAwakenGameUserSettings::setUpscalingMethod(E_UpscalingMethod newMethod){
    upscalingMethod = newMethod;

    // Start from "everything off", then enable exactly one.
    setCvarInt(TEXT("r.FidelityFX.FSR.Enabled"), 0);
    setCvarInt(TEXT("r.NGX.DLSS.Enable"), 0);
    // NIS defaults to 1 from plugin load; it must be explicitly disabled as a spatial upscaler.
    // This is separate from r.NIS.Enable (the sharpening pass).
    setCvarInt(TEXT("r.NIS.Upscaling"), 0);

    switch(newMethod){
        case E_UpscalingMethod::Tsr:
            setCvarInt(TEXT("r.AntiAliasingMethod"), 4); // 4 = TSR
            break;

        case E_UpscalingMethod::Fsr:
            setCvarInt(TEXT("r.FidelityFX.FSR.Enabled"), 1);
            break;

        case E_UpscalingMethod::Dlss:
            setCvarInt(TEXT("r.NGX.DLSS.Enable"), 1);
            break;

        case E_UpscalingMethod::None:
        default:
            // Nothing to enable; leave the AA method at whatever the project default is.
            break;
    }

    // Re-apply the quality for whichever method is now active so the numbers stay in sync
    // with the dropdown.
    setUpscalingQuality(upscalingQuality);

    if(newMethod != E_UpscalingMethod::Dlss){
        // Frame Generation and Sharpening are DLSS children. If we just switched away from
        // DLSS, make sure they are off at the console variable level even though the panel
        // should already be hiding their rows.
        if(frameGenerationEnabled){
            setFrameGeneration(false);
        }
        // NIS must turn off when leaving DLSS, or it keeps sharpening an image (TSR or FSR)
        // that nobody asked it to touch.
        setCvarInt(TEXT("r.NIS.Enable"), 0);
    }else{
        // Coming back to DLSS with a non-zero Sharpening value: turn NIS back on.
        // setSharpening no longer does this unprompted.
        setSharpening(sharpeningValue);
    }
}

// ---------------------------------------------------------------------
// Upscaling Quality: one generic row shared by TSR, FSR and DLSS.
//
// The three backends order their own quality tiers differently:
//   - TSR only has 3 usable tiers (r.ScreenPercentage: 50 / 67 / 100).
//   - FSR's QualityMode runs BEST first: 0 = Native AA .. 4 = Ultra Performance.
//   - DLSS's Quality enum runs CHEAPEST first: 0 = Performance .. 4 = DLAA.
//
// newValue is therefore a CANONICAL index (0 = Ultra Performance .. 4 = Native), independent of
// the backend, and each branch remaps it into the backend's own ordering. Without the maps, one
// raw index would mean three different things.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setUpscalingQuality(int32 newValue){
    upscalingQuality = newValue;
    const int32 canonical = FMath::Clamp(newValue, 0, 4); // 0 = Ultra Perf .. 4 = Native

    switch(upscalingMethod){
        case E_UpscalingMethod::Tsr:{
            // TSR only exposes 3 real tiers. Fold the 5 canonical steps down:
            // {UltraPerf, Perf} -> 50, {Balanced, Quality} -> 67, Native -> 100.
            static const float screenPct[] = { 50.f, 50.f, 67.f, 67.f, 100.f };
            setCvarFloat(TEXT("r.ScreenPercentage"), screenPct[canonical]);
            break;
        }
        case E_UpscalingMethod::Fsr:{
            // FSR QualityMode: 0 = Native AA, 1 = Quality, 2 = Balanced, 3 = Performance,
            // 4 = Ultra Performance: the reverse of the canonical order.
            static const int32 fsrMap[] = { 4, 3, 2, 1, 0 };
            setCvarInt(TEXT("r.FidelityFX.FSR.QualityMode"), fsrMap[canonical]);
            break;
        }
        case E_UpscalingMethod::Dlss:{
            // DLSS Quality: 0 = Performance, 1 = Balanced, 2 = Quality, 3 = Ultra Performance,
            // 4 = DLAA. Canonical {UltraPerf, Perf, Balanced, Quality, Native} -> DLSS {3,0,1,2,4}.
            static const int32 dlssMap[] = { 3, 0, 1, 2, 4 };
            setCvarInt(TEXT("r.NGX.DLSS.Quality"), dlssMap[canonical]);
            break;
        }
        case E_UpscalingMethod::None:
        default:
            break;
    }
}

// ---------------------------------------------------------------------
// Frame Generation. Guarded on isFrameGenerationSupported() so a caller that skips the row
// visibility check (for example applyPreset applying a preset built for an RTX 40 series PC
// onto an RTX 30 series one) cannot silently turn on something the hardware cannot do.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setFrameGeneration(bool enabled){
    enabled = enabled && isFrameGenerationSupported();
    frameGenerationEnabled = enabled;
    setCvarInt(TEXT("r.Streamline.DLSSG.Enable"), enabled ? 1 : 0);

    if(enabled){
        // REQUIRED: VSync + Frame Generation causes stutter. Both lines are needed: the console
        // variable AND the engine's own setting (a later ApplySettings would turn VSync back on
        // from the engine's stored value otherwise).
        setCvarInt(TEXT("r.VSync"), 0);
        SetVSyncEnabled(false);
    }
}

// ---------------------------------------------------------------------
// Sharpening. NIS is only on when the value is above 0 AND DLSS is the active method;
// setUpscalingMethod handles turning it off or on when the method itself changes.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setSharpening(int32 newValue){
    sharpeningValue = newValue;
    // NVIDIA removed native DLSS sharpening (r.NGX.DLSS.Sharpness / r.NGX.DLSS.PreferNISSharpen,
    // plus the matching Blueprint functions) in DLSS UE plugin 8.3.0. The RTX UI Developer
    // Guidelines now say NIS is the preferred sharpening path for DLSS. This only sets NIS's
    // sharpening pass (r.NIS.Enable), NOT r.NIS.Upscaling: that variable controls NIS as a
    // spatial upscaler and must stay off while DLSS is the active upscaler, or the two plugins
    // fight over FViewFamily::SetPrimarySpatialUpscalerInterface.
    // Requires the NIS plugin to be enabled in the project.
    static const float steps[] = { 0.0f, 0.3f, 0.6f, 1.0f };
    const int32 index = FMath::Clamp(newValue, 0, 3);
    const bool nisOn = (index > 0) && (upscalingMethod == E_UpscalingMethod::Dlss);
    setCvarInt(TEXT("r.NIS.Enable"), nisOn ? 1 : 0);
    setCvarFloat(TEXT("r.NIS.Sharpness"), steps[index]);
}

// ---------------------------------------------------------------------
// Capability checks. These decide whether a row or an option even appears, not whether it is
// greyed out.
// ---------------------------------------------------------------------
bool UAwakenGameUserSettings::isDlssSupported() const{
    // The DLSS/Streamline plugin is enabled: defer to its own hardware and driver check. It
    // returns false on non-RTX hardware or old drivers, which is exactly the "disappear, not grey
    // out" behaviour wanted for the Upscaling row.
    return UDLSSLibrary::IsDLSSSupported();
}

// isDlssSupported() alone is true for RTX 20 and 30 series, which cannot run Frame Generation.
// That needs an RTX 40 series or newer, which is what the Streamline DLSS-G check answers.
bool UAwakenGameUserSettings::isFrameGenerationSupported() const{
    return isDlssSupported() && UStreamlineLibraryDLSSG::IsDLSSGSupported();
}

bool UAwakenGameUserSettings::isGIAllowed(UObject* worldContextObject) const{
    // Confirmed through a compiler error against the real 5.8 engine header:
    // UGameUserSettings::IsGlobalIlluminationAllowed(UObject* WorldContextObject) const.
    // The first assumption of a zero-argument signature was wrong.
    return Super::IsGlobalIlluminationAllowed(worldContextObject);
}
```

**Reading and writing a row by option (the switch the whole panel uses).**

```cpp
int32 UAwakenGameUserSettings::getOptionsValue(E_SettingsOption optionType) const{
    switch(optionType){
        case E_SettingsOption::Overall:              return GetOverallScalabilityLevel();
        case E_SettingsOption::GlobalIllumination:   return GetGlobalIlluminationQuality();
        case E_SettingsOption::Shadow:               return GetShadowQuality();
        case E_SettingsOption::AntiAliasing:         return GetAntiAliasingQuality();
        case E_SettingsOption::ViewDistance:         return GetViewDistanceQuality();
        case E_SettingsOption::TextureQuality:       return GetTextureQuality();
        case E_SettingsOption::Effects:              return GetVisualEffectQuality();
        case E_SettingsOption::Reflections:          return GetReflectionQuality();
        case E_SettingsOption::PostProcessing:       return GetPostProcessingQuality();
        case E_SettingsOption::LodBias:              return getLodBias();
        case E_SettingsOption::AnisotropicFiltering: return getAnisotropicFiltering();
        case E_SettingsOption::VolumetricFog:        return getVolumetricFogQuality();
        case E_SettingsOption::AmbientOcclusion:     return getAmbientOcclusion();
        case E_SettingsOption::Bloom:                return getBloomQuality();
        case E_SettingsOption::Upscaling:            return static_cast<int32>(getUpscalingMethod());
        case E_SettingsOption::UpscalingQuality:     return getUpscalingQuality();
        case E_SettingsOption::FrameGeneration:      return getFrameGeneration() ? 1 : 0;
        case E_SettingsOption::Sharpening:           return getSharpening();
        case E_SettingsOption::RayTracing:           return getRayTracingEnabled() ? 1 : 0;
        case E_SettingsOption::MotionBlur:           return getMotionBlurQuality();
        case E_SettingsOption::FoliageFadeOut:       return getFoliageFadeOut();
        default:
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: getOptionsValue: unhandled option %d"), *getUIRoleName(nullptr), static_cast<int32>(optionType));
            return 0;
    }
}

void UAwakenGameUserSettings::applyOptionValue(E_SettingsOption optionType, int32 value){
    switch(optionType){
        case E_SettingsOption::Overall:              SetOverallScalabilityLevel(value); break;
        case E_SettingsOption::GlobalIllumination:   SetGlobalIlluminationQuality(value); break;
        case E_SettingsOption::Shadow:               SetShadowQuality(value); break;
        case E_SettingsOption::AntiAliasing:         SetAntiAliasingQuality(value); break;
        case E_SettingsOption::ViewDistance:         SetViewDistanceQuality(value); break;
        case E_SettingsOption::TextureQuality:       SetTextureQuality(value); break;
        case E_SettingsOption::Effects:              SetVisualEffectQuality(value); break;
        case E_SettingsOption::Reflections:          SetReflectionQuality(value); break;
        case E_SettingsOption::PostProcessing:       SetPostProcessingQuality(value); break;
        case E_SettingsOption::LodBias:              setLodBias(value); break;
        case E_SettingsOption::AnisotropicFiltering: setAnisotropicFiltering(value); break;
        case E_SettingsOption::VolumetricFog:        setVolumetricFogQuality(value); break;
        case E_SettingsOption::AmbientOcclusion:     setAmbientOcclusion(value); break;
        case E_SettingsOption::Bloom:                setBloomQuality(value); break;
        case E_SettingsOption::Upscaling:            setUpscalingMethod(static_cast<E_UpscalingMethod>(value)); break;
        case E_SettingsOption::UpscalingQuality:     setUpscalingQuality(value); break;
        case E_SettingsOption::FrameGeneration:      setFrameGeneration(value > 0); break;
        case E_SettingsOption::Sharpening:           setSharpening(value); break;
        case E_SettingsOption::RayTracing:           setRayTracingEnabled(value > 0); break;
        case E_SettingsOption::MotionBlur:           setMotionBlurQuality(value); break;
        case E_SettingsOption::FoliageFadeOut:       setFoliageFadeOut(value); break;
        default:
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: applyOptionValue: unhandled option %d"), *getUIRoleName(nullptr), static_cast<int32>(optionType));
            break;
    }
}
```

**Startup, presets and the benchmark.**

```cpp
// Call once after the settings are loaded (the game instance Init, below) so every console
// variable matches the saved config values, not just the engine defaults.
void UAwakenGameUserSettings::applyNonNativeSettings(){
    ensureStorage();
    // AWAKEN: a config copied from a PC with DLSS must not enable DLSS on a PC without it.
    if(upscalingMethod == E_UpscalingMethod::Dlss && !isDlssSupported()){
        upscalingMethod = E_UpscalingMethod::Fsr;
    }
    setLodBias(lodBias);
    setAnisotropicFiltering(anisotropicFiltering);
    setBloomQuality(bloomQuality);
    setVolumetricFogQuality(volumetricFogQuality);
    setAmbientOcclusion(ambientOcclusion);
    setMotionBlurQuality(motionBlurQuality);
    setFoliageFadeOut(foliageFadeOut);
    setRayTracingEnabled(rayTracingEnabled);
    setUpscalingMethod(upscalingMethod); // also re-applies upscalingQuality
    if(upscalingMethod == E_UpscalingMethod::Dlss){
        setFrameGeneration(frameGenerationEnabled);
        setSharpening(sharpeningValue);
    }
}

// ---------------------------------------------------------------------
// ApplyPreset. Finds the DT_GraphicsPresets row for this tier and the current isDlssSupported()
// result, then applies every column. Upscaling is applied before its three dependents (Super
// Resolution, Frame Generation, Sharpening) because they read upscalingMethod internally.
// Frame Generation is additionally clamped to what the PC can do: a High or Ultra DLSS preset
// authored for an RTX 40 series PC must not turn Frame Generation on for an RTX 20 or 30 series.
// ---------------------------------------------------------------------
const FS_GraphicsPresetRow* UAwakenGameUserSettings::findPreset(int32 tier, bool dlssVariant) const{
    const UDA_SettingsConfig* config = getConfig();
    UDataTable* presetsTable = (config != nullptr) ? config->graphicsPresets.LoadSynchronous() : nullptr;
    if(presetsTable == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: DT_GraphicsPresets is not set in DA_SettingsConfig"), *getUIRoleName(nullptr));
        return nullptr;
    }
    const FS_GraphicsPresetRow* foundRow = nullptr;
    presetsTable->ForeachRow<FS_GraphicsPresetRow>(TEXT("findPreset"),
        [&foundRow, tier, dlssVariant](const FName& /*key*/, const FS_GraphicsPresetRow& row){
            if(foundRow == nullptr && row.tier == tier && row.dlssVariant == dlssVariant){
                foundRow = &row;
            }
        });
    return foundRow;
}

void UAwakenGameUserSettings::applyPreset(int32 tier){
    tier = FMath::Clamp(tier, 0, 3);
    const bool dlss = isDlssSupported();
    const FS_GraphicsPresetRow* foundRow = findPreset(tier, dlss);
    if(foundRow == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: applyPreset: no DT_GraphicsPresets row for tier %d, DLSS %d"), *getUIRoleName(nullptr), tier, dlss ? 1 : 0);
        return;
    }

    // Overall first, as the old logic did.
    applyOptionValue(E_SettingsOption::Overall, tier);

    // Global Illumination is applied like every other option even though its row may be hidden
    // in the panel. Hardware that does not allow GI is assumed to ignore the value harmlessly
    // (unverified; see Appendix F.1).
    applyOptionValue(E_SettingsOption::GlobalIllumination, foundRow->globalIllumination);
    applyOptionValue(E_SettingsOption::Shadow, foundRow->shadow);
    applyOptionValue(E_SettingsOption::AntiAliasing, foundRow->antiAliasing);
    applyOptionValue(E_SettingsOption::ViewDistance, foundRow->viewDistance);
    applyOptionValue(E_SettingsOption::TextureQuality, foundRow->textureQuality);
    applyOptionValue(E_SettingsOption::Effects, foundRow->effects);
    applyOptionValue(E_SettingsOption::Reflections, foundRow->reflections);
    applyOptionValue(E_SettingsOption::PostProcessing, foundRow->postProcessing);
    applyOptionValue(E_SettingsOption::LodBias, foundRow->lodBias);
    applyOptionValue(E_SettingsOption::AnisotropicFiltering, foundRow->anisotropicFiltering);
    applyOptionValue(E_SettingsOption::VolumetricFog, foundRow->volumetricFog);
    applyOptionValue(E_SettingsOption::AmbientOcclusion, foundRow->ambientOcclusion);
    applyOptionValue(E_SettingsOption::Bloom, foundRow->bloom);

    // Upscaling before its dependents (Super Resolution, Frame Generation, Sharpening).
    applyOptionValue(E_SettingsOption::Upscaling, foundRow->upscaling);
    applyOptionValue(E_SettingsOption::UpscalingQuality, foundRow->upscalingQuality);

    // Never let a preset turn Frame Generation on for a PC that cannot do it.
    const int32 frameGenValue = isFrameGenerationSupported() ? foundRow->frameGeneration : 0;
    applyOptionValue(E_SettingsOption::FrameGeneration, frameGenValue);
    applyOptionValue(E_SettingsOption::Sharpening, foundRow->sharpening);

    applyOptionValue(E_SettingsOption::RayTracing, foundRow->rayTracing);
    applyOptionValue(E_SettingsOption::MotionBlur, foundRow->motionBlur);
    applyOptionValue(E_SettingsOption::FoliageFadeOut, foundRow->foliageFadeOut);

    // AWAKEN (see "Which call makes a quality level take effect" below): nothing else applies
    // the engine quality levels set above. This call is harmless if the engine already did.
    ApplyNonResolutionSettings();

    SaveSettings();
}

void UAwakenGameUserSettings::applyRecommendedGraphics(){
    const UDA_SettingsConfig* config = getConfig();
    const int32 fallback = (config != nullptr) ? config->fallbackTier : 1;
    applyPreset(benchmarkTier >= 0 ? benchmarkTier : fallback);
}

bool UAwakenGameUserSettings::shouldRunInitialBenchmark() const{
    const UDA_SettingsConfig* config = getConfig();
    const int32 maximum = (config != nullptr) ? config->maximumBenchmarkAttempts : 2;
    return benchmarkTier < 0 && benchmarkAttempts < maximum;
}

// ---------------------------------------------------------------------
// Measures the PC once. Stores a tier on a valid result; leaves benchmarkTier at -1 on an
// invalid one so the caller (runFirstLaunchSetup) decides the fallback. Does not call
// ApplyHardwareBenchmarkResults(): applyPreset is the only thing allowed to set option values
// from a benchmark result.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::runBenchmark(int32 workScale, float cpuMultiplier, float gpuMultiplier){
    RunHardwareBenchmark(workScale, cpuMultiplier, gpuMultiplier);

    const bool benchmarkValid = (GetLastCPUBenchmarkResult() > 0.f) && (GetLastGPUBenchmarkResult() > 0.f);
    if(!benchmarkValid){
        return; // benchmarkTier stays -1; the caller decides the fallback.
    }

    int32 tier = GetOverallScalabilityLevel(); // -1 if the categories disagree, else 0..4

    if(tier < 0){
        // Mixed result: fall back to the WORST category present rather than averaging, so the
        // game never promises more performance than the PC has.
        tier = FMath::Min(GetViewDistanceQuality(),
            FMath::Min(GetAntiAliasingQuality(),
            FMath::Min(GetShadowQuality(),
            FMath::Min(GetGlobalIlluminationQuality(),
            FMath::Min(GetReflectionQuality(),
            FMath::Min(GetPostProcessingQuality(),
            FMath::Min(GetTextureQuality(), GetVisualEffectQuality())))))));
    }

    benchmarkTier = FMath::Clamp(tier, 0, 3); // fold the engine's Cinematic (4) into our Ultra (3)
    benchmarkAttempts = 0;
    SaveSettings();
}

// ---------------------------------------------------------------------
// First-launch entry point, called from the loading cover only when shouldRunInitialBenchmark()
// is true. The attempt count is saved BEFORE the run so a crash or hang during the benchmark
// still counts as an attempt.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::runFirstLaunchSetup(int32 workScale, float cpuMultiplier, float gpuMultiplier){
    benchmarkAttempts++;
    SaveSettings();

    runBenchmark(workScale, cpuMultiplier, gpuMultiplier);

    // Medium (1) is the failure fallback.
    const UDA_SettingsConfig* config = getConfig();
    const int32 fallback = (config != nullptr) ? config->fallbackTier : 1;
    applyPreset(benchmarkTier >= 0 ? benchmarkTier : fallback);
}

// AWAKEN: dev command support only.
void UAwakenGameUserSettings::resetBenchmarkState(){
    benchmarkTier = -1;
    benchmarkAttempts = 0;
    SaveSettings();
}
```

**Monitor Select and the risky rows (display).**

```cpp
// ---------------------------------------------------------------------
// Monitor Select.
//
// getMonitorNames(): documented 5.8 API (FDisplayMetrics::RebuildDisplayMetrics and
// FMonitorInfo::FriendlyName). The old name FDisplayMetrics::GetDisplayMetrics was REMOVED in
// 5.8 and fails to compile; RebuildDisplayMetrics is its documented
// replacement with the same signature. FriendlyName was added in 5.8 because ::Name is not
// presentable.
//
// setActiveMonitor(): UNVERIFIED, never compiled or run on two
// monitors. UGameUserSettings has no public SetDisplayIndex or SetDisplayID setter, only getters.
// The 5.8 multi-monitor change added the r.SetRes.MonitorIndex console variable as the
// counterpart of r.SetRes for choosing a monitor, and the engine writes DisplayIndex and
// DisplayID into the user settings once the window has actually moved (after a drag or an
// Alt+Enter), not necessarily the moment the variable is set. Before treating Monitor Select as
// done: compile, run with two or more monitors, confirm the window moves, and confirm
// GetDisplayIndex() reflects it. If it does not move: SWindow::MoveWindowTo() through
// GEngine->GameViewport->GetWindow() (Slate and ApplicationCore).
// ---------------------------------------------------------------------
TArray<FString> UAwakenGameUserSettings::getMonitorNames() const{
    FDisplayMetrics metrics;
    FDisplayMetrics::RebuildDisplayMetrics(metrics);
    TArray<FString> names;
    names.Reserve(metrics.MonitorInfo.Num());
    for(const FMonitorInfo& monitor : metrics.MonitorInfo){
        names.Add(monitor.FriendlyName.IsEmpty() ? monitor.Name : monitor.FriendlyName);
    }
    return names;
}

void UAwakenGameUserSettings::setActiveMonitor(int32 monitorIndex){
    FDisplayMetrics metrics;
    FDisplayMetrics::RebuildDisplayMetrics(metrics);
    if(!metrics.MonitorInfo.IsValidIndex(monitorIndex)){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: setActiveMonitor: index %d out of range (%d monitors found)"), *getUIRoleName(nullptr), monitorIndex, metrics.MonitorInfo.Num());
        return;
    }
    setCvarInt(TEXT("r.SetRes.MonitorIndex"), monitorIndex);
    ApplyResolutionSettings(false);
}

int32 UAwakenGameUserSettings::getActiveMonitorIndex() const{
    return GetDisplayIndex();
}

TArray<FIntPoint> UAwakenGameUserSettings::getSupportedResolutionList() const{
    TArray<FIntPoint> list;
    UKismetSystemLibrary::GetSupportedFullscreenResolutions(list);
    return list;
}

// AWAKEN: the risky rows (Step 13.6).
void UAwakenGameUserSettings::beginRiskyChange(E_RiskyChange kind, int32 newValue){
    if(pendingRisky.kind != E_RiskyChange::None){
        discardRiskyChange();   // two pending changes never exist at once
    }
    pendingRisky.kind = kind;
    pendingRisky.previousMonitorIndex = GetDisplayIndex();
    pendingRisky.previousHdr = IsHDREnabled();
    switch(kind){
        case E_RiskyChange::ScreenMode:
            SetFullscreenMode(static_cast<EWindowMode::Type>(newValue));
            ApplyResolutionSettings(false);
            break;
        case E_RiskyChange::Resolution:{
            const TArray<FIntPoint> list = getSupportedResolutionList();
            if(list.IsValidIndex(newValue)){
                SetScreenResolution(list[newValue]);
                ApplyResolutionSettings(false);
            }
            break;
        }
        case E_RiskyChange::Monitor:
            setActiveMonitor(newValue);
            break;
        case E_RiskyChange::Hdr:
            EnableHDRDisplayOutput(newValue > 0, GetHDRDisplayOutputNits()); // confirm the nits getter name (F.1)
            break;
        default:
            break;
    }
}

void UAwakenGameUserSettings::keepRiskyChange(){
    if(pendingRisky.kind == E_RiskyChange::ScreenMode || pendingRisky.kind == E_RiskyChange::Resolution){
        ConfirmVideoMode();
    }
    pendingRisky = FS_PendingRiskyChange();
    SaveSettings();     // raises Settings.Changed
}

void UAwakenGameUserSettings::discardRiskyChange(){
    switch(pendingRisky.kind){
        case E_RiskyChange::ScreenMode:
        case E_RiskyChange::Resolution:
            RevertVideoMode();
            break;
        case E_RiskyChange::Monitor:
            setActiveMonitor(pendingRisky.previousMonitorIndex);
            break;
        case E_RiskyChange::Hdr:
            EnableHDRDisplayOutput(pendingRisky.previousHdr, GetHDRDisplayOutputNits());
            break;
        default:
            break;
    }
    pendingRisky = FS_PendingRiskyChange();
}
```

**The Awaken additions: single-number values, `Settings.Changed`, the saved language and device.**

```cpp
void UAwakenGameUserSettings::ensureStorage(){
    const UDA_SettingsConfig* config = getConfig();
    const int32 count = static_cast<int32>(E_SettingsValue::Count);
    while(numberValues.Num() < count){
        const FS_SettingsValueRange* range = (config != nullptr) ? config->findRange(static_cast<E_SettingsValue>(numberValues.Num())) : nullptr;
        numberValues.Add(range != nullptr ? range->defaultValue : 0.0f);
    }
}

float UAwakenGameUserSettings::getValue(E_SettingsValue value) const{
    const int32 index = static_cast<int32>(value);
    if(numberValues.IsValidIndex(index)){
        return numberValues[index];
    }
    const UDA_SettingsConfig* config = getConfig();
    const FS_SettingsValueRange* range = (config != nullptr) ? config->findRange(value) : nullptr;
    return range != nullptr ? range->defaultValue : 0.0f;
}

void UAwakenGameUserSettings::setValue(E_SettingsValue value, float newValue, bool commit){
    ensureStorage();
    const UDA_SettingsConfig* config = getConfig();
    const FS_SettingsValueRange* range = (config != nullptr) ? config->findRange(value) : nullptr;
    if(range != nullptr){
        // The lower limit of the screen effect intensity is above zero here (B17 3.13).
        newValue = FMath::Clamp(newValue, range->minimum, range->maximum);
    }
    numberValues[static_cast<int32>(value)] = newValue;
    if(commit){
        SaveSettings();     // raises Settings.Changed
    }else{
        broadcastChanged(); // a slider being dragged: tell the others, do not write the disk
    }
}

void UAwakenGameUserSettings::resetValue(E_SettingsValue value){
    const UDA_SettingsConfig* config = getConfig();
    const FS_SettingsValueRange* range = (config != nullptr) ? config->findRange(value) : nullptr;
    setValue(value, range != nullptr ? range->defaultValue : 0.0f, true);
}

void UAwakenGameUserSettings::setOutputDeviceId(const FString& deviceId){
    outputDeviceId = deviceId;
    SaveSettings();
}

void UAwakenGameUserSettings::setCultureName(const FString& culture){
    cultureName = culture;
    SaveSettings();
}

// Every save raises Settings.Changed once. The panels call SaveSettings after
// each change, so Graphics needs no new node. The engine's own ApplySettings also saves, so a
// Settings.Changed may arrive without a player change: every reader only re-reads its values
// (no payload, D-3), so an extra message is harmless.
void UAwakenGameUserSettings::SaveSettings(){
    Super::SaveSettings();
    broadcastChanged();
}

void UAwakenGameUserSettings::broadcastChanged() const{
    UGameInstance* gameInstance = GEngine->GetWorldContexts().Num() > 0 ? GEngine->GetWorldContexts()[0].OwningGameInstance : nullptr;
    if(gameInstance == nullptr){
        return;
    }
    UGameplayMessageSubsystem* router = gameInstance->GetSubsystem<UGameplayMessageSubsystem>();
    if(router == nullptr){
        return;
    }
    FS_SettingsChangedMessage message;
    router->BroadcastMessage(T_Settings_Changed, message);
}
```

`UDA_SettingsConfig::GetPrimaryAssetId` and `findRange` are the usual two lines (a `FPrimaryAssetId("SettingsConfig", GetFName())` and a loop over `valueRanges`).

**Startup (the Reference Project's Fix 1).** The Reference Project re-applied the saved values once from its game instance's `Init`; the engine does not restore these variables by itself. Do the same in C++ in the project's game instance, after `Super::Init()` (Doc B19 class table):

```cpp
void UAwakenGameInstance::Init(){
    Super::Init();
    if(UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get()){
        settings->applyNonNativeSettings();
    }else{
        // The project's Game User Settings Class is not UAwakenGameUserSettings (Step 13.4).
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] Settings: the Game User Settings Class is not AwakenGameUserSettings"), *getUIRoleName(nullptr));
    }
}
```

The Reference Project's own cast had an unwired `CastFailed` pin (a silent no-op); the log line above is the fix its notes asked for. This runs before any widget exists, so every console variable is right before the Main Menu draws. R09 and R10 read their own values at boot (R09 3.12, R10 3.5).

**Console variable names to confirm (at the first run, Checkpoint 13).** FSR: type `r.FidelityFX.FSR.Enabled` in the console. The Reference Project started from the FSR 3.1.4 plugin's `r.FidelityFX.FSR3.*` names and settled on `r.FidelityFX.FSR.*` for the UE 5.8 plugin; if the variable is missing in your plugin version, try the other spelling and change `setUpscalingMethod` and `setUpscalingQuality` (**and the FSR quality-mode values**, which the plugin guide lists). A wrong name does nothing silently except one log line.

**Which call makes a quality level take effect (open in the Reference Project).** `SetShadowQuality` and its seven siblings and `SetOverallScalabilityLevel` store a level; the engine applies the stored levels in `ApplyNonResolutionSettings()` (and in `ApplySettings`). The Reference Project's panel graphs call `ApplyOptionValue` and then `SaveSettings()` and **never** an apply call, and its notes record no test that the picture changes. `applyPreset` here ends with `ApplyNonResolutionSettings()` (AWAKEN). **Test:** change Shadow in the panel with the Output Log open and check `sg.ShadowQuality`; if it did not change, add the engine node `Apply Non Resolution Settings` after `applyOptionValue` in `OnOptionChanged` (Step 13.16). Record the result in Appendix F.1.

> **Plugins.** `DLSSBlueprint` and `StreamlineDLSSGBlueprint` (Step 1.2) are the **NVIDIA** modules; FSR is the AMD FidelityFX plugin; sharpening needs the **NIS** plugin. All must be enabled in the `.uproject` (Step 1.1). On a PC without an RTX card the DLSS entry is removed from the Upscaling list (Step 13.16) and the presets use the `dlssVariant == false` rows.

> **Measure the benchmark.** `RunHardwareBenchmark` is synchronous (it blocks until done) and the Reference Project never measured how long it takes; its notes say Windows may mark the window "not responding" if it is long. Log the time before and after on a low-end and a high-end PC (a measured task, Step 14.4). The Reference Project's loading bar already runs it **after** the fill animation has finished, with the bar full and the text on screen (Step 13.13).

**The lines that are new in The Awaken (review them here).**

| Where | What | Why |
|---|---|---|
| `getConfig`, `findPreset` | Presets table reached through `DA_SettingsConfig`, not a fixed path | A moved asset cannot break `applyPreset` |
| `applyNonNativeSettings` | DLSS saved but not supported falls back to FSR | A copied config must not turn DLSS on without a card; also closes the Reference Project's "edge case" where the Upscaling row would show a stale entry |
| `applyPreset` | `ApplyNonResolutionSettings()` before saving | The Reference Project showed no call that applies quality levels (test above) |
| `beginRiskyChange`, `keepRiskyChange`, `discardRiskyChange`, `getSupportedResolutionList` | Keep or Discard for Screen Mode, Resolution, Monitor, HDR | Designed in the Reference Project, never built (Step 13.6) |
| `ensureStorage`, `getValue`, `setValue`, `resetValue` | Volumes, grade, comfort, gamepad values in the same local file | D-27 |
| `SaveSettings` override, `broadcastChanged` | `Settings.Changed` after every save | The other frameworks listen to it (D-35) |
| `UAwakenGameInstance::Init` | Log line on a cast failure | The Reference Project's unwired `CastFailed` |
| `resetBenchmarkState` | Benchmark tier -1, attempts 0, saved | The dev command `Awaken.Settings.ResetBenchmark` (Step 14.2) needs it; the members are protected |

Everything else is the Reference Project's.

### Step 13.6 — Display options and the Keep or Discard rule (PROPOSED design)

**The Reference Project designed this and never built it.** Its Display notes decided: no Apply button; every row applies at once; Screen Mode, Resolution and Monitor ask Keep or Discard because a bad choice can leave the game unreachable (wrong monitor, an unsupported resolution). This step adopts that, **adds HDR** to the risky rows (designer decision for v3), and wraps the engine calls. The code is in Step 13.5 (`beginRiskyChange`, `keepRiskyChange`, `discardRiskyChange`, `getMonitorNames`, `setActiveMonitor`, `getSupportedResolutionList`); the panel is Step 13.19.

| Row | Engine call | Keep or Discard? |
|---|---|---|
| Screen Mode (Fullscreen, Windowed Fullscreen, Windowed) | `SetFullscreenMode` then `ApplyResolutionSettings(false)` | Yes |
| Resolution | list from `GetSupportedFullscreenResolutions` (re-read after a Monitor change); `SetScreenResolution` then `ApplyResolutionSettings(false)` | Yes |
| Monitor | `getMonitorNames()` then `setActiveMonitor` | Yes |
| HDR on or off | `SupportsHDRDisplayOutput` gates the entry; `EnableHDRDisplayOutput(enabled, nits)` | Yes |
| Frame Rate limit | `SetFrameRateLimit` then `ApplySettings(false)` (30, 60, 90, 120, 144, Unlimited; the list is data) | No |
| VSync | `SetVSyncEnabled` then `ApplySettings(false)` (frame generation turns it off, Step 13.5) | No |
| Brightness, Saturation, Contrast | `setValue(...)` and the display grade below | No (live) |
| HDR calibration (paper white nits) | `hdrNitsSteps` data; engine HDR nits | No (live) |

**Which revert call per row (the Reference Project's Section 5).** Screen Mode and Resolution use the engine's own pair: **Keep calls `ConfirmVideoMode()`, Discard or timeout calls `RevertVideoMode()`** (the engine also has `GetLastConfirmedScreenResolution()` and `GetLastConfirmedFullscreenMode()`). Monitor keeps the previous index itself (`pendingRisky.previousMonitorIndex`) and calls `setActiveMonitor(previous)`. The Reference Project noted that `GetLastConfirmedDisplayIndex()` and `GetLastConfirmedDisplayID()` suggest the engine may have a native confirm and revert path for the monitor too, **and did not check it**: check it before relying on the manual version (Appendix F.1).

> **UNVERIFIED (carried over).** The Reference Project's Monitor Select used the 5.8 variable `r.SetRes.MonitorIndex` and was **never compiled or run on two monitors**. `ConfirmVideoMode`, `RevertVideoMode` and the "last confirmed" getters are documented engine calls that its notes also did not test. Build Monitor and HDR **last**, test them on a two-monitor PC, and if the window does not move use `SWindow::MoveWindowTo` through `GEngine->GameViewport->GetWindow()`. Record the result in Appendix F.1. A failed engine call here is a reason to change the call, not the Keep or Discard design.

**Reset while a change is pending** (from the Reference Project's Display notes): the panel first runs **Discard** for the pending row (and closes the overlay), then runs its normal Reset. Reset always wins (Step 13.19).

**The display grade (Brightness, Saturation, Contrast) — PROPOSED, never built in the Reference Project.** `UDisplayGradeSubsystem` is a `UWorldSubsystem`, created only where there is a local player (never on a dedicated server). It spawns one **unbound** `APostProcessVolume` with a high priority holding a dynamic material instance of `DA_SettingsConfig.displayGradeMaterial`, and sets the three scalar parameters from `getValue(Brightness/Saturation/Contrast)` when the world starts and on `Settings.Changed`. Rules:
- The material blends **after the tonemapper** (blendable location "After Tonemapping"), so it grades the final image and never weakens the screen effects that warn of illness, tiredness and low health (B17 3.13, screen effect intensity floor).
- It applies only in SDR. When HDR is on, the three sliders are hidden and the HDR nits row is shown instead.
- It does not poll: it updates the material from the message only.

Create the material (three scalar parameters named `Brightness`, `Saturation`, `Contrast`) as an art task.

`Public/SettingsFramework/DisplayGradeSubsystem.h` and `Private/SettingsFramework/DisplayGradeSubsystem.cpp`:

```cpp
// .h
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "DisplayGradeSubsystem.generated.h"

class APostProcessVolume;
class UMaterialInstanceDynamic;

UCLASS()
class THEAWAKEN_API UDisplayGradeSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void OnWorldBeginPlay(UWorld& world) override;
    virtual void Deinitialize() override;

    // Reads the three values and the HDR state and writes the material. Called on start and on Settings.Changed.
    void refresh();

private:
    void onSettingsChanged(FGameplayTag channel, const FS_SettingsChangedMessage& message);

    UPROPERTY()
    TObjectPtr<APostProcessVolume> volume;

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> material;

    FGameplayMessageListenerHandle listenerHandle;
};

// .cpp
#include "SettingsFramework/DisplayGradeSubsystem.h"
#include "SettingsFramework/AwakenGameUserSettings.h"
#include "SettingsFramework/DA_SettingsConfig.h"
#include "UIFramework/AwakenUISettings.h"
#include "Engine/PostProcessVolume.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/GameInstance.h"

bool UDisplayGradeSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    // No grade on a dedicated server (no screen) or in an editor preview world.
    return world != nullptr && world->IsGameWorld() && world->GetNetMode() != NM_DedicatedServer;
}

void UDisplayGradeSubsystem::OnWorldBeginPlay(UWorld& world){
    Super::OnWorldBeginPlay(world);
    const UDA_SettingsConfig* config = GetDefault<UAwakenUISettings>()->settingsConfig.LoadSynchronous();
    UMaterialInterface* base = (config != nullptr) ? config->displayGradeMaterial.LoadSynchronous() : nullptr;
    if(base == nullptr){
        return; // the grade material is an art task; until it exists there is no grade
    }
    FActorSpawnParameters parameters;
    volume = world.SpawnActor<APostProcessVolume>(parameters);
    volume->bUnbound = true;
    volume->Priority = 1000.0f;
    material = UMaterialInstanceDynamic::Create(base, this);
    volume->Settings.AddBlendable(material, 1.0f);
    if(UGameInstance* gameInstance = world.GetGameInstance()){
        if(UGameplayMessageSubsystem* router = gameInstance->GetSubsystem<UGameplayMessageSubsystem>()){
            listenerHandle = router->RegisterListener(T_Settings_Changed, this, &UDisplayGradeSubsystem::onSettingsChanged);
        }
    }
    refresh();
}

void UDisplayGradeSubsystem::Deinitialize(){
    listenerHandle.Unregister();
    Super::Deinitialize();
}

void UDisplayGradeSubsystem::onSettingsChanged(FGameplayTag channel, const FS_SettingsChangedMessage& message){
    refresh();
}

void UDisplayGradeSubsystem::refresh(){
    UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings == nullptr || material == nullptr){
        return;
    }
    // SDR only: with HDR on the three values must not grade the image.
    const bool grade = !settings->IsHDREnabled();
    material->SetScalarParameterValue(TEXT("Brightness"), grade ? settings->getValue(E_SettingsValue::Brightness) : 1.0f);
    material->SetScalarParameterValue(TEXT("Saturation"), grade ? settings->getValue(E_SettingsValue::Saturation) : 1.0f);
    material->SetScalarParameterValue(TEXT("Contrast"), grade ? settings->getValue(E_SettingsValue::Contrast) : 1.0f);
}
```

The neutral values (1.0 each) and the ranges of the three values are PROPOSED (set them in `valueRanges`; Brightness 0.5 to 1.5, Saturation 0 to 2, Contrast 0.5 to 1.5, default 1). `IsHDREnabled` is an engine getter to confirm (Appendix F.1).

**HDR calibration** is the one number row under HDR (paper white nits), a first step; a full image-based calibration screen is future scope, as in the Reference Project's notes.

### Step 13.7 — The generic confirm overlay (the Keep or Discard dialog)

**The Reference Project designed a generic dialog** (one text, up to three buttons, a timeout owned by the dialog, a default button that "answers" when the time runs out) and **never built it**. B16 and Step 9.7 already ask for one confirmation widget; build it **once** here and use it for Keep or Discard, Start Again, the handover confirmation, the saves-pending prompt and the key-conflict question (Step 13.9).

- It is `UI.Screen.Confirm` on the **Overlay** layer, **takes input** (cursor shown, look off, B17 3.2). Register it in `DA_UIScreenRegistry`; its class is `UConfirmOverlayWidget : UScreenBaseWidget`, with a Blueprint child that has three buttons, a message text and a countdown text.
- A caller never holds the widget. It raises the message **`UI.Request.ShowConfirm`** (`FS_UIShowConfirmMessage`, Step 13.3) with a `requestId`, a message key, one to three button keys, an optional `timeoutSeconds` and a `defaultButtonIndex`.
- The widget knows nothing about what a button means. When a button is pressed, or the timer reaches 0 (which behaves as the `defaultButtonIndex` button, with `timedOut = true`), it raises **`UI.Confirm.Answered`** (`FS_UIConfirmAnsweredMessage`) and closes.
- The caller listens for `UI.Confirm.Answered`, compares `requestId`, and acts. Keep or Discard: button 0 is Keep and button 1 is Discard, `defaultButtonIndex` = 1, `timeoutSeconds` = `DA_SettingsConfig.confirmTimeoutSeconds` (10).
- Only one confirm overlay is shown at a time; a second request while one is open is queued behind it. A scene start or a loading cover closes it as an unanswered request, and the **caller treats a close with no answer as Discard**.
- Gamepad: the focus starts on the **safe** button, the one the timeout would press (`defaultButtonIndex`). For Keep or Discard that is **Discard**, so a stray press can never lock in a change the player has not seen working.

**How the manager hands over the message.** Add to `ULocalUIManager`: a listener for `UI.Request.ShowConfirm` (in `registerMessageListeners()`), a queue `TArray<FS_UIShowConfirmMessage> pendingConfirms`, and `bool takeNextConfirm(FS_UIShowConfirmMessage& out)`. The handler pushes the message and, if `UI.Screen.Confirm` is not open, calls `openScreen(T_UI_Screen_Confirm, FGuid(), refusal)`. The widget takes its message when it is activated, and when it closes the manager opens the screen again if the queue is not empty.

`Public/UIFramework/ConfirmOverlayWidget.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UIFramework/ScreenBaseWidget.h"
#include "SettingsFramework/01Structs/S_SettingsFramework.h"
#include "ConfirmOverlayWidget.generated.h"

UCLASS(Abstract)
class THEAWAKEN_API UConfirmOverlayWidget : public UScreenBaseWidget{
    GENERATED_BODY()

public:
    // The Blueprint child shows the text, builds one button per entry and focuses the safe button.
    UFUNCTION(BlueprintImplementableEvent, Category="Confirm")
    void onConfigured(const FText& message, const TArray<FText>& buttonTexts, int32 safeButtonIndex);

    // Called each second while a timeout runs; secondsLeft counts down to 0.
    UFUNCTION(BlueprintImplementableEvent, Category="Confirm")
    void onCountdown(int32 secondsLeft);

    // The Blueprint button calls this with its index.
    UFUNCTION(BlueprintCallable, Category="Confirm")
    void pressButton(int32 buttonIndex);

protected:
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;

private:
    void tickSecond();
    void answer(int32 buttonIndex, bool timedOut);

    FS_UIShowConfirmMessage current;
    int32 secondsLeft = 0;
    bool answered = false;
    FTimerHandle countdownHandle;
};
```

`Private/UIFramework/ConfirmOverlayWidget.cpp`

```cpp
#include "UIFramework/ConfirmOverlayWidget.h"
#include "UIFramework/LocalUIManager.h"
#include "SettingsFramework/02Tags/T_SettingsFramework.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"

void UConfirmOverlayWidget::NativeOnActivated(){
    Super::NativeOnActivated();
    ULocalUIManager* manager = GetOwningLocalPlayer()->GetSubsystem<ULocalUIManager>();
    if(manager == nullptr || !manager->takeNextConfirm(current)){
        requestClose();
        return;
    }
    answered = false;
    TArray<FText> texts;
    for(int32 index = 0; index < current.buttonKeys.Num(); index++){
        texts.Add(manager->resolveText(current.buttonKeys[index]));
    }
    onConfigured(manager->resolveText(current.messageKey), texts, current.defaultButtonIndex);
    if(current.timeoutSeconds > 0.0f){
        secondsLeft = FMath::CeilToInt(current.timeoutSeconds);
        onCountdown(secondsLeft);
        // One-second timer of the game instance's timer manager: no Tick, no polling.
        GetGameInstance()->GetTimerManager().SetTimer(countdownHandle, this, &UConfirmOverlayWidget::tickSecond, 1.0f, true);
    }
}

void UConfirmOverlayWidget::NativeOnDeactivated(){
    GetGameInstance()->GetTimerManager().ClearTimer(countdownHandle);
    Super::NativeOnDeactivated();
}

void UConfirmOverlayWidget::tickSecond(){
    secondsLeft--;
    onCountdown(FMath::Max(secondsLeft, 0));
    if(secondsLeft <= 0){
        answer(current.defaultButtonIndex, true);   // behaves as the default button
    }
}

void UConfirmOverlayWidget::pressButton(int32 buttonIndex){
    answer(buttonIndex, false);
}

void UConfirmOverlayWidget::answer(int32 buttonIndex, bool timedOut){
    if(answered){
        return;
    }
    answered = true;
    GetGameInstance()->GetTimerManager().ClearTimer(countdownHandle);
    if(UGameplayMessageSubsystem* router = GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>()){
        FS_UIConfirmAnsweredMessage message;
        message.requestId = current.requestId;
        message.buttonIndex = buttonIndex;
        message.timedOut = timedOut;
        router->BroadcastMessage(T_UI_Confirm_Answered, message);
    }
    requestClose();
}
```

Add the two tags `UI.Request.ShowConfirm` and `UI.Confirm.Answered` and the screen tag `UI.Screen.Confirm` (Appendix C); `T_UI_Confirm_Answered` is declared in `T_UIFramework.h`. This extends the request path of Step 4.2 by one request; nothing else in Step 4 changes.

### Step 13.8 — Audio: volumes and output device

**Volumes — one owner, one applier.** The settings class **owns** the five slider values (`E_SettingsValue::VolumeMaster` to `VolumeAmbient`, 0 to 1, defaults from the data ranges). **Doc R09 applies them**: on `Settings.Changed` it re-reads the five numbers (`getValue`) and sets its bus levels, and it applies them once at boot before the Main Menu draws (R09 3.12). The UI never touches a bus. The UI bus follows the Effects slider (R09, PROPOSED). The Reference Project applied the sound mix from inside its widgets (the code was not supplied) and saved the volumes in a game-instance SaveGame; **neither is ported** (D-27, D-28). The panel is Step 13.18.

**Dragging a slider** calls `setValue(volume, v, false)` on each change (stores the value, raises `Settings.Changed`, no disk write) and `setValue(volume, v, true)` once when the slider is **released** (D-29). R09's re-read is five reads, cheap enough for every drag step.

**Output device — the Reference Project's built logic, ported (D-36).** The Reference Project listed output devices and swapped them in its game-instance Blueprint with four events, and **that logic works**, so it is ported as it is, into one game-instance subsystem. R09 3.12 lists five sliders only, so this is a **request to the Doc R09 owner** (a change report to R09): R09 may take the subsystem over unchanged, or it stays in the settings framework until R09 does. What the four Blueprint events did:

| Reference event | What it did | Here |
|---|---|---|
| `AutoSwapOutputDevice` | Binds `DefaultRenderDeviceChanged` of the audio device notification subsystem, then calls `GetAvailableAudioOutputDevices` with `OnGotStartupOutputDevices` | `start()` |
| `OnGotStartupOutputDevices(devices)` | Loops (with break) over the devices; at the first with `bIsSystemDefault` calls `SwapAudioOutputDevice(its DeviceId, OnCompleteDeviceSwap)` | `onGotDevices` |
| `OnAudioDefaultDeviceChanged(role, deviceId)` | The system default changed: `SwapAudioOutputDevice(deviceId, OnCompleteDeviceSwap)` | `onDefaultDeviceChanged` |
| `OnCompleteDeviceSwap(result)` | Switch on the result state: Failure prints a problem line; Success calls the dispatcher `OnOutputDeviceSwapped` | `onSwapCompleted` |

`Public/SettingsFramework/AudioOutputDeviceSubsystem.h` and `Private/SettingsFramework/AudioOutputDeviceSubsystem.cpp` (**the delegate types and names are the audio mixer module's; confirm them against the 5.8 headers, Appendix F.1**; the Blueprint nodes are `UAudioMixerBlueprintLibrary::GetAvailableAudioOutputDevices`, `SwapAudioOutputDevice` and `UAudioDeviceNotificationSubsystem::DefaultRenderDeviceChanged`):

```cpp
// .h
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AudioMixerBlueprintLibrary.h"
#include "AudioOutputDeviceSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FD_OutputDeviceSwapped);

UCLASS()
class THEAWAKEN_API UAudioOutputDeviceSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;

    // Asynchronous. The panel binds a callback to the result (the device list).
    void requestOutputDevices(const FOnAudioOutputDevicesObtained& callback);

    // Swaps to a device, or to the system default when the id is empty or not found.
    UFUNCTION(BlueprintCallable, Category="Audio")
    void swapOutputDevice(const FString& deviceId);

    // Raised when a swap succeeded (the panel refreshes its list and the current device).
    UPROPERTY(BlueprintAssignable)
    FD_OutputDeviceSwapped onOutputDeviceSwapped;

private:
    UFUNCTION()
    void onGotDevices(const TArray<FAudioOutputDeviceInfo>& devices);

    UFUNCTION()
    void onDefaultDeviceChanged(EAudioDeviceChangedRole role, const FString& deviceId);

    UFUNCTION()
    void onSwapCompleted(const FSwapAudioOutputResult& result);
};

// .cpp
#include "SettingsFramework/AudioOutputDeviceSubsystem.h"
#include "SettingsFramework/AwakenGameUserSettings.h"
#include "UIFramework/AwakenUILog.h"
#include "AudioDeviceNotificationSubsystem.h"

void UAudioOutputDeviceSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    // Follow the system default from the start.
    if(UAudioDeviceNotificationSubsystem* notifications = UAudioDeviceNotificationSubsystem::Get()){
        notifications->DefaultRenderDeviceChanged.AddDynamic(this, &UAudioOutputDeviceSubsystem::onDefaultDeviceChanged);
    }
    FOnAudioOutputDevicesObtained callback;
    callback.BindDynamic(this, &UAudioOutputDeviceSubsystem::onGotDevices);
    requestOutputDevices(callback);
}

void UAudioOutputDeviceSubsystem::requestOutputDevices(const FOnAudioOutputDevicesObtained& callback){
    UAudioMixerBlueprintLibrary::GetAvailableAudioOutputDevices(GetGameInstance(), callback);
}

void UAudioOutputDeviceSubsystem::swapOutputDevice(const FString& deviceId){
    FOnCompletedDeviceSwap done;
    done.BindDynamic(this, &UAudioOutputDeviceSubsystem::onSwapCompleted);
    UAudioMixerBlueprintLibrary::SwapAudioOutputDevice(GetGameInstance(), deviceId, done);
}

// Startup device list: the stored device when it is present,
// else the system default (the first device with the system-default flag).
void UAudioOutputDeviceSubsystem::onGotDevices(const TArray<FAudioOutputDeviceInfo>& devices){
    const UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    const FString stored = (settings != nullptr) ? settings->getOutputDeviceId() : FString();
    for(int32 index = 0; index < devices.Num() && !stored.IsEmpty(); index++){
        if(devices[index].DeviceId == stored){
            swapOutputDevice(stored);   // AWAKEN: the player's own choice wins
            return;
        }
    }
    for(int32 index = 0; index < devices.Num(); index++){
        if(devices[index].bIsSystemDefault){
            swapOutputDevice(devices[index].DeviceId);
            return;                      // the loop breaks at the first system default
        }
    }
}

// The system default changed. AWAKEN: a player who chose a device
// keeps it; only a player on "System default" (empty id) follows the system.
void UAudioOutputDeviceSubsystem::onDefaultDeviceChanged(EAudioDeviceChangedRole role, const FString& deviceId){
    const UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings != nullptr && !settings->getOutputDeviceId().IsEmpty()){
        return;
    }
    swapOutputDevice(deviceId);
}

void UAudioOutputDeviceSubsystem::onSwapCompleted(const FSwapAudioOutputResult& result){
    if(result.Result == ESwapAudioOutputDeviceResultState::Failure){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Audio: the output device swap failed"), *getUIRoleName(nullptr));
        return;
    }
    onOutputDeviceSwapped.Broadcast();
}
```

- The settings class stores the chosen id (`outputDeviceId`; empty means "System default"); the Options panel calls `setOutputDeviceId` and `swapOutputDevice`. On a stored id that is no longer present the device list (Step 13.18) shows "System default" and `onGotDevices` falls back to the system default.
- `Audio.OutputDeviceChanged` (Appendix B) is the local message R09 or this subsystem raises from `onOutputDeviceSwapped`; the panel may bind the dispatcher directly instead until R09 takes it over.
- A device name shown to the player is the platform's own string (like a platform name, B17 rule 7), not a text key; the row label "Output device" is a key.

### Step 13.9 — Controls (its own subsystem) and gamepad

**The Controls panel is Blueprint-only in the Reference Project** (Step 13.20 lists exactly what its graph does). Here the enumeration and the rebinding become `UControlsSettingsSubsystem`, a `ULocalPlayerSubsystem` (Enhanced Input user settings belong to each local player), **separate from the settings class** (designer-confirmed).

**Set up.**
1. **Project Settings > Engine > Enhanced Input > Enable User Settings** on. Without it there is no user-settings object.
2. In every `IMC_*` (Step 5.2) mark which actions the player may rebind. In Enhanced Input an action is player-mappable when its **Input Action** has player-mappable key settings (a mapping name and a category), or when the individual mapping in the IMC overrides that. **Leave `IA_Pause` and the UI Back/navigation actions without it**: they are then never listed. Confirm the exact property names in 5.8 (F.1).
3. Keyboard and mouse **and** gamepad keys are mappings of the **same** Input Actions in the same IMCs (no extra contexts). Each rebindable action row shows one keyboard/mouse key and one gamepad key, told apart by `FKey::IsGamepadKey()`; confirm how the 5.8 slots are assigned (F.1).
4. Register every rebindable IMC with the user settings so that it lists **inactive** contexts too (Build, Dialogue and the rest are not active while the player is in Gameplay): `RegisterInputMappingContext` for each IMC of `contextsByMode` at the player's first setup. The Reference Project's panel waited for its character to say "the context is registered" (`OnIMCRegistered`); the subsystem registers them itself.

**The fixed actions.** `IA_Pause`: Escape, and Start on a gamepad. UI Back: Escape, and B or Circle on a gamepad. UI navigation: arrows/D-pad and the confirm key. They sit in `IMC_UIGlobal` as **non-mappable** mappings. The Controls tab never shows them. (B17 3.3 says everything except interaction is a rebindable data mapping; Pause and Back become two named exceptions, D-25.)

**The reserved-key rule.** Hiding the action does not stop a player giving Escape to another action. Before `MapPlayerKey`, the subsystem builds the set of keys used by **non-mappable mappings in contexts that are active together** (everything in `IMC_UIGlobal`) and refuses a new key that is in it, with the reason tag `Reason.Settings.KeyReserved` (shown as a line, R10). The same check covers gamepad keys (Start, B or Circle, the D-pad).

**Conflicts.** A key already used by another action **in a context set that is active together** (the sets of Step 5.1: Gameplay, Build, Screen, Dialogue, Menu) asks "Swap or cancel?" through the generic confirm overlay (Step 13.7: two buttons, no timeout) with the request message key `UI.Settings.Controls.Conflict`; Swap exchanges the two keys, Cancel changes nothing. The same key in two contexts that are never active together is allowed.

Declare the reason tag in `Public/SettingsFramework/02Tags/T_SettingsFramework.h` (and define it in the `.cpp`, as in Step 2.3):

```cpp
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Reason_Settings_KeyReserved);
// .cpp
UE_DEFINE_GAMEPLAY_TAG(T_Reason_Settings_KeyReserved, "Reason.Settings.KeyReserved");
```

It needs a row in `DT_ReasonText` (Doc R10) and the key `UI.Settings.Controls.KeyReserved`; a reason is a data row, never new code.

`Public/SettingsFramework/ControlsSettingsSubsystem.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "GameplayTagContainer.h"
#include "SettingsFramework/01Structs/S_SettingsFramework.h"
#include "ControlsSettingsSubsystem.generated.h"

class UEnhancedInputUserSettings;
class UInputMappingContext;

UCLASS()
class THEAWAKEN_API UControlsSettingsSubsystem : public ULocalPlayerSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;

    // Rows for the Controls tab, already filtered to rebindable actions (the fixed ones are never in it).
    UFUNCTION(BlueprintCallable, Category="Controls")
    TArray<FS_ControlsRow> getRows() const;

    // Returns an empty tag when the key was mapped; else the refusal reason.
    UFUNCTION(BlueprintCallable, Category="Controls")
    FGameplayTag tryRebind(FName mappingName, bool gamepad, FKey newKey);

    UFUNCTION(BlueprintCallable, Category="Controls")
    void resetAll();          // profile back to default; the engine's own file is rewritten

    bool isKeyReserved(const FKey& key) const;
    FName findConflict(FName mappingName, const FKey& newKey) const;

private:
    UEnhancedInputUserSettings* getUserSettings() const;

    // The contexts of the fixed actions (IMC_UIGlobal) and the rebindable ones, from DA_UIConfig.
    TArray<const UInputMappingContext*> collectContexts(bool fixedOnly) const;
};
```

`Private/SettingsFramework/ControlsSettingsSubsystem.cpp` (**every Enhanced Input user-settings call below is from memory of the 5.x API and appears in Appendix F.1; the Reference Project's Blueprint used `GetUserSettings`, `FindMappingsInRow`, `IsActionKeyMappingPlayerMappable` and `ResetKeyProfileToDefault` with the profile tag `InputUserSettings.Profiles.Default`, which confirms those exist**):

```cpp
#include "SettingsFramework/ControlsSettingsSubsystem.h"
#include "SettingsFramework/AwakenGameUserSettings.h"
#include "SettingsFramework/DA_SettingsConfig.h"
#include "SettingsFramework/02Tags/T_SettingsFramework.h"
#include "UIFramework/AwakenUISettings.h"
#include "UIFramework/AwakenUILog.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedInputLibrary.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "InputMappingContext.h"

UEnhancedInputUserSettings* UControlsSettingsSubsystem::getUserSettings() const{
    const ULocalPlayer* localPlayer = GetLocalPlayer();
    const UEnhancedInputLocalPlayerSubsystem* input = (localPlayer != nullptr) ? localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    return (input != nullptr) ? input->GetUserSettings() : nullptr;
}

TArray<const UInputMappingContext*> UControlsSettingsSubsystem::collectContexts(bool fixedOnly) const{
    TArray<const UInputMappingContext*> result;
    const UDA_UIConfig* config = GetDefault<UAwakenUISettings>()->uiConfig.LoadSynchronous();
    if(config == nullptr){
        return result;
    }
    // The contexts of every input mode (DA_UIConfig, Step 5.1). IMC_UIGlobal holds the fixed actions.
    for(const FS_UIModeContexts& modeContexts : config->contextsByMode){
        for(const TSoftObjectPtr<UInputMappingContext>& soft : modeContexts.contexts){
            const UInputMappingContext* context = soft.LoadSynchronous();
            if(context != nullptr && (context == config->globalContext.LoadSynchronous()) == fixedOnly){
                result.AddUnique(context);
            }
        }
    }
    return result;
}

void UControlsSettingsSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    if(userSettings == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Controls: no Enhanced Input user settings (is 'Enable User Settings' on?)"), *getUIRoleName(nullptr));
        return;
    }
    // Register every rebindable context so that inactive ones are listed too.
    for(const UInputMappingContext* context : collectContexts(false)){
        userSettings->RegisterInputMappingContext(context);
    }
}

TArray<FS_ControlsRow> UControlsSettingsSubsystem::getRows() const{
    TArray<FS_ControlsRow> rows;
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    const UDA_SettingsConfig* config = GetDefault<UAwakenUISettings>()->settingsConfig.LoadSynchronous();
    if(userSettings == nullptr || userSettings->GetCurrentKeyProfile() == nullptr){
        return rows;
    }
    // One row per mapping name; the first key that is not a gamepad key is the keyboard key,
    // the first gamepad key is the gamepad key.
    for(const TPair<FName, FKeyMappingRow>& pair : userSettings->GetCurrentKeyProfile()->GetPlayerMappingRows()){
        FS_ControlsRow row;
        row.mappingName = pair.Key;
        for(const FPlayerKeyMapping& mapping : pair.Value.Mappings){
            row.category = FName(*mapping.GetDisplayCategory().ToString());
            const FKey key = mapping.GetCurrentKey();
            if(key.IsGamepadKey()){
                if(!row.gamepadKey.IsValid()){ row.gamepadKey = key; }
            }else{
                if(!row.keyboardKey.IsValid()){ row.keyboardKey = key; }
            }
        }
        const FName* labelKey = (config != nullptr) ? config->actionTextKeys.Find(pair.Key) : nullptr;
        row.labelKey = (labelKey != nullptr) ? *labelKey : pair.Key;   // no entry: the panel shows [name] (R10)
        rows.Add(row);
    }
    return rows;
}

bool UControlsSettingsSubsystem::isKeyReserved(const FKey& key) const{
    for(const UInputMappingContext* context : collectContexts(true)){
        for(const FEnhancedActionKeyMapping& mapping : context->GetMappings()){
            if(mapping.Key == key){
                return true;
            }
        }
    }
    return false;
}

FName UControlsSettingsSubsystem::findConflict(FName mappingName, const FKey& newKey) const{
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    if(userSettings == nullptr || userSettings->GetCurrentKeyProfile() == nullptr){
        return NAME_None;
    }
    // Same key, another mapping name. Contexts that are never active together may share a key:
    // keep that rule in one place by comparing only inside the same active set (Step 5.1).
    // First version: any other mapping with this key is a conflict.
    for(const TPair<FName, FKeyMappingRow>& pair : userSettings->GetCurrentKeyProfile()->GetPlayerMappingRows()){
        if(pair.Key == mappingName){
            continue;
        }
        for(const FPlayerKeyMapping& mapping : pair.Value.Mappings){
            if(mapping.GetCurrentKey() == newKey){
                return pair.Key;
            }
        }
    }
    return NAME_None;
}

FGameplayTag UControlsSettingsSubsystem::tryRebind(FName mappingName, bool gamepad, FKey newKey){
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    if(userSettings == nullptr){
        return FGameplayTag();
    }
    if(isKeyReserved(newKey)){
        return T_Reason_Settings_KeyReserved;
    }
    FMapPlayerKeyArgs args;
    args.MappingName = mappingName;
    args.NewKey = newKey;
    // Slot: the keyboard key is the first slot and the gamepad key is the second (confirm, F.1).
    args.Slot = gamepad ? EPlayerMappableKeySlot::Second : EPlayerMappableKeySlot::First;
    FGameplayTagContainer failure;
    userSettings->MapPlayerKey(args, failure);
    if(!failure.IsEmpty()){
        return failure.First();
    }
    userSettings->ApplySettings();
    userSettings->SaveSettings();
    if(UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get()){
        settings->broadcastChanged();
    }
    return FGameplayTag();
}

void UControlsSettingsSubsystem::resetAll(){
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    if(userSettings == nullptr){
        return;
    }
    // The engine object owns its file, so only the reset and the save are needed.
    userSettings->ResetKeyProfileToDefault(FGameplayTag::RequestGameplayTag(TEXT("InputUserSettings.Profiles.Default")));
    userSettings->ApplySettings();
    userSettings->SaveSettings();
    if(UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get()){
        settings->broadcastChanged();
    }
}
```

> **Two things this code leaves to the build.** (1) `findConflict` is the simple version (any other mapping with the same key). The "active together" rule of the Conflicts paragraph needs the context sets of Step 5.1; refine it when the sets exist, because the same key in two contexts that are never active together is allowed. (2) `collectContexts` reads `contextsByMode` and `globalContext` from `DA_UIConfig`; use the real member names of Step 2.5.

The label key of a row comes from `DA_SettingsConfig.actionTextKeys` (action mapping name to text key); an action with no entry shows its name in square brackets as R10 does for a missing key. Engine calls to confirm (F.1): `UEnhancedInputLocalPlayerSubsystem::GetUserSettings`, `UEnhancedInputUserSettings::GetCurrentKeyProfile`, `MapPlayerKey` and its `FMapPlayerKeyArgs`, `GetPlayerMappingRows`, `ResetKeyProfileToDefault`, `RegisterInputMappingContext`.

**The second local file.** The engine keeps these mappings in its own input-settings save (named by the Enhanced Input user-settings class, the file the Reference Project's Reset deletes when it resets the profile). It is local, per machine, never replicated and never a Save-framework slot, so B17 3.13 still holds; it is simply a **second** file next to `GameUserSettings.ini` (D-30). Do not copy it into the settings class.

**Press once instead of hold** (`PressOnceInsteadOfHold`, Step 13.10) is stored with the other values; Doc B18 3.6 reads it for both devices.

### Step 13.10 — Comfort, language and gamepad values

All in `numberValues` of the settings class, by `E_SettingsValue`, with their range and default in `DA_SettingsConfig.valueRanges` (read with `getValue`, written with `setValue`, Step 13.5):

| Value | Range (PROPOSED) | Read by |
|---|---|---|
| `HideHud` (0 or 1) | 0 to 1 | the UI (Step 7.4, `readHideHudSetting`) |
| `ScreenEffectIntensity` | minimum = `DA_UIConfig.screenEffectIntensityMinimum` (above 0), maximum 1 | Doc B04 |
| `CameraShakeScale`, `HeadBobScale` | 0 to 1 (zero is allowed) | Doc B04 |
| `FieldOfView` | the range Doc B04 gives | Doc B04 |
| `PressOnceInsteadOfHold` (0 or 1) | 0 to 1 | Doc B18 3.6 |
| `SubtitlesEnabled` | 0 to 1 | Doc R09 (the subtitle setting) |
| `StickDeadzone` | 0.05 to 0.5, default 0.2 (PROPOSED) | the input setup (Step 5.8) |
| `LookSensitivityGamepad` | 0.25 to 3, default 1 (PROPOSED) | Doc B04 |
| `InvertLookY` (0 or 1) | 0 to 1 | Doc B04 |
| `VibrationEnabled` (0 or 1) | 0 to 1 | whoever plays force feedback (Doc B21) |

`setValue` clamps to the range, so the screen effect intensity can never reach zero. **Language** is `cultureName`: the Language row calls `ULocalizationService::SetCulture` (Doc R10) and `setCultureName`; R10 reads it at boot. The gamepad values and the comfort values are **consumed by the owning framework** on `Settings.Changed`; this phase only stores them. The deadzone is applied by the input setup (the stick axis settings of the engine's input settings, confirm in F.1); that is a **GUIDE CHOICE**.

### Step 13.11 — The Options screen (panels, rows, Reset, saving)

**PORT of the Reference Project's built shape** (not a rewrite): one Options screen (`UI.Screen.Options`, Blueprint `W_Settings`) with a tab list and an animated switcher; the panels share one base class (`W_OptionPanel`) with a scrolling row list, a description column and the **Reset** and **Back** buttons. Panels: **Graphics, Display, Audio, Controls, Language**. The Account tab of the Reference Project is **not** built.

The widgets are the Reference Project's **Blueprints**; their exact wiring is in Steps 13.15 to 13.21:

| Widget | Step |
|---|---|
| `W_OptionCycle` (the row) | 13.15 |
| `W_GraphicsOptions` (built and checked in the Reference Project) | 13.16 |
| `W_Settings` (the shell) and `W_OptionPanel` (the base) | 13.17 |
| `W_Slider`, `W_AudioOptions` | 13.18 |
| `W_DisplayOptions` (designed, never built) | 13.19 |
| `W_ControlOptions`, `W_Category` | 13.20 |
| The first-launch benchmark in the loading cover | 13.21 |

**Rules that hold for every panel (the Reference Project's, kept):**
1. A row is `W_OptionCycle` (a choice) or `W_Slider` (a number). A programmatic refresh (`UpdateSelection`) **never raises the change event**, so refreshing cannot loop or save twice (Step 13.15 rule 1). The Reference Project matched rows **by display text**; that stays (Step 13.15 rule 2: the texts of one row must be unique) because it is built and works. v3's "index-based rows" are **withdrawn**.
2. A row change applies at once and saves **once** (`SaveSettings()` after each change; `applyPreset` saves itself). **Sliders** apply live while dragged and save on release (`setValue(..., false)` then `setValue(..., true)`, Step 13.18).
3. **Reset per panel** (the Reference Project's three meanings, kept):
   - **Graphics:** `applyRecommendedGraphics()` (the benchmark tier's preset, the fallback tier if none), with no confirmation. It does not run the benchmark again and there is no benchmark button.
   - **Display:** discard any pending risky change first, then every Display row back to its default. Resetting Screen Mode, Resolution or Monitor goes through Keep or Discard again.
   - **Audio:** the five volumes to their data defaults and the output device to "System default".
   - **Controls:** `resetAll()` of the Controls subsystem; this does not touch Graphics or Audio.
   - **Language:** no Reset button (the language is not "reset").
4. **Gamepad:** every panel is navigable by focus, `GetDesiredFocusTarget` is the first row, and Back is the fixed Back action (Step 5.8).
5. **`UI.Screen.Options`** in `DA_UIScreenRegistry` is `W_Settings`, **re-parented onto `UScreenBaseWidget`** so Back and the close action work like every other screen. Keep its input mode `Menu`. The pause menu and the Main Menu open it with `openScreen(T_UI_Screen_Options, ...)`. Only the outermost Options widget becomes a `UScreenBaseWidget`; **do not rewrite the working panels** (v3's C++ `UOptionPanelBase` is withdrawn).

### Step 13.12 — `Settings.Changed`

The settings class broadcasts **from one place**, `broadcastChanged()` (Step 13.5), never from widgets. It runs from the `SaveSettings` override (so every save raises it once, which covers every Graphics and Display change because the panels already call `SaveSettings`, D-35), from `setValue(..., false)` (a slider being dragged), and from a successful Controls rebind or reset. It is local only; no payload (D-3). The UI listens to `Settings.Changed` for exactly two things: re-read the **Hide HUD** setting (`hudRoot->setHiddenBySetting(readHideHudSetting())`) and rebuild any screen that cached a setting. Add that listener to `registerMessageListeners()`. Doc R09, R10, B21, B04 and B18 and `UDisplayGradeSubsystem` (Step 13.6) listen to the same message in their own code.

Replace the stub `readHideHudSetting()` with `UAwakenGameUserSettings::get()->getValue(E_SettingsValue::HideHud) > 0.5f`. The value lives in the **local file**, not in any save.

### Step 13.13 — First launch and startup order

1. **Startup (every launch):** the game instance's `Init` calls `applyNonNativeSettings()` (Step 13.5). R09 and R10 apply their values at boot, and `UAudioOutputDeviceSubsystem` (Step 13.8) follows.
2. **First launch only:** when `shouldRunInitialBenchmark()` is true, the **Loading cover** (Doc B16, GUIDE CHOICE D-31) runs the Reference Project's flow (Step 13.21): it shows the key `UI.Settings.Benchmark.Running` ("Initializing game settings...") with the bar filled, plays the fill animation, and **when the animation has finished** calls `runFirstLaunchSetup(10, 1.0, 1.0)` and continues. The call blocks the game thread, which is why the text is drawn first. After a success the tier is stored and later launches skip it. After two failures it stops and the fallback preset (Medium) stays.
3. A settings object that is missing (no `UAwakenGameUserSettings`, because the project class is not set) must **not** hang the cover: log an error and continue (the Reference Project's `CastFailed` pin was left unwired; Step 13.21).

### Step 13.14 — Check the rules; later additions

- Settings never replicate, never go to the host, never enter a save slot (open a save file and confirm no setting is in it).
- Changing a setting changes no gameplay result (try each Graphics, Audio and Display row in a listen-server test; the other player sees no change in the world).
- The screen effect intensity slider cannot go to zero; camera shake and head bob can.
- Language changes with no restart and screens rebuild their text (Step 6.1).
- Press once instead of hold is read by Doc B18 (an Interaction check, not a UI one).
- A Keep or Discard change that is not answered reverts (timeout, scene start, closing the Options screen). Pause and Back never appear in the Controls tab, and no other action can be given Escape or Start.
- **The upscaling code is the Reference Project's.** Test it on the hardware matrix of Step 13.16; if something fails, compare with the Reference Project's `ProjectGameUserSettings.cpp` before changing it (Step 13.5 lists the only new lines).
- If the designer adds more settings later, **ask for the updated Reference Project settings and C++ again** (notice, rule F), repeat the review (Appendix E), add the option as a new row **below the Upscaling group** of `DT_GraphicsOptions` (Step 13.3) or the value to `E_SettingsValue`, and add it to the Settings table of Appendix B. Adding a setting never changes a framework: it is data and a `Settings.Changed` reader (Doc02 19.8, Extension rule).

### Step 13.15 — Blueprint wiring: the option row `W_OptionCycle`

**KEEP the Reference Project's Blueprint panels; do not rebuild them in C++ (D-34).** v3 replaced them with C++ widget classes of its own. They were built, compiled and checked in the editor by the designer; Steps 13.15 to 13.21 write down **their exact wiring** (taken from the decompiled graphs and the design notes) so an agent can rebuild them node for node in The Awaken, with only the changes listed in the "Awaken changes" tables. Blueprint asset names are the Reference Project's (`W_*`); rename them to the project's own widget prefix if it has one (the C++ side of this guide never refers to them). Variables and functions inside these Blueprints keep the PascalCase of the Blueprint editor; Doc02 20 governs C++ only.

`W_OptionCycle` is one row: a label and a `ComboBoxString`. It is the base of every discrete choice (Graphics, Display, Audio device, Language).

**Variables** (all Instance Editable; the first four also *Expose on Spawn*):

| Variable | Type | Purpose |
|---|---|---|
| `OptionsArray` | Array of Text | The choices, in order. Position in the array = option value |
| `DefaultSelectedIndex` | int | The position shown when the row is created |
| `InText` | Text | The row label |
| `optionType` | `E_SettingsOption` (the native enum, Step 13.3) | Which option this row is. **Lower-case `o`** exactly as in the Reference Project |
| `SelectedIndex` | int | Updated on every selection change |

**Event dispatchers:** `OnOptionChanged(SelectedOption: int)` and `OnOptionChangedWithType(OptionType: E_SettingsOption, SelectedIndex: int)`.

**Functions:**
- `GetSelectedIndex()` returns `SelectedIndex`.
- `UpdateSelection(InValue: int)`: **only** `SetSelectedIndex(InValue)` on the combo box. Nothing else. (The Reference Project removed the old `markedAsCustom` line; `MarkAsCustom` and `markedAsCustom` are **not built** in The Awaken, because there is no older panel that calls them. Custom is shown by `UpdateSelection(4)` on the Overall row.)
- `PreConstruct`: loop over `OptionsArray` calling `AddOption(text)` on the combo box, then `SetSelectedIndex(DefaultSelectedIndex)`, then set the label text to `InText`. `InitializeOptions` always passes a valid index, so there is no branch.
- Two hover events (`OnMouseEnter`, `OnMouseLeave`) change the row style (the designer's own look; not needed for function).

**The selection-changed event** (a designer-bound event of the combo box, bound once; do **not** add a second binding in C++), in this exact order:
1. `ForEachLoopWithBreak` over `OptionsArray`. For each entry compare the entry (as a string) with the combo box's selected option.
2. On the first match set `SelectedIndex` to the loop index and break.
3. On `Completed`: branch on **`SelectionType != Direct`**.
4. If true: call `OnOptionChanged(SelectedIndex)`, then, chained after it, `OnOptionChangedWithType(optionType, SelectedIndex)`.

**The three rules this depends on (do not break them):**

1. **A programmatic change never raises the events.** `SetSelectedIndex` from code is reported as `Direct`, so the branch in step 3 is false. This is why `UpdateSelection` can refresh every row without the handlers running again (no loops, no double saves). Never remove that branch.
2. **Matching is by display text.** Every entry of one row's `OptionsArray` must have a **different text**. An entry whose text is not in the array is not tracked (`SelectedIndex` keeps its old value). That is why **Custom is a real entry** of the Overall row. With text keys (below) the rule applies to the **resolved** texts: two keys of one row must not resolve to the same text in any language.
3. **The value is the position.** The option number and the list position are the same thing: the keys of a row's `option` map run 0..N-1 with no gaps. DLSS works as "remove key 3" only because it is the **last** entry of Upscaling.

> **Awaken change (D-29).** The Reference Project's rows received plain Text and the label came from the enum entry name (cannot be translated). In The Awaken `W_GraphicsOptions` resolves every key of the data row with `ULocalUIManager::resolveText` (Step 6.1) **before** it creates the row, so `OptionsArray` and `InText` are already localized Text and this widget does not change. After a language change the Options screen is rebuilt (Step 6.1), which rebuilds every row.

### Step 13.16 — Blueprint wiring: `W_GraphicsOptions`

`W_GraphicsOptions` is a child of `W_OptionPanel` (Step 13.17). **Variables:**

| Variable | Type | Purpose |
|---|---|---|
| `AsAwakenGameUserSettings` | `UAwakenGameUserSettings` reference | Set in `PreConstruct` from the cast below |
| `AllOptions` | Map: `E_SettingsOption` to `W_OptionCycle` | Every **non-Overall** row, filed by option |
| `OverallOptions` | `W_OptionCycle` | The Overall row (one row, so a variable) |
| `DT_GraphicsOptions`, `DT_GraphicsPresets` | Data table references | The two tables of Step 13.3. Presets are read **by row name** in `RefreshOverall` |
| `FilteredOptionMap`, `GraphicsOptionType`, `LocalLoopIndex` | local to the functions | |

**`PreConstruct`:** call the parent `PreConstruct`; `PreviewVisibility(Visible)` (the Graphics panel is the one panel that shows the preview column); `GetGameUserSettings` → cast to `AwakenGameUserSettings` → set `AsAwakenGameUserSettings` → `InitializeOptions()`. The cast's `CastFailed` pin is **not left empty**: print and log "Graphics panel: wrong Game User Settings Class" (Step 13.4) (the Reference Project left it unwired).

**`InitializeOptions`** — the list is built **once**, when the panel opens, in **two loops**. Do not merge them (the Reference Project's notes: the two-loop form is a deliberate readability trade-off that depends on the locked-rows rule of Step 13.3).

Setup:
1. Call the parent `InitializeOptions`.
2. `Map_Clear(AllOptions)`; set `OverallOptions` to empty; `SC_Scroll.ClearChildren()` (this also removes old separators on a rebuild).
3. If `DT_GraphicsOptions` is not set, stop (print and log).
4. `GetDataTableRowNames(DT_GraphicsOptions)`.

**Loop A, rows with array index 0 to 16** (`ForEachLoopWithBreak` over the row names, first node a **Branch: `Array Index < 17`**; the false branch does nothing, so the last four iterations are skipped):
1. `GetDataTableRow` (on `RowNotFound`: print "InitializeOptions first loop failed"). Set `GraphicsOptionType` = the row's `optionType`; set `FilteredOptionMap` = the row's `option` (the **copy** of the map; never edit the table's own).
2. Build the two arrays: the **keys** and the **texts** (the values resolved from text keys, see below). The Reference Project used `Map_Keys` and `Map_Values`.
3. **Starting index** = `Select` on `(Array_Find(keys, GetOptionsValue(GraphicsOptionType)) < 0)`: if the saved value is found in the keys, its position; otherwise the position of the row's `defaultValue` in the keys. For the **Overall** row this value is not meaningful (Overall is set by `RefreshOverall` at the end).
4. `CreateWidget(W_OptionCycle)` with the exposed pins: `OptionsArray` = the texts, `DefaultSelectedIndex` = the starting index, `InText` = the resolved label, `optionType` = `GraphicsOptionType`.
5. `SC_Scroll.AddChild(widget)`, then cast the returned slot to `ScrollBoxSlot` and `SetPadding(Margin(0, 4, 0, 4))`. (Fallback if the padding variable misbehaves: a `Make Margin` node plugged straight in.)
6. **File and bind, by option:**
   - If `GraphicsOptionType == Overall`: set `OverallOptions` = the widget and bind its **`OnOptionChanged`** (the index-only dispatcher) to `ChangeOverallValues(SelectedIndex)`.
   - Else: `Map_Add(AllOptions, GraphicsOptionType, widget)` and bind its **`OnOptionChangedWithType`** to the panel's `OnOptionChanged(OptionType, SelectedIndex)`.

After Loop A: add the **first separator**: `Construct Object from Class (Image)` with `Outer = self`, `SetBrush` (the panel's separator brush; a thin `Image`, because an empty border has no height), size 2 px high, `SC_Scroll.AddChild`, padding about 12 above and below (design values, set by eye).

**Loop B, rows with array index 17 to 20** (the Upscaling group: Upscaling, Super Resolution, Frame Generation, Sharpening, in this order). Iterate the same row names; the first Branch is `Array Index < 17` → do nothing; a second Branch `Array Index > 20` → break. Per row, the same body as Loop A (steps 1 to 6) with one addition:
- **Hardware filter (the Upscaling row only):** if `GraphicsOptionType == Upscaling` **and not** `isDlssSupported()`, `Map_Remove(FilteredOptionMap, 3)` **before** the keys and texts are built. Without DLSS the list is Off, TSR, FSR. (Keys 0..2 stay gap-free because DLSS is last.)
- All four rows take the "Else" side of step 6 (none is Overall): `Map_Add` and the `OnOptionChangedWithType` binding.

After Loop B: add the **second separator** (same construction). Then call **`UpdateRowVisibility()`** and then **`RefreshOverall()`**, in this order (the comparison in `RefreshOverall` skips collapsed rows, so the visibility must be right first).

Every row exists after `InitializeOptions`; rows that should not show are **Collapsed** (not Hidden), never removed. So `AllOptions` always holds every non-Overall option, and later code never checks whether a row exists.

> **Awaken change: text keys.** Where the Reference Project wrote `Conv_StringToText(GetEnumeratorNameAsString(type))` for the label, use `resolveText(labelKey)` of the row; where it used `Map_Values` use `resolveText` on each value. Optional hardening (GUIDE CHOICE): instead of `Map_Keys` / `Map_Values` (which rely on the map keeping insertion order), build both arrays by looping `index = 0 .. Length-1` and `Map_Find(index)`; the keys are 0..N-1 by rule, so this gives the same result without depending on map order.

**`UpdateRowVisibility()`** — show or collapse rows that depend on the current state; never create or destroy rows; a collapsed row keeps its stored value. Port as is:

1. Branch on `isGIAllowed(self)` (the world context is the widget).
   - True: `Map_Find(AllOptions, GlobalIllumination).SetVisibility(Visible)`, then the Switch below.
   - False: `SetVisibility(Collapsed)` on the Global Illumination row, then the same Switch (the false pin goes to the Switch's input).
2. `SwitchInteger` on `GetOptionsValue(Upscaling)`. Rows: Super Resolution = option 15, Frame Generation = 16, Sharpening = 17.

| Upscaling value | Super Resolution | Frame Generation | Sharpening |
|---|---|---|---|
| 0 Off | Collapsed | Collapsed | Collapsed |
| 1 TSR | Visible | Collapsed | Collapsed |
| 2 FSR | Visible | Collapsed | Collapsed |
| 3 DLSS, `isFrameGenerationSupported()` true | Visible | Visible | Visible |
| 3 DLSS, `isFrameGenerationSupported()` false | Visible | **Collapsed** | Visible |

Frame Generation and Sharpening stay **DLSS-only** (the Reference Project's decision: FSR does offer its own sharpening and frame generation, but the code only wires them for DLSS; adding them needs new code in `setFrameGeneration` and `setSharpening` plus tests). Use named values for the Upscaling numbers in the Switch (0 Off, 1 TSR, 2 FSR, 3 DLSS) with the comment from the Reference Project's graph: "Upscaling: 0 = Off, 1 = TSR, 2 = FSR, 3 = DLSS".

**`RowMatchTierValue(OptionType, PresetValue) -> bool`** — branch on `Map_Find(AllOptions, OptionType).Value.GetVisibility() == Visible`: true: return `GetOptionsValue(OptionType) == PresetValue`; false: **return true** (a hidden row never blocks a match).

**`RefreshOverall()`** — decide whether Overall shows a tier or Custom. Display only: it never writes a setting.
1. `ForLoopWithBreak` from 0 to 3 (the tier). Set `LocalLoopIndex`.
2. `GetDataTableRow(DT_GraphicsPresets, RowName = Select(isDlssSupported ? [Low_DLSS, Medium_DLSS, High_DLSS, Ultra_DLSS] : [Low_NoDLSS, Medium_NoDLSS, High_NoDLSS, Ultra_NoDLSS], by LocalLoopIndex))`. On `RowNotFound` print "RefreshOverall".
3. Call `RowMatchTierValue(option, row column)` for **each of the 20 options** (Global Illumination, Shadow, Anti-Aliasing, View Distance, Texture Quality, Effects, Reflections, Post Processing, LOD Bias, Anisotropic Filtering, Volumetric Fog, Ambient Occlusion, Bloom, Upscaling, Super Resolution, Frame Generation, Sharpening, Ray Tracing, Motion Blur, Foliage Fade-Out) with the matching column of the preset row.
4. `AND` all twenty results (a tree of `BooleanAND` nodes). If true: `OverallOptions.UpdateSelection(LocalLoopIndex)` and break the loop.
5. `Completed` (no tier matched): `OverallOptions.UpdateSelection(4)` (Custom).

If two tiers ever match, the lowest wins (the loop breaks on the first). The Reference Project's graph keeps its nodes in a hand-built AND tree; a `ForEach` over a small array of (option, column) pairs is an acceptable simplification, but keep the visible-row rule.

**`OnOptionChanged(OptionType, SelectedIndex)`** (every row except Overall):
1. `AsAwakenGameUserSettings.applyOptionValue(OptionType, SelectedIndex)`. **If Step 13.5's test shows the quality level did not take effect, call `Apply Non Resolution Settings` right after this node.**
2. Branch: `OptionType == Upscaling`?
   - **Yes**, and `SelectedIndex != 3` (not DLSS): `applyOptionValue(FrameGeneration, 0)`; `applyOptionValue(Sharpening, 0)`; `Map_Find(AllOptions, FrameGeneration).Value.UpdateSelection(0)`; the same for Sharpening; then `UpdateRowVisibility()`, `RefreshOverall()`, `SaveSettings()`.
   - **Yes**, and `SelectedIndex == 3` (DLSS): `UpdateRowVisibility()`, `RefreshOverall()`, `SaveSettings()`.
   - **No:** `RefreshOverall()`, `SaveSettings()`.

The forced Off values close the item left open in the Reference Project's Part 3: a hidden Frame Generation or Sharpening must not stay on (the C++ also turns them off at the variable level, Step 13.5). `SaveSettings()` raises `Settings.Changed` (Step 13.5, D-35).

**`ChangeOverallValues(SelectedIndex)`** (the Overall row): Branch `SelectedIndex == 4` (Custom): true: **do nothing** (Custom means "whatever is set now"). False: `applyPreset(SelectedIndex)` (it saves), `RefreshAllRows()`, `UpdateRowVisibility()`. `RefreshOverall` is **not** called (Overall already shows the tier). **Do not use `ApplyOverallTier`** (not ported).

**`RefreshAllRows()`**: `MapForEach(AllOptions)`: `Value.UpdateSelection(GetOptionsValue(Key))`. It does not touch the Overall row and does not change visibility; the caller does both as needed. **Decision to take (the Reference Project left it open):** if a saved value is not in a row's list (for example DLSS on a PC without it), `UpdateSelection` with an out-of-range index does nothing and the row keeps its old display. Step 13.5 already turns a saved DLSS into FSR at startup (AWAKEN), which removes the main case; for the rest, clamp: `UpdateSelection(Min(value, Length of OptionsArray - 1))`.

**`Reset` (override of the parent):** call the parent `Reset`; `AsAwakenGameUserSettings.applyRecommendedGraphics()` (this is the Reference Project's Branch on `GetBenchmarkTier() == -1` → `ApplyPreset(1)` else `ApplyPreset(tier)`, now one C++ call); `RefreshAllRows()`; `UpdateRowVisibility()`; `RefreshOverall()`. No confirmation. It does not run the benchmark again and there is no benchmark button; the first-launch run retries by itself after a failure (Step 13.13).

**Save rule.** Settings are saved to disk after **every** player change, not when the panel closes: the panels sit in a switcher with no single "leave" moment, and a crash would lose unsaved changes. `applyOptionValue` only applies; each handler ends with one `SaveSettings()`; `applyPreset` saves by itself.

**Test list (the Reference Project's Part 8, kept; tick each in the editor):**
- [ ] All rows appear in table order; each shows the saved value (not the data default); Overall shows the tier or Custom; Global Illumination is hidden when not allowed; DLSS is missing from the Upscaling list when not supported.
- [ ] Change a normal row: Overall becomes Custom. Change Overall to each tier: every row updates and the Upscaling group appears or disappears correctly. Pick Custom by hand: nothing changes.
- [ ] Upscaling Off: the three rows are hidden. TSR or FSR: only Super Resolution. DLSS: all three (Frame Generation only if supported).
- [ ] Upscaling from DLSS to TSR and back: Frame Generation and Sharpening are Off and `r.NIS.Enable` is 0.
- [ ] Reset: everything returns to the benchmark tier's preset and Overall shows it; with tier -1 it gives Medium.
- [ ] Refreshing rows from code fires no handler (no double saves, no loops).
- [ ] Force-close right after a change and relaunch: the change is still there.
- [ ] Hardware matrix: RTX 40+ (DLSS and frame generation), RTX 20 or 30 (DLSS, no frame generation), AMD or non-RTX (no DLSS, presets use FSR), and a PC where the benchmark fails (retry path).

### Step 13.17 — Blueprint wiring: the Options shell `W_Settings` and the panel base `W_OptionPanel`

**`W_OptionPanel`** (the base of every panel; it is the Reference Project's class, kept):
- A `ScrollBox` named `SC_Scroll` for the rows; a description column (a title text, a body text and an image) that is **collapsed** by default; **Reset** and **Back** buttons. **There is no Apply button** (rows apply at once, Step 13.2 decision 3).
- Functions to override: `InitializeOptions()` (empty in the base), `Reset()` (empty in the base), `PreviewVisibility(InVisibility)` (sets the description column's visibility). `PreConstruct` calls nothing; each child decides. Only `W_GraphicsOptions` calls `PreviewVisibility(Visible)`; the Display panel may do the same two nodes later (Step 13.19: the preview content is **deferred**, as in the Reference Project's notes).
- The Reset button's click calls `Reset()`; the Back button calls the screen's close action (Step 5.5).
- **Awaken change:** `GetDesiredFocusTarget` returns the first row (Step 5.8, gamepad).

**`W_Settings`** (the Options screen, `UI.Screen.Options`): a `CommonTabListWidgetBase` (named `W_TabListWidgetBase`) and a `CommonAnimatedSwitcher` whose children are the panels, **in this order: Graphics, Display, Audio, Controls, Language.** The Reference Project had a sixth child, **Account, which The Awaken does not build** (Step 13.2 decision 9): do not add it, and the tab-name list has five entries.

`PreConstruct`, as built:
1. `W_TabListWidgetBase.SetLinkedSwitcher(CommonAnimatedSwitcher)`.
2. `ForLoop` from 0 to `GetChildrenCount - 1`: set `TabListIndex`; `RegisterTab(TabNameID = Select(index → Graphics, Display, Audio, Controls, Language), ButtonWidgetType = W_StyledButton, ContentWidget = switcher.GetChildAt(index), TabIndex = index)`.
3. After the loop (**Completed**; the Reference Project's graph shows these nodes inside the loop body; run them **once, after** the loop): `SelectTabByID(Graphics)`; `SetActiveWidgetIndex(0)` on the switcher; cast `GetTabButtonBaseByID(Graphics)` to `W_StyledButton` and `SetActiveTab(true)`.

The tab name ids are tags or names (not shown text); the **tab button text** is a key (`UI.Settings.Tab.Graphics` and so on, Appendix C) resolved by the styled button. The Reference Project called a function `InitialOverallIndex()` first; its content was not supplied and it has no role here. Re-parent `W_Settings` onto `UScreenBaseWidget` (Step 13.11) so Back and the close action work like every other screen.

### Step 13.18 — Blueprint wiring: `W_Slider` and `W_AudioOptions`

**`W_Slider`** (the Reference Project's slider, reused unchanged for volumes, Brightness, Saturation, Contrast and comfort values): an `AnalogSlider`, a fill material parameter `Percent` on a dynamic material `DM_SliderFill`, and a value text `TXT_CurrentValue`. Functions: `GetValue()` returns `Slider.Value`; `UpdateSlider(Value)` sets the material `Percent`, the text and the displayed value. Dispatcher `OnValueChanged`: on drag, call `UpdateSlider` and broadcast.

> **Awaken change (one dispatcher).** Add `OnValueCommitted(Value)`, raised from the slider's **`OnMouseCaptureEnd`** (mouse release) **and** `OnControllerCaptureEnd` (gamepad release). A panel calls `setValue(..., false)` from `OnValueChanged` and `setValue(..., true)` from `OnValueCommitted` (apply live, save on release; Step 13.2 decision 7). The Reference Project's slider had only `OnValueChanged` and the audio code saved elsewhere.

**`W_AudioOptions`** (child of `W_OptionPanel`) as built in the Reference Project:
- `PreConstruct`: call the parent `PreConstruct`; call `InitializeOptions()`.
- `InitializeOptions` (override): call the parent `InitializeOptions`; call `InitializeVolumeSliders()`; then request the output devices (below).
- `Destruct`: cast the game instance and **remove the delegate** `OnOutputDeviceSwapped` it bound.

**Volumes (Awaken, replaces what the Reference Project did).** The Reference Project's `InitializeVolumeSliders`, the slider handlers and its sound-mix calls were not supplied; its `SG_UserSettings` SaveGame stored an `AudioSettings` struct through `GI_SaveAudioSettings`. In The Awaken:
1. `InitializeVolumeSliders`: for each of the five volumes (Master, Music, Effects, Voice, Ambient) create a labelled `W_Slider`, `UpdateSlider(getValue(E_SettingsValue::Volume…))`; the label is the text key of the value range (`labelKey`, Appendix C).
2. Slider `OnValueChanged(v)` → `setValue(Volume…, v, false)`. Slider `OnValueCommitted(v)` → `setValue(Volume…, v, true)`.
3. **The panel never touches a sound class, a sound mix or a bus.** Doc R09 re-reads the five values on `Settings.Changed` and applies them (Step 13.8, D-28). `GI_SaveAudioSettings`, `LoadSettings`, the `SG_UserSettings` SaveGame and its slot are **not built** (D-27).
4. **Reset** (override): `resetValue` for each of the five volumes, refresh the sliders with `UpdateSlider`, and `setOutputDeviceId("")` (System default).

**Output device** (the Reference Project's flow, Step 13.8 for the code): the panel asks `UAudioOutputDeviceSubsystem::requestOutputDevices` for the list (an asynchronous callback), creates one `W_OptionCycle` whose entries are the device names (platform strings, not keys; the first entry is the key "System default"), marks the current one, and on a change calls `setOutputDeviceId` and `swapOutputDevice`. It listens to `Audio.OutputDeviceChanged` (Step 13.8) to refresh the list. The row is hidden until the subsystem exists.

### Step 13.19 — Blueprint wiring: `W_DisplayOptions` (PROPOSED, never built in the Reference Project)

Build this panel **after** the Graphics panel works. It reuses `W_OptionCycle` and `W_Slider` and the C++ of Step 13.5; its rules are the Reference Project's Display notes (Steps 13.6 and 13.7 here). Every row is a `W_OptionCycle` unless marked.

| Row | Choices | On change |
|---|---|---|
| Screen Mode | Fullscreen, Windowed Fullscreen, Windowed (value = `EWindowMode`) | `beginRiskyChange(ScreenMode, value)` then the confirm request |
| Resolution | `getSupportedResolutionList()` formatted "W x H" | `beginRiskyChange(Resolution, index)` then the confirm request; **rebuild this list after a Monitor change** (it is per monitor) |
| Monitor | `getMonitorNames()` | store nothing yourself: `beginRiskyChange(Monitor, index)` stores the previous index; then rebuild Resolution; then the confirm request |
| Display Mode | `["HDR", "Standard"]`, index 0 HDR, 1 Standard, **default 1**; HDR only offered when `SupportsHDRDisplayOutput()` | HDR: `beginRiskyChange(Hdr, 1)` + confirm; hide the Standard preset row and Saturation, Contrast; show the HDR nits row. Standard: `beginRiskyChange(Hdr, 0)` + confirm; show them again |
| Frame Rate Limit | 30, 60, 90, 120, 144, Unlimited | `SetFrameRateLimit(value)` then `ApplySettings(false)`; `SaveSettings()` |
| VSync | Off, On | `SetVSyncEnabled(value)` then `ApplySettings(false)`; `SaveSettings()`. **Refresh this row after frame generation turns on** (the C++ turns VSync off) |
| Standard preset | "Standard" plus 1 or 2 more (for example "Cinematic"; names are the designer's) | **Never** flips to Custom; stays selected and editable. **Do not port the Graphics Custom behaviour here** (the Reference Project ruled it out) |
| Brightness, Saturation, Contrast | `W_Slider` | `setValue(…, false)` while dragging, `setValue(…, true)` on release; the display grade (Step 13.6) updates live |
| HDR nits | `W_Slider` over `hdrNitsSteps` | live |

**Confirm flow.** After `beginRiskyChange`, send `UI.Request.ShowConfirm` (Step 13.7) with a fresh `requestId` and remember it in the panel. In the handler of `UI.Confirm.Answered` compare the id: button 0 → `keepRiskyChange()`; button 1 or a timeout or no answer → `discardRiskyChange()` and **refresh the three rows from the engine** (`GetFullscreenMode`, the current resolution index, `getActiveMonitorIndex()`) so the displayed value matches what was reverted. **Reset while a change is pending:** first run the Discard handler for the pending row and close the overlay, then the normal Reset (Reset always wins). This is the Reference Project's decision (its Section 7).

**Reset (Display):** discard any pending change first; then every Display row back to its default (the engine's defaults for mode and resolution, the data ranges for the sliders); the three risky rows go through Keep or Discard again. The window-behaviour **Project Settings** of the Reference Project's Display notes also apply: `bAllowWindowResize` **off** (the only way to change the size is the Resolution row), and decide `bAllowMaximize`, `bAllowMinimize`, `bAllowClose`, `bUseBorderlessWindow` and `bShouldWindowPreserveAspectRatio` (the last matters only if resize is ever turned on).

**Deferred (as in the Reference Project):** the preview column content for the Standard and Cinematic presets (Title, Description, Image) is designed **once**, shared with Graphics, after the Graphics panel is finished; do not build it yet. **Aspect ratio test:** anchor to corners and edges, test an ultrawide and a 4:3 size with `r.setres WIDTHxHEIGHTw`, and wrap full-screen widgets in a Scale Box where a safe area is needed. **No debounce is needed**: the discrete rows make one engine call per choice and the sliders only drive material parameters; if a future slider ever needs a heavy apply call (`ApplyResolutionSettings`, `ApplySettings`), debounce it on the slider's release instead.

### Step 13.20 — Blueprint wiring: `W_ControlOptions` and `W_Category`

The Reference Project's Controls panel is Blueprint-only and enumerates the mapping contexts itself. **Its flow, as built:**
1. `Construct`: call the parent; cast the player character and bind its `OnIMCRegistered` dispatcher to the custom event `RefreshAll`.
2. The event (`RefreshAll`): if the user-settings object is valid, `SC_Scroll.ClearChildren()`, then in two steps:
   - **Collect the categories:** for every mapping context, for every mapping in `DefaultKeyMappings`, if the mapping is player-mappable, take the mappings of that row (`FindMappingsInRow(MappingName)`), and `Array_AddUnique` each `DisplayCategory` converted to a **Name** (add-unique only works on names) into `AllCategories`.
   - **Build the category widgets:** for every category, `CreateWidget(W_Category, AllCategories = the category as Text, ControlOptions = self)` and `SC_Scroll.AddChild`.
3. `Destruct`: unbind `OnIMCRegistered`.
4. `Reset` (override): call the parent; if the save slot `EnhancedInputUserSettings` exists: delete it, `ResetKeyProfileToDefault(profile tag InputUserSettings.Profiles.Default)`, then `RefreshAll`.

`W_Category` (not supplied) shows one category's title and one row per mapping of that category; a row shows the action label and its key button(s).

**In The Awaken** the enumeration is done by `UControlsSettingsSubsystem` (Step 13.9: it registers every rebindable context at the player's first setup, so inactive contexts are listed too, and it filters out the fixed actions), so the Blueprint is shorter:
1. `Construct`: call the parent; call `RefreshAll`. (There is no `OnIMCRegistered` binding: the subsystem has already registered the contexts. Bind the subsystem's `onRowsChanged` event instead, if present.)
2. `RefreshAll`: `getRows()` from the subsystem; group the rows by `category` (a small set, built with `Array_AddUnique` on names as in the Reference Project); one `W_Category` per category with its rows. Row label = `resolveText` of `labelKey`; each row has **two** key buttons, keyboard and gamepad (a gamepad glyph from Common UI controller data, Step 5.8).
3. A key button waits for a key press and calls `tryRebind(mappingName, isGamepad, key)`. An empty result: refresh. `Reason.Settings.KeyReserved`: show the reason line (R10). A conflict: the confirm overlay "Swap or cancel" (Step 13.9).
4. `Reset` (override): call the parent; `resetAll()`; `RefreshAll`. `resetAll` resets the profile to default **and** saves; the Blueprint does **not** delete the save slot by name (the subsystem owns the file).

### Step 13.21 — Blueprint wiring: the first-launch benchmark in the loading cover

The Reference Project ran the benchmark from `W_LoadingBar` (`BeginLoading`, `HandleBenchmarkAnimationFinished`). The Awaken's loading cover is the Loading layer of Phase 12 (Doc B16, D-31). **Keep the same flow and the same three fixes**, wherever the cover's own widget code is:

1. At the start of loading, get the settings and check `shouldRunInitialBenchmark()` (the Reference Project's first fix: it must be **`shouldRunInitialBenchmark`**, not `hasRunInitialBenchmark`, otherwise a PC that failed twice would see the benchmark screen on every launch, or a failure would never be retried).
2. **True:** set the loading text to the key `UI.Settings.Benchmark.Running` ("Initializing game settings..."), play the fill animation (`Anim_BenchmarkFill`), and bind **"animation finished"** to `HandleBenchmarkAnimationFinished`. **False** (already has a tier, or has failed twice): set the bar to 25 percent and start the preload.
3. `HandleBenchmarkAnimationFinished`: `runFirstLaunchSetup(10, 1.0, 1.0)` (the Reference Project's second fix: it replaced `CheckAndRunInitialBenchmark`), then start the preload.
4. **The cast or the settings object is missing** (the Reference Project's third fix, not applied there): the failed branch must **log and continue to the preload**, never stop. With no `UAwakenGameUserSettings` the cover must still finish.
5. The benchmark call blocks the game thread; because it runs **after the fill animation has ended**, the bar is full and the text is on screen while it runs. Check that the fill animation ends at 25 percent so the bar does not jump when the preload sets 25 percent.

Test (the Reference Project's list): delete the saved settings file and start (text, animation, benchmark, preload, finish); start again (straight to the preload); force a failed benchmark twice (Medium applied, tier -1, attempts 1 then 2, the third launch skips the screen); a successful retry stores the tier and resets the attempts; clear the Game User Settings Class and confirm the cover still finishes with a log line.

### Checkpoint 13

- Compile. The Options screen opens from the pause menu and from the Main Menu, and Back closes it.
- Graphics: **the test list of Step 13.16 passes** (each preset tier applies; Overall shows the tier when the rows match and Custom when not; DLSS and Frame Generation rows appear and disappear correctly; on a PC without DLSS the DLSS entry is missing and High and Ultra use FSR). `r.NIS.Enable`, `r.NIS.Upscaling`, `r.Streamline.DLSSG.Enable`, `r.VSync` and the FSR variables read the values Step 13.5 sets for each method.
- First launch: the benchmark runs once behind the cover; the second launch skips it; a failed benchmark retries and stops after two (Step 13.21).
- Display: Screen Mode, Resolution, Monitor and HDR show Keep or Discard; Discard and the timeout both revert; Reset while the overlay is open discards first.
- Audio: a volume slider changes the level live and is saved on release; restart and the level is the same before the Main Menu draws. The output device list shows the devices and a swap works.
- Controls: a rebind works for keyboard and for gamepad; Escape cannot be given to another action; the same key in two contexts that are active together asks to swap; Reset restores the defaults.
- A setting changed raises `Settings.Changed` (Output Log line from `Awaken.UI.Settings`, Step 14.2) and the Hide HUD value hides the five elements.
- The Reference Review (Appendix E) is filled, and the change report for the framework and document changes of Appendix D (D-24 to D-36) awaits the designer.

---
## Phase 14 — Dev Tools and Testing (closing phase, Doc B22 3.10)

Everything here exists **only in non-shipping builds** (Doc B22 3.1: the shipping build holds no cheat code at all; wrap with `#if !UE_BUILD_SHIPPING`).

### Step 14.1 — Rules the commands follow (Doc B22 3.2)

Names are `Awaken.<Domain>.<Verb>`. Every command here is **Local** (it reads or draws, or changes only this machine's presentation), so it needs no host permission. Each writes one line to `LogAwakenUI` with its result. A command never writes a save. A command calls the manager's public functions, the same ones play uses; it never edits another framework's data.

### Step 14.2 — Commands

| Command | Runs | What it does |
|---|---|---|
| `Awaken.UI.OpenScreen <tag>` | Local | `openScreen` by tag; prints a refusal reason if refused |
| `Awaken.UI.CloseScreen <tag>` | Local | `closeScreen` |
| `Awaken.UI.CloseAll` | Local | Closes every Screen and Menu entry |
| `Awaken.UI.Mode <Gameplay\|Build\|Dialogue\|Scene\|Loading>` | Local | Sets the matching owner-state flag (and clears the others) so each owner-set input mode can be tested before its owner exists. The Screen and Menu modes come from an open screen: use `Awaken.UI.OpenScreen` |
| `Awaken.UI.Life <Healthy\|Downed\|Restrained\|Arriving\|Dead>` | Local | Calls `setIncapacitated` and opens or closes the matching overlay |
| `Awaken.UI.Feed <element> <a> <b>` | Local | Feeds a HUD element: `health 70 100`, `stamina 20 100`, `hunger 2`, `armor 1 0.5` |
| `Awaken.UI.Notice <Kind> [count]` | Local | Queues a notice of that kind |
| `Awaken.UI.Refusal <reasonTag>` | Local | Shows a refusal line |
| `Awaken.UI.Prompt <on\|off>` | Local | Shows a test prompt (verb, object, key, hold) or clears it |
| `Awaken.UI.Settings` | Local | Broadcasts `Settings.Changed` |
| `Awaken.Settings.Dump` | Local | Prints every option value, number value, the benchmark tier and attempts, and the pending risky change, one line each |
| `Awaken.Settings.Preset <0-3>` | Local | `applyPreset` for a tier (Low, Medium, High, Ultra) |
| `Awaken.Settings.Risky <ScreenMode\|Resolution\|Monitor\|Hdr> <value>` | Local | `beginRiskyChange` and raises the confirm request, to test Keep, Discard and the timeout without the panel |
| `Awaken.Settings.Confirm <timeoutSeconds>` | Local | Raises `UI.Request.ShowConfirm` with two test buttons, prints the answer when `UI.Confirm.Answered` arrives |
| `Awaken.Settings.ResetBenchmark` | Local | Calls `resetBenchmarkState()` (Step 13.5): benchmark tier back to -1, attempts to 0, saved, so the first-launch run can be repeated |
| `Awaken.UI.Break` | Local | **The situation most likely to break** (see below) |

**`Awaken.UI.Break`** opens the pause menu, the bag and the chat entry, then sets Downed, then fires nine different notices at once, then starts a scene, then ends it, then reloads the layout. It must finish with: no screens open, the HUD hidden during the scene and back after it, nothing left in `appliedContexts` that does not belong to the current mode, and no crash. It targets the places where this framework is most fragile: the stack bookkeeping, the incapacitation close rule, the notice queue limit, and a layout that is destroyed and re-created.

### Step 14.2a — Code (`Private/UIFramework/UIDebugCommands.cpp`)

```cpp
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "UIFramework/AwakenUILog.h"
#include "UIFramework/LocalUIManager.h"

static ULocalUIManager* getLocalManager(UWorld* world){
    if(world == nullptr){
        return nullptr;
    }
    ULocalPlayer* localPlayer = world->GetFirstLocalPlayerFromController();
    if(localPlayer == nullptr){
        return nullptr;
    }
    return localPlayer->GetSubsystem<ULocalUIManager>();
}

static void runOpenScreen(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr || args.Num() < 1){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.OpenScreen <tag>: no manager or no tag"), *getUIRoleName(world));
        return;
    }
    FGameplayTag tag = FGameplayTag::RequestGameplayTag(FName(*args[0]), false);
    FGameplayTag refusal;
    const bool opened = manager->openScreen(tag, FGuid(), refusal);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.OpenScreen %s -> %d, refusal %s"), *getUIRoleName(world), *args[0], opened ? 1 : 0, *refusal.ToString());
}

static void runCloseScreen(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr || args.Num() < 1){
        return;
    }
    manager->closeScreen(FGameplayTag::RequestGameplayTag(FName(*args[0]), false));
}

static void runMode(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr || args.Num() < 1){
        return;
    }
    manager->setSceneActive(args[0] == TEXT("Scene"));
    manager->setLoadingActive(args[0] == TEXT("Loading"));
    manager->setDialogueActive(args[0] == TEXT("Dialogue"));
    manager->setBuildToolActive(args[0] == TEXT("Build"));
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.Mode %s -> mode %d"), *getUIRoleName(world), *args[0], static_cast<int32>(manager->getInputMode()));
}

static FAutoConsoleCommandWithWorldAndArgs openScreenCommand(
    TEXT("Awaken.UI.OpenScreen"),
    TEXT("Opens a screen by tag. Example: Awaken.UI.OpenScreen UI.Screen.Pause"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runOpenScreen));

static FAutoConsoleCommandWithWorldAndArgs closeScreenCommand(
    TEXT("Awaken.UI.CloseScreen"),
    TEXT("Closes a screen by tag."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runCloseScreen));

static FAutoConsoleCommandWithWorldAndArgs modeCommand(
    TEXT("Awaken.UI.Mode"),
    TEXT("Sets a test input mode: Gameplay, Build, Dialogue, Scene, Loading."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runMode));

#endif
```

Write the remaining commands (`CloseAll`, `Life`, `Feed`, `Notice`, `Refusal`, `Prompt`, `Settings`, `Break`, and the `Awaken.Settings.*` commands of the table) in the same pattern: one `static void run...(const TArray<FString>&, UWorld*)`, one `FAutoConsoleCommandWithWorldAndArgs`, one result line. `Feed` calls the HUD root's public feed functions (`manager->getHudRoot()`; add a small getter). The parsing of the Kind and the life state is a plain string comparison, as in `runMode`.

When Doc B22's cheat manager and extensions exist, move these into a **UI extension** of that cheat manager (Doc B22 4). Until then the console commands are acceptable and keep the same names.

### Step 14.3 — Debug view and log

**Debug view.** `Awaken.Debug.UI 0|1` (a console variable, local, never replicated, zero cost when 0). It prints on screen: the current input mode, the top screen, `screenOrder`, the input overlays, the pause state, the incapacitated flag, the notice queue length, and the HUD elements with their visibility. **No tick:** redraw only when the manager changes state (call the draw from `refreshTop()` and from the notice show and clear). It is a **new row** for Doc B22's debug-view table (owner B17); list it in the change report.

```cpp
static TAutoConsoleVariable<int32> debugUiVariable(
    TEXT("Awaken.Debug.UI"),
    0,
    TEXT("Draws the UI manager state on screen (non-shipping)."));
```

Draw with the engine's on-screen debug message call keyed by a fixed key, so each redraw replaces the last one.

**Log category:** `LogAwakenUI` (Doc B22 3.6). One `Log` line per state change, already written in the code above: layout attached; screen opened; screen closed; input mode changed; world paused or resumed; incapacitated changed; HUD built with N elements; HUD shown; `Awaken.UI.*` command results. Every line starts with the machine role in brackets (`getUIRoleName`, Doc B22 3.6) and every refusal line prints its reason tag. The two Phase 6 lines, **notice shown** (kind, key, reason tag) and **notice dropped** (kind and why), are already in the code of Step 6.3. Warnings: a screen with no widget class, a HUD element with no class, a `canOpenBag` owner query still stubbed. A reason tag or key with no text row is logged by Doc R10's lookup (it shows the key in square brackets, R10 3.1), not by this framework.

### Step 14.4 — Automated tests (Doc B22 3.7)

Tests live next to the code (`Private/UIFramework/Tests/UITests.cpp`) and use the engine's automation framework. The set below has **tier 1, tier 2 and tier 3** tests (tests 10 to 15 are the settings and gamepad tests added in v3) (the rule: at least three, not all of one kind; at least one that is not tier 1).

To make tier 1 possible, extract two small **pure** functions from the manager (no widgets, no world): the mode priority rule of Step 5.4 as `static E_UIInputMode pickInputMode(bool loading, bool scene, bool chatOpen, bool dialogue, bool inputOverlay, bool hasTop, E_UIInputMode topMode, bool build)` (`computeMode` calls it), and the notice drop choice of Step 6.3 as `static int32 pickNoticeToDrop(const TArray<E_UINoticeKind>& waiting, const TMap<E_UINoticeKind, int32>& orderByKind)`.

| # | Test | Tier | Sets up | Checks |
|---|---|---|---|---|
| 1 | `Awaken.UI.InputModePriority` | 1 | Calls `pickInputMode` with every combination of the flags | Loading beats Scene beats Chat beats Dialogue beats an input overlay beats the top screen beats Build beats Gameplay; chat inside a dialogue gives Menu |
| 2 | `Awaken.UI.NoticeQueue` | 1 | Fills a queue past `noticeQueueLength` with mixed kinds | Order is failures first; equal kind and key merge into one line with a count; `pickNoticeToDrop` never picks a failed save; a full queue of failed saves keeps all of them |
| 3 | `Awaken.UI.StackRules` | 2 | A test map with a layout; opens Bag then Pause; sends the bag key; sends Back | The open key of a screen **not on top** does nothing; Back pops **only the top**; a second open of the same tag is refused |
| 4 | `Awaken.UI.IncapacitationClose` | 2 | Opens Bag; Pause then Options; ChatEntry; sets Downed | The bag closes; Pause and Options stay; the chat entry stays; setting a scene then closes **all** of them and none reopens |
| 5 | `Awaken.UI.BagInputMode` (Doc B22 starter test) | 2 | Opens the bag with an enemy nearby | No movement, look, hotbar, attack or interact reach the world; the cursor is visible; the world keeps running and the enemy can still hit the player |
| 6 | `Awaken.UI.BagOpenPlaces` (Doc B22 starter test) | 2 | A map with water, a ledge, a block box, an allow box overlapping a block, and a station | Refused with no animation and the message in each blocked state; allowed in the allow box; a station skips only the place checks and still refuses Bagless or heavy |
| 7 | `Awaken.UI.HudVisibility` | 2 | Feeds the five elements; opens the pause menu; plays a scene; turns Hide HUD on | The HUD hides in the pause menu and in a scene; Hide HUD hides only the five elements; the prompt hides while a Screen entry is open |
| 8 | `Awaken.UI.NoReplication` (B22 starter "Bag is local only") | 3 | Listen server plus one client; the host opens and closes the bag and changes a setting | **No replicated state and no network message** from either; the client sees no change in the host's character; each machine's HUD shows only its own health |
| 9 | `Awaken.UI.StartAgainWhileDowned` (B22 starter) | 2 | Co-op, a Downed guest chooses Start Again | The old body is removed with the old character: no bleed-out continues |
| 10 | `Awaken.Settings.PresetTable` | 2 | `DT_GraphicsPresets` loaded from `DA_SettingsConfig` | All 8 rows exist (tier 0 to 3, with and without DLSS), each found by `findPreset`; every column equals the table of Step 13.3; the row names are the eight names `RefreshOverall` reads |
| 11 | `Awaken.Settings.RangeClamp` | 1 | `setValue` with values below, inside and above each range | Every value is clamped; `ScreenEffectIntensity` can never reach 0; camera shake and head bob can |
| 12 | `Awaken.Settings.UpscalerRules` | 2 | `setUpscalingMethod` and `setUpscalingQuality` on a test settings object, then read the console variables back through the console manager | The five canonical indices give TSR 50, 50, 67, 67, 100; FSR 4, 3, 2, 1, 0; DLSS 3, 0, 1, 2, 4; switching method turns the other two off and writes `r.NIS.Upscaling` 0; `setFrameGeneration(true)` is refused when unsupported and, when applied, writes `r.VSync` 0; `setSharpening` above 0 turns `r.NIS.Enable` on only under DLSS; leaving DLSS turns frame generation and NIS off |
| 13 | `Awaken.Settings.ConfirmFlow` | 2 | Test map; `Awaken.Settings.Risky Resolution`; then Keep, Discard and no answer | Keep stores the value and saves; Discard and the timeout revert; a close with no answer (scene start, closing Options) reverts; two pending changes never exist at once |
| 14 | `Awaken.Settings.ReservedKey` | 2 | The Controls subsystem with a test local player | Escape, Start and B cannot be given to another action (`Reason.Settings.KeyReserved`); a key shared by two contexts that are never active together is allowed; a conflict inside an active set asks Swap or Cancel |
| 15 | `Awaken.Settings.GamepadStaging` | 2 | Bag test map, gamepad input only | Focus plus X stages one unit; modifier plus X stages the stack; X on a staged item returns one; the host's answer is the same as for the mouse |

The **bag page 3D cost** is a **measured task**, not a test with a pass mark (Doc B22 3.7): record the open time of a full page on the test machine and write it in the report.

Test 3 to 7 need the layout attached on a test map: create `Tests/Maps/UI_TestMap` with the Game Mode and PlayerController of the project and the `DA_UIConfig` set.

### Step 14.5 — Two-player check (one listen server plus one client)

1. Start a listen server and join one client (two editor windows, or two builds).
2. **Pause:** the host opens the pause menu: the host's world does **not** pause (co-op) and the client's HUD is unchanged. The HUD hides only on the host's screen.
3. **Bag:** the client opens and closes the bag. The host sees the client's character **unchanged** (no animation, no state). The client's HUD health is the client's, not the host's.
4. **Names:** each player sees the other's platform name within 50 m and not beyond. No name entry anywhere.
5. **Chat:** the client types a message; both players see it in the chat box; it fades; offline play shows no chat.
6. **Downed:** the host forces the client Downed: the client sees the countdown overlay and can open **only** the pause menu and chat; the host sees the marker and countdown.
7. **Sleep counter:** both players choose to sleep: both see the same **n of N** counter; the fade starts on both only when the skip runs.
8. **Reconnect:** drop the client's connection: the client shows the reconnecting overlay; after the data's number of tries it shows Leave Server, which returns to the Main Menu.
9. **Difficulty:** the host changes Normal to Hard: the client's label updates; the client sees the value read-only; Peaceful cannot be switched to or from.
10. **Settings:** change a setting on the client: nothing changes for the host, and no setting is in any save file.
11. **Settings and gamepad:** on the client, change a graphics row, a volume, a keybinding and a gamepad value; run Keep and Discard on a resolution change. Nothing changes for the host, `Settings.Changed` is raised only on the client, and the client can play the bag and the pause menu with a gamepad alone.

What the **client must see**: its own HUD, its own prompt, the other player's name and chat, the shared sleep counter and difficulty label, and **nothing from the host's screens** (no bag, no pause menu, no notices that belong to the host).

### Step 14.6 — Done when

- [ ] Every phase's Checkpoint passed and was reported to the designer.
- [ ] The commands of 14.2 run, and `Awaken.UI.Break` finishes clean.
- [ ] The tests of 14.4 pass (the measured bag task and the benchmark duration of Step 13.5 are recorded).
- [ ] The two-player check of 14.5 has been done on a listen server plus one client.
- [ ] The five `ownerIs...` stubs of Step 11.2 are replaced, or each remaining stub is listed with the reason.
- [ ] The Reference Review (Appendix E) is filled, any change it proposes is in a **separate change report**, and the designer has answered the open points of Appendix D (or recorded each as still open).
- [ ] The Doc02 20.7 checklist (F.3) is ticked and **no Awaken file mentions the Reference Project**.

---

# REFERENCE TABLES (used by the phases above)

Phase 14 (Dev Tools and Testing) closes the build phases above; these appendices are for reference.

---

## Appendix A — Designer-confirmed decisions this guide must not change

Source: Doc B17 and its amendments. A change to any of these needs the designer's word (Doc00 2.8, 7.1).

1. UI is built with **Common UI**; every action goes through **Enhanced Input**. **A gamepad is supported at launch** (designer's word, 2026-11-07; this replaces "no gamepad at launch", D7 and B17 3.3, D-24).
2. The always-there HUD shows **only health, stamina, hunger, thirst and external armor**, always visible, **bottom right**, hideable in the game settings (a local setting). The **hotbar is never drawn**. No damage numbers, hit markers, boss bar, clock or minimap. Illness, tiredness, enemy blood and low health reach the player **only through screen effects** (Doc B04), no icons.
3. Notices: a **single short line** near the prompt, only for save succeeded or failed, an item did not fit and was dropped, something unlocked, and the world is older than the character. Refusal reasons use the same single line. Everything else stays hidden.
4. The interaction prompt appears **only when the player can interact**; a refused object shows no prompt; pressing the key anyway shows a short reason line.
5. Names show above **other players within 50 m**; there is a text chat but **no teammate list, no pings, no voice chat**; no name-entry widget.
6. The pause menu: **Continue, Start Again, Options, Exit Game, Exit Server**; no save button; **only single player pauses the world**. A Downed or Restrained player can open **only** the pause menu and the screens inside it (Options, Difficulty, Server widget, Known blueprints), plus **chat**.
7. **Nothing pauses** otherwise: opening the bag or a dialogue never stops the world, hunger or time.
8. **The bag**: one screen, five pages, no All page, fixed slots, 3D piles, UI-only input, local-only presentation, no dragging to reposition (dragging only into crafting), craft buttons, a separate staged widget. Clothes are visible on the Others page and worn from a hover button; the HUD shows none.
9. A map exists as a permanent bag item; it shows only the player's position and the ground type around; no markers, no compass, no minimap.
10. **Settings** are local, never saved with a world or character, never replicated, never change a gameplay result. (v3.1: the settings code is the Reference Project's proven code and Blueprints ported to the Awaken conventions, in its own framework folder, D-26 and D-34; B17 3.13 still holds for everything it fixes.)
11. Start Again: a guest gets a new character; the host resets the whole server; a confirmation first; **no save is written**.
12. Difficulty is changed **by the host only**; Peaceful is locked both ways and its options are chosen before the server is created.
13. Every string is a **text key**; the only exceptions are chat text and the platform name.
14. A message sent on the host is **never received on a client**: screens read state or messages raised locally from replicated state.
15. Code style: **Doc02 section 20** (camelCase, no `b` prefix, `E_`, `FS_`, `FD_`, `T_`, brace layout, `00Enums` to `04Delegates`).
16. **The Awaken's project files never name the Reference Project** or its document numbers.
17. *(designer's word, 2026-11-07)* **All settings ship at launch**: DLSS, Streamline frame generation, NIS and FSR upscalers, the benchmark, audio output device selection. No later settings update. The **Account tab is dropped**.
18. *(designer's word, 2026-11-07)* **Pause and UI Back are fixed** (Escape; Start; B or Circle), are never shown in the Controls tab, and a key used by a fixed action cannot be given to another action.
19. *(designer's word, 2026-11-07)* **Settings apply immediately, with no Apply button.** Only Screen Mode, Resolution, Monitor and HDR ask Keep or Discard (10 second default, reverts on Discard or timeout).
20. *(designer's word, 2026-11-07)* **One local settings class** holds Graphics, Display, audio volumes, comfort and gamepad values; **Controls is its own subsystem** on Enhanced Input user settings (a second local file accepted). Audio volumes are owned by the settings class and applied by Doc R09.
21. *(designer's word, 2026-11-07)* **Gamepad crafting** uses focus, not a virtual cursor: a focused item plus a button stages, the same requests as the mouse (Step 11.8; the button choices are PROPOSED).

---

## Appendix B — What the UI listens to (from B17 section 5)

"Local owner" means the owning player's machine only. Read the owner's real struct in the source; the fields below are the specification's, not a guarantee of the code. Two names are written in full as the Tag Registry has them (`Building.Blueprint.StepAdvanced`, `Building.Piece.DurabilityChanged`); B17 section 5 drops the `Building.` root.

| Message | Owner | Delivery stated by the owner | Fields (spec) | What the UI does |
|---|---|---|---|---|
| `Interaction.FocusChanged` | B18 | Local to the owning player | prompt (`S_InteractionPrompt`) | Show or clear the prompt |
| `Interaction.HoldStarted`, `HoldCancelled` | B18 | Server, then local to the owner | duration, cancel reason | Hold ring; cancel reason |
| `Hotbar.Changed` | R01 | Local on every machine | | Refresh the hotbar **inside the bag only** (no hotbar on the HUD) |
| `Inventory.GrantDropped` | R01 | Server only, then local to the owner | Player, ItemID, Quantity | Notice: item did not fit |
| `Crafting.SessionOpened`, `SessionClosed` | R02 | Local to the crafting player | | Staged piles; returned items |
| `Crafting.ItemCrafted` | R02 | Server, then local to the crafter | | Result appears in its slot |
| `Stats.HPChanged`, `StaminaChanged` | R08 | Server, then local to the owner (owner's machine only) | NewValue, MaxValue, SourceTag, PlayerId | Health and stamina |
| `Survival.Meter.TierChanged` | B03 | Server, then local to the owner | MeterType, OldTier, NewTier | Hunger and thirst tiers |
| `Survival.Meter.CriticalThresholdReached` | B03 | same | | **Nothing** (no icon or warning on the HUD) |
| `Combat.WeaponBroke` | R03 | Server, then local to the owner | | **Nothing** by default |
| `Combat.BloodSplashed` | R03 | Server only | | Not listened to |
| `Checkpoint.PlayerDowned`, `PlayerRevived` | B02 | Local on every machine (from replicated state) | DownedCharacter | Downed overlay; **compare with the local pawn** |
| `Checkpoint.PlayerRestrained`, `EscapeCompleted` | B02 | Local on every machine | | Restrained prompt |
| `Checkpoint.RespawnResolved` | B02 | Server, then local to the owner | DeadCharacter, `S_DeathResolutionResult` | Death screen |
| `Checkpoint.DeathBagSpawned` | B02 | Server, then local to the owner | | The faint in-world marker for the owner only (not a HUD element) |
| `Time.SleepWaitingForGroup` | R12 | Local on every machine | WaitingCount, RequiredCount | Counter n of N |
| `Time.SkipStarted`, `SkipEnded` | R12 | Local on every machine | FadeOutSeconds | Fade out; fade in; pause key off |
| `Progression.UnlockGranted` | R06 | Local on every machine | unlock tag | Notice: unlocked (ignore story tags) |
| `Harvest.Completed` | B08 | Server, then local to the owner | | **Nothing** (no popup) |
| `Save.Started`, `Completed`, `Failed` | R13 | Server, then local to the owner | Scope, Player | Completed and Failed: notice. Started: nothing |
| `Save.WorldOlderThanCharacter` (PROPOSED) | R13 | Server, then local to the owner, once at join | | Notice |
| `Processing.JobReady`, `JobInterrupted` | B10 | Local on every machine | | **Nothing** by default |
| `Building.Placement.Rejected`, `Building.Blueprint.StepAdvanced`, `Building.Piece.DurabilityChanged` | B01 | Server then local (rejection, next step); local from state (piece) | | Preview reason; next requirement; piece health (Build mode only) |
| `Carry.Began`, `Carry.Ended` | B07 | Local on every machine | | **No carry icon** (the HUD shows none) |
| `Equipment.ArmorEquipped`, `ArmorUnequipped` | R05 | Local on every machine | StackIndex, ItemInstanceID | External armor |
| `Dialogue.NodeReached`, `Completed` | R11 | Server, then local to the talking player | | Dialogue line; close the screen |
| `Cinematic.SceneStarted`, `SceneEnded` | R17 | Server, then local to the owner (PROPOSED) | | Hide and restore the HUD; Scene mode; close screens |
| `Session.PeerJoinRejected` | B05 | Server, then local on the joining machine | PeerId, FailReasonTag | Join failed |
| `Session.Reconnecting`, `ReconnectFailed` | B20 | Local on the guest | Attempt number | Reconnecting overlay |
| `Session.HandoverRequested` | B20 | to the chosen player | | Handover confirmation |
| `Session.PlayerJoined`, `PlayerLeft` | B20 | Local on every machine | PlayerIdentity, display name | Name tags |
| `Session.Chat.Message` | B20 | Server, then local on every machine | Sender, text | Chat box |
| `Difficulty.Changed` | B13 | Local on every machine (from the replicated carrier) | OldDifficulty, NewDifficulty | Difficulty label |
| `GameFlow.LoadStarted`, `LoadCompleted`, `ReadyForGameplay` | B06 | Local | SlotName, isReload | Loading widget; push the HUD |
| `OnLoadingFinished` | B16 | Local event | | HUD may start its first update |
| `Audio.Voice.Started`, `Ended` | R09 | Local on each machine | | Subtitles: **on hold, not wired** |
| `Audio.OutputDeviceChanged` (PROPOSED, v3, Step 13.8) | R09 | Local | | The Audio panel refreshes its device list |
| `Settings.Changed` | The settings framework (Phase 13) | Local, no payload (D-3) | | Re-read Hide HUD; rebuild screens that cached a setting. R09, R10, B04, B18, B21 listen to the same message |
| `UI.Confirm.Answered` (v3, Step 13.7) | This framework | Local | requestId, buttonIndex, timedOut | The caller that raised `UI.Request.ShowConfirm` acts on the answer |
| `Localization.CultureChanged` | R10 | Local | Culture | Rebuild cached text |
| `AI.Phase.Changed`, `Wounded`, `Duty.Changed`, `Zone.Cleared` | B12 | Server only | | None |

Messages this framework **sends or owns**: `UI.Request.OpenScreen`, `UI.Request.CloseScreen`, `UI.Request.ShowRefusal` (PROPOSED), `UI.Request.ShowConfirm` and `UI.Confirm.Answered` (PROPOSED, v3), `Settings.Changed`.

---

## Appendix C — Tags and text keys

**Tags** (all declared in `T_UIFramework.h`; leaf names marked PROPOSED are GUIDE CHOICE until the designer accepts them; add to the Tag Registry through the change report):

| Tag | Status |
|---|---|
| `UI.Request.OpenScreen`, `UI.Request.CloseScreen` | In the Tag Registry (B17) |
| `UI.Request.ShowRefusal` | **PROPOSED, new** (gap in the spec, D-5) |
| `UI.Request.ShowConfirm`, `UI.Confirm.Answered`, `UI.Screen.Confirm` | **PROPOSED, new in v3** (generic confirm overlay, D-32); add through the change report |
| `Reason.Settings.KeyReserved` | **PROPOSED, new in v3** (D-25); needs a `DT_ReasonText` row |
| `Settings.Changed` | In the spec (B17 4, R09, R10); **not yet in the Tag Registry**: add it through the change report |
| `UI.Screen.*` (the 27 screen tags of Step 2.3) | Root in the registry; leaves PROPOSED |
| `UI.HUD.*` (Health, Stamina, Hunger, Thirst, ExternalArmor, InteractionPrompt, PlayerName, ChatBox, BuildFeedback, NoticeLine, Subtitles) | Root in the registry; leaves PROPOSED |
| `Inventory.FailReason.CannotOpenHere` | PROPOSED name (B17 3.6) |
| `Interaction.FailReason.HandsFull`, `NotAllowedInState`, `BagFull`, `HostOnly`, `Busy`, `EnemyAware`, `Cooldown` | Owned by Doc B18; the UI only maps them to text |
| `Interaction.FailReason.Bagless` | In the Tag Registry (owner R13, PROPOSED); used for a Bagless refusal (D-9); needs an R10 row and key |
| `Player.State.Incapacitated` | In the Tag Registry (owner B02, R04); a possible state read for the incapacitated flag (D-10) |

**Text keys** (strings live in Doc R10's String Tables; never in code):

| Key | Table | Status |
|---|---|---|
| `UI.SlotList.NeverSaved`, `UI.Coop.SaveNote`, `Reason.Interaction.BagFull` | ST_UI / ST_Reasons | Approved (Index A100) |
| `UI.Crafting.DropHere`, `UI.Crafting.NeedsStation` | ST_UI | PROPOSED (Index A115). `Reason.Crafting.ExtraIngredients` was dropped with Doc R02's white state (2026-12-17) |
| `UI.Inventory.Page.Weapons / Tools / Consumables / Materials / Others`, `UI.Inventory.Hover.Specs`, `UI.Inventory.Hover.Durability`, `Reason.Inventory.CannotOpenHere` | ST_UI / ST_Reasons | PROPOSED (Index A115); the refusal wording is the designer's |
| `Reason.Time.WindowClosed / NotCounted / InScene / SkipRunning` | ST_Reasons | PROPOSED (R12-IG6) |
| `UI.Notice.SaveSucceeded / SaveFailed / ItemDidNotFit / ItemsDidNotFit / Unlocked / UnlockedMany / WorldOlderThanCharacter` | ST_UI | **GUIDE CHOICE (PROPOSED)** names; wording is the designer's |
| Pause menu, Start Again confirmation, saves-pending prompt, death screen, lobby, downed and restrained texts | ST_UI | To be collected while building Phases 9 to 12 and sent to Doc R10 as one batch |
| `UI.Settings.Tab.Graphics / Display / Audio / Controls / Language`, `UI.Settings.Reset`, `UI.Settings.Back` | ST_UI | **PROPOSED, new in v3**; wording is the designer's |
| One label key per graphics row (`labelKey` of `DT_GraphicsOptions`) and one key per choice (the values of its `option` map), for example `UI.Settings.Graphics.Shadow.Label`, `UI.Settings.Graphics.Level.Low / Medium / High / Ultra / Custom`, `UI.Settings.Graphics.Off / On`, `UI.Settings.Graphics.Upscaling.Off / Tsr / Fsr / Dlss`, `UI.Settings.Graphics.Quality.UltraPerformance / Performance / Balanced / Quality / Native`, `UI.Settings.Graphics.Sharpening.Low / Medium / High`, and one key per Bloom value | ST_UI | **PROPOSED, new in v3** (D-29); the data names them, the strings are the designer's. The texts of one row must differ (Step 13.15) |
| `UI.Settings.Display.ScreenMode / Resolution / Monitor / Hdr / FrameRate / Vsync / Brightness / Saturation / Contrast / HdrNits` and their choice keys | ST_UI | **PROPOSED, new in v3** |
| `UI.Settings.Audio.Master / Music / Effects / Voice / Ambient`, `UI.Settings.Audio.OutputDevice`, `UI.Settings.Audio.SystemDefault` | ST_UI | **PROPOSED, new in v3** |
| `UI.Settings.Comfort.*` (hide HUD, screen effect intensity, camera shake, head bob, field of view, press once, subtitles) and `UI.Settings.Gamepad.*` (stick deadzone, look sensitivity, invert Y, vibration) | ST_UI | **PROPOSED, new in v3** |
| `UI.Settings.Controls.Conflict`, `UI.Settings.Controls.Swap`, `UI.Settings.Controls.Cancel`, `UI.Settings.Controls.KeyReserved`, `UI.Settings.Controls.Keyboard`, `UI.Settings.Controls.Gamepad` | ST_UI / ST_Reasons | **PROPOSED, new in v3** |
| `UI.Settings.Risky.Question`, `UI.Settings.Risky.Keep`, `UI.Settings.Risky.Discard`, `UI.Settings.Risky.Countdown` (argument: Seconds) | ST_UI | **PROPOSED, new in v3** |
| `UI.Settings.Benchmark.Running` | ST_UI | **PROPOSED, new in v3** |
| Refusal reasons of every framework | `DT_ReasonText` (reason tag to key) | A new reason is a new row, never new code |

---

## Appendix D — Decisions and open points for the designer

Everything the guide could not take from the spec. **Recommended** is the default the guide used; none is final until the designer says so (Doc00 2.6). Items marked **SPEC GAP** are places where Doc B17 or a neighbouring document is silent or inconsistent.

| # | Point | Recommended / used in the guide |
|---|---|---|
| D-1 | New small closed enums `E_UILayer`, `E_HUDVisibilityRule`, `E_UINoticeKind` | Accept |
| D-2 | `DA_UIConfig` holds every UI number; reached from **Project Settings > Awaken > UI** | Accept |
| D-3 | `Settings.Changed` has **no payload** (R10); consumers re-read | Accept; add one field later if wanted |
| D-4 | HUD and Overlay are **free layers** (several widgets at once); Loading, Menu, Screen are Common UI stacks (a stack shows only its top) | Accept |
| D-5 | **SPEC GAP.** No message carries a refusal reason to the UI. New `UI.Request.ShowRefusal` | Accept, or name another path |
| D-6 | **SPEC GAP.** The in-game server widget is *Screen* mode in B17 3.3 but is reached from the *Menu*-mode pause menu | Used: Screen; asked |
| D-7 | HUD visibility rule `WhenChanged` is not implemented (all five use Always); `WhileActive` and `WhenBelowFull` are | Accept |
| D-8 | Where the Difficulty, Known blueprints and Server widget buttons sit in the pause menu (the spec lists five entries only) | Extra marked buttons; designer decides |
| D-9 | Bagless refusal tag. B17 says "a short reason, not a silent nothing" without a tag. The Tag Registry already has `Interaction.FailReason.Bagless` (owner R13, PROPOSED; no R10 key yet) | Used `Interaction.FailReason.Bagless` for Bagless and `Inventory.FailReason.CannotOpenHere` for a blocked place; the designer may merge them |
| D-10 | **SPEC GAP.** No message for the **Arriving** state in B17's list | Read `E_PlayerLifeState` or the loose tag `Player.State.Incapacitated` (B02, R04); ask the Doc B02 owner for a local message |
| D-11 | **SPEC GAP.** No message tells the UI that a container or station lock was released (too far, destroyed, unloaded) | Ask the Doc B18 owner for a local message; no polling |
| D-12 | "Single player" = `NM_Standalone` for the pause (and "Offline" in log lines). Doc B20 has no offline query: offline means no session object | Accept; ask the B20 owner for an offline query if offline ever runs as a listen server |
| D-13 | `UI.Screen.Options` sits on the **Screen** layer from both the pause menu and the Main Menu | Accept |
| D-14 | Names above players: a low-rate timer that exists only while other players exist | Accept, or a widget component |
| D-15 | Notice line keys; the world-older notice order (second in the queue) | Accept; wording is the designer's |
| D-16 | `UI.Screen.*` and `UI.HUD.*` leaf names | Accept or rename in one place |
| D-17 | Back and the open key close through Common UI (`bIsBackHandler`, a bound Enhanced Input action) | Accept; the Reference Project's working approach wins |
| D-18 | `Content/UI/...` folder layout | Keep the designer's own layout if it exists |
| D-19 | Common UI input mode per screen mode (Menu and Dialogue = Menu, Screen = All, others fall back to Game) | Confirm in the editor |
| D-20 | The HUD root is created by the manager from `DA_UIConfig.hudRootClass`, not from the screen registry | Accept |
| D-21 | **Spec convention clash.** B17 section 10 says tags go in `DefaultGameplayTags.ini`; Doc02 20.2 declares native tags in C++ | Used native tags (one source per tag) |
| D-22 | Doc B17 3.2 repeats the phrase "designer-approved, Index A112, written in Index A109, S7-F04" several times in one paragraph | Editorial only; clean up in the next doc pass |
| D-23 | **GUIDE CHOICE.** Doc B16 does not say how its cover widget reaches the Loading layer. This guide proposes `ULocalUIManager::pushToLayer(E_UILayer::Loading, ...)` | Accept; the B16 owner adopts it or names another path |
| D-24 | **Gamepad at launch** (designer's word, v3). Reverses "no gamepad at launch" (B17 3.3, D7). Gamepad keys live in the same mapping contexts; gamepad-only settings are stick deadzone, look sensitivity, invert Y and vibration; chat entry stays keyboard-only on PC | Used. Needs the B17 3.3 sentence changed (change report) |
| D-25 | **Pause and UI Back are fixed** (Escape; Start; B or Circle) and never appear in the Controls tab; a key used by a fixed action cannot be given to another action (`Reason.Settings.KeyReserved`). B17 3.3 says everything except interaction is a rebindable data mapping | Used (designer's word). B17 3.3 gets one exception sentence |
| D-26 | **GUIDE CHOICE.** The settings code is its own framework folder `SettingsFramework`, reached from **Awaken > UI** (`settingsConfig`), not part of `UIFramework`. B17 3.13 said settings are built outside the UI framework | Accept, or name another folder |
| D-27 | One local settings class holds Graphics, Display, audio volumes, comfort and gamepad values in `GameUserSettings.ini`. The audio volumes **move** there (the Reference Project kept them in a game-instance SaveGame) | Used (designer's word) |
| D-28 | Doc R09 **applies** the five volumes (on `Settings.Changed` and at boot); the UI never touches an audio bus. **Audio output device selection** is a request to the Doc R09 owner (list, swap, `Audio.OutputDeviceChanged`) because R09 3.12 lists five sliders only | Used; the R09 change report is needed |
| D-29 | Sliders **apply live and save on release**; every row label and choice is a **text key** (the `labelKey` and the `option` map of `DT_GraphicsOptions`, replacing the enum-name labels and plain-Text choices of the Reference Project). *(v3 also said rows come from data with `sortOrder`, `groupId` and `condition`; v3.1 withdraws that, see D-34.)* | Used (designer's word) |
| D-30 | Controls is its own `ULocalPlayerSubsystem` on Enhanced Input user settings; the engine keeps the mappings in a **second local file** | Used (designer's word) |
| D-31 | **GUIDE CHOICE.** The first-launch benchmark runs behind the Loading cover (text `UI.Settings.Benchmark.Running`, one frame drawn first), triggered from the Loading layer; the settings class does the work | Accept; the B16 owner adopts it |
| D-32 | **Auto-apply with no Apply button; only Screen Mode, Resolution, Monitor and HDR ask Keep or Discard** (10 s default, reverts on Discard or timeout). HDR as a risky row departs from the Reference Project's notes. One **generic confirm overlay** serves Keep or Discard, Start Again, saves pending, handover and key conflicts. Brightness, Saturation, Contrast and HDR nits are **designed here** (PROPOSED) because the Reference Project never built them | Used; Display and the confirm overlay are new, not ports |
| D-33 | **Gamepad crafting** is focus-based, no virtual cursor: a focused item plus X stages one unit, modifier plus X stages the stack, X on a staged item returns it; LB and RB switch pages; the modifier is the left trigger (PROPOSED buttons). Needs one sentence in B17 3.3 and one in Doc R02 3.3 | Used; the R02 owner approves |
| D-34 | **v3.1 correction.** The Reference Project's settings code and Blueprints are **kept as built**: `UAwakenGameUserSettings` is a line-by-line port of `ProjectGameUserSettings.cpp` (hard-coded setters, switch 0 to 20, DLSS, FSR, NIS and frame generation code and comments intact); the Graphics, Audio and Controls panels are the Reference Project's Blueprints wired as they were (Steps 13.15 to 13.21). Withdrawn from v3: `DT_SettingsOptions`, the data-driven upscaler and cvar tables, `FS_SettingsOptionRow` and its relatives, the C++ widget classes (`UOptionPanelBase`, `UOptionCycleRow`, `UOptionSliderRow`), index-based rows, `applyAllSettings`. Only Awaken-forced changes remain and are marked `AWAKEN` or "Awaken change" | Used (designer's word, 2026-11-07: "i dont want to reinvent the wheel") |
| D-35 | **GUIDE CHOICE.** `UAwakenGameUserSettings::SaveSettings` is overridden to raise `Settings.Changed` after every save, so the Reference Project's panels (which already call `SaveSettings` after each change) need no extra node; a slider being dragged raises it through `setValue(..., false)` | Accept, or name another path |
| D-36 | **GUIDE CHOICE.** The audio output device logic (four events of the Reference Project's game instance Blueprint) is ported to a game instance subsystem `UAudioOutputDeviceSubsystem` in the settings framework, with two additions: the player's stored device wins over "follow the system default", and `Settings.Changed` carries the choice. R09 3.12 lists five sliders only, so R09's owner may adopt the subsystem unchanged | Used; the R09 change report is needed |

---

## Appendix E — Reference Project review

**E.1 Supply status** (the agent fills this in at Step 0.1 and again at Step 13)

| Item | Asked on | Supplied? | Notes |
|---|---|---|---|
| R1 Settings assets (Graphics, Audio, Display, Controls) | 2026-11-07 | **Mostly.** Blueprint dumps of Graphics (all functions), Audio (event graph, `InitializeOptions`), Controls (event graph, Reset), the Options shell and the game instance's save and audio-device graphs; Graphics Options design notes Parts 1 to 8, the code fixes, the loading bar fixes and the Display Options notes | Not supplied: `DT_GraphicsOptions` rows as CSV (defaults unverified), `DT_SoundConfig`, `W_OptionPanel`, `W_Slider`, `W_Category`, `W_OptionCycle` as a dump (its design notes, Part 7, were used), the volume slider functions and the output-device list callback of `W_AudioOptions`, `BPFL_InputLibrary`, the `W_LoadingBar` graphs (the fix notes were used) |
| R2 C++ source (settings class, UI helpers, `Build.cs`, `.uproject`) | 2026-11-07 | **Mostly.** The complete `ProjectGameUserSettings.h/.cpp` (ported in Steps 13.4 and 13.5), `Build.cs`, the audio, localization, UI manager and loading preloader sources, and the documentation | Not supplied: the `.uproject`, `DefaultEngine.ini`, any confirm dialog class (none exists) |
| R3 Engine version, plugin list, build notes | 2026-11-07 | **Partly.** The code fixes and the build notes in the documentation | Plugin list not supplied (Step 1.1 asks for it) |

**E.2 Reference points in this guide** (read the Reference Project here first)

| Step | What to look for |
|---|---|
| 1.1, 1.2 | Plugin and module names; `Build.cs` dependencies |
| 1.3 | Common Input Settings, Back and Click actions |
| 3.1, 3.2 | A layered layout and push functions |
| 3.3, 5.5 | Activatable base with Back and an input config |
| 5.2 | Adding and removing mapping contexts; Common UI input mode |
| 9.7, 13.7 | A generic confirm/discard dialog (**designed there, never built**; nothing to port) |
| 11.6 | 3D previews in widgets |
| 13.3 to 13.5, 13.15 to 13.18, 13.21 | Built and compiled there: option panels, rows, data tables, the settings class, presets, upscalers, benchmark, the loading cover flow |
| 13.6, 13.7 | Display options and the confirm-or-discard flow (designed there, **never built**; the monitor select code was never tested) |
| 13.8, 13.9 | Audio panel, output device swap, and the Controls panel (Blueprints only) |

**E.3 Review table** (one row per finding)

| # | Area | Reference Project has | This guide / B17 has | Better? | Conflict with B17? | Recommendation |
|---|---|---|---|---|---|---|
| 1 | Graphics settings class: CVar setters, canonical 0 to 4 upscaling quality remapped per upscaler | Built and compiled | Nothing (B17 3.13 builds it outside) | Reference | No | **Ported line by line** (13.4, 13.5), nothing moved to data (D-34) |
| 2 | Upscalers: TSR, FSR, DLSS, frame generation, NIS sharpening | Built | Nothing | Reference | No | Ported, all at launch (D-24 list, Appendix A 17) |
| 3 | Preset table (tier by DLSS variant, 8 rows, values checked row by row) and first-launch benchmark with retry and fallback | Built | Nothing | Reference | No | Ported (13.3, 13.5, 13.21); benchmark duration never measured, so it is a measured task (Step 14.4). **Correction:** v3 called the preset values placeholders; they are the checked values |
| 4 | Overall row detection (compare rows to the preset, Custom = index 4) | Built, works | Nothing | Reference | No | Ported; hidden rows skipped |
| 5 | Row selection matched by display text | Built, works | v3 proposed index-based rows | Reference (built, checked) | No | **Kept** (13.15; the texts of one row must be unique). v3's index-based rows are withdrawn |
| 6 | Row counts and cvar values hard-coded, "first 17 rows are fixed" | Built | v3 proposed data columns | Reference (built, checked) | No | **Kept** (13.3, 13.16); new options go below the Upscaling group. v3's data columns are withdrawn |
| 7 | Display Options (mode, resolution, monitor, HDR, grade) | **Designed, never built** | Nothing | n/a | No | New PROPOSED design (13.6) |
| 8 | Confirm-or-discard dialog | **Designed, never built** | B16 "existing Common UI confirmation widget" | n/a | No | Built once (13.7) |
| 9 | Monitor select via `r.SetRes.MonitorIndex` | Code written, **never tested** | Nothing | n/a | No | UNVERIFIED; test on two monitors (13.6) |
| 10 | Audio volumes in a game-instance SaveGame | Built | R09: volumes in the local settings file | This guide | **Yes** (a save file) | Moved into the settings class (D-27) |
| 11 | Sound mix applied from the widgets | Built | R09 applies volumes | This guide | **Yes** (presentation must listen) | R09 applies on `Settings.Changed` (D-28) |
| 12 | Audio output device list and swap (four game-instance events) | Built (Blueprints) | R09 3.12: five sliders only | Reference | SPEC GAP | Ported to `UAudioOutputDeviceSubsystem` (13.8, D-36); request to the R09 owner |
| 13 | Controls panel on Enhanced Input user settings | Blueprints only | B17 3.3 "all rebindable" | Reference (the approach) | **Yes** (Pause becomes fixed) | Flow written down (13.20); enumeration and rebind in a subsystem (13.9, D-25, D-30) |
| 14 | First-launch benchmark started from the loading bar widget | Built | B16 cover | Reference | No | Triggered from the Loading layer (13.13, D-31) |
| 15 | Account tab | Built | Not in B17 | n/a | No | Dropped (designer) |
| 16 | Test list (Part 8) mostly unticked | Partly done | B22 tests | n/a | No | Tests 10 to 15 and the measured benchmark task (Step 14.4) |

**E.4 Change reports.** Every proposed change to this guide or to Doc B17 is a separate `.md` change report with the old and the new text, marked PROPOSED, approved by the designer **before** anything is edited. Written so far: (1) `UI_HUD_Settings_Guide_v1_to_v2_ChangeReport.md` (the reviewer's 18 changes, all accepted); (2) `UI_HUD_Settings_Guide_v2_to_v3_ChangeReport.md` (with a section listing the changes other documents' owners must approve: B17 3.3 and 3.13, R02 3.3, R09 3.12, B04, R10, B16, B21 and the Tag Registry); (3) `UI_HUD_Settings_Guide_v3_to_v3.1_ChangeReport.md` (this version: the Reference Project's code and Blueprints kept, old and new text of every change).

**E.5 Port checklist** for anything taken from the Reference Project: Doc02 section 20 names; no `b` prefixes; messages through the Gameplay Message Subsystem; text as keys; tuning in data; **no mention of the Reference Project in any file, comment, tag, asset or log line**.

---

## Appendix F — Engine API to confirm, files and checklist

### F.1 Verified Engine API (fill during the build)

Each line is something this guide wrote from memory of Unreal 5.x. **Confirm against the 5.8 headers (or the Reference Project's working code) at the step shown; record the result.**

| Step | Call or name | Confirmed? | Real name or note |
|---|---|---|---|
| 1.2 | Module `GameplayMessageRuntime`; header `GameFramework/GameplayMessageSubsystem.h`; `RegisterListener(Channel, this, &Member)`; `FGameplayMessageListenerHandle::Unregister` | | |
| 1.3 | Common Input Settings: Input Data, Enhanced Input support | | |
| 3.2 | `UCommonActivatableWidgetStack::AddWidget`, `RemoveWidget`, `GetActiveWidget`; `ActivateWidget` / `DeactivateWidget` on a widget outside a stack | | |
| 3.3 | `GetDesiredInputConfig`, `FUIInputConfig` constructor, `ECommonInputMode`, `EMouseCaptureMode` | | |
| 3.5 | `UUserWidget::AddToPlayerScreen`; `ULocalPlayer::GetSubsystem`; `UGameInstance::GetSubsystem` | | |
| 5.4 | `UEnhancedInputLocalPlayerSubsystem::AddMappingContext` / `RemoveMappingContext` | | |
| 5.5 | `bIsBackHandler`; `NativeOnHandleBackAction`; `FBindUIActionArgs` with an Enhanced Input action; `RegisterUIActionBinding`; `FUIActionBindingHandle::Unregister`; headers `Input/UIActionBindingHandle.h` and `Input/CommonUIInputTypes.h` | | |
| 5.6 | `UGameplayStatics::SetGamePaused`; `NM_Standalone` | | |
| 6.3 | `UGameInstance::GetTimerManager`; `FPlatformTime::Seconds` | | |
| 7.2 | `UAssetManager::GetPrimaryAssetIdList`, `GetPrimaryAssetPath`; `FSoftObjectPath::TryLoad` | | |
| 8.1 | `FKey::GetDisplayName`; `UGameplayStatics::ProjectWorldToScreen` | | |
| 11.2 | `AVolume::EncompassesPoint`; `UGameplayStatics::GetAllActorsOfClass` | | |
| 2.3 | `UE_DECLARE_GAMEPLAY_TAG_EXTERN` / `UE_DEFINE_GAMEPLAY_TAG`; a native tag used where an `FGameplayTag` is expected | | |
| 2.6 | `UDeveloperSettings::GetCategoryName` | | |
| 14.2 | `FAutoConsoleCommandWithWorldAndArgs`, `FConsoleCommandWithWorldAndArgsDelegate` | | |
| 5.8 | `UCommonInputSubsystem::GetCurrentInputType` and its input-method-changed delegate; `UCommonActivatableWidget::GetDesiredFocusTarget`; the Common UI action widget and controller data | | |
| 13.5 | **Which call makes a changed quality level take effect** (`ApplyNonResolutionSettings()` or `ApplySettings(false)`); the Reference Project's graphs call neither (test in Step 13.5; the C++ `applyPreset` calls the first) | | |
| 13.5 | `UDLSSLibrary::IsDLSSSupported`; `UStreamlineLibraryDLSSG::IsDLSSGSupported`; headers `DLSSLibrary.h`, `StreamlineLibraryDLSSG.h`; console variables `r.NGX.DLSS.Quality`, `r.Streamline.DLSSG.Enable`, `r.NIS.Enable`, `r.NIS.Sharpness`, `r.NIS.Upscaling`, `r.FidelityFX.FSR.QualityMode`, `r.ScreenPercentage` | | |
| 13.5 | `UGameUserSettings` setters used (`SetShadowQuality` and the other seven, `SetOverallScalabilityLevel`, `GetOverallScalabilityLevel`, `RunHardwareBenchmark`, `GetLastCPUBenchmarkResult`, `GetLastGPUBenchmarkResult`); `IsGlobalIlluminationAllowed` and its world argument | | |
| 13.6 | `ConfirmVideoMode`, `RevertVideoMode`, `SetFullscreenMode`, `SetScreenResolution`, `ApplyResolutionSettings`, `GetSupportedFullscreenResolutions`, `FDisplayMetrics::RebuildDisplayMetrics` | | |
| 13.6 | **Monitor select:** `r.SetRes.MonitorIndex` (untested; fallback `SWindow::MoveWindowTo`) and the last-confirmed monitor getters | | |
| 13.6 | HDR: `SupportsHDRDisplayOutput`, `EnableHDRDisplayOutput`, `IsHDREnabled`, the nits getter | | |
| 13.9 | Enhanced Input user settings: "Enable User Settings", `UEnhancedInputLocalPlayerSubsystem::GetUserSettings`, `RegisterInputMappingContext`, `MapPlayerKey` and `FMapPlayerKeyArgs`, `GetCurrentKeyProfile`, `GetPlayerMappingRows`, `ResetKeyProfileToDefault`, the player-mappable key settings on an action and on a mapping, how key slots are assigned, `FKey::IsGamepadKey` | | |
| 13.5 | `UGameUserSettings::IsHDREnabled` and the HDR nits getter name; `UKismetSystemLibrary::GetSupportedFullscreenResolutions`; `GetDisplayIndex`; the "last confirmed" display getters | | |
| 13.8 | Audio mixer: `UAudioMixerBlueprintLibrary::GetAvailableAudioOutputDevices`, `SwapAudioOutputDevice`; delegate and struct names (`FOnAudioOutputDevicesObtained`, `FAudioOutputDeviceInfo`, `FOnCompletedDeviceSwap`, `FSwapAudioOutputResult`, `ESwapAudioOutputDeviceResultState`); `UAudioDeviceNotificationSubsystem::DefaultRenderDeviceChanged` and its delegate signature | | |
| 13.6 | `APostProcessVolume` blendables (`AddBlendable`), "After Tonemapping" blendable location | | |
| 13.15 | Common UI `CommonTabListWidgetBase` and `CommonAnimatedSwitcher` (the Reference Project's shell); `ComboBoxString` `SetSelectedIndex` reports `Direct` (the rule behind `UpdateSelection`) | | |

### F.2 Files To Create (Doc02 20.3 layout, full paths)

```
Source/TheAwaken/Public/UIFramework/
    00Enums/E_UIFramework.h              E_UILayer, E_UIInputMode, E_HUDVisibilityRule, E_UINoticeKind
    01Structs/S_UIFramework.h            FS_UIScreenEntry, FS_UIOpenScreenMessage, FS_UICloseScreenMessage,
                                         FS_UIShowRefusalMessage, FS_SettingsChangedMessage, FS_UINoticeRequest,
                                         FS_UIModeContexts
    02Tags/T_UIFramework.h
    03Interfaces/                        (none, reserved)
    04Delegates/D_UIFramework.h          FD_UITopScreenChanged, FD_UIInputModeChanged, FD_UINoticeShown, FD_UINoticeCleared
    AwakenUILog.h
    LocalUIManager.h
    GameLayoutWidget.h
    ScreenBaseWidget.h
    HUDRootWidget.h
    HUDElementWidget.h
    DA_UIScreenRegistry.h
    DA_HUDElement.h
    DA_UIConfig.h
    AwakenUISettings.h
    BagOpenCheck.h
    BagBlockVolume.h
    BagAllowVolume.h
    ConfirmOverlayWidget.h               (v3, Step 13.7)
Source/TheAwaken/Private/UIFramework/
    02Tags/T_UIFramework.cpp
    AwakenUILog.cpp
    LocalUIManager.cpp
    GameLayoutWidget.cpp
    ScreenBaseWidget.cpp
    HUDRootWidget.cpp
    HUDElementWidget.cpp
    AwakenUISettings.cpp
    BagOpenCheck.cpp
    BagBlockVolume.cpp
    BagAllowVolume.cpp
    UIDebugCommands.cpp                  (non-shipping only)
    Tests/UITests.cpp                    (Automation specs, Step 14.4)
    ConfirmOverlayWidget.cpp             (v3, Step 13.7)
Source/TheAwaken/Public/SettingsFramework/     (Step 13.3; v3, new framework folder, D-26)
    00Enums/E_SettingsFramework.h
    01Structs/S_SettingsFramework.h      FS_GraphicsOptionRow, FS_GraphicsPresetRow,
                                         FS_SettingsValueRange, FS_PendingRiskyChange,
                                         FS_UIShowConfirmMessage, FS_UIConfirmAnsweredMessage, FS_ControlsRow
    02Tags/T_SettingsFramework.h         T_Reason_Settings_KeyReserved
    04Delegates/D_SettingsFramework.h
    AwakenGameUserSettings.h
    DA_SettingsConfig.h
    AudioOutputDeviceSubsystem.h
    ControlsSettingsSubsystem.h
    DisplayGradeSubsystem.h
Source/TheAwaken/Private/SettingsFramework/
    02Tags/T_SettingsFramework.cpp
    AwakenGameUserSettings.cpp
    AudioOutputDeviceSubsystem.cpp
    ControlsSettingsSubsystem.cpp
    DisplayGradeSubsystem.cpp
    Tests/SettingsTests.cpp
Content/UI/...                           (Step 1.4)
Content/Settings/...                     DT_GraphicsOptions, DT_GraphicsPresets, DA_SettingsConfig, the display grade material; the Blueprint panels W_Settings, W_OptionPanel, W_OptionCycle, W_Slider, W_GraphicsOptions, W_DisplayOptions, W_AudioOptions, W_ControlOptions, W_Category (Steps 13.15 to 13.20)
```

Plus: the game instance `Init` change (Step 13.5), the Game User Settings Class setting (Step 13.4), the Player Controller changes (Steps 3.6 and 5.5), the `Build.cs` change (Step 1.2), the Asset Manager scan entries (Step 2.7), `DA_UIConfig`, `DA_UIScreenRegistry`, five `DA_HUDElement_*` assets and the Blueprint widgets of Phases 7 to 12.

### F.3 Doc02 20.7 checklist (run before handing the guide's code back)

- [ ] No PascalCase variable or function declared by the project; no `b` prefix on any boolean (`isReady`-style names only).
- [ ] Every enum is `E_`, struct `FS_`, delegate `FD_`, tag variable `T_`; enum values PascalCase; tag strings unchanged.
- [ ] `Files To Create` shows the `00Enums` to `04Delegates` layout, one file per category.
- [ ] Every block follows 20.4: `){` on the same line, `}` alone on its line, `}else{` joined, braces always present, 4-space indent. Turn format-on-save off (20.6).
- [ ] Names Unreal forces are listed as exceptions (20.5): `Initialize`, `Deinitialize`, `BeginPlay`, `SetupInputComponent`, `NativeOnActivated`, `NativeOnDeactivated`, `NativeOnHandleBackAction`, `GetDesiredInputConfig`, `GetPrimaryAssetId`, `GetCategoryName`, `bIsBackHandler`, and every engine call and macro used above.
- [ ] No file, comment, tag, asset, log line or change report mentions the Reference Project by name.
- [ ] The settings framework follows the same layout and names (`SettingsFramework`, Step 13.3); engine settings names used there (`SetShadowQuality`, `ApplyResolutionSettings`, `ConfirmVideoMode` and the rest) are listed as exceptions (20.5).
- [ ] No parameter or variable carries an `in` or `out` prefix (20.1), and no struct, enum or delegate is declared outside its category file (20.3).
- [ ] Every `UE_LOG` line names the machine role (`[Host]`, `[Client]`, `[Offline]`) and every refusal line prints its reason tag (Doc B22 3.6).

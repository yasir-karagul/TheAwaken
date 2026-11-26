# Integration of Mohamed's frameworks — change log

Date: 2026-11-26 · Source: `C:\Users\tr\Desktop\TheAwaken\TheAwaken` (a full copy of the `Source/TheAwaken` module; `TheAwaken.zip` beside it is byte-identical) · Target: `Source/TheAwaken`

This file records every file outside a plain "copy Mohamed's version" step, and why. Everything not listed here was either copied unchanged from Mohamed's delivery or left untouched.

## What was transferred

Mohamed's 28 frameworks, as delivered:

| Framework | Folder | New files | Updated files |
| --- | --- | --- | --- |
| Combat (R03) | `CombatFramework` | 24 | 6 |
| Ability & Action (R04) | `AbilityActionFramework` | 0 | 2 |
| Progression (R06) | `ProgressionFramework` | 0 | 2 |
| Stats (R08) | `StatsFramework` | 0 | 2 |
| Audio (R09) | `AudioFramework` | 24 | 15 |
| Localization (R10) | `LocalizationFramework` | 0 | 0 (already current) |
| Dialogue (R11) | `DialogueFramework` | 18 | 7 |
| Time (R12) | `TimeFramework` | 0 | 0 (already current) |
| Save (R13) | `SaveFramework` | 0 | 4 |
| Spawn (R14) | `SpawnFramework` | 0 | 0 (already current) |
| VFX (R15) | `VFXFramework` | 16 | 11 |
| Cinematic (R17) | `CinematicFramework` | 8 | 7 |
| Survival Tick (B03) | `SurvivalTickFramework` | 17 | 7 |
| Camera (B04) | `CameraFramework` | 0 | 1 (+2 removed, see below) |
| Session Handshake (B05) | `SessionHandshakeFramework` | 0 | 3 |
| Game Flow & Save Slot (B06) | `GameFlowSaveSlotFramework` | 12 | 6 |
| Interaction Extension (B11) | `InteractionFrameworkExtension` | 9 | 3 |
| Difficulty (B13) | `DifficultyFramework` | 5 | 8 |
| Weather (B14) | `WeatherFramework` | 0 | 0 (already current) |
| Area Trigger Volume (B15) | `AreaTriggerVolumeFramework` | 1 | 3 |
| Loading Screen (B16) | `LoadingScreenFramework` | 12 | 7 |
| UI, HUD & Settings (B17) | `UIHUDSettingsFramework` | 34 | 15 |
| Interaction Core (B18) | `InteractionCoreFramework` | 1 | 6 |
| Game Framework Class Table (B19) | `GameFrameworkClassTable` | 0 | 16 |
| Session & Lobby (B20) | `SessionLobbyFramework` | 18 | 6 |
| Cosmetic Events & Environment (B21) | `CosmeticEventsEnvironmentPresentationFramework` | 0 | 7 (+2 removed, see below) |
| Dev Tools & Testing (B22) | `DevToolsTestingFramework` | 0 | 0 (already current) |
| Character Animation (R07, in progress) | `CharacterAnimationFramework` | 0 | 0 (already current) |

Total: 199 new files, 144 updated files.

Rules applied:
- Files whose only difference was line endings (CRLF vs LF) were **not** copied. Git stores them as LF (`core.autocrlf=true`), so they are already identical. These were 122 files, nearly all in Yasir's Item & Inventory, Equipment and in Save.
- Before overwriting, every line that Yasir's last two commits (`984c861`, `0cdfe7a`) added to Mohamed's files (Interaction Core/Extension, Save Point, AwakenCharacter, Time/Weather cheat commands) was checked against Mohamed's copy: all of it is there. The few lines that are not are Mohamed's own later rewrites (TEMPORARY Camera/HUD stubs replaced by the real Doc B04/B17 code; `getHoldDuration` gained an `instigator` parameter).
- Yasir's frameworks (Item & Inventory, Equipment, Carry & Encumbrance, Crafting, Building, Processing, Item Transport, Harvest & Corpse) and the unassigned ones (AI NPC, Checkpoint & Respawn, NPC) were left as they were, except for the three Item & Inventory files below. Mohamed's copies of these were identical to the project apart from line endings.

## Removed files (Mohamed's frameworks)

| File | Why |
| --- | --- |
| `Private/CameraFramework/BPC_FirstPersonCameraComponent.cpp`, `Public/CameraFramework/BPC_FirstPersonCameraComponent.h` | Empty (0 bytes) placeholders from the first upload, not in Mohamed's delivery. `BPC_FirstPersonCameraComponent` is a Blueprint child of `UFirstPersonCameraComponent`, not a C++ class. |
| `Private/CosmeticEventsEnvironmentPresentationFramework/WaterBody.cpp`, `Public/.../WaterBody.h` | Empty (0 bytes) placeholders, not in Mohamed's delivery. The real class is `AAwakenWaterBody` (`AwakenWaterBody.h/.cpp`). |

## Changes to Yasir's frameworks (Item & Inventory, Doc R01)

These are Mohamed's own edits, shipped in his copy of R01. Without them the project does not link and R01's tests fail:

| File | Change | Reason |
| --- | --- | --- |
| `Public/ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h` | Removed `UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Illness)`; includes `CombatFramework/02Tags/T_CombatFramework.h` (and moves the B18 include up); comment updated. | Combat (R03, the owner) now declares and defines `T_DamageType_Illness`. Two definitions of the same native tag is a duplicate-symbol link error. R01 now takes the tag from its owner's header, the same as `Action.Reload` (R04) and `Stats.Source.Medicine` (R08). |
| `Private/ItemInventoryFramework/02Tags/T_ItemInventoryFramework.cpp` | Removed `UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Illness, "DamageType.Illness")`. | Same as above. |
| `Private/ItemInventoryFramework/Tests/InventoryTestFixture.cpp` | The fixture registers `UStubSurvivalService` and `UStubHealthService` again for each test. | Survival Tick (B03, `SurvivalServices`) and Combat (R03, `CombatServices`) now register the real `IBPI_SurvivalService` / `IBPI_HealthService` when the game instance starts, over R01's stubs. R01's specs check what R01 asked of those seams, so they need the recording stubs back. Game code is unchanged. |

## Changes to Mohamed's frameworks (unity-build name collisions)

The first full build failed: UBT's unity build put two files that each define the same name in an anonymous namespace into one translation unit (C2084 / C2086 / C2374). This is the same class of bug as the 2026-11-14 maintenance in `IMPLEMENTATION_STATUS.md`, and the fix follows that rule. Only one file of each pair was changed, and no behaviour changed. A scan of every anonymous namespace and every file-scope `static` in the module found these pairs (same name, same parameters):

| Changed file | Fix | Collided with |
| --- | --- | --- |
| `Private/CombatFramework/CombatCheatCommands.cpp` (R03) | anonymous namespace nested in `namespace CombatCheatCommands{ }` | `cmdZones` (B21 `CosmeticEnvironmentCheatCommands.cpp`, failed the build), `roleOf` (R06 `ProgressionCheatCommands.cpp`) |
| `Private/GameFlowSaveSlotFramework/DevTools/GameFlowDevCommands.cpp` (B06) | nested in `namespace GameFlowDevCommands{ }` | `parseDifficulty` (B13 `DifficultyCheatCommands.cpp`, failed the build), `logResult` (R09 `AudioCheatCommands.cpp`) |
| `Private/CinematicFramework/CinematicCheatCommands.cpp` (R17) | nested in `namespace CinematicCheatCommands{ }` | `cmdPlay` (R09 `AudioCheatCommands.cpp`), `refusedOnClient` (R11 `DialogueDevCommands.cpp`) |
| `Private/AudioFramework/AudioValidation.cpp` (R09) | local helper `findTag` renamed `findAudioTag` (3 places; it is used outside the anonymous block, so nesting would need a `using`) | `findTag` (R06 `ProgressionFrameworkTests.cpp`) |
| `Private/UIHUDSettingsFramework/DevTools/SettingsDevCommands.cpp` (B17) | file-scope `static` console object `dumpCommand` renamed `settings_dumpCommand` (Mohamed's own `survival_dumpCommand` style) | `static dumpCommand` (R08 `StatsCheatCommands.cpp`) |

The console command names (`Awaken.Combat.Zones`, `Awaken.Settings.Dump`, …) are unchanged. `raiseMessage` in Interaction Core and Interaction Extension share a name but take different parameter types (legal overloads), so they were left alone.

## Changes to Mohamed's frameworks (VFX crash in bare worlds)

| File | Change | Reason |
| --- | --- | --- |
| `Private/VFXFramework/VFXCosmeticBridge.cpp` (R15) | `Initialize` returns before registering its `Cosmetic.Received` listener when `UGameplayMessageSubsystem::HasInstance(this)` is false. | `UVFXCosmeticBridge` is a world subsystem created for every game world. A world without a game instance (the bare worlds the automation specs create, e.g. `Awaken.Carry`) has no message router, so `UGameplayMessageSubsystem::Get` hit `check(Router)` and **crashed the editor** in the first Carry spec. Such a world has nothing to listen to. In a real game world nothing changes. |
| `Private/VFXFramework/VFXWeatherPresenter.cpp` (R15) | Same guard before registering the weather / lightning listeners. | Same pattern. Today it is only reached once a `VFXWeatherParticles` asset exists, but it would crash the same specs then. |

The guard is the one Yasir's Carry / Crafting components and Mohamed's own `DialogueComponent` already use. The other world subsystems call `Get` only from events or `OnWorldBeginPlay`, which bare worlds never reach, so they were left alone.

## Shared project files

| File | Change | Reason |
| --- | --- | --- |
| `Source/TheAwaken/TheAwaken.Build.cs` | Mohamed's version (adds LevelSequence, MovieScene, UMG, Slate, SlateCore, CommonUI, CommonInput, Niagara, AssetRegistry, MoviePlayer, ApplicationCore, AudioMixer, editor-only UnrealEd), with **one integration change**: `DLSSBlueprint` and `StreamlineDLSSGBlueprint` are added only when the `DLSS` / `StreamlineDLSSG` plugin is enabled in `TheAwaken.uproject` (`IsProjectPluginEnabled` reads the project descriptor). | The NVIDIA DLSS and Streamline plugins are not installed on this machine. UBT stops the whole build on a module it cannot find, or on a module of a plugin that is not enabled. Mohamed's own comment says to enable the plugins in the `.uproject` first, so that is the test. His `AwakenGameUserSettings.cpp` already wraps both headers in `__has_include`, so without the plugins the DLSS / frame-generation options report "not supported" and everything else builds. Once the plugins are installed and enabled in the `.uproject`, the modules are linked again with no further edit. |
| `TheAwaken.uproject` | Enabled the `CommonUI` plugin. | Mohamed's UI / Loading Screen code links the `CommonUI` and `CommonInput` modules, which belong to the engine's CommonUI plugin (off by default). |

## History note (2026-11-27)

This integration replaces two earlier commits that were pushed to `yasir` and then withdrawn: `0f6f565` (an integration of an older snapshot of Mohamed's tree, plus 36 Enhanced Input assets, `EnhancedInputAction.md`, `INTEGRATION_CHANGES.md` and two config entries) and `46372a4` (the latest delivery layered on top of it). The branch was rebuilt from `0cdfe7a` with Mohamed's latest delivery only. Nothing of `0f6f565` remains: no Content, no Config entries (`GameUserSettingsClassName`, Combat `attackAction`), no documents. Both old commits stay reachable in git history (and on the local branch `backup/yasir-before-cleanup`) if anything from them is wanted later.

## Not part of this delivery (to ask Mohamed)

- Only `Source/` was delivered: no `Config/*.ini` or `Content/` assets. Any data assets, widgets, Blueprints (`BPC_FirstPersonCameraComponent`, HUD widgets, DA_* settings) or config entries (project settings, input, CommonUI input data) his frameworks expect at runtime must come from his project separately.
- Known setup the code expects and that is therefore missing now: `GameUserSettingsClassName=/Script/TheAwaken.AwakenGameUserSettings` in `DefaultEngine.ini` (Settings, B17); `[/Script/TheAwaken.CombatSettings] attackAction` in `DefaultGame.ini` (Combat, R03); the input context `/Game/Awaken/Cinematics/Input/IMC_SceneBlock` that `CinematicSubsystem` loads (it logs an error and blocks only move / look without it); Difficulty profiles, Survival tuning, `DA_UIConfig`, `DA_SettingsConfig`.
- NVIDIA DLSS / Streamline plugins: install and enable them in `TheAwaken.uproject` if the DLSS and frame-generation settings are wanted.

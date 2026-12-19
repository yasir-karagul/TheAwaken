# Localization Framework — Implementation Guide (UE 5.8)

> **AMENDED Dec 2026 for the field tablet (Doc B17 v5).** New text keys for the tablet, Server Friends and the invite link, and one new refusal reason, are listed in Step 10.4b. They are PROPOSED; the wording is the designer's. Nothing else in this guide changes. The old pause-menu, difficulty and Start Again screens need no keys any more: **retire** any key that was added for them (`UI.Pause.*`, `UI.Difficulty.*`, `UI.StartAgain.*`, if they exist in your tables) by setting the `Retired` metadata, never by deleting (R10 3.3).

Oct 15, 2026

**Amended Oct 23, 2026**, after the framework specs moved to v6 and Save, Time, Class Table and Session Handshake were built (Documentation_v25). (1) A new closing section, **Dev Tools and Testing** (B22 §3.10), with the language commands, role-prefixed log lines and five tests; the log lines in Steps 6 to 8 now carry the machine role (B22 §3.6). (2) Step 10.5 and a new 10.5a: the four `Time.FailReason.*` rows that R12-IG6 requires (Time is built and relies on them), and proposed rows for Save and Session. (3) Step 10.4: the batched-notice plural keys are R10's now (R10 §3.1, Index A112). (4) Steps 3, 8 and 9: a `Name` argument kind that wraps a player or host name so it keeps its own direction (R10 §3.6, Index A108, Q-05). (5) Unresolved: right-to-left languages and voices are resolved by R10 §8 (items 84 and 87). (6) `foundTable` is now `foundTable`, because Doc02 §20 bans `out` prefixes. The source specs are the v6 set.

**Amended Oct 24, 2026**, after the first build against UE 5.8 (`TheAwakenEditor Win64 Development`), which now compiles with no errors. (1) One include was wrong and is fixed in Steps 3, 7 and 12.1: `UStringTable` is in `Internationalization/StringTable.h`, not `Engine/StringTable.h`. (2) Step 4: the tag declarations no longer carry `THEAWAKEN_API`, matching the built Time, Save and Session headers. (3) Step 5: the `IsDataValid` hook of 12.2 is now part of the settings asset's code. (4) Dev Tools: the helper `report` is `reportResult`, because the built `TimeCheatCommands.cpp` already has a `report` and a unity build merges the two. (5) The closing section on engine calls is rewritten: what the compile confirmed, and what only a run can confirm. The code blocks in this guide are the files that compiled. A compile is not a test run: the Step 13 checklist and the Dev Tools tests have not been run yet.

This guide builds Doc R10's localization layer as one C++ GameInstance subsystem with a Blueprint-callable surface, written to Doc02 §20 (camelCase names, no b prefix, `){` braces, the 00Enums to 04Delegates layout).

## Scope and ground rules

The source is **Doc R10 (Localization Framework)** from your Framework\_v6 archive (the first revision of this guide was written from v1). Where a neighbouring framework is already built (Save, Time, Class Table, Session Handshake: Documentation_v25), the wiring in Step 11 was checked against its source. Its code style comes from **Doc02 §20**, which says every implementation guide and code sample must follow it. Your pasted subsystem is treated as a shape reference only, as you said.

**What this framework owns** (Doc R10 §0.1)

- The rule that all displayed text is a key resolved in the active language.
- String Tables, the key naming convention, lookup, arguments, plurals, gender and lists.
- The active language, switching it while the game runs, and the fallback chain.
- Fonts and layout rules, numbers and dates, voice and subtitle availability per language.
- The checks and tools that keep text complete.

**What it does not own**

- The words and translations (content).
- Which languages ship (designer decision; English first).
- The language menu and subtitle widget (Doc B17).
- Playing a voice line (Doc R09).
- Player names (platform names, never translated, Doc B05).
- Right-to-left languages and layout. None are shipped (R10 §8, item 84). The one thing built for direction is the `Name` argument of Step 8: a player or host name inside a sentence keeps its own direction (R10 §3.6).

**Placeholders to replace.** The module is written as `TheAwaken` (API macro `THEAWAKEN_API`). Change these to your real module name. This guide builds no separate editor module.

### Doc02 §20 at a glance

| Thing | Rule | Example in this guide |
| --- | --- | --- |
| Variables, parameters, members, functions | camelCase, no prefix, no underscores (§20.1) | `activeCulture`, `setCulture()` |
| Booleans | Same as any variable, no `b` prefix | `hasVoice`, `success` |
| Enum | `E_Name` | `E_LocalizationLookupOutcome` |
| Enum value | PascalCase (the one camelCase exception) | `E_LocalizationLookupOutcome::MissingKey` |
| Struct | `FS_Name` (shown as `S_Name`) | `FS_LocalizationResult` |
| Delegate type | `FD_Name` | none needed here (Doc02 §11 uses Gameplay Messages) |
| Tag variable / tag string | `T_Domain_Noun_Verb` / `Domain.Noun.Verb` | `T_Localization_CultureChanged` / `"Localization.CultureChanged"` |
| Classes, subsystems, data assets | Unchanged: `U…`, `A…`, `DA_` | `ULocalizationService`, `UDA_LocalizationSettings` |
| Braces (§20.4) | `if(x){`, `}` alone on its line, `}else{`, braces always, 4 spaces | every code block below |
| Names Unreal defines (§20.5) | Used exactly as Unreal spells them | `Initialize`, `Deinitialize`, `ShouldCreateSubsystem`, `GENERATED_BODY()`, `Num()`, `Super::` |

### How this differs from your example subsystem

| Your example | This guide | Why |
| --- | --- | --- |
| `ULocalPlayerSubsystem` | `UGameInstanceSubsystem` named `ULocalizationService` | R10 §2: it must exist in the Main Menu before any world, and be local to each machine. |
| `SetLanguage`, `GetLanguage` (PascalCase) | `setCulture`, `getActiveCulture` | Doc02 §20.1. |
| Allman braces, `0_Enums/…` includes | `){` braces, `LocalizationFramework/00Enums/…` includes | Doc02 §20.3 and §20.4. |
| `FGameplayTag` culture plus Text, Voice and Subtitle channels | `FName` culture code, one language for the whole game | R10 §3.5 and §3.8 use one language. Voices are not localized (R10 §8, item 87). The culture code is the engine's own id. |
| `BlueprintAssignable OnLanguageChanged` delegate | Gameplay Message `Localization.CultureChanged` | Doc02 §11 allows one broadcast mechanism. Blueprint listens with the Listen For Gameplay Messages node. |
| `PersistLanguageSelection` written by hand | `SetCurrentCulture(culture, true)` saves to the engine's own config | R10 §3.5: the language is a local setting. No second settings path. |
| `FS_LocalizationResult` return | Kept | It is exactly Doc02 §6 (explained rejection: a fail reason tag, never a bare false). |
| `GetSupportedLanguages`, `GetDefaultCulture` | Kept as `getAvailableCultures`, `getDefaultCulture` | R10 §3.4 and the example agree. |

## Dependencies and ownership

`ULocalizationService` is a `UGameInstanceSubsystem` because it passes the Doc00 §5 ownership test at the "whole application session" row. It must exist in the Main Menu before any world, and it survives level changes. It is not per-player, not world state, and nothing in it is saved or replicated. The text itself lives in the engine's String Tables, not in the subsystem.

### Dependency manifest (Doc R10 §1, Doc00 §7)

| Framework | Kind | Relationship |
| --- | --- | --- |
| Engine text system | Hard | `FText`, String Tables, culture. This framework is a thin layer of rules and tools over it. |
| GameplayMessageRouter plugin | Hard | The one broadcast mechanism (Doc02 §11). |
| UI (Doc B17) | Hard | The Language setting calls `setCulture`. Every screen shows keys. |
| Audio (Doc R09) | Hard | Listens for the culture change; asks which voice and text belong to a language. |
| Data-owning frameworks (R01, R02, R06, B03, B13, B14, R12, R16, B16, B18) | Hard | Their data assets hold keys, never text. |
| Dialogue (Doc R11) | Hard | Every node holds a key. |
| Time (Doc R12) | Soft | Supplies hour, minute, day and season values for the format keys. |
| Local settings (Doc B17 §3.13) | Hard | Stores the chosen language per machine. |
| Refusal-reason owners (Time R12, Save R13, Session B05 and B20, and the rest) | Hard | Return `FailReason` tags. B17 turns each into text through `getReasonText`. Time is built and needs four rows (Step 10.5). |
| Dev tools (Doc B22) | Call in | `Awaken.Language.Set`, `Awaken.Language.Pseudo` (Dev Tools and Testing). |

This framework never calls up into UI or Audio (Doc00 §4.3). It broadcasts `Localization.CultureChanged`, and they listen.

### The six rules the code enforces (Doc R10 §3.1)

1. All player-read text is an `FText` resolved from a String Table by key. No sentence is typed into a widget, data asset or code.
2. Text never crosses the network and is never saved. The one exception is a chat message a player typed (Doc B20). Messages and saves carry ids, tags and numbers.
3. A key is never built by joining strings. A sentence with parts is one key with named arguments.
4. A key is permanent. A changed meaning is a new key. The old one is retired in the table, never reused.
5. A missing key never crashes and never shows a blank. A missing translation falls back to the default language. If the default text is missing, the display shows `[Key.Name]` and logs one line.
6. Gameplay never compares, parses or branches on text.

## Step 1 — Project setup

Do this once, before any class exists, so the first compile already links everything.

**1. Enable the plugin.** Confirm the Gameplay Message Router plugin is present in the project (`Plugins/GameplayMessageRouter`). It ships with Lyra and sample content and may not be in the engine's own plugin list. If it is missing, copy it in from a Lyra project first. Then open Edit > Plugins, enable **Gameplay Message Router** (Doc02 §1) and restart the editor. In `TheAwaken.uproject` it appears as:

```json
{
    "Name": "GameplayMessageRouter",
    "Enabled": true
}
```

**2. Add the modules to `TheAwaken.Build.cs`.** Names that Unreal defines (`PublicDependencyModuleNames`, `Add`) stay as the engine spells them (§20.5).

```csharp
PublicDependencyModuleNames.Add("Core");
PublicDependencyModuleNames.Add("CoreUObject");
PublicDependencyModuleNames.Add("Engine");
PublicDependencyModuleNames.Add("GameplayTags");
PublicDependencyModuleNames.Add("GameplayMessageRuntime");
```

`GameplayMessageRuntime` is the module name of the Gameplay Message Router plugin. `GameplayTags` gives you the native tag macros. String Tables, `FText` and the internationalization library are in `Core` and `Engine`.

**3. Register the settings asset type with the Asset Manager** (Doc02 §19.8: a definition that points at assets is a Primary Data Asset). In Project Settings > Game > Asset Manager add a Primary Asset Type to Scan:

| Field | Value |
| --- | --- |
| Primary Asset Type | `LocalizationSettings` |
| Asset Base Class | `DA_LocalizationSettings` |
| Has Blueprint Classes | off |
| Directories | `/Game/Localization/Data` |
| Cook Rule | Always Cook |

The same entry as it lands in `Config/DefaultGame.ini`. `bHasBlueprintClasses` and the other struct fields are Unreal's own names:

```ini
[/Script/Engine.AssetManagerSettings]
+PrimaryAssetTypesToScan=(PrimaryAssetType="LocalizationSettings",AssetBaseClass=/Script/TheAwaken.DA_LocalizationSettings,bHasBlueprintClasses=False,bIsEditorOnly=False,Directories=((Path="/Game/Localization/Data")),SpecificAssets=(),Rules=(Priority=-1,ChunkId=-1,bApplyRecursively=True,CookRule=AlwaysCook))
```

The class entry will not resolve until Step 5 compiles. Add it then, or add it now and ignore the one warning.

**4. Choose the cultures that package** (Doc R10 §3.10: only shipped cultures, so players download only what they need). Project Settings > Packaging > Localizations to Package: tick `en` (the native culture) and every culture you ship. This writes:

```ini
[/Script/UnrealEd.ProjectPackagingSettings]
+CulturesToStage=en
```

**5. Create the folders on disk** under `Source/TheAwaken/Public/LocalizationFramework/` and mirror them under `Private/LocalizationFramework/` only where a `.cpp` needs one. Doc02 §20.3 fixes the names. The full list with paths is in "Files to create" at the end.

```
Public/LocalizationFramework/
    00Enums/
    01Structs/
    02Tags/
    (03Interfaces and 04Delegates are not used by this framework)
```

Native gameplay tags need no `DefaultGameplayTags.ini` edit. They register themselves from C++ (Step 4).

**6. Regenerate project files** (right-click the `.uproject` > Generate Visual Studio project files, or your Rider equivalent) and build once. You should see no errors; there is nothing to compile against yet.

## Step 2 — Enums

Doc02 §3: an enum is a small, closed set that drives code branching. Three sets qualify here. The list of languages does **not**: it is open-ended content, so it lives in data (`DA_LocalizationSettings`), not in an enum.

One file holds every enum of the framework (Doc02 §20.3). Create `Public/LocalizationFramework/00Enums/E_LocalizationFramework.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_LocalizationFramework.generated.h"

UENUM(BlueprintType)
enum class E_LocalizationLookupOutcome : uint8{
    Found UMETA(DisplayName = "Found"),
    EmptyKey UMETA(DisplayName = "Empty Key"),
    UnknownRoot UMETA(DisplayName = "Unknown Root"),
    MissingKey UMETA(DisplayName = "Missing Key")
};

UENUM(BlueprintType)
enum class E_LocalizationArgumentKind : uint8{
    Text UMETA(DisplayName = "Text"),
    Integer UMETA(DisplayName = "Integer"),
    Float UMETA(DisplayName = "Float"),
    Gender UMETA(DisplayName = "Gender"),
    Name UMETA(DisplayName = "Name")
};

UENUM(BlueprintType)
enum class E_LocalizationGender : uint8{
    Masculine UMETA(DisplayName = "Masculine"),
    Feminine UMETA(DisplayName = "Feminine"),
    Neuter UMETA(DisplayName = "Neuter")
};
```

| Enum | Used by | Why it is an enum |
| --- | --- | --- |
| `E_LocalizationLookupOutcome` | `lookupText`, the validator, development logging | The service branches on it: `Found` returns the text, the others return the `[Key]` placeholder and log once. |
| `E_LocalizationArgumentKind` | `FS_LocalizationArgument`, `formatText` | Picks which field of an argument is sent to `FText::Format`. Numbers must stay numbers, or plural forms (1 plank, 2 planks) stop working. `Name` is a player or host name: it uses `textValue`, and Step 8 wraps it so it keeps its own direction (R10 §3.6). |
| `E_LocalizationGender` | `FS_LocalizationArgument` | Maps to the engine's gender argument so a translation can use the gender form syntax. The code never chooses a form (Doc R10 §3.4). |

Enum values are PascalCase (§20.1). `UENUM`, `UMETA` and `DisplayName` are Unreal's own names (§20.5). The values `Found`, `Text` and the rest are written exactly as shown, so a value is never mistaken for a variable.

## Step 3 — Structs

Doc02 §7: a USTRUCT is for single-owner, point-in-time data such as requests, results and records. Every struct is `FS_` and lives in one file. Create `Public/LocalizationFramework/01Structs/S_LocalizationFramework.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataTable.h"
#include "Internationalization/StringTable.h"
#include "LocalizationFramework/00Enums/E_LocalizationFramework.h"
#include "S_LocalizationFramework.generated.h"

// Result of a command (Doc02 section 6: explained rejection, never a bare false).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_LocalizationResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Localization")
    bool success = false;

    UPROPERTY(BlueprintReadOnly, Category = "Localization")
    FGameplayTag failReason;

    UPROPERTY(BlueprintReadOnly, Category = "Localization")
    FName cultureName;
};

// Result of one key lookup. Text is always filled, never blank (Doc R10 section 3.1).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_LocalizationLookupResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Localization")
    FName key;

    UPROPERTY(BlueprintReadOnly, Category = "Localization")
    FText text;

    UPROPERTY(BlueprintReadOnly, Category = "Localization")
    E_LocalizationLookupOutcome outcome = E_LocalizationLookupOutcome::Found;
};

// One named argument for a format key, for example {ItemName} or {Count}.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_LocalizationArgument{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Localization")
    FName name;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Localization")
    E_LocalizationArgumentKind kind = E_LocalizationArgumentKind::Text;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Localization")
    FText textValue;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Localization")
    int64 integerValue = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Localization")
    double floatValue = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Localization")
    E_LocalizationGender genderValue = E_LocalizationGender::Masculine;
};

// Routes the first part of a key (the root, for example "UI") to its String Table.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_LocalizationTableRoute{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Localization")
    FName keyRoot;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Localization")
    TSoftObjectPtr<UStringTable> table;
};

// One language the game offers. Entries live in DA_LocalizationSettings.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SupportedCultureEntry{
    GENERATED_BODY()

    // Engine culture code, for example "en", "tr", "pt-BR".
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Localization")
    FName cultureName;

    // The language's own name, typed in the data asset (for example the Turkish name). Never translated, so it is a plain string.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Localization")
    FString nativeName;

    // Voice availability. R10 item 87: no language has voice yet.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Localization")
    bool hasVoice = false;

    // True for the pseudo-localization test culture. Hidden in shipping builds.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Localization")
    bool isDevelopmentOnly = false;
};

// One row of DT_ReasonText: a refusal reason tag to a text key (Doc R10 section 3.9).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ReasonTextRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Localization")
    FGameplayTag reasonTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Localization")
    FName textKey;
};

// Payload of the Localization.CultureChanged message.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_LocalizationCultureChanged{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Localization")
    FName cultureName;

    UPROPERTY(BlueprintReadOnly, Category = "Localization")
    FName previousCultureName;
};
```

| Struct | Purpose |
| --- | --- |
| `FS_LocalizationResult` | Return type of `setCulture`. Same pattern as your example, with a fail reason tag per Doc02 §6. |
| `FS_LocalizationLookupResult` | Return type of `lookupText`. Tools and the validator read `outcome`. |
| `FS_LocalizationArgument` | One named argument. Text and numbers stay separate so plurals work. |
| `FS_LocalizationTableRoute` | Data row: key root to String Table (soft reference, Doc02 §19.8). |
| `FS_SupportedCultureEntry` | Data row: one offered language. Replaces your `FS_SupportedLanguageEntry`. |
| `FS_ReasonTextRow` | Row of `DT_ReasonText`. A new reason tag is a new row, not new code. |
| `FS_LocalizationCultureChanged` | Message payload (R10 §5: "the new culture"). `previousCultureName` is a small addition for listeners that need to release per-language assets. |

Notes on names Unreal forces (§20.5): `THEAWAKEN_API` is the module export macro. It exports the types so other modules can use them. The Step 12 validator lives in this same module, under `WITH_EDITOR`. `FTableRowBase`, `GENERATED_BODY()`, `UPROPERTY`, `USTRUCT` and `TSoftObjectPtr` are engine names. The comments inside the code are not code and may use normal sentences.

## Step 4 — Native gameplay tags

Doc02 §2 says to extend an existing tag root before creating a new one. The Tag Registry already lists `Localization.*`, `Localization.CultureChanged` and `Localization.FailReason.*` for R10, so no new root is added. The tag string stays `Domain.Noun.Verb`. Only the C++ variable gets the `T_` form (§20.2).

**Header.** Create `Public/LocalizationFramework/02Tags/T_LocalizationFramework.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Localization_CultureChanged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Localization_FailReason_UnknownCulture);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Localization_FailReason_MissingKey);
```

**Source.** Create `Private/LocalizationFramework/02Tags/T_LocalizationFramework.cpp`:

```cpp
#include "LocalizationFramework/02Tags/T_LocalizationFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Localization_CultureChanged, "Localization.CultureChanged");
UE_DEFINE_GAMEPLAY_TAG(T_Localization_FailReason_UnknownCulture, "Localization.FailReason.UnknownCulture");
UE_DEFINE_GAMEPLAY_TAG(T_Localization_FailReason_MissingKey, "Localization.FailReason.MissingKey");
```

| Tag string | C++ variable | Used for |
| --- | --- | --- |
| `Localization.CultureChanged` | `T_Localization_CultureChanged` | The message channel raised after the language changes. |
| `Localization.FailReason.UnknownCulture` | `T_Localization_FailReason_UnknownCulture` | `setCulture` was asked for a culture that is not offered or that the engine rejects. |
| `Localization.FailReason.MissingKey` | `T_Localization_FailReason_MissingKey` | Development only. Returned by `checkKey` and the validator. Never shown to a player. |

The declarations carry no `THEAWAKEN_API`, the same as the built Time, Save and Session headers. Only one module uses these tags. Add the macro back only if another module must. To use a tag in code, call `.GetTag()` on the variable, as Step 7 does. Native tags appear in the editor's tag picker automatically, so no `DefaultGameplayTags.ini` edit is needed.

Add the two `FailReason` leaves to the Tag Registry document in the same pass (Doc00 §7.1: update every document that references a decision).

## Step 5 — The settings data asset

R10 §4 lists `DA_LocalizationSettings`: the default language, the offered languages with their own names, font sets and voice availability. Doc02 §12 says a Data Asset carries configuration and never runtime state. Doc02 §19.8 says a definition that points at assets is a Primary Data Asset with a `PrimaryAssetId`, and heavy assets are soft references.

This class sits in the framework folder itself (§20.3: only enums, structs, tags and delegates get a numbered folder).

**Header:** `Public/LocalizationFramework/DA_LocalizationSettings.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "Misc/DataValidation.h"
#include "LocalizationFramework/01Structs/S_LocalizationFramework.h"
#include "DA_LocalizationSettings.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_LocalizationSettings : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
    static FPrimaryAssetId makeAssetId();

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& context) const override;
#endif

    // The game's default language. Must equal the Dashboard native culture: the engine falls back to that language's source text.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Localization")
    FName defaultCulture = TEXT("en");

    // Every language the game offers, in the order the language menu shows them.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Localization")
    TArray<FS_SupportedCultureEntry> supportedCultures;

    // Key root to String Table. One row per root.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Localization")
    TArray<FS_LocalizationTableRoute> tableRoutes;

    // DT_ReasonText: refusal reason tag to text key.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Localization")
    TSoftObjectPtr<UDataTable> reasonTextTable;
};
```

**Source:** `Private/LocalizationFramework/DA_LocalizationSettings.cpp`

```cpp
#include "LocalizationFramework/DA_LocalizationSettings.h"
#include "LocalizationFramework/LocalizationKeyValidator.h"

FPrimaryAssetId UDA_LocalizationSettings::makeAssetId(){
    return FPrimaryAssetId(FPrimaryAssetType(TEXT("LocalizationSettings")), FName(TEXT("DA_LocalizationSettings")));
}

FPrimaryAssetId UDA_LocalizationSettings::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType(TEXT("LocalizationSettings")), GetFName());
}

#if WITH_EDITOR
EDataValidationResult UDA_LocalizationSettings::IsDataValid(FDataValidationContext& context) const{
    const EDataValidationResult baseResult = Super::IsDataValid(context);
    const EDataValidationResult settingsResult = FLocalizationKeyValidator::validateSettings(this, context);
    return CombineDataValidationResults(baseResult, settingsResult);
}
#endif
```

The override makes the asset type `LocalizationSettings`, which is the name you registered with the Asset Manager in Step 1. Without it the type would default to the class name and the scan entry would not match.

| Field | Holds | Notes |
| --- | --- | --- |
| `defaultCulture` | Culture code of the default language | Must also appear in `supportedCultures` (the validator checks it). Must equal the native culture set in the Localization Dashboard (Step 10.7), because the engine's fallback for a missing translation is that language's source text. This field only names it for the code. Checked by hand in test 19. |
| `supportedCultures` | `FS_SupportedCultureEntry` rows | A language is added by adding a row plus its text, with no code change (R10 §8, item 83). |
| `tableRoutes` | `FS_LocalizationTableRoute` rows | Soft references to the String Tables. |
| `reasonTextTable` | `DT_ReasonText` | Soft reference. A flat table of names, so a DataTable is right (Doc02 §19.8). |

## Step 6 — `ULocalizationService` header

This is the class your example subsystem corresponds to. Commands change state, queries never do (Doc02 §4), and the header groups them that way. Functions that Blueprints call are camelCase `UFUNCTION`s, so a designer sees `Set Culture`, `Get Text` and `Format Text` as nodes.

`Public/LocalizationFramework/LocalizationService.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "Internationalization/Text.h"
#include "LocalizationFramework/00Enums/E_LocalizationFramework.h"
#include "LocalizationFramework/01Structs/S_LocalizationFramework.h"
#include "LocalizationService.generated.h"

class UDA_LocalizationSettings;
class UStringTable;
class UDataTable;

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenLocalization, Log, All);

UCLASS()
class THEAWAKEN_API ULocalizationService : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;

    // ---- Commands ----
    UFUNCTION(BlueprintCallable, Category = "Localization")
    FS_LocalizationResult setCulture(FName cultureName);

    // ---- Queries (never mutate) ----
    UFUNCTION(BlueprintPure, Category = "Localization")
    FText getText(FName key) const;

    UFUNCTION(BlueprintPure, Category = "Localization")
    FS_LocalizationLookupResult lookupText(FName key) const;

    UFUNCTION(BlueprintPure, Category = "Localization")
    bool hasKey(FName key) const;

    // Development only: explains a missing key with Localization.FailReason.MissingKey.
    UFUNCTION(BlueprintPure, Category = "Localization")
    FS_LocalizationResult checkKey(FName key) const;

    UFUNCTION(BlueprintPure, Category = "Localization")
    FText formatText(FName key, const TArray<FS_LocalizationArgument>& arguments) const;

    // C++ only. FFormatNamedArguments is not a Blueprint type.
    FText formatTextNamed(FName key, const FFormatNamedArguments& namedArguments) const;

    UFUNCTION(BlueprintPure, Category = "Localization")
    FText formatList(const TArray<FText>& items) const;

    // For real-world times only: the save slot's last write time (Doc R10 section 3.7).
    UFUNCTION(BlueprintPure, Category = "Localization")
    FText formatRealDateTime(const FDateTime& dateTime) const;

    // DT_ReasonText: refusal reason tag to text (Doc R10 section 3.9).
    UFUNCTION(BlueprintPure, Category = "Localization")
    FText getReasonText(FGameplayTag reasonTag) const;

    UFUNCTION(BlueprintPure, Category = "Localization")
    FName getActiveCulture() const;

    // Raw defaultCulture from the settings asset. Applies no fallback logic.
    UFUNCTION(BlueprintPure, Category = "Localization")
    FName getDefaultCulture() const;

    // The language menu list, in settings order. Development-only entries are removed in shipping.
    UFUNCTION(BlueprintPure, Category = "Localization")
    TArray<FS_SupportedCultureEntry> getAvailableCultures() const;

    UFUNCTION(BlueprintPure, Category = "Localization")
    bool isCultureSupported(FName cultureName) const;

    // Fallback chain: the culture itself, then its regional parent, then the default.
    UFUNCTION(BlueprintPure, Category = "Localization")
    FName resolveEffectiveCulture(FName requestedCulture) const;

    // Audio asks this to choose between a voice and the default voice with subtitles.
    UFUNCTION(BlueprintPure, Category = "Localization")
    bool hasVoice(FName cultureName) const;

    // Host, Client or Offline, for log lines (Doc B22 section 3.6). Not a Blueprint node.
    FString roleName() const;

    // A player or host name inside a sentence, wrapped so that it keeps its own direction (Doc R10 section 3.6, Step 8).
    static FText wrapNameForSentence(const FText& name);

private:
    UPROPERTY()
    TObjectPtr<UDA_LocalizationSettings> settings;

    // Key root (for example "UI") to its loaded String Table.
    UPROPERTY()
    TMap<FName, TObjectPtr<UStringTable>> routedTables;

    UPROPERTY()
    TObjectPtr<UDataTable> reasonTable;

    // Built from reasonTable once at startup.
    UPROPERTY()
    TMap<FGameplayTag, FName> reasonKeys;

    UPROPERTY()
    FName activeCulture;

    // Log de-duplication only. It is bookkeeping, not state a caller can observe.
    mutable TSet<FName> loggedMissingKeys;

    bool loadSettings();
    void buildRouteTable();
    void buildReasonTable();
    FName readStartupCulture() const;
    const FS_SupportedCultureEntry* findEntry(FName cultureName) const;
    const UStringTable* findTableForKey(FName key) const;
    E_LocalizationLookupOutcome classifyKey(FName key, const UStringTable*& foundTable) const;
    FText joinListPair(FName key, const FText& first, const FText& second) const;
    FText makeMissingText(FName key) const;
    void logMissingOnce(FName key, E_LocalizationLookupOutcome outcome) const;
};
```

### Public API (Doc02 §4 table)

| Function | Kind | Summary |
| --- | --- | --- |
| `setCulture` | Command | Changes the language, saves it, raises `Localization.CultureChanged`. Returns a result with a fail reason. |
| `getText` | Query | The text for a key in the active language. Never blank. |
| `lookupText` | Query | Same, plus how the lookup ended. |
| `hasKey` | Query | Whether the default-language entry exists. |
| `checkKey` | Query | Development only: `hasKey` with an explained failure. |
| `formatText` | Query | Fills named arguments of a format key. Blueprint form. |
| `formatTextNamed` | Query | The same for C++ callers that already hold `FFormatNamedArguments`. |
| `formatList` | Query | A culture-correct list: A, B and C. |
| `formatRealDateTime` | Query | A real date and time in the culture's format. |
| `getReasonText` | Query | A refusal reason tag turned into text through `DT_ReasonText`. |
| `getActiveCulture`, `getDefaultCulture` | Queries | Current and default culture codes. |
| `getAvailableCultures` | Query | The offered languages for the menu. |
| `isCultureSupported`, `resolveEffectiveCulture` | Queries | Fallback chain helpers. |
| `hasVoice` | Query | Voice availability for a language (R09). |
| `roleName` | Query | Host, Client or Offline, for the log lines (B22 §3.6). |
| `wrapNameForSentence` | Static query | A player or host name wrapped to keep its own direction (R10 §3.6). |

`getReasonText`, `checkKey`, `hasVoice`, `formatRealDateTime`, `roleName`, `wrapNameForSentence` and `previousCultureName` are small additions to the R10 §3.4 list. They are marked PROPOSED in the Unresolved section.

Names Unreal defines (§20.5): `Initialize`, `Deinitialize`, `ShouldCreateSubsystem`, `FSubsystemCollectionBase`, `GENERATED_BODY()`, `UCLASS`, `UFUNCTION`, `UPROPERTY` and `DECLARE_LOG_CATEGORY_EXTERN`. The parameter names of the three overrides (`collection`, `outer`) are the project's, so they are camelCase.

## Step 7 — Service implementation, part A: startup, switching, fallback

Create `Private/LocalizationFramework/LocalizationService.cpp`. Part A is below. Step 8 adds the lookup and formatting functions to the same file.

```cpp
#include "LocalizationFramework/LocalizationService.h"
#include "LocalizationFramework/DA_LocalizationSettings.h"
#include "LocalizationFramework/02Tags/T_LocalizationFramework.h"
#include "Engine/AssetManager.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Internationalization/StringTable.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/StringTableCore.h"
#include "Internationalization/StringTableRegistry.h"
#include "Kismet/KismetInternationalizationLibrary.h"

DEFINE_LOG_CATEGORY(LogAwakenLocalization);

bool ULocalizationService::ShouldCreateSubsystem(UObject* outer) const{
    // Doc R10 section 6: a dedicated server resolves no text.
    if(IsRunningDedicatedServer()){
        return false;
    }
    return Super::ShouldCreateSubsystem(outer);
}

void ULocalizationService::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency(UGameplayMessageSubsystem::StaticClass());

    if(!loadSettings()){
        UE_LOG(LogAwakenLocalization, Error, TEXT("[%s] DA_LocalizationSettings was not found. All text will show as [Key]."), *roleName());
        activeCulture = readStartupCulture();
        return;
    }

    buildRouteTable();
    buildReasonTable();

    // The engine has already applied the saved or platform culture before this runs.
    // Make sure it is one the game offers, so the first menu frame is in a valid language.
    const FName engineCulture = readStartupCulture();
    const FName startupCulture = resolveEffectiveCulture(engineCulture);
    if(startupCulture != engineCulture){
        UKismetInternationalizationLibrary::SetCurrentCulture(startupCulture.ToString(), false);
    }
    activeCulture = startupCulture;
    UE_LOG(LogAwakenLocalization, Log, TEXT("[%s] Localization ready: language '%s', %d cultures, %d table routes, %d reason rows."), *roleName(), *activeCulture.ToString(), settings->supportedCultures.Num(), routedTables.Num(), reasonKeys.Num());
}

void ULocalizationService::Deinitialize(){
    routedTables.Reset();
    reasonKeys.Reset();
    Super::Deinitialize();
}

FString ULocalizationService::roleName() const{
    const UGameInstance* gameInstance = GetGameInstance();
    const UWorld* world = gameInstance != nullptr ? gameInstance->GetWorld() : nullptr;
    if(world == nullptr){
        return TEXT("Offline");   // the Main Menu: no world exists yet
    }
    if(world->GetNetMode() == NM_Client){
        return TEXT("Client");
    }
    if(world->GetNetMode() == NM_Standalone){
        return TEXT("Offline");
    }
    return TEXT("Host");
}

bool ULocalizationService::loadSettings(){
    const FPrimaryAssetId settingsId = UDA_LocalizationSettings::makeAssetId();
    UAssetManager& assetManager = UAssetManager::Get();
    const FSoftObjectPath settingsPath = assetManager.GetPrimaryAssetPath(settingsId);
    if(!settingsPath.IsValid()){
        return false;
    }
    // Synchronous on purpose: the Main Menu needs text on its first frame (Doc R10 section 3.5).
    settings = Cast<UDA_LocalizationSettings>(assetManager.GetStreamableManager().LoadSynchronous(settingsPath));
    return settings != nullptr;
}

void ULocalizationService::buildRouteTable(){
    routedTables.Reset();
    for(const FS_LocalizationTableRoute& route : settings->tableRoutes){
        UStringTable* table = route.table.LoadSynchronous();
        if(route.keyRoot.IsNone() || table == nullptr){
            UE_LOG(LogAwakenLocalization, Warning, TEXT("[%s] A table route has no root or no String Table: '%s'."), *roleName(), *route.keyRoot.ToString());
            continue;
        }
        routedTables.Add(route.keyRoot, table);
    }
}

void ULocalizationService::buildReasonTable(){
    reasonKeys.Reset();
    reasonTable = settings->reasonTextTable.LoadSynchronous();
    if(reasonTable == nullptr){
        UE_LOG(LogAwakenLocalization, Warning, TEXT("[%s] DT_ReasonText is not set. Refusal reasons will show as [Tag]."), *roleName());
        return;
    }
    TArray<FS_ReasonTextRow*> rows;
    reasonTable->GetAllRows<FS_ReasonTextRow>(TEXT("ULocalizationService::buildReasonTable"), rows);
    for(const FS_ReasonTextRow* row : rows){
        if(row != nullptr && row->reasonTag.IsValid() && !row->textKey.IsNone()){
            reasonKeys.Add(row->reasonTag, row->textKey);
        }
    }
}

FName ULocalizationService::readStartupCulture() const{
    return FName(*FInternationalization::Get().GetCurrentLanguage()->GetName());
}

// ---- Commands ----

FS_LocalizationResult ULocalizationService::setCulture(FName cultureName){
    FS_LocalizationResult result;
    result.cultureName = cultureName;

    // 1. Validate everything first. Fail-fast, no partial application (Doc02 section 6).
    if(!isCultureSupported(cultureName) || !FInternationalization::Get().GetCulture(cultureName.ToString()).IsValid()){
        result.failReason = T_Localization_FailReason_UnknownCulture.GetTag();
        UE_LOG(LogAwakenLocalization, Warning, TEXT("[%s] setCulture('%s') refused: %s"), *roleName(), *cultureName.ToString(), *result.failReason.ToString());
        return result;
    }

    // 2. Same language: nothing changes and nothing is broadcast.
    if(cultureName == activeCulture){
        result.success = true;
        return result;
    }

    // 3. Apply. Outside the editor the choice is also saved to the local settings file.
    const FName previousCulture = activeCulture;
    // In the editor (PIE included) the culture is process-wide, so it is not persisted there.
    const bool saveToConfig = !GIsEditor;
    if(!UKismetInternationalizationLibrary::SetCurrentCulture(cultureName.ToString(), saveToConfig)){
        result.failReason = T_Localization_FailReason_UnknownCulture.GetTag();
        UE_LOG(LogAwakenLocalization, Warning, TEXT("[%s] setCulture('%s') refused by the engine: %s"), *roleName(), *cultureName.ToString(), *result.failReason.ToString());
        return result;
    }
    activeCulture = cultureName;

    // 4. Broadcast on this machine only (Doc02 sections 11 and 19.2).
    UGameInstance* gameInstance = GetGameInstance();
    UGameplayMessageSubsystem* messageSubsystem = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
    if(messageSubsystem != nullptr){
        FS_LocalizationCultureChanged message;
        message.cultureName = cultureName;
        message.previousCultureName = previousCulture;
        messageSubsystem->BroadcastMessage(T_Localization_CultureChanged.GetTag(), message);
    }

    UE_LOG(LogAwakenLocalization, Log, TEXT("[%s] Language changed from '%s' to '%s'."), *roleName(), *previousCulture.ToString(), *cultureName.ToString());
    result.success = true;
    return result;
}

// ---- Culture queries ----

FName ULocalizationService::getActiveCulture() const{
    return activeCulture;
}

FName ULocalizationService::getDefaultCulture() const{
    if(settings == nullptr){
        return FName(TEXT("en"));
    }
    return settings->defaultCulture;
}

const FS_SupportedCultureEntry* ULocalizationService::findEntry(FName cultureName) const{
    if(settings == nullptr){
        return nullptr;
    }
    for(const FS_SupportedCultureEntry& entry : settings->supportedCultures){
        if(entry.cultureName == cultureName){
#if UE_BUILD_SHIPPING
            if(entry.isDevelopmentOnly){
                return nullptr;
            }
#endif
            return &entry;
        }
    }
    return nullptr;
}

bool ULocalizationService::isCultureSupported(FName cultureName) const{
    return findEntry(cultureName) != nullptr;
}

TArray<FS_SupportedCultureEntry> ULocalizationService::getAvailableCultures() const{
    TArray<FS_SupportedCultureEntry> available;
    if(settings == nullptr){
        return available;
    }
    for(const FS_SupportedCultureEntry& entry : settings->supportedCultures){
        if(isCultureSupported(entry.cultureName)){
            available.Add(entry);
        }
    }
    return available;
}

FName ULocalizationService::resolveEffectiveCulture(FName requestedCulture) const{
    if(isCultureSupported(requestedCulture)){
        return requestedCulture;
    }
    // Regional parent chain: "zh-Hans-CN" -> "zh-Hans" -> "zh".
    FString candidate = requestedCulture.ToString();
    int32 separatorIndex = INDEX_NONE;
    while(candidate.FindLastChar(TEXT('-'), separatorIndex)){
        candidate.LeftInline(separatorIndex);
        const FName parentCulture(*candidate);
        if(isCultureSupported(parentCulture)){
            return parentCulture;
        }
    }
    return getDefaultCulture();
}

bool ULocalizationService::hasVoice(FName cultureName) const{
    const FS_SupportedCultureEntry* entry = findEntry(cultureName);
    return entry != nullptr && entry->hasVoice;
}

```

### Why it is written this way

- **Validate, then mutate.** `setCulture` checks the whole request first. It changes `activeCulture` only after the engine accepted the culture. A rejected call changes nothing (Doc02 §6).
- **Persistence is the engine's.** `SetCurrentCulture(culture, saveToConfig)` writes the language to the local `GameUserSettings.ini` when `saveToConfig` is true. The engine reads it back on the next start, before any menu, which meets R10 §3.5 ("applied at boot before the Main Menu is drawn"). Nothing is added to a save file (R10 §3.11). In the editor `GIsEditor` is true, so nothing is written there. Persistence is tested in a standalone game (test 8).
- **No detection that overrides the player.** Startup trusts the engine's culture, which is the saved choice or else the platform language. It then snaps that to a culture you offer (exact, regional parent, default). Your Options code never needs to read a file.
- **The message is local.** `BroadcastMessage` reaches only listeners on this machine. That is the intended delivery for this framework (Doc02 §19.2).
- **Null checks on the subsystem.** On a dedicated server `ShouldCreateSubsystem` returns false, so a caller that might run there must test the pointer from `GetSubsystem`.
- **Names Unreal forces (§20.5):** `Super::`, `Cast`, `TEXT`, `UE_LOG`, `Num`, `Add`, `Reset`, `LoadSynchronous`, `FindLastChar`, `LeftInline`, `IsNone`, `IsValid`, `GetTag`, `GetSubsystem`, `GetGameInstance`, `GetWorld`, `GetNetMode`, `NM_Client`, `NM_Standalone`, `UE_BUILD_SHIPPING`, `GIsEditor` and every other engine call keep their engine spelling.

## Step 8 — Service implementation, part B: lookup and formatting

Append this to the same `LocalizationService.cpp`. It needs two private helpers beyond the ones listed in Step 6: `classifyKey` (finds out how a lookup would end, without logging) and `joinListPair`. Both are already in the Step 6 header above.

```cpp
namespace{
    ETextGender toEngineGender(E_LocalizationGender gender){
        switch(gender){
            case E_LocalizationGender::Feminine:{
                return ETextGender::Feminine;
            }
            case E_LocalizationGender::Neuter:{
                return ETextGender::Neuter;
            }
            default:{
                return ETextGender::Masculine;
            }
        }
    }
}

// ---- Lookup ----

const UStringTable* ULocalizationService::findTableForKey(FName key) const{
    // The root is the part before the first dot: "UI.Pause.Continue" -> "UI".
    const FString keyString = key.ToString();
    int32 dotIndex = INDEX_NONE;
    if(!keyString.FindChar(TEXT('.'), dotIndex) || dotIndex <= 0){
        return nullptr;
    }
    const FName root(*keyString.Left(dotIndex));
    const TObjectPtr<UStringTable>* table = routedTables.Find(root);
    if(table == nullptr){
        return nullptr;
    }
    return table->Get();
}

E_LocalizationLookupOutcome ULocalizationService::classifyKey(FName key, const UStringTable*& foundTable) const{
    foundTable = nullptr;
    if(key.IsNone()){
        return E_LocalizationLookupOutcome::EmptyKey;
    }
    foundTable = findTableForKey(key);
    if(foundTable == nullptr){
        return E_LocalizationLookupOutcome::UnknownRoot;
    }
    // The default-language text is the String Table's source string. Empty counts as missing.
    FString defaultText;
    if(!foundTable->GetStringTable()->GetSourceString(FTextKey(key.ToString()), defaultText) || defaultText.IsEmpty()){
        return E_LocalizationLookupOutcome::MissingKey;
    }
    return E_LocalizationLookupOutcome::Found;
}

FText ULocalizationService::makeMissingText(FName key) const{
    // Never blank (Doc R10 section 3.1). Culture-invariant so it is never gathered for translation.
    return FText::AsCultureInvariant(FString::Printf(TEXT("[%s]"), *key.ToString()));
}

void ULocalizationService::logMissingOnce(FName key, E_LocalizationLookupOutcome outcome) const{
    if(loggedMissingKeys.Contains(key)){
        return;
    }
    loggedMissingKeys.Add(key);
    UE_LOG(LogAwakenLocalization, Warning, TEXT("[%s] Missing text for key '%s' (%s)."), *roleName(), *key.ToString(), *UEnum::GetValueAsString(outcome));
}

FS_LocalizationLookupResult ULocalizationService::lookupText(FName key) const{
    FS_LocalizationLookupResult result;
    result.key = key;

    const UStringTable* table = nullptr;
    result.outcome = classifyKey(key, table);
    if(result.outcome != E_LocalizationLookupOutcome::Found){
        result.text = makeMissingText(key);
        logMissingOnce(key, result.outcome);
        return result;
    }

    // A text object tied to the table and key. It re-resolves by itself when the language
    // changes, which is why bound widgets refresh without any code (Doc R10 section 3.5).
    result.text = FText::FromStringTable(table->GetStringTableId(), key.ToString());
    return result;
}

FText ULocalizationService::getText(FName key) const{
    return lookupText(key).text;
}

bool ULocalizationService::hasKey(FName key) const{
    const UStringTable* table = nullptr;
    return classifyKey(key, table) == E_LocalizationLookupOutcome::Found;
}

FS_LocalizationResult ULocalizationService::checkKey(FName key) const{
    FS_LocalizationResult result;
    result.cultureName = activeCulture;
    if(hasKey(key)){
        result.success = true;
        return result;
    }
    result.failReason = T_Localization_FailReason_MissingKey.GetTag();
    return result;
}

FText ULocalizationService::getReasonText(FGameplayTag reasonTag) const{
    const FName* textKey = reasonKeys.Find(reasonTag);
    if(textKey == nullptr){
        logMissingOnce(reasonTag.GetTagName(), E_LocalizationLookupOutcome::MissingKey);
        return FText::AsCultureInvariant(FString::Printf(TEXT("[%s]"), *reasonTag.ToString()));
    }
    return getText(*textKey);
}

// ---- Formatting ----

FText ULocalizationService::formatTextNamed(FName key, const FFormatNamedArguments& namedArguments) const{
    const FS_LocalizationLookupResult lookup = lookupText(key);
    if(lookup.outcome != E_LocalizationLookupOutcome::Found){
        return lookup.text;
    }
    return FText::Format(lookup.text, namedArguments);
}

FText ULocalizationService::formatText(FName key, const TArray<FS_LocalizationArgument>& arguments) const{
    FFormatNamedArguments namedArguments;
    for(const FS_LocalizationArgument& argument : arguments){
        const FString argumentName = argument.name.ToString();
        switch(argument.kind){
            case E_LocalizationArgumentKind::Text:{
                namedArguments.Add(argumentName, FFormatArgumentValue(argument.textValue));
                break;
            }
            case E_LocalizationArgumentKind::Integer:{
                namedArguments.Add(argumentName, FFormatArgumentValue(argument.integerValue));
                break;
            }
            case E_LocalizationArgumentKind::Float:{
                namedArguments.Add(argumentName, FFormatArgumentValue(argument.floatValue));
                break;
            }
            case E_LocalizationArgumentKind::Gender:{
                namedArguments.Add(argumentName, FFormatArgumentValue(toEngineGender(argument.genderValue)));
                break;
            }
            case E_LocalizationArgumentKind::Name:{
                // A player or host name inside a sentence (R10 3.6, Index A108, Q-05): shown as the platform wrote it, wrapped to keep its own direction.
                namedArguments.Add(argumentName, FFormatArgumentValue(wrapNameForSentence(argument.textValue)));
                break;
            }
        }
    }
    return formatTextNamed(key, namedArguments);
}

FText ULocalizationService::wrapNameForSentence(const FText& name){
    // U+2068 FIRST STRONG ISOLATE and U+2069 POP DIRECTIONAL ISOLATE. The name keeps its own direction whatever language the sentence is in,
    // and it does not change the order of the words around it. The text itself is not changed (a platform name is never translated).
    FString wrapped;
    wrapped.AppendChar(static_cast<TCHAR>(0x2068));
    wrapped += name.ToString();
    wrapped.AppendChar(static_cast<TCHAR>(0x2069));
    return FText::AsCultureInvariant(wrapped);
}

FText ULocalizationService::joinListPair(FName key, const FText& first, const FText& second) const{
    FFormatNamedArguments namedArguments;
    namedArguments.Add(TEXT("First"), first);
    namedArguments.Add(TEXT("Second"), second);
    return formatTextNamed(key, namedArguments);
}

FText ULocalizationService::formatList(const TArray<FText>& items) const{
    // Built from four format keys, the same way CLDR defines lists, so each language
    // chooses its own separators and its own "and". The code never decides a form.
    const int32 count = items.Num();
    if(count == 0){
        return FText::GetEmpty();
    }
    if(count == 1){
        return items[0];
    }
    if(count == 2){
        return joinListPair(FName(TEXT("Format.List.Two")), items[0], items[1]);
    }
    FText tail = joinListPair(FName(TEXT("Format.List.End")), items[count - 2], items[count - 1]);
    for(int32 index = count - 3; index >= 1; index--){
        tail = joinListPair(FName(TEXT("Format.List.Middle")), items[index], tail);
    }
    return joinListPair(FName(TEXT("Format.List.Start")), items[0], tail);
}

FText ULocalizationService::formatRealDateTime(const FDateTime& dateTime) const{
    // The only real-world date in the game (Doc R10 section 3.7). Culture-aware by the engine.
    return FText::AsDateTime(dateTime, EDateTimeStyle::Medium, EDateTimeStyle::Short);
}
```

### How the pieces behave

| Case | Result |
| --- | --- |
| Key exists, translation exists | The translated text, tied to the table so it re-resolves on a language change. |
| Key exists, no translation in the active language | The engine falls back to the default (source) text. This is the chain of R10 §3.5. |
| Key has no default text, or its root has no table, or the key is empty | `[Key.Name]`, one warning in the log, never blank, never a crash. |
| Format key with `{Count}` as an `Integer` argument | The translation can use plural syntax such as `{Count}\|plural(one=item,other=items)`. Each language writes its own forms (see the example in 10.4, checked by test 6). |
| Format key with a `Gender` argument | The translation uses the engine's gender form syntax. The code passes the value and never picks a form. |

Development builds show `[Key.Name]` too, which satisfies both R10 §3.1 sentences: the key itself is visible, and a bracketed key means "missing" in every build. This is listed as a reading in the Unresolved section.

The four `Format.List.*` keys and the `Format.Clock.Time` and `Format.Calendar.Day` keys live in `ST_World` (R10 §3.9). Step 10 gives their English text.

## Step 9 — Blueprint function library

The service already shows up in Blueprints as a **Get Localization Service** node. Widgets, though, want one pure node that turns a key into text with no service wire. This thin library gives them that. It holds no logic, so the C++ service stays the single owner (Doc00 §2.2).

**Header:** `Public/LocalizationFramework/LocalizationBlueprintLibrary.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTagContainer.h"
#include "LocalizationFramework/01Structs/S_LocalizationFramework.h"
#include "LocalizationBlueprintLibrary.generated.h"

UCLASS()
class THEAWAKEN_API ULocalizationBlueprintLibrary : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "Localization", meta = (WorldContext = "worldContextObject"))
    static FText getLocalizedText(const UObject* worldContextObject, FName key);

    UFUNCTION(BlueprintPure, Category = "Localization", meta = (WorldContext = "worldContextObject"))
    static FText formatLocalizedText(const UObject* worldContextObject, FName key, const TArray<FS_LocalizationArgument>& arguments);

    UFUNCTION(BlueprintPure, Category = "Localization", meta = (WorldContext = "worldContextObject"))
    static FText getLocalizedReason(const UObject* worldContextObject, FGameplayTag reasonTag);

    UFUNCTION(BlueprintPure, Category = "Localization", meta = (WorldContext = "worldContextObject"))
    static FName getCurrentCulture(const UObject* worldContextObject);

    UFUNCTION(BlueprintCallable, Category = "Localization", meta = (WorldContext = "worldContextObject"))
    static FS_LocalizationResult setGameCulture(const UObject* worldContextObject, FName cultureName);

    // Argument builders so a Blueprint does not need a Make Struct node per argument.
    UFUNCTION(BlueprintPure, Category = "Localization")
    static FS_LocalizationArgument makeTextArgument(FName name, FText value);

    UFUNCTION(BlueprintPure, Category = "Localization")
    static FS_LocalizationArgument makeIntegerArgument(FName name, int64 value);

    UFUNCTION(BlueprintPure, Category = "Localization")
    static FS_LocalizationArgument makeFloatArgument(FName name, double value);

    UFUNCTION(BlueprintPure, Category = "Localization")
    static FS_LocalizationArgument makeGenderArgument(FName name, E_LocalizationGender value);

    // A player or host name inside a sentence. Use this, not Make Text Argument, so the name keeps its own direction (R10 3.6).
    UFUNCTION(BlueprintPure, Category = "Localization")
    static FS_LocalizationArgument makeNameArgument(FName name, FText value);
};
```

**Source:** `Private/LocalizationFramework/LocalizationBlueprintLibrary.cpp`

```cpp
#include "LocalizationFramework/LocalizationBlueprintLibrary.h"
#include "LocalizationFramework/LocalizationService.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace{
    ULocalizationService* findService(const UObject* worldContextObject){
        if(worldContextObject == nullptr || GEngine == nullptr){
            return nullptr;
        }
        const UWorld* world = GEngine->GetWorldFromContextObject(worldContextObject, EGetWorldErrorMode::ReturnNull);
        if(world == nullptr){
            return nullptr;
        }
        UGameInstance* gameInstance = world->GetGameInstance();
        if(gameInstance == nullptr){
            return nullptr;
        }
        return gameInstance->GetSubsystem<ULocalizationService>();
    }

    FText placeholderText(const FString& name){
        return FText::AsCultureInvariant(FString::Printf(TEXT("[%s]"), *name));
    }
}

FText ULocalizationBlueprintLibrary::getLocalizedText(const UObject* worldContextObject, FName key){
    const ULocalizationService* service = findService(worldContextObject);
    if(service == nullptr){
        return placeholderText(key.ToString());
    }
    return service->getText(key);
}

FText ULocalizationBlueprintLibrary::formatLocalizedText(const UObject* worldContextObject, FName key, const TArray<FS_LocalizationArgument>& arguments){
    const ULocalizationService* service = findService(worldContextObject);
    if(service == nullptr){
        return placeholderText(key.ToString());
    }
    return service->formatText(key, arguments);
}

FText ULocalizationBlueprintLibrary::getLocalizedReason(const UObject* worldContextObject, FGameplayTag reasonTag){
    const ULocalizationService* service = findService(worldContextObject);
    if(service == nullptr){
        return placeholderText(reasonTag.ToString());
    }
    return service->getReasonText(reasonTag);
}

FName ULocalizationBlueprintLibrary::getCurrentCulture(const UObject* worldContextObject){
    const ULocalizationService* service = findService(worldContextObject);
    if(service == nullptr){
        return NAME_None;
    }
    return service->getActiveCulture();
}

FS_LocalizationResult ULocalizationBlueprintLibrary::setGameCulture(const UObject* worldContextObject, FName cultureName){
    ULocalizationService* service = findService(worldContextObject);
    if(service == nullptr){
        FS_LocalizationResult result;
        result.cultureName = cultureName;
        return result;
    }
    return service->setCulture(cultureName);
}

FS_LocalizationArgument ULocalizationBlueprintLibrary::makeTextArgument(FName name, FText value){
    FS_LocalizationArgument argument;
    argument.name = name;
    argument.kind = E_LocalizationArgumentKind::Text;
    argument.textValue = value;
    return argument;
}

FS_LocalizationArgument ULocalizationBlueprintLibrary::makeIntegerArgument(FName name, int64 value){
    FS_LocalizationArgument argument;
    argument.name = name;
    argument.kind = E_LocalizationArgumentKind::Integer;
    argument.integerValue = value;
    return argument;
}

FS_LocalizationArgument ULocalizationBlueprintLibrary::makeFloatArgument(FName name, double value){
    FS_LocalizationArgument argument;
    argument.name = name;
    argument.kind = E_LocalizationArgumentKind::Float;
    argument.floatValue = value;
    return argument;
}

FS_LocalizationArgument ULocalizationBlueprintLibrary::makeGenderArgument(FName name, E_LocalizationGender value){
    FS_LocalizationArgument argument;
    argument.name = name;
    argument.kind = E_LocalizationArgumentKind::Gender;
    argument.genderValue = value;
    return argument;
}

FS_LocalizationArgument ULocalizationBlueprintLibrary::makeNameArgument(FName name, FText value){
    FS_LocalizationArgument argument;
    argument.name = name;
    argument.kind = E_LocalizationArgumentKind::Name;
    argument.textValue = value;
    return argument;
}
```

- A pure node has no execution pin, so a Text widget can call `Get Localized Text` straight in a binding or in Construct.
- When the service is missing (dedicated server, or a context with no world) every call returns `[Key]` instead of failing. Setting a culture without a service returns an unsuccessful result with no fail tag, because nothing was attempted.
- `meta = (WorldContext = ...)` names the parameter the engine fills in. The value `worldContextObject` is the project's camelCase parameter name.
- Names Unreal forces (§20.5): `GEngine`, `GetWorldFromContextObject`, `EGetWorldErrorMode`, `NAME_None`, `UBlueprintFunctionLibrary` and the `meta` keys.

## Step 10 — Editor content setup

Compile the C++ first (Steps 2 to 9), then open the editor. Everything below is content, not code. It is the part designers keep using after you are done.

### 10.1 Folders

```
Content/Localization/
    StringTables/     ST_UI, ST_Items, ST_World, ST_Reasons, ST_Dialogue, ST_Tips
    Data/             DA_LocalizationSettings, DT_ReasonText
```

The `Data` folder must match the Asset Manager directory you set in Step 1. The asset must be named exactly `DA_LocalizationSettings`, because the service builds its id from that name.

### 10.2 String Tables

Content Browser > right click > Miscellaneous > **String Table**. Create the six tables of R10 §3.2. `ST_Tutorial` is left out because the designer decided there are no tutorials (Doc B17 §3.12). Give each table its own namespace in the table editor so translators see one group per domain. Never type a table id in code. The service reads each table's id from the loaded asset.

Each entry is a **key** and a **source string** (the default-language text). The source string is the English text. Other languages are added by the Localization Dashboard, not here.

### 10.3 Key roots and which table they use

The first part of a key (the root) picks the table, through `tableRoutes` in the settings asset. A new root is a new row, not new code.

| Key root | Table | Example key | Status |
| --- | --- | --- | --- |
| `UI` | `ST_UI` | `UI.Pause.Continue` | R10 §3.3 |
| `Item` | `ST_Items` | `Item.Wood.Name`, `Item.Wood.Description` | R10 §3.3. The middle part is the stable item id (Doc02 §19.3). |
| `Reason` | `ST_Reasons` | `Reason.Interaction.BagFull` | R10 §3.3 |
| `Dialogue` | `ST_Dialogue` | `Dialogue.<TreeId>.<NodeId>` | R10 §3.3 |
| `Tip` | `ST_Tips` | `Tip.Loading.001` | R10 §3.3 |
| `Survival` | `ST_World` | `Survival.Hunger.Tier.Starving` | R10 §3.3 |
| `Format` | `ST_World` | `Format.Clock.Time` | R10 §3.3 |
| `Weather`, `Season`, `Phase`, `Difficulty` | `ST_World` | `Season.Spring` | PROPOSED root names. R10 §3.9 puts these texts in `ST_World` but does not name the roots. |
| `Recipe`, `Blueprint`, `Piece`, `Unlock` | `ST_Items` | `Recipe.Plank.Name` | PROPOSED root names (R10 §3.9). |

Key rules (R10 §3.3): dotted PascalCase parts, permanent once shipped, never built by joining strings. A retired key stays in its table with metadata `Retired` set (String Table editor, entry metadata), so an old translation file can never reuse its id.

### 10.4 Keys R10 already specifies, with their English text

| Key | Table | English text |
| --- | --- | --- |
| `UI.SlotList.NeverSaved` | `ST_UI` | New, not saved |
| `Reason.Interaction.BagFull` | `ST_Reasons` | Your bag cannot hold any more of this. |
| `UI.Coop.SaveNote` | `ST_UI` | When anyone saves, everyone who is connected is saved. A player who is away for more than {Minutes} minutes comes back from their older save. |

R10's session 12b amendment lists ten more keys (`UI.Crafting.DropHere`, `UI.Inventory.Page.Weapons` and the rest). They are PROPOSED there and enter the tables the same way.

Keys this guide's code needs. The key names are fixed by the code. The English text is a suggestion, and each language chooses its own wording and separators:

| Key | Table | Suggested English text |
| --- | --- | --- |
| `Format.List.Two` | `ST_World` | `{First} and {Second}` |
| `Format.List.Start` | `ST_World` | `{First}, {Second}` |
| `Format.List.Middle` | `ST_World` | `{First}, {Second}` |
| `Format.List.End` | `ST_World` | `{First} and {Second}` |
| `Format.Clock.Time` | `ST_World` | `{Hour}:{Minute}` (R10 §3.7 makes the 12 or 24 hour choice content) |
| `Format.Calendar.Day` | `ST_World` | `Day {Day}` |
| `Reason.Localization.UnknownCulture` | `ST_Reasons` | That language is not available. |

`Reason.Localization.UnknownCulture` is the text for the framework's own refusal (PROPOSED name). Its `DT_ReasonText` row is in 10.5.

A plural key looks like this. `{Count}` is sent as an `Integer` argument, so every language can add its own forms:

```
UI.Notice.ItemsDropped = {Count} {Count}|plural(one=item,other=items) did not fit in your bag.
```

R10 §3.1 (Index A112, written in A109, S7-F14) says batched notice lines, such as several unlocks or several dropped items, use a plural key owned by this document. R10 does not name the keys, so these two names are PROPOSED. The English text is a suggestion:

| Key | Table | Suggested English text |
| --- | --- | --- |
| `UI.Notice.ItemsDropped` | `ST_UI` | `{Count} {Count}\|plural(one=item,other=items) did not fit in your bag.` |
| `UI.Notice.UnlocksLearned` | `ST_UI` | `{Count} new {Count}\|plural(one=unlock,other=unlocks) learned.` |

The owners that raise a batched notice (B17 for the notification, R01 for dropped items, R06 for unlocks) hold only the key and send `{Count}` as an `Integer` argument. Both keys are also added to `codeReferencedKeys` (Step 12.1), because code and not an asset is the only user.

### 10.4b Keys the field tablet needs (Dec 2026, PROPOSED)

All in `ST_UI` except the last. The key names are fixed by Doc B17 v5 Step 6.2 and 10.10 to 10.19; the English text is a suggestion.

| Key | Suggested English text |
| --- | --- |
| `UI.Tablet.Tab.Blueprints`, `UI.Tablet.Tab.Map`, `UI.Tablet.Tab.Settings` | Blueprints, Map, Settings |
| `UI.Blueprints.Variants` | Variants |
| `UI.Blueprints.Materials` | Materials Required |
| `UI.Blueprints.Preview` | In-Game Preview |
| `UI.Blueprints.Build` | Build |
| `UI.Map.Location` | Location |
| `UI.Map.Nearby` | Nearby |
| `UI.Settings.Continue`, `UI.Settings.Options`, `UI.Settings.ServerFriends`, `UI.Settings.ExitServer`, `UI.Settings.ExitGame` | Continue, Options, Server Friends, Exit Server, Exit Game |
| `UI.Tablet.ExitServer.Guest` | You leave the server. |
| `UI.Tablet.ExitServer.Host` | This ends the server for everyone. |
| `UI.Server.Tab.Players`, `UI.Server.Tab.Invite`, `UI.Server.Tab.Banned` | Players, Invite, Banned |
| `UI.Server.Kick`, `UI.Server.Ban`, `UI.Server.Unban` | Kick, Ban, Unban |
| `UI.Server.Invite`, `UI.Server.Invited` | Invite, Invited |
| `UI.Server.InAnotherGame` | In another game |
| `UI.Server.CopyLink`, `UI.Server.ResetLink` | Copy link, Reset link |
| `UI.Server.LinkNote` | Anyone with this link can join, even without the password. If you reset it, the old link stops working. Players already in the server stay. |
| `Reason.UI.TabletPageBlocked` (`ST_Reasons`) | You cannot use this right now. |

The player's own name on the Map page is a character name, not a key. All keys are also added to `codeReferencedKeys` (Step 12.1) if code names them.

### 10.5 `DT_ReasonText`

Content Browser > Miscellaneous > **Data Table**, row structure `S_ReasonTextRow` (the editor name of `FS_ReasonTextRow`). Save it as `Content/Localization/Data/DT_ReasonText`.

| Row name | `reasonTag` | `textKey` |
| --- | --- | --- |
| `InteractionBagFull` | `Interaction.FailReason.BagFull` | `Reason.Interaction.BagFull` |
| `InventoryCannotOpenHere` | `Inventory.FailReason.CannotOpenHere` | `Reason.Inventory.CannotOpenHere` |
| `LocalizationUnknownCulture` | `Localization.FailReason.UnknownCulture` | `Reason.Localization.UnknownCulture` |
| `TimeWindowClosed` | `Time.FailReason.WindowClosed` | `Reason.Time.WindowClosed` |
| `TimeNotCounted` | `Time.FailReason.NotCounted` | `Reason.Time.NotCounted` |
| `TimeInScene` | `Time.FailReason.InScene` | `Reason.Time.InScene` |
| `TimeSkipRunning` | `Time.FailReason.SkipRunning` | `Reason.Time.SkipRunning` |
| `UITabletPageBlocked` | `Reason.UI.TabletPageBlocked` (Doc B17 v5, Step 2.3; **PROPOSED**) | `Reason.UI.TabletPageBlocked` |

There is no `CraftingExtraIngredients` row any more: Doc R02's `Crafting.FailReason.ExtraIngredients` was removed on 2026-12-17 (an unused staged item no longer blocks a craft), so `Reason.Crafting.ExtraIngredients` is not added to `ST_Reasons` either.

`Localization.FailReason.MissingKey` has no row on purpose. It is development-only and never shown to a player (Step 4). `Time.FailReason.NotAuthority` has no row either: R12-IG6 says it is never shown.

The four `Time.FailReason.*` rows are required by R10 §3.3 (Index R12-IG6, PROPOSED) and the Time framework is built and returns exactly these tags (`Time.FailReason.WindowClosed`, `NotCounted`, `InScene`, `SkipRunning`; the Tag Registry lists the same four). The row names above are this guide's choice. Suggested English text for the four new keys (each language chooses its own wording):

| Key | Table | Suggested English text |
| --- | --- | --- |
| `Reason.Time.WindowClosed` | `ST_Reasons` | You can only sleep at night. |
| `Reason.Time.NotCounted` | `ST_Reasons` | You cannot take part in the sleep right now. |
| `Reason.Time.InScene` | `ST_Reasons` | You cannot sleep during a conversation. |
| `Reason.Time.SkipRunning` | `ST_Reasons` | Time is already passing. |

The last part of the key matches the reason tag (R10 §3.3). R10 §3.9 also says texts are still needed for the reasons HostOnly, Busy, EnemyAware, Cooldown, HandsFull and NotAllowedInState, plus the end causes TimedOut and SceneTookNPC if they are shown. Their key names are PROPOSED in R10, so confirm them with the owning documents before adding rows.

### 10.5a Reason rows other built frameworks already point at

These are not in R10 §3.3. The frameworks that are built return the tags, and their guides say the UI shows them through `DT_ReasonText`, so the rows will be needed. All names below are PROPOSED. Confirm each with its owner before adding a row, and add a row only for a reason a player can actually see.

| Tag | Owner | Seen by the player? | Suggested key |
| --- | --- | --- | --- |
| `Save.FailReason.SlotUnreadable` | R13 | Yes: R13 §3.11 (ST-08) shows the reason and three choices when a slot cannot be loaded | `Reason.Save.SlotUnreadable` |
| `Save.FailReason.WriteFailed`, `SchemaTooNew`, `SaveInProgress` | R13 | Probably: the Save guide says to map the `Save.Failed` reason through `DT_ReasonText` and never show the tag | `Reason.Save.WriteFailed`, `Reason.Save.SchemaTooNew`, `Reason.Save.SaveInProgress` |
| `Session.JoinFailReason.*` | B05, B20 | Yes: the joining player sees why they were refused. The built `AAwakenGameMode` currently passes the raw tag string to the engine's kick call, which is an id, not a sentence, so the joining machine's own service must map it | `Reason.Session.<Name>` |

Save's other fail reasons (for example `NotAuthority`, `NoActiveSlot`, `RestoreNotFinished`) are host-side or logged only, and need no text unless B17 decides to show them.

### 10.6 `DA_LocalizationSettings`

Content Browser > Miscellaneous > **Data Asset** > pick `DA_LocalizationSettings`. Save it as `Content/Localization/Data/DA_LocalizationSettings` and fill in:

| Field | Value to start with |
| --- | --- |
| `defaultCulture` | `en` (R10 §8, item 83: English first). Must match the Dashboard native culture. |
| `supportedCultures` | One row: `en`, native name `English`, `hasVoice` off, `isDevelopmentOnly` off |
| `tableRoutes` | One row per root in 10.3, each pointing at its String Table |
| `reasonTextTable` | `DT_ReasonText` |

R10 §8, item 87: voices are not localized yet, so `hasVoice` stays off for every language. Then open Project Settings > Asset Manager and confirm `LocalizationSettings` is listed. Use the Primary Asset Types refresh if it is not.

The language name in `nativeName` is the language written in itself ("Türkçe", "Deutsch"). It is the one string this framework keeps as plain data, because it must never be translated. This is listed in the Unresolved section. Type the name exactly as the language writes it, with its accents. An `FString` holds it fine; the UI font must have the glyphs.

### 10.7 Localization Dashboard (gather, export, import, compile)

1. Tools > **Localization Dashboard**. In the Game target set the native culture to English (`en`) and add each culture you ship. The native culture code must be the same as `defaultCulture` in `DA_LocalizationSettings` (Step 10.6).
2. Under Gather from Packages include the folder `Content/Localization/StringTables`. Leave Gather from Text Files and Gather from Source off. R10 §3.10: no text is extracted from code, because no text is in code.
3. Choose Gather Text, then Export. Translators receive standard PO files under `Content/Localization/Game/<culture>/`.
4. After translation choose Import, then Compile. Compiling writes the runtime files the game loads.
5. For a build machine, the Dashboard also writes `Config/Localization/Game_Gather.ini`, `Game_Export.ini`, `Game_Import.ini` and `Game_Compile.ini`. Run each with `-run=GatherText -config=Config/Localization/<file>` from a command-line editor build.

Translation workflow, file format and who translates are production decisions (R10 §8) and are not decided here.

### 10.8 Fonts and layout (R10 §3.6)

- Create one **composite font** (Content Browser > User Interface > Font). Add a sub-font for each script you ship (Cyrillic, Chinese, Japanese, Korean) with its character ranges, and a last-resort fallback typeface. A glyph a font lacks is taken from the next font in the list.
- Player names come from the platform and can be in any script (Doc B05). The fallback list must cover them, and a glyph no font has must show a placeholder, never a blank.
- Per-script fallback is the composite font's job. This framework keeps no font reference. Doc B17 owns text styles.
- Never give a text widget a fixed width. Size to content or wrap. Translations are often 30 to 40 percent longer than English.
- Text scale follows the UI scale and text size settings (Doc B17 §3.13), which are outside this framework.
- No right-to-left language is shipped (R10 §8, item 84), so nothing here mirrors a layout. A name that arrives in a right-to-left script is still wrapped by the `Name` argument (Step 8), so it keeps its own direction inside an English or Turkish sentence.

## Step 11 — Wiring the other frameworks

The service is finished. This step shows how each neighbour uses it. Every example has a C++ form and a Blueprint form, because the C++ is the logic and Blueprint is the last mile (your stated split).

### 11.1 The language menu (Doc B17)

Doc B17 owns the menu. Your existing Options screen only needs these calls (R10 §7: "UI calls GetText, FormatText, SetCulture, the language list"):

| Need | C++ | Blueprint |
| --- | --- | --- |
| Fill the dropdown | `getAvailableCultures()`, show each `nativeName` | Get Localization Service > Get Available Cultures > For Each |
| Select the current entry | `getActiveCulture()` | Get Current Culture |
| The player picks one | `setCulture(cultureName)` | Set Game Culture |

```cpp
ULocalizationService* localization = gameInstance->GetSubsystem<ULocalizationService>();
if(localization != nullptr){
    const FS_LocalizationResult result = localization->setCulture(selectedCulture);
    if(!result.success){
        // Explained rejection (Doc02 section 6): the reason is a tag, shown through DT_ReasonText.
        showRefusalLine(localization->getReasonText(result.failReason));
    }
}
```

`showRefusalLine` stands for B17's one-line refusal feedback. The row for `Localization.FailReason.UnknownCulture` is part of the starting content in Step 10.5, with the key `Reason.Localization.UnknownCulture` (PROPOSED name).

If your Options code currently writes the language to a file itself, change it to call `setCulture` instead. Two writers of one value break Doc00 §2.2 (single owner), and the engine already saves it.

### 11.2 Showing text in widgets

- **Static labels.** In Construct, call `Get Localized Text` with the key and set the Text Block. The returned text object stays tied to the String Table, so it re-resolves by itself on a language change.
- **Text with arguments.** Build the argument array with `Make Text Argument`, `Make Integer Argument`, `Make Float Argument` or `Make Gender Argument`, then call `Format Localized Text`. A player or host name inside a sentence is passed with **`Make Name Argument`**, never `Make Text Argument`, so it keeps its own direction (R10 §3.6). Keep the result as a text object. Do not convert it to a string, because a string stops following the language.
- **A widget that builds text once** (for example it concatenates pieces in code) must rebuild when the language changes. Listen for the message:

```cpp
void UPauseMenuWidget::NativeConstruct(){
    Super::NativeConstruct();
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(this);
    cultureListener = messages.RegisterListener(T_Localization_CultureChanged.GetTag(), this, &UPauseMenuWidget::onCultureChanged);
    rebuildText();
}

void UPauseMenuWidget::NativeDestruct(){
    cultureListener.Unregister();
    Super::NativeDestruct();
}

void UPauseMenuWidget::onCultureChanged(FGameplayTag channel, const FS_LocalizationCultureChanged& message){
    rebuildText();
}
```

In the widget header declare `FGameplayMessageListenerHandle cultureListener;` and `void onCultureChanged(FGameplayTag channel, const FS_LocalizationCultureChanged& message);`. `NativeConstruct`, `NativeDestruct`, `RegisterListener` and `Unregister` are engine names (§20.5).

In a Blueprint widget use the **Listen For Gameplay Messages** async node: Channel `Localization.CultureChanged`, Payload Type `S_LocalizationCultureChanged`, then call your rebuild event from **On Message**.

### 11.3 Audio (Doc R09)

- R09 listens for `Localization.CultureChanged` the same way as above and does not poll.
- To choose a voice, it calls `hasVoice(getActiveCulture())`. True: play that language's voice line. False: play the default voice and show the subtitle (R10 §3.8).
- The subtitle text is `getText(textKey)`. The voice line and its subtitle share one key (R09 §3.7).
- A line already playing finishes. The new language applies to the next line.

### 11.4 Dialogue (Doc R11) and every data owner

A node or data asset stores a key as an `FName`, never a sentence. The machine that shows it calls `getText(textKey)`. For items, derive the key from the item id instead of storing one (R10 §3.3, PROPOSED): `FName(*FString::Printf(TEXT("Item.%s.Name"), *itemId.ToString()))`. An asset may override the derived key. The validator in Step 12 checks that the key exists.

Text never travels over the network. A host sends the guest an id, a tag or numbers, and the guest's own service turns them into words (R10 §3.11).

### 11.5 Time (Doc R12) and real dates

The game clock and calendar are shown through format keys, not the real date (R10 §3.7):

```cpp
TArray<FS_LocalizationArgument> arguments;
arguments.Add(ULocalizationBlueprintLibrary::makeIntegerArgument(FName(TEXT("Hour")), hour));
arguments.Add(ULocalizationBlueprintLibrary::makeIntegerArgument(FName(TEXT("Minute")), minute));
const FText clockText = localization->formatText(FName(TEXT("Format.Clock.Time")), arguments);
```

Season and phase names are plain keys such as `Season.Spring`. The mapping from a season to its key is Doc R12's data. The only real-world date in the game is the last write time of a save slot (Doc B06). Use `formatRealDateTime(dateTime)` for that, and never the engine's real-date functions for game time.

R10 §8, item 85: there is no clock on the HUD. If a time is ever shown (for example at a bed), its format is one key per language.

Time is built now. It owns no player-facing text (R12 §3.8): the only things the UI maps to text are its four `Time.FailReason.*` refusal tags (rows in Step 10.5) and, for the sleep counter, the names in the still-needed list, which are player names and so go through `Make Name Argument`. The built `UTimeSaveParticipant` also fills the slot list with the day and the season tag; the slot-list widget turns the season tag into a `Season.*` key.

### 11.6 Refusal reasons

Any framework that refuses a request returns a `FailReason` tag (Doc02 §6). B17 turns the tag into a line with `getReasonText(reasonTag)`. A new reason is one `DT_ReasonText` row and one table entry. No code changes. The built Time, Save and Session code already return tags that need rows: see Step 10.5 and 10.5a.

### 11.7 Save (Doc R13)

Nothing to wire for persistence. Saves hold ids only, the language is a local setting, and `ULocalizationService` has no snapshot functions (Doc02 §9 applies only to frameworks that persist state). The built Save framework is a consumer of text, not a participant: the slot list shows `UI.SlotList.NeverSaved` for a slot with no files (`FS_SaveSlotHeader`, built `S_SaveFramework.h`), the Save Point prompt uses keys from R10, and a failed save or load shows its reason tag through `getReasonText` (Step 10.5a).

### Integration table (Doc R10 §7)

| Framework | Direction | What passes |
| --- | --- | --- |
| Every framework with text (R10 §3.9) | They hold keys, this resolves them | Keys and arguments |
| UI (Doc B17) | UI calls | `getText`, `formatText`, `setCulture`, `getAvailableCultures`, `getReasonText` |
| Audio (Doc R09) | Audio listens and calls | `Localization.CultureChanged`, `hasVoice`, the key of each voice line |
| Time (Doc R12) | Time supplies values | Hour, minute, day, season for the format keys |
| Save (Doc R13) | None | Saves hold ids only |

## Step 12 — Validator, key checks and pseudo-localization

R10 §3.10 asks for four checks: a validator that fails the build on a missing or empty default text, an unused-key report, a gather and export pipeline (done in Step 10), and a pseudo-localization culture. This guide builds them without a separate editor module. Unreal already validates assets through `IsDataValid`, and its `DataValidation` commandlet runs that for a whole project, so the build gate is free. The validator code is wrapped in `WITH_EDITOR` and compiles to nothing in a shipped game. This guide adds a fifth, a translation check (12.6), because the four do not catch a missing or broken translation.

### 12.1 The key validator

**Header:** `Public/LocalizationFramework/LocalizationKeyValidator.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Misc/DataValidation.h"
#include "LocalizationFramework/00Enums/E_LocalizationFramework.h"

class UDA_LocalizationSettings;

// Editor and build checks for text keys (Doc R10 section 3.10).
struct THEAWAKEN_API FLocalizationKeyValidator{
#if WITH_EDITOR
    // How the key would resolve, with no game instance running.
    static E_LocalizationLookupOutcome findOutcome(FName key);

    // Adds an error to the context when the key is empty or has no default text.
    static EDataValidationResult validateKey(FName key, const FText& ownerLabel, FDataValidationContext& context);

    // Checks the settings asset, every routed String Table and DT_ReasonText.
    static EDataValidationResult validateSettings(const UDA_LocalizationSettings* settings, FDataValidationContext& context);

    // Logs every table key that no validated asset referenced. Lists, never deletes.
    static void reportUnusedKeys();
#endif
};
```

**Source:** `Private/LocalizationFramework/LocalizationKeyValidator.cpp`

```cpp
#include "LocalizationFramework/LocalizationKeyValidator.h"

#if WITH_EDITOR

#include "LocalizationFramework/DA_LocalizationSettings.h"
#include "LocalizationFramework/LocalizationService.h"
#include "Engine/AssetManager.h"
#include "Engine/DataTable.h"
#include "Internationalization/StringTable.h"
#include "HAL/IConsoleManager.h"
#include "Internationalization/StringTableCore.h"

namespace{
    TSet<FName> referencedKeys;

    // Keys that code or other frameworks use directly, so no asset references them.
    // Add a key here when code, not an asset, is the only user.
    TArray<FName> codeReferencedKeys(){
        TArray<FName> keys;
        keys.Add(FName(TEXT("Format.List.Two")));
        keys.Add(FName(TEXT("Format.List.Start")));
        keys.Add(FName(TEXT("Format.List.Middle")));
        keys.Add(FName(TEXT("Format.List.End")));
        keys.Add(FName(TEXT("Format.Clock.Time")));
        keys.Add(FName(TEXT("Format.Calendar.Day")));
        keys.Add(FName(TEXT("UI.Notice.ItemsDropped")));
        keys.Add(FName(TEXT("UI.Notice.UnlocksLearned")));
        return keys;
    }

    const UDA_LocalizationSettings* loadSettingsAsset(){
        const FPrimaryAssetId settingsId = UDA_LocalizationSettings::makeAssetId();
        UAssetManager& assetManager = UAssetManager::Get();
        const FSoftObjectPath settingsPath = assetManager.GetPrimaryAssetPath(settingsId);
        if(!settingsPath.IsValid()){
            return nullptr;
        }
        return Cast<UDA_LocalizationSettings>(assetManager.GetStreamableManager().LoadSynchronous(settingsPath));
    }

    const UStringTable* findRoutedTable(const UDA_LocalizationSettings* settings, FName key){
        const FString keyString = key.ToString();
        int32 dotIndex = INDEX_NONE;
        if(!keyString.FindChar(TEXT('.'), dotIndex) || dotIndex <= 0){
            return nullptr;
        }
        const FName root(*keyString.Left(dotIndex));
        for(const FS_LocalizationTableRoute& route : settings->tableRoutes){
            if(route.keyRoot == root){
                return route.table.LoadSynchronous();
            }
        }
        return nullptr;
    }

    void addMessage(FDataValidationContext& context, const FString& message){
        context.AddError(FText::FromString(message));
    }
}

E_LocalizationLookupOutcome FLocalizationKeyValidator::findOutcome(FName key){
    if(key.IsNone()){
        return E_LocalizationLookupOutcome::EmptyKey;
    }
    const UDA_LocalizationSettings* settings = loadSettingsAsset();
    if(settings == nullptr){
        return E_LocalizationLookupOutcome::UnknownRoot;
    }
    const UStringTable* table = findRoutedTable(settings, key);
    if(table == nullptr){
        return E_LocalizationLookupOutcome::UnknownRoot;
    }
    FString defaultText;
    if(!table->GetStringTable()->GetSourceString(FTextKey(key.ToString()), defaultText) || defaultText.IsEmpty()){
        return E_LocalizationLookupOutcome::MissingKey;
    }
    return E_LocalizationLookupOutcome::Found;
}

EDataValidationResult FLocalizationKeyValidator::validateKey(FName key, const FText& ownerLabel, FDataValidationContext& context){
    referencedKeys.Add(key);
    const E_LocalizationLookupOutcome outcome = findOutcome(key);
    if(outcome == E_LocalizationLookupOutcome::Found){
        return EDataValidationResult::Valid;
    }
    addMessage(context, FString::Printf(TEXT("%s: text key '%s' cannot be resolved (%s)."), *ownerLabel.ToString(), *key.ToString(), *UEnum::GetValueAsString(outcome)));
    return EDataValidationResult::Invalid;
}

EDataValidationResult FLocalizationKeyValidator::validateSettings(const UDA_LocalizationSettings* settings, FDataValidationContext& context){
    EDataValidationResult result = EDataValidationResult::Valid;

    // 1. Languages: no duplicates, and the default is one of them.
    bool hasDefault = false;
    TSet<FName> seenCultures;
    for(const FS_SupportedCultureEntry& entry : settings->supportedCultures){
        if(seenCultures.Contains(entry.cultureName)){
            addMessage(context, FString::Printf(TEXT("Culture '%s' is listed twice."), *entry.cultureName.ToString()));
            result = EDataValidationResult::Invalid;
        }
        seenCultures.Add(entry.cultureName);
        if(entry.cultureName == settings->defaultCulture){
            hasDefault = true;
        }
    }
    if(!hasDefault){
        addMessage(context, TEXT("defaultCulture is not in supportedCultures."));
        result = EDataValidationResult::Invalid;
    }

    // 2. Routes: one table per root, and every entry has default text and sits in the right table.
    TSet<FName> seenRoots;
    TSet<const UStringTable*> checkedTables;
    for(const FS_LocalizationTableRoute& route : settings->tableRoutes){
        if(route.keyRoot.IsNone() || seenRoots.Contains(route.keyRoot)){
            addMessage(context, FString::Printf(TEXT("Table route root '%s' is empty or listed twice."), *route.keyRoot.ToString()));
            result = EDataValidationResult::Invalid;
            continue;
        }
        seenRoots.Add(route.keyRoot);
        const UStringTable* table = route.table.LoadSynchronous();
        if(table == nullptr){
            addMessage(context, FString::Printf(TEXT("Table route '%s' has no String Table."), *route.keyRoot.ToString()));
            result = EDataValidationResult::Invalid;
            continue;
        }
        if(checkedTables.Contains(table)){
            continue;
        }
        checkedTables.Add(table);

        auto visitEntry = [&](const FString& entryKey, const FString& sourceString){
            if(sourceString.IsEmpty()){
                addMessage(context, FString::Printf(TEXT("Key '%s' has an empty default text."), *entryKey));
                result = EDataValidationResult::Invalid;
            }
            if(findRoutedTable(settings, FName(*entryKey)) != table){
                addMessage(context, FString::Printf(TEXT("Key '%s' is in a table its root does not route to."), *entryKey));
                result = EDataValidationResult::Invalid;
            }
            return true;
        };
        table->GetStringTable()->EnumerateSourceStrings(visitEntry);
    }

    // 3. DT_ReasonText: set, no duplicate reason, every key resolves.
    const UDataTable* reasonTable = settings->reasonTextTable.LoadSynchronous();
    if(reasonTable == nullptr){
        addMessage(context, TEXT("reasonTextTable (DT_ReasonText) is not set."));
        return EDataValidationResult::Invalid;
    }
    TArray<FS_ReasonTextRow*> rows;
    reasonTable->GetAllRows<FS_ReasonTextRow>(TEXT("FLocalizationKeyValidator::validateSettings"), rows);
    TSet<FGameplayTag> seenReasons;
    for(const FS_ReasonTextRow* row : rows){
        if(row == nullptr){
            continue;
        }
        if(!row->reasonTag.IsValid() || seenReasons.Contains(row->reasonTag)){
            addMessage(context, FString::Printf(TEXT("DT_ReasonText has an empty or duplicate reason tag near key '%s'."), *row->textKey.ToString()));
            result = EDataValidationResult::Invalid;
        }
        seenReasons.Add(row->reasonTag);
        if(validateKey(row->textKey, FText::FromString(TEXT("DT_ReasonText")), context) != EDataValidationResult::Valid){
            result = EDataValidationResult::Invalid;
        }
    }
    return result;
}

void FLocalizationKeyValidator::reportUnusedKeys(){
    const UDA_LocalizationSettings* settings = loadSettingsAsset();
    if(settings == nullptr){
        UE_LOG(LogAwakenLocalization, Warning, TEXT("No DA_LocalizationSettings. Nothing to report."));
        return;
    }
    TSet<FName> usedKeys = referencedKeys;
    for(const FName& codeKey : codeReferencedKeys()){
        usedKeys.Add(codeKey);
    }
    int32 unusedCount = 0;
    TSet<const UStringTable*> checkedTables;
    for(const FS_LocalizationTableRoute& route : settings->tableRoutes){
        const UStringTable* table = route.table.LoadSynchronous();
        if(table == nullptr || checkedTables.Contains(table)){
            continue;
        }
        checkedTables.Add(table);
        auto visitEntry = [&](const FString& entryKey, const FString& sourceString){
            if(!usedKeys.Contains(FName(*entryKey))){
                UE_LOG(LogAwakenLocalization, Log, TEXT("Unused key: %s"), *entryKey);
                unusedCount++;
            }
            return true;
        };
        table->GetStringTable()->EnumerateSourceStrings(visitEntry);
    }
    UE_LOG(LogAwakenLocalization, Log, TEXT("%d unused keys listed. Nothing was deleted."), unusedCount);
    // Start the next validate-then-report cycle from a clean set.
    referencedKeys.Reset();
}

static FAutoConsoleCommand reportUnusedKeysCommand(
    TEXT("Awaken.Localization.ReportUnusedKeys"),
    TEXT("Lists text keys no validated asset references. Run Validate Data first. The list is cleared after each report."),
    FConsoleCommandDelegate::CreateStatic(&FLocalizationKeyValidator::reportUnusedKeys));

#endif
```

The messages above are developer-facing build output, not player-read text, so they are written as plain strings. R10 §3.1 covers text the player reads.

The validator does not compare `defaultCulture` with the Dashboard native culture, because the guide has not confirmed a clean 5.8 API for reading the Game target's native culture from game-module code. Do not add a module dependency or read `.ini` files by hand for this. Test 19 covers it manually. If a clean API exists in 5.8, add the comparison to `validateSettings` §1 and add it to the run-time table in "Engine calls: compile result, and what is still to confirm".

### 12.2 Validate the settings asset itself

This is already part of `UDA_LocalizationSettings` in Step 5 (the include, the declaration and the definition), so there is nothing to add. It is shown here so the check is easy to find. Header, inside the class, plus `#include "Misc/DataValidation.h"` at the top:

```cpp
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& context) const override;
#endif
```

Source, at the end of `DA_LocalizationSettings.cpp` (with `#include "LocalizationFramework/LocalizationKeyValidator.h"` at the top):

```cpp
#if WITH_EDITOR
EDataValidationResult UDA_LocalizationSettings::IsDataValid(FDataValidationContext& context) const{
    const EDataValidationResult baseResult = Super::IsDataValid(context);
    const EDataValidationResult settingsResult = FLocalizationKeyValidator::validateSettings(this, context);
    return CombineDataValidationResults(baseResult, settingsResult);
}
#endif
```

### 12.3 How every other framework checks its keys

Each data-owning asset validates the keys it holds, in its own `IsDataValid`. R01's item definition is shown as the pattern. R01's field table (v6) calls its `DisplayName` and `Description` fields localization keys, while R10 §3.1 (PROPOSED) says an asset holds no typed key when the key follows the convention: the key is derived from the asset id (`Item.<id>.Name`) with an optional override. The example shows the override form; `nameKey` and `descriptionKey` stand in for whatever R01 names those fields. A derived key is validated the same way, with the derived key as the argument (Step 11.4):

```cpp
#if WITH_EDITOR
EDataValidationResult UDA_ItemDefinition::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    const FText ownerLabel = FText::FromName(GetFName());
    result = CombineDataValidationResults(result, FLocalizationKeyValidator::validateKey(nameKey, ownerLabel, context));
    result = CombineDataValidationResults(result, FLocalizationKeyValidator::validateKey(descriptionKey, ownerLabel, context));
    return result;
}
#endif
```

This is Doc02 §19.8 applied to text: the build fails on an empty key or a key that does not exist. Dialogue nodes (R11), loading tips (B16) and the rest follow the same pattern. Keys that are derived from an id are validated the same way, with the derived key as the argument.

### 12.4 Running the checks

| Check | How |
| --- | --- |
| In the editor | Tools > Validate Data > Validate Assets in `/Game`. Fix every error shown. |
| Build or release gate | `UnrealEditor-Cmd.exe TheAwaken.uproject -run=DataValidation` from your build script. Errors fail the run. |
| Unused keys | In the same editor session, right after Validate Data, open the console and run `Awaken.Localization.ReportUnusedKeys`. Read the Output Log. It cannot run from the `-run=DataValidation` gate. Keys are listed, never deleted (R10 §3.10). |
| Translations | `python Tools/checkTranslations.py Content/Localization/Game --native en --skip en-XA`, with `--strict` for a release gate. See 12.6. |

What this does not catch is a retired key that someone reuses later. Keeping retired keys in the table with `Retired` metadata (Step 10.3) is what prevents it, and that is a review rule, not a script.

### 12.5 Pseudo-localization

A test culture that lengthens every string, accents the letters and adds non-Latin glyphs. Anything on screen that is **not** inside square brackets was typed into a widget or code, which R10 forbids, so this test also finds hard-coded text.

1. In the Localization Dashboard add the culture `en-XA` to the Game target, then Gather and Export. If the engine refuses that code, use any culture you will never ship (for example `eo`) as the test slot.
2. Save this script as `Tools/pseudoLocalize.py` and run `python Tools/pseudoLocalize.py Content/Localization/Game/en-XA/Game.po`. It keeps `{Arguments}`, plural blocks and `\n`-style escapes exactly as they are.

```python
import re
import sys

accents = str.maketrans("aeiouAEIOUcnsyCNSY", "àéîõüÀÉÎÕÜçñšýÇÑŠÝ")
tokenPattern = re.compile(r"(\{[^{}]*\}(?:\|\w+\([^)]*\))?|\\.)")

def pseudoText(source):
    parts = tokenPattern.split(source)
    pieces = []
    for index, part in enumerate(parts):
        if index % 2 == 1:
            pieces.append(part)
        else:
            pieces.append(part.translate(accents))
    padding = "~" * max(2, int(len(source) * 0.4))
    return "[" + "".join(pieces) + padding + " Жж漢字]"

path = sys.argv[1]
lines = open(path, encoding="utf-8").read().split("\n")
lastSource = ""
for index, line in enumerate(lines):
    if line.startswith('msgid "') and line != 'msgid ""':
        lastSource = line[7:-1]
    elif line == 'msgstr ""' and lastSource != "":
        lines[index] = 'msgstr "' + pseudoText(lastSource) + '"'
        lastSource = ""
open(path, "w", encoding="utf-8").write("\n".join(lines))
```

3. In the Dashboard choose Import, then Compile.
4. In `DA_LocalizationSettings` add a culture row: `en-XA`, native name `Pseudo (test)`, `isDevelopmentOnly` on. Do not add `en-XA` to the packaged cultures. The row is hidden in shipping builds by `findEntry`.
5. Run the game and pick the language from the menu, or start with `-culture=en-XA`. Look for clipped or overlapping text, boxes where a glyph is missing, and any text without brackets.

The script handles single-line entries only. Multi-line PO entries are left as they are, which is fine for UI keys.

### 12.6 Translation check

Run it on the exported PO files, before Import. It reports, per culture:

- **Error:** the translation changes the `{Argument}` names of the source text, or its braces do not balance. Fails the run.
- **Warning:** no translation (the player sees the default text, which is allowed at runtime but is a content gap), or the source uses `|plural(...)` or `|gender(...)` and the translation does not. `--strict` turns warnings into errors for a release gate.

Save as `Tools/checkTranslations.py`:

```python
#!/usr/bin/env python3
"""Checks exported Localization Dashboard PO files for missing or broken translations.

Usage:
    python Tools/checkTranslations.py Content/Localization/Game --native en --skip en-XA
    python Tools/checkTranslations.py Content/Localization/Game --native en --strict

The folder holds one subfolder per culture, each with a Game.po file (Dashboard export).
Errors (exit code 1): the translation changes the {Argument} names of the source text,
or its braces do not balance. Warnings: a missing translation, or a source text that uses
|plural(...) or |gender(...) whose translation does not. --strict turns warnings into errors.
"""
import argparse
import pathlib
import re
import sys

argumentPattern = re.compile(r"(?<!`)\{([^{}|]+)\}")
formPattern = re.compile(r"\|(plural|gender|hpp)\(")
openBrace = re.compile(r"(?<!`)\{")
closeBrace = re.compile(r"(?<!`)\}")


def unquote(text):
    text = text.strip()
    if len(text) >= 2 and text.startswith('"') and text.endswith('"'):
        return text[1:-1]
    return text


def readEntries(path):
    entries = []
    current = {}
    field = None
    for rawLine in path.read_text(encoding="utf-8").splitlines():
        line = rawLine.strip()
        if line == "":
            if current:
                entries.append(current)
            current = {}
            field = None
            continue
        if line.startswith("#"):
            continue
        match = re.match(r"^(msgctxt|msgid|msgstr)\s+(.*)$", line)
        if match:
            field = match.group(1)
            current[field] = unquote(match.group(2))
        elif line.startswith('"') and field is not None:
            current[field] = current.get(field, "") + unquote(line)
    if current:
        entries.append(current)
    return entries


def checkFile(path, culture):
    errors = []
    warnings = []
    for entry in readEntries(path):
        source = entry.get("msgid", "")
        target = entry.get("msgstr", "")
        label = entry.get("msgctxt", source[:40])
        if source == "":
            continue  # PO header
        if target == "":
            warnings.append(f"{culture}: {label}: no translation (falls back to the source text)")
            continue
        sourceArguments = set(argumentPattern.findall(source))
        targetArguments = set(argumentPattern.findall(target))
        if sourceArguments != targetArguments:
            errors.append(f"{culture}: {label}: arguments differ. source {sorted(sourceArguments)}, translation {sorted(targetArguments)}")
        if len(openBrace.findall(target)) != len(closeBrace.findall(target)):
            errors.append(f"{culture}: {label}: braces do not balance in the translation")
        sourceForms = set(formPattern.findall(source))
        targetForms = set(formPattern.findall(target))
        if sourceForms - targetForms:
            warnings.append(f"{culture}: {label}: source uses {sorted(sourceForms - targetForms)} but the translation does not")
    return errors, warnings


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("folder")
    parser.add_argument("--native", default="en")
    parser.add_argument("--skip", nargs="*", default=[])
    parser.add_argument("--strict", action="store_true")
    options = parser.parse_args()

    root = pathlib.Path(options.folder)
    allErrors = []
    allWarnings = []
    checked = 0
    for cultureFolder in sorted(p for p in root.iterdir() if p.is_dir()):
        culture = cultureFolder.name
        if culture == options.native or culture in options.skip:
            continue
        poFile = cultureFolder / "Game.po"
        if not poFile.exists():
            allErrors.append(f"{culture}: Game.po not found")
            continue
        errors, warnings = checkFile(poFile, culture)
        allErrors += errors
        allWarnings += warnings
        checked += 1

    for line in allErrors:
        print("ERROR  " + line)
    for line in allWarnings:
        print("WARN   " + line)
    print(f"{checked} culture(s) checked, {len(allErrors)} error(s), {len(allWarnings)} warning(s).")
    failed = len(allErrors) > 0 or (options.strict and len(allWarnings) > 0)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
```

Run it:

```
python Tools/checkTranslations.py Content/Localization/Game --native en --skip en-XA
```

It reads `Content/Localization/Game/<culture>/Game.po` for every culture except the native one and the skipped ones. It does not check whether a language's plural forms are correct. That needs a translator or a reviewer who reads the language.

## Step 13 — Test checklist

Run these in order. Tests 1, 8 and 14 need a standalone game (`UnrealEditor.exe TheAwaken.uproject -game`) or a packaged build, because the boot language is applied before PIE starts. Add one real translation (any language, even three entries) before tests 2 and 7, or use the pseudo-localization culture from Step 12. In PIE, `setCulture` may change the culture of the whole editor process for the rest of the session. Set it back with `Set Game Culture` or restart the editor.

| # | Test | How | Expected |
| --- | --- | --- | --- |
| 1 | Language at boot | Start standalone with `-culture=<shipped culture>` | The first Main Menu frame is already in that language. |
| 2 | Translation fallback | Pick a language that has an entry missing a translation | The default-language text shows. Never blank. |
| 3 | Missing key | `Get Localized Text` with `UI.Nope.Missing`, called many times | `[UI.Nope.Missing]` on screen. Exactly one log line. |
| 4 | Unknown root | Key `Zzz.Key` | `[Zzz.Key]` and a log line that says `UnknownRoot`. |
| 5 | Empty key | Key left as None | `[None]` and a log line that says `EmptyKey`. No crash. |
| 6 | Plurals | Format `UI.Notice.ItemsDropped` with Count 1, 2 and 5 | "1 item", "2 items", "5 items". Repeat in a language with more plural forms. |
| 7 | Live switch | Change language in the menu while a screen with static labels and a screen that builds text once are open | Static labels change by themselves. Rebuilt widgets change on the message. No restart. |
| 8 | Persistence | Pick a language, quit, start again | Same language on the first frame. `Saved/Config/<Platform>/GameUserSettings.ini` has `Culture=` under `[Internationalization]`. |
| 9 | Rejected culture | `Set Game Culture` with `xx` | `success` false and `failReason` `Localization.FailReason.UnknownCulture`. Active culture unchanged. No message. `getReasonText(failReason)` returns the English line, not `[Localization.FailReason.UnknownCulture]`. |
| 10 | Same culture | `Set Game Culture` with the current culture | `success` true. No `Localization.CultureChanged` message. |
| 11 | Regional parent | Start with `-culture=pt-BR` while only `pt` is offered | `getActiveCulture` returns `pt`. |
| 12 | Co-op, two languages | Two instances in different languages join one session, then trigger a notice | Each shows its own language. Nothing textual crosses the network. |
| 13 | Dedicated server | Run with `-server -log` | No localization errors and no crash. Callers that might run there null-check the subsystem. |
| 14 | Shipping build | Package Shipping | The pseudo culture is not in the language list and `setCulture` on it fails. |
| 15 | Validation | Delete one key from `ST_Items`, then run Validate Data. Also blank one default text. | Both fail the validation and name the asset or key. |
| 16 | Lists | `formatList` with 1, 2, 3 and 4 items | "A", "A and B", "A, B and C", "A, B, C and D" in English. |
| 17 | Real date | `formatRealDateTime` with a fixed timestamp in two cultures | Each uses its own date and time order. |
| 18 | Fonts | Show a player name in Cyrillic, Chinese and an unmapped glyph | Names render. The unmapped glyph shows a placeholder, never blank or a crash. |
| 19 | Default matches native | Open the Dashboard Game target and `DA_LocalizationSettings` | The native culture equals `defaultCulture`. |
| 20 | Translation check | Export a culture, remove `{Count}` from one translation, blank another, run the script | The first is an `ERROR` that names the key, the second a `WARN`. Exit code 1. |
| 21 | Name direction | Format a key such as `{Name} joined.` with `Make Name Argument` for a Latin name, an Arabic name and a Hebrew name | Each name keeps its own direction. The English words around it keep their order and no stray characters show (the isolate marks are invisible). With `Make Text Argument` the Arabic name can reorder the sentence, which is why the Name kind exists. |

When all 21 pass, the framework meets every R10 rule that has code behind it. Mark Doc R10 as implemented, and record the additions (Unresolved section) in the Index in the same pass (Doc00 §7.1).

## Communication contract, networking and save

### Communication contract (Doc R10 §5, Doc02 §11 and §19.2)

| Message | Payload | Delivery (Doc02 §19.2) | Listener |
| --- | --- | --- | --- |
| `Localization.CultureChanged` | `FS_LocalizationCultureChanged` (new culture, previous culture) | Local on the machine that changed it | Doc B17 (rebuild cached text), Doc R09 (voice language), Doc B16 (tips) |
| `Settings.Changed` (owned by Doc B17) | None | Local | Not listened to here. The language setting calls `setCulture` directly (Step 11.1). |

The message is never sent to other machines. Each player changes their own language, and two players can read the game in two languages at once (R10 §3.1).

### Networking (Doc02 §8 and §19.1)

- **Carrier:** none. Nothing here replicates, so there is no GameState component and no `COND_*` property.
- **Server authority:** not applicable. Text is resolved on the machine that shows it.
- **Dedicated server (future):** `ShouldCreateSubsystem` returns false, so no text is resolved there.
- **What crosses the network:** ids, tags and numbers only. The one exception is a chat message a player typed (Doc B20 §3.13).

### Save integration (Doc02 §9)

- Nothing is saved. `ULocalizationService` has no `getSnapshotForSave` or `restoreFromSnapshot`, and no `FS_...SaveRecord`.
- The chosen language lives in the local settings file (`GameUserSettings.ini`), never in a world or character save (R10 §3.11).
- Saves hold ids only (Doc R13), so translating or renaming a word can never break a save.

### Blueprint notes

| Need | Blueprint node |
| --- | --- |
| Text for a key | `Get Localized Text` (library) |
| Text with arguments | `Make Text Argument`, `Make Integer Argument`, `Make Float Argument`, `Make Gender Argument` or `Make Name Argument` (for a player or host name), then `Format Localized Text` |
| Refusal line | `Get Localized Reason` |
| Language list | `Get Localization Service` > `Get Available Cultures` |
| Change language | `Set Game Culture`, then read `success` and `failReason` |
| React to a change | `Listen For Gameplay Messages`, channel `Localization.CultureChanged`, payload `S_LocalizationCultureChanged` |
| Plain C++ logic from Blueprint | Every `UFUNCTION` on the service shows as a node on `Get Localization Service` |

Logic stays in C++. Blueprints only call these functions and bind text to widgets. A designer never needs to open a header to change a language, add a key or add a refusal reason.

## Unresolved

Doc00 §2.6 says a choice nobody decided must be marked and logged, not made silently. The guide made the choices below so the code compiles and runs. Each one is one line to change if you decide differently.

| Marker | Item | What the guide did | Documents that depend on it |
| --- | --- | --- | --- |
| RECONCILIATION | Class name. R10 §2 says `ULocalizationService`. Doc02 §2 says subsystems are `U…Subsystem`. | Kept R10's name, because other documents cite it. Rename to `ULocalizationSubsystem` if you want Doc02's form. | B17, R09, R11, R12 |
| RECONCILIATION | Tags. R10 §9 says add `Localization.*` to `DefaultGameplayTags.ini`. Doc02 §20.2 declares tags natively. | Native tags only. A tag in both places is a duplicate. Update R10 §9 to match. | R10, Tag Registry |
| RECONCILIATION | Missing-key display. R10 §3.1 says development builds show the key, and every build shows `[Key]` when the default text is missing. | One rule: `[Key.Name]` in every build. It shows the key and marks it missing. | R10 |
| RECONCILIATION | `defaultCulture` against the engine's fallback. R10 §3.5 says a missing translation falls back to the default language. | The engine falls back to the native culture's source text, so `defaultCulture` must equal the Dashboard native culture. Documented in Step 5 and 10.6, checked by test 19. | R10 §3.5 |
| PROPOSED | Additions to the R10 §3.4 function list. | `getReasonText`, `checkKey`, `hasVoice`, `formatRealDateTime`, `roleName`, `wrapNameForSentence`, and `previousCultureName` in the message payload. | B17, R09, B06 |
| DECISION | Per-culture font sets. The first draft had `fontSet` on each culture row and `getActiveFontSet`. | Removed. Script fallback is the composite font's job (10.8). If R10 §3.6 needs per-culture sets, add a `fontSet` field and a query with an async load, and name the consumer in B17. | B17 |
| PROPOSED | New key names and roots. | `Format.List.Two/Start/Middle/End`, the `Hour`, `Minute` and `Day` argument names, `Reason.Localization.UnknownCulture`, and the roots `Weather`, `Season`, `Phase`, `Difficulty`, `Recipe`, `Blueprint`, `Piece`, `Unlock`. | B17, B03, B13, B14, R01, R02, R06, R12 |
| PROPOSED | Translation check (12.6) and the `codeReferencedKeys` list (12.1). | `Tools/checkTranslations.py`. Neither is among the four checks of R10 §3.10. | R10 |
| PROPOSED | `nativeName` is a plain string, not a key. | A language name must show in its own language whatever the UI language is, so it cannot come from a table that follows the active language. | R10 §3.1 (an exception to "no text in data"), B17 |
| PROPOSED | Culture is an `FName` (the engine's own code). Your example used `FGameplayTag`. | `FName` needs no extra tag per language and no mapping to the engine id. For tags, change the type in `FS_SupportedCultureEntry`, `FS_LocalizationResult`, `FS_LocalizationCultureChanged` and the service parameters, and add a `Localization.Culture.*` tag per language. | Tag Registry |
| PROPOSED | A `Name` argument kind (`E_LocalizationArgumentKind::Name`, `makeNameArgument`). | R10 §3.6 (Index A108, Q-05) says a name in a sentence is wrapped so it keeps its own direction but not how. The guide wraps it in the Unicode isolates U+2068 and U+2069 (Step 8). Callers pass player and host names with this kind. | B17, B20, R12 |
| PROPOSED | Names of the plural notice keys. | R10 §3.1 (A112) says a batched notice uses a plural key owned by R10 but names none. `UI.Notice.ItemsDropped` and `UI.Notice.UnlocksLearned` (Step 10.4). | B17, R01, R06 |
| PROPOSED | Reason rows beyond the R10 §3.3 list. | The four `Reason.Time.*` keys are R12-IG6 (PROPOSED); the Save and Session rows of Step 10.5a are this guide's suggestion. Confirm with the owners. | R12, R13, B05, B20 |
| PROPOSED | The dev commands. | `Awaken.Language.Set` and `Awaken.Language.Pseudo` are B22 §3.4's; `Awaken.Localization.CheckKey` is added here. They register directly with the console, like the built Time commands, until B22's cheat manager exists. | B22 |
| CONFIRMED (not adopted) | Per-channel language (text, voice, subtitle) from your example. | One language for the whole game. R10 §3.5 and §3.8 use one language, and item 87 says voices are not localized. If voices are localized later, add an `E_LocalizationChannel` enum and one active culture per channel. | R09, B17 |
| CONFIRMED (not adopted) | `BlueprintAssignable OnLanguageChanged` from your example. | Doc02 §11 allows one event mechanism. Blueprint uses Listen For Gameplay Messages. Adding a delegate needs an AMENDMENT NOTICE. | Doc02 |
| CONFIRMED (not adopted) | `ULocalPlayerSubsystem` from your example. | R10 §2 decides a GameInstance subsystem, because the Main Menu needs text before any world and before any local player exists. | R10 |
| UNRESOLVED | Translation workflow, file format and who translates (R10 §8). | Nothing built. Step 10.7 uses the engine's standard PO export. | Production |
| RESOLVED for now | Voice localization (R10 §8, item 87, designer-approved: voices are not localized, subtitles only until decided; Doc R09 §8). | `hasVoice` is false for every language. | R09 |
| RESOLVED | Right-to-left languages (R10 §8, item 84, designer-approved: none are shipped, because they need mirrored layouts). | Nothing built for layout. A name in a right-to-left script inside a sentence is still wrapped (the `Name` row above). If one is ever added, it needs a text-direction field on `FS_SupportedCultureEntry` and B17 owns the mirroring. | B17 |
| UNRESOLVED | First-run language. | The engine reads the OS language. The store language (Steam, Epic) is not read. Nothing built. | B17 |
| UNRESOLVED | Culture code for the pseudo-localization test slot. | `en-XA`, with `eo` as the fallback if the engine refuses it. | Test only |

## Files to create

Full paths in the Doc02 §20.3 layout. The same tree is used under `Public/` and `Private/`. Each category has one file, and `00Enums` to `04Delegates` go in `Public/` because other frameworks include them.

```
Source/TheAwaken/Public/LocalizationFramework/
    00Enums/E_LocalizationFramework.h
    01Structs/S_LocalizationFramework.h
    02Tags/T_LocalizationFramework.h
    03Interfaces/        (none: this framework has no interface)
    04Delegates/         (none: broadcasts use Gameplay Messages, Doc02 section 11)
    DA_LocalizationSettings.h
    LocalizationService.h
    LocalizationBlueprintLibrary.h
    LocalizationKeyValidator.h

Source/TheAwaken/Private/LocalizationFramework/
    02Tags/T_LocalizationFramework.cpp
    DA_LocalizationSettings.cpp
    LocalizationService.cpp
    LocalizationBlueprintLibrary.cpp
    LocalizationKeyValidator.cpp
    LocalizationCheatCommands.cpp      (non-shipping dev commands, Dev Tools and Testing)
    Tests/LocalizationTests.cpp         (automated tests, Dev Tools and Testing)

Content/Localization/
    StringTables/ST_UI, ST_Items, ST_World, ST_Reasons, ST_Dialogue, ST_Tips
    Data/DA_LocalizationSettings, DT_ReasonText

Tools/pseudoLocalize.py
Tools/checkTranslations.py

Edited, not created:
    Source/TheAwaken/TheAwaken.Build.cs
    TheAwaken.uproject
    Config/DefaultGame.ini
```

| File | Holds | Step |
| --- | --- | --- |
| `E_LocalizationFramework.h` | `E_LocalizationLookupOutcome`, `E_LocalizationArgumentKind`, `E_LocalizationGender` | 2 |
| `S_LocalizationFramework.h` | `FS_LocalizationResult`, `FS_LocalizationLookupResult`, `FS_LocalizationArgument`, `FS_LocalizationTableRoute`, `FS_SupportedCultureEntry`, `FS_ReasonTextRow`, `FS_LocalizationCultureChanged` | 3 |
| `T_LocalizationFramework.h/.cpp` | `T_Localization_CultureChanged`, `T_Localization_FailReason_UnknownCulture`, `T_Localization_FailReason_MissingKey` | 4 |
| `DA_LocalizationSettings.h/.cpp` | `UDA_LocalizationSettings` | 5 |
| `LocalizationService.h/.cpp` | `ULocalizationService` | 6 to 8 |
| `LocalizationBlueprintLibrary.h/.cpp` | `ULocalizationBlueprintLibrary` | 9 |
| `LocalizationKeyValidator.h/.cpp` | `FLocalizationKeyValidator` | 12 |
| `LocalizationCheatCommands.cpp` | `Awaken.Language.Set`, `Awaken.Language.Pseudo`, `Awaken.Localization.CheckKey` | Dev Tools and Testing |
| `Tests/LocalizationTests.cpp` | `Awaken.Localization.KeyOutcome`, `Awaken.Localization.NameIsolation` | Dev Tools and Testing |

## Cross-references and Doc02 §20.7 checklist

**Cross-references.** Doc00 §2.2, §4.3, §5, §7. Doc02 §2, §3, §4, §6, §7, §8, §9, §11, §12, §19.2, §19.3, §19.8, §20. Doc B17 §3.1, §3.12 to §3.14. Doc R09 §3.7. Doc R11 §3.4. Doc R12. Doc B06 (save slot date). Doc B05 (platform names). Doc B20 §3.13 (chat). Doc B22 §3.2 to §3.10 (commands, logging, tests, the closing section). Doc R12 §3.8 and Index R12-IG6 (sleep refusal keys). Owners of text: R01, R02, R06, B03, B13, B14, B16, B18, R11, R16. Review items M-03, R10-01. Index A84.

**Doc02 §20.7 checklist, checked against this guide's code.**

| Check | Result |
| --- | --- |
| No PascalCase variable or function declared by the project, no `b` prefix on a boolean | Met. Functions are `setCulture`, `getText` and so on. Booleans are `success`, `hasVoice`, `isDevelopmentOnly`. |
| Enums `E_`, structs `FS_`, interfaces `UBPI_/IBPI_`, delegates `FD_`, tag variables `T_` | Met. No interface and no delegate is needed, and the reasons are in the Unresolved section. |
| Enum values PascalCase, tag strings unchanged | Met. `Found`, `MissingKey`, `Masculine`. Tag strings are `Localization.CultureChanged` and so on. |
| Files To Create shows the 00Enums to 04Delegates layout, one file per category | Met. `03Interfaces` and `04Delegates` are listed as not used. |
| Every block follows §20.4 | Met. `){` on one line, `}` alone on its line, `}else{` joined, braces always, 4 spaces. Checked line by line against the §20.4 examples. |
| Names Unreal forces are listed | Met. Each step ends with its §20.5 list. |

Format-on-save must be off for these files, or configured to reproduce §20.4 exactly (§20.6). Rider and Visual Studio will otherwise turn `}else{` into `} else {`.

### Engine calls: compile result, and what is still to confirm

**Compile result (Oct 24, 2026).** The framework builds with no errors against UE 5.8 (`TheAwakenEditor Win64 Development`, MSVC 14.44, Windows SDK 10.0.26100). That confirms the names, signatures and include paths of every engine call in Steps 2 to 12 and in Dev Tools: `UStringTable`, `FStringTable::GetSourceString` and `EnumerateSourceStrings`, `GetStringTableId` with `FText::FromStringTable`, `UKismetInternationalizationLibrary::SetCurrentCulture`, `FInternationalization::GetCurrentLanguage` and `GetCulture`, `UGameplayMessageSubsystem::BroadcastMessage` and `InitializeDependency`, `FText::AsDateTime`, `UAssetManager::GetPrimaryAssetPath` and `GetStreamableManager().LoadSynchronous`, `IsDataValid(FDataValidationContext&)` with `CombineDataValidationResults` and `Misc/DataValidation.h`, the native tag macros, and `FAutoConsoleCommandWithWorldAndArgs` with `CreateLambda`. The only message besides the plugin warnings was the engine's `IncludeOrderVersion` upgrade notice, which does not affect the build.

The one correction: `UStringTable` is declared in `Internationalization/StringTable.h`. The first draft used `Engine/StringTable.h`, which does not exist in 5.8.

**Not compiled yet.** Only the Editor target was built. A Game or Shipping target has not been through a compiler, so the `UE_BUILD_SHIPPING` branch of `findEntry` and the non-editor paths (the validator, the validator's console command and the automation tests compile to nothing there) are untested. Build one Game target before packaging (test 14).

**Still to confirm by running the game.** A compile proves a call exists, not that it behaves as this guide says. Each row names the Step 13 test or check that settles it.

| Call or setting | Where used | What to confirm | Settled by |
| --- | --- | --- | --- |
| `SetCurrentCulture(culture, saveToConfig)` | Step 7 | That it writes `Culture=` under `[Internationalization]` in `GameUserSettings.ini`. Also whether it changes the editor UI language in a PIE session. If it does not, remove the `GIsEditor` guard. | Tests 1, 8 |
| `GetPrimaryAssetPath` during `Initialize` | Step 7 | That it returns a valid path at game start, in a standalone and a packaged build. If the Asset Manager has not scanned yet, the service logs the settings error and shows `[Key]` everywhere. | Test 1 |
| `FText::FromStringTable` with `GetStringTableId` | Step 8 | That the table id from the loaded asset resolves the entry and that translations apply. | Tests 2, 7 |
| `GetSourceString` | Steps 8, 12 | That it returns the default text, and that an empty text counts as missing. | Tests 3, 15 |
| `FText::AsDateTime` with an empty time zone | Step 8 | Whether a UTC timestamp is shown in local time. If not, pass the time zone explicitly. | Test 17 |
| U+2068 and U+2069 (isolate marks) in Slate text shaping | Step 8 | That a name in a right-to-left script inside an English sentence keeps its own direction on screen. If 5.8's shaper ignores the isolates, fall back to the direction marks U+200E and U+200F or to a rich-text span around the name. | Test 21 |
| `Localization.CultureChanged` broadcast and listener | Steps 7, 11 | That a listener receives exactly one message per change and none for a refused or repeated call. | Tests 7, 9, 10 and Dev Tools test 3 |
| Culture `en-XA` accepted by the engine | Step 12.5 | Otherwise use the fallback slot (`eo`). | Step 12.5 |
| Native culture of the Game localization target, read from game-module code | Step 12.1 | Whether a clean 5.8 API exists, so `validateSettings` can check `defaultCulture` against it. | Test 19 (by hand) |
| Localization Dashboard labels and generated `Config/Localization/Game_*.ini` names | Step 10.7 | Menu wording and file names in 5.8. | Step 10.7 |
| The three dev commands | Dev Tools | That each logs the line described in the commands table. | Dev Tools, two-player check |

---

## Dev Tools and Testing

Doc B22 §3.10 asks every implementation guide to end with this section. The commands, log categories and tiers below are B22's (all PROPOSED there). Doc B22 is not built yet: `UAwakenCheatManager` is a shell that does not mention any framework. The built Time framework shows the interim pattern, and this section follows it: the commands are standalone console commands in a non-shipping file that call the framework's own public functions, so moving them behind B22's cheat extension later changes only the registration. Two commands are B22's (§3.4); one is added by this guide.

### Commands

Rules from B22 §3.2: a command goes through the owner's public functions, writes one line to `LogAwakenLocalization` with its result (and the reason tag when it was refused), and never writes a save. Language commands are **Local** in B22 §3.4: they change only the machine that typed them and are never forwarded to the host, which is how two machines can run in two languages. Choosing a language outside the editor also writes the engine's own settings file (Step 7), which is a setting, not a save.

| Command | Runs | What it does and what it calls |
| --- | --- | --- |
| `Awaken.Language.Set code` | Local | Calls `setCulture(code)`. Logs the new language, or the refusal with `Localization.FailReason.UnknownCulture`. Safe to repeat: the current language answers success and raises no message. |
| `Awaken.Language.Pseudo` | Local | The command that puts the framework in the situation most likely to break: it switches to the pseudo-localization culture (the row marked `isDevelopmentOnly`, Step 12.5), where every string is longer and has accented and non-Latin characters, so clipped layouts and missing glyphs show. A second call returns to the language that was active before. It does nothing in a Shipping build, where the row is not offered. |
| `Awaken.Localization.CheckKey key` (PROPOSED) | Local (read) | Calls `lookupText(key)` and logs the outcome (`Found`, `EmptyKey`, `UnknownRoot`, `MissingKey`) and the text it resolved to in the active language. Used in the two-player check to compare two machines. |
| `Awaken.Localization.ReportUnusedKeys` | Local (editor only) | Already built in Step 12.4. Lists keys no validated asset references. Never deletes. |

**File:** `Private/LocalizationFramework/LocalizationCheatCommands.cpp`. Delete it to remove the commands. When B22 builds its cheat manager, move the three registrations there and keep the service functions they call.

```cpp
#include "LocalizationFramework/LocalizationService.h"

#if !UE_BUILD_SHIPPING

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace{
    ULocalizationService* serviceOf(UWorld* world){
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        return gameInstance != nullptr ? gameInstance->GetSubsystem<ULocalizationService>() : nullptr;
    }

    void reportResult(const ULocalizationService* localization, const TCHAR* command, const FS_LocalizationResult& result){
        if(result.success){
            UE_LOG(LogAwakenLocalization, Log, TEXT("[%s] %s done: the language is '%s'."), *localization->roleName(), command, *localization->getActiveCulture().ToString());
        }else{
            UE_LOG(LogAwakenLocalization, Warning, TEXT("[%s] %s refused: %s"), *localization->roleName(), command, *result.failReason.ToString());
        }
    }

    FName findPseudoCulture(const ULocalizationService* localization){
        for(const FS_SupportedCultureEntry& entry : localization->getAvailableCultures()){
            if(entry.isDevelopmentOnly){
                return entry.cultureName;
            }
        }
        return NAME_None;
    }

    FAutoConsoleCommandWithWorldAndArgs cmdLanguageSet(
        TEXT("Awaken.Language.Set"),
        TEXT("Awaken.Language.Set code. Changes this machine's language only, for example Awaken.Language.Set tr."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            ULocalizationService* localization = serviceOf(world);
            if(localization == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenLocalization, Warning, TEXT("Usage: Awaken.Language.Set code (and a game instance must exist)."));
                return;
            }
            reportResult(localization, TEXT("Awaken.Language.Set"), localization->setCulture(FName(*args[0])));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdLanguagePseudo(
        TEXT("Awaken.Language.Pseudo"),
        TEXT("Awaken.Language.Pseudo. Switches this machine to the pseudo-localization culture, and back on the second call."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            static FName cultureBeforePseudo;
            ULocalizationService* localization = serviceOf(world);
            const FName pseudoCulture = localization != nullptr ? findPseudoCulture(localization) : NAME_None;
            if(localization == nullptr || pseudoCulture.IsNone()){
                UE_LOG(LogAwakenLocalization, Warning, TEXT("Awaken.Language.Pseudo: no culture is marked isDevelopmentOnly in DA_LocalizationSettings (Step 12.5)."));
                return;
            }
            if(localization->getActiveCulture() == pseudoCulture){
                const FName target = cultureBeforePseudo.IsNone() ? localization->getDefaultCulture() : cultureBeforePseudo;
                reportResult(localization, TEXT("Awaken.Language.Pseudo"), localization->setCulture(target));
            }else{
                cultureBeforePseudo = localization->getActiveCulture();
                reportResult(localization, TEXT("Awaken.Language.Pseudo"), localization->setCulture(pseudoCulture));
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdCheckKey(
        TEXT("Awaken.Localization.CheckKey"),
        TEXT("Awaken.Localization.CheckKey key. Resolves a key on this machine and logs how it ended."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            const ULocalizationService* localization = serviceOf(world);
            if(localization == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenLocalization, Warning, TEXT("Usage: Awaken.Localization.CheckKey key"));
                return;
            }
            const FS_LocalizationLookupResult lookup = localization->lookupText(FName(*args[0]));
            UE_LOG(LogAwakenLocalization, Log, TEXT("[%s] CheckKey '%s' in '%s': %s. Text: %s"), *localization->roleName(), *args[0], *localization->getActiveCulture().ToString(), *UEnum::GetValueAsString(lookup.outcome), *lookup.text.ToString());
        }));
}

#endif
```

`FAutoConsoleCommandWithWorldAndArgs`, `CreateLambda` and `UEnum::GetValueAsString` are engine names (§20.5). The helper is called `reportResult` and not `report` because `TimeCheatCommands.cpp` already has a `report` in an anonymous namespace, and a unity build would merge the two. `getAvailableCultures()` keeps the development-only rows in non-shipping builds, which is why the pseudo row is found.

### Debug view

None. B22 §3.5 lists no Localization view, and the state is one culture code plus a set of tables, which `Awaken.Localization.CheckKey` and the log line at startup already print. A view would have nothing to draw in the world.

### Log category

`LogAwakenLocalization` (B22 §3.6), declared in Step 6. Every runtime line starts with the machine role, `[Host]`, `[Client]` or `[Offline]`, taken from `roleName()` (Step 7). The service is local, so on a client it says `[Client]` and in the Main Menu, before any world, it says `[Offline]`. Lines written by the editor validator and by Python tools run outside a running game and carry no role. Nothing is logged at Log level per lookup: `getText` runs every frame, so a missing key is logged once and the rest is Verbose or silent.

| State change | Level | Line | Where |
| --- | --- | --- | --- |
| The service starts | Log | `Localization ready: language 'en', N cultures, N table routes, N reason rows.` | Step 7 |
| The language changes | Log | `Language changed from 'en' to 'tr'.` | Step 7 |
| `setCulture` is refused | Warning | `setCulture('xx') refused: Localization.FailReason.UnknownCulture` (the reason tag, so a test can read it) | Step 7 |
| A key has no text, once per key | Warning | `Missing text for key 'UI.Nope.Missing' (MissingKey).` | Step 8 |
| The settings asset is missing | Error | `DA_LocalizationSettings was not found. All text will show as [Key].` | Step 7 |
| A table route or `DT_ReasonText` is not set | Warning | `A table route has no root or no String Table: '...'.` / `DT_ReasonText is not set...` | Step 7 |
| A dev command ran | Log or Warning | `Awaken.Language.Set done: the language is 'tr'.` / `... refused: <tag>` | this section |

### Automated tests

At least three are required, and not all of one kind (B22 §3.7). Keep them in `Private/LocalizationFramework/Tests/`. B22 §3.7 has one starter test for this framework: the key validator, tier 1 (test 1 below). Tests 1 and 2 need no world and no game instance, and test 1 needs the real content (the settings asset and the String Tables). Tests 3 to 5 need a running game, and test 3 needs a standalone game or a packaged build because the boot language is applied before PIE starts (Step 13).

| # | Test | Tier | Sets up | Checks |
| --- | --- | --- | --- | --- |
| 1 | Key outcomes (B22 starter test) | 1 | Editor context, the real content, no game instance | `FLocalizationKeyValidator::findOutcome`: an empty key gives `EmptyKey`, `Zzz.Key` gives `UnknownRoot`, `UI.Nope.Missing` gives `MissingKey`, `UI.SlotList.NeverSaved` gives `Found`. No sentence is stored in a save or sent over the network, except a typed chat message (B22 §3.7, R10 row). |
| 2 | Name isolation | 1 | None | `wrapNameForSentence` for a Latin name, an Arabic name and an empty name: the result starts with U+2068, ends with U+2069, is the name plus two characters long, and holds the name unchanged inside. |
| 3 | Switch, same, refuse and fallback | 2 | Standalone game, test map, one real translation plus one entry left untranslated, a listener on `Localization.CultureChanged` | `setCulture` to a shipped language succeeds and raises exactly one message with the previous culture. The same language again succeeds and raises none. `xx` is refused with `Localization.FailReason.UnknownCulture`, the active culture does not change and no message is raised. The untranslated entry shows the default text, never blank. A missing key shows `[Key]` and one log line however many times it is read. |
| 4 | Reason rows resolve | 2 | The real `DT_ReasonText` | `getReasonText` for `Localization.FailReason.UnknownCulture` and for the four `Time.FailReason.*` tags returns the English line and not `[<tag>]`. `Time.FailReason.NotAuthority` and `Localization.FailReason.MissingKey` have no row on purpose and return `[<tag>]`. |
| 5 | Two languages, one session | 3 | A listen server and one client, started as two standalone processes with different `-culture` values | Each machine shows its own language. A language change on the client changes only the client: the host raises no `Localization.CultureChanged` and logs no `Language changed` line. Nothing textual is sent between them (the log lines of both name `[Host]` or `[Client]`, and no machine logs a sentence it received). |

Tests 1 and 2 in code, in the same style as the built Time tests:

```cpp
// Private/LocalizationFramework/Tests/LocalizationTests.cpp
// Dev Tools tests 1 and 2 (tier 1). Tests 3 to 5 need a running game and are run by hand with the commands above.
// Run: Automation RunTests Awaken.Localization
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "LocalizationFramework/LocalizationKeyValidator.h"
#include "LocalizationFramework/LocalizationService.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLocalizationKeyOutcomeTest, "Awaken.Localization.KeyOutcome", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLocalizationKeyOutcomeTest::RunTest(const FString& parameters){
    TestTrue(TEXT("an empty key is EmptyKey"), FLocalizationKeyValidator::findOutcome(NAME_None) == E_LocalizationLookupOutcome::EmptyKey);
    TestTrue(TEXT("an unknown root is UnknownRoot"), FLocalizationKeyValidator::findOutcome(FName(TEXT("Zzz.Key"))) == E_LocalizationLookupOutcome::UnknownRoot);
    TestTrue(TEXT("a key with no entry is MissingKey"), FLocalizationKeyValidator::findOutcome(FName(TEXT("UI.Nope.Missing"))) == E_LocalizationLookupOutcome::MissingKey);
    TestTrue(TEXT("a real key is Found"), FLocalizationKeyValidator::findOutcome(FName(TEXT("UI.SlotList.NeverSaved"))) == E_LocalizationLookupOutcome::Found);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLocalizationNameIsolationTest, "Awaken.Localization.NameIsolation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLocalizationNameIsolationTest::RunTest(const FString& parameters){
    FString arabicName;
    arabicName.AppendChar(static_cast<TCHAR>(0x0645));
    arabicName.AppendChar(static_cast<TCHAR>(0x062D));
    arabicName.AppendChar(static_cast<TCHAR>(0x0645));
    arabicName.AppendChar(static_cast<TCHAR>(0x062F));

    TArray<FString> names;
    names.Add(TEXT("Ali"));
    names.Add(arabicName);
    names.Add(FString());

    for(const FString& name : names){
        const FString wrapped = ULocalizationService::wrapNameForSentence(FText::AsCultureInvariant(name)).ToString();
        TestEqual(TEXT("two characters longer than the name"), wrapped.Len(), name.Len() + 2);
        TestEqual(TEXT("opens with U+2068"), static_cast<int32>(wrapped[0]), 0x2068);
        TestEqual(TEXT("closes with U+2069"), static_cast<int32>(wrapped[wrapped.Len() - 1]), 0x2069);
        TestEqual(TEXT("the name is unchanged inside"), wrapped.Mid(1, name.Len()), name);
    }
    return true;
}
#endif
```

### Two-player check (Doc B22 §3.8)

Run it on a listen server with one client, and once in plain offline play. In the editor, PIE windows share one process-wide culture (Step 7), so two languages need two standalone processes: start each with `UnrealEditor.exe TheAwaken.uproject -game -culture=<code>` (or a packaged build), host first.

1. Start the host with `-culture=en` and a client with another shipped language, or with the pseudo culture. Each Main Menu already shows its own language on the first frame.
2. Join. On both machines run `Awaken.Localization.CheckKey UI.SlotList.NeverSaved`. Each log line names its own role and language, and the two texts differ.
3. On the client run `Awaken.Language.Set en`. Only the client's screens change. The host's log shows no `Language changed` line and its screens do not move.
4. On the host, outside the sleep window, run `Awaken.Time.SimulateRegister 0`. The refusal line appears in the host's language and the client shows nothing, because a refusal belongs to the machine that asked (this also checks the new `Reason.Time.WindowClosed` row).
5. Run `Awaken.Language.Pseudo` on each machine in turn and open the Settings page of the tablet (the old pause menu), the join screen and a notification. Nothing is clipped and no glyph is blank. A second call goes back to the previous language.
6. Send a platform name written in Arabic or Hebrew through a sentence that uses `Make Name Argument` (for example a join notice once B17 builds it, or `Awaken.Localization.CheckKey` on a key with a `{Name}` slot filled in a test widget). The name keeps its own direction and the English words around it keep their order.
7. Repeat steps 1 to 3 in plain offline play: the log shows `[Offline]`.

### Done when

The three commands run on every machine, tests 1 to 5 pass (test 5 needs two processes), the Step 13 checklist of 21 tests passes, and the two-player check has been done, offline and on a listen server.

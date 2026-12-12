# The Awaken — VFX Framework (Doc R15): Step-by-Step Implementation Guide

Engine: Unreal Engine 5.8 · IDE: Rider · Built from `TheAwaken_DocR15_VFXFramework_ReworkSpec.docx` in `Framework_v14.zip`, with Doc00, Doc02 (section 20 code style), Doc B21 (cosmetic channel), Doc B14 (weather), Doc R09 (audio, the sibling framework) and Doc B22 (dev tools).

Every code block follows Doc02 section 20: camelCase names, no `b` prefix on booleans, `E_` / `FS_` / `UBPI_` / `T_` type names, `){` on the same line, closing `}` alone on its line, `}else{` joined, braces always written, 4 spaces. Names that Unreal forces (`Initialize`, `GetPrimaryAssetId`, `IsDataValid`, `OnExecute_Implementation`, `Notify`, `Execute_...`) keep the engine spelling (Doc02 20.5).

---

## How to use this guide

- Do the steps in order. Each step gives the **full final file**. Copy it into Rider as it is.
- **Part 1 (Steps 1 to 13)** builds the framework itself. It compiles and can be tested **without any other framework**. Do all of Part 1 first.
- **Part 2 (Steps 14 to 20)** connects the callers (cosmetic channel, weather, lightning, GameplayCues, animation notifies). Each step says which other framework must exist first. Skip a step until that framework is in the project.
- After adding new `.h` files: **close the editor, then build from Rider** (not Live Coding). New classes and `UPROPERTY` changes need a full build.
- If a compile error appears, send me the error. I will tell you what to replace and where. I will not resend whole files.
- Turn off format-on-save for project files, or configure the formatter to reproduce Doc02 20.4 exactly (Doc02 20.6). Otherwise `}else{` becomes `} else {`.

---

## 0. What you are building

R15 is a **thin, client-side service**. Callers ask for an effect by tag. One subsystem plays it with Niagara.

| Piece | What it is |
| --- | --- |
| `UVFXSubsystem` | World subsystem on every machine. `requestEffect(tag, transform, attachTarget, socket, sourceTag)` plays an effect. It also attaches, detaches and destroys effects, and cleans up by source and owner. On a dedicated server every call returns an invalid handle at once. |
| `UDA_VFXEffectDefinition` | Primary Data Asset, one per authored effect: tag, Niagara system, category, lifetime mode, default socket, budget group (inert). |
| `UBFL_VFXDatabase` | Tag to data asset lookup (through the Asset Manager). |
| `FS_EffectHandle`, `E_EffectLifetimeMode`, `UBPI_VFXAttachProvider` | The handle, the two lifetime modes (Temporary, Persistent), and the optional "where do I attach" interface. |
| `VFX.*` tags | `VFX.Source.*` (nine sources), `VFX.FailReason.*` (three reasons), `VFX.Effect.*` and `VFX.Category.*` (content). |

**R15 does not own** (so this guide never builds them): screen effects and camera shake (Doc B04), deciding that something happened (every effect is a reaction), sound (Doc R09), weather state (Doc B14), global fog and visibility (Doc B21), and the list of effects and how they look (content).

**Three rules that shape all the code**

1. **Effects are cosmetic and local.** Nothing is saved, replicated or authoritative. A missing, doubled or late effect changes no result.
2. **A persistent effect (fire, light, working station) is asked for by its owner's state callback on each machine.** VFX never decides that a fire is lit. After a load, stream-in, late join or respawn the owner asks again.
3. **Cleanup takes the source tag and the owner.** One framework can never remove another framework's effects. Cleanup by tag alone is only for world teardown and dev tools.

---

## 1. Before you start

**Checked against your project.** The Part 2 names below were checked against your project's Weather, Cosmetic Events, Ability and Environment code in a review. Nothing has been compiled: Niagara spawn signatures and similar engine calls are checked by reading only.

**Your project already has empty stub files.** Eleven zero-byte VFX files exist in the layout of Step 2. Paste each file below into its stub. Only `VFXLog.h`, `VFXLog.cpp` and `VFXDevCommands.cpp` are new. If a stub sits at a different path from the one shown, keep your path and fix the include prefix.

| Assumption | Where it matters | What to do |
| --- | --- | --- |
| The game module's export macro is `THEAWAKEN_API` | Every header | Use the macro your other frameworks use |
| Source root is `Source/TheAwaken/` with `Public/` and `Private/` | Step 2 | Adjust paths |
| Framework folder is `VFXFramework/` | Every include | Keep it, or change the include prefix everywhere |

**Plugins.** In the editor open *Edit > Plugins* and confirm: **Niagara** (on by default), **Gameplay Message Router** (Part 2), **Gameplay Abilities** (Part 2, Step 18).

**Content folder used in the examples:** `/Game/VFX/Effects/`. Change it if your project uses another VFX folder, and use the same folder in Step 12.

---

# PART 1 — The core framework

## Step 1. Build.cs

Open `Source/TheAwaken/TheAwaken.Build.cs`. In your project `GameplayTags`, `AssetRegistry`, `GameplayMessageRuntime` and `GameplayAbilities` are already listed. **Only `Niagara` is missing.** Add it to the same list:

```csharp
PublicDependencyModuleNames.AddRange(new string[]{
    "Niagara"
});
```

If a build error later says a module is missing, add that module the same way.

---

## Step 2. Folder layout

Doc02 20.3 layout. The files below sit under `Source/TheAwaken/`. Eleven of them already exist as empty stubs. `VFXLog.h`, `VFXLog.cpp` and `VFXDevCommands.cpp` are new.

```
Public/VFXFramework/
    00Enums/E_VFXFramework.h
    01Structs/S_VFXFramework.h
    02Tags/T_VFXFramework.h
    03Interfaces/BPI_VFXAttachProvider.h
    04Delegates/D_VFXFramework.h
    DA_VFXEffectDefinition.h
    BFL_VFXDatabase.h
    VFXSubsystem.h
    VFXLog.h
Private/VFXFramework/
    02Tags/T_VFXFramework.cpp
    DA_VFXEffectDefinition.cpp
    BFL_VFXDatabase.cpp
    VFXSubsystem.cpp
    VFXLog.cpp
    VFXDevCommands.cpp
```

`04Delegates/D_VFXFramework.h` is a placeholder (Step 7a). Doc02 20.7 asks for the full layout even when a framework declares no delegate.

---

## Step 3. Log category

Doc B22 3.6 gives R15 the category `LogAwakenVFX`.

**`Public/VFXFramework/VFXLog.h`**

```cpp
#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenVFX, Log, All);
```

**`Private/VFXFramework/VFXLog.cpp`**

```cpp
#include "VFXFramework/VFXLog.h"

DEFINE_LOG_CATEGORY(LogAwakenVFX);
```

---

## Step 4. Enum

One file per category (Doc02 20.3). R15 has one enum.

**`Public/VFXFramework/00Enums/E_VFXFramework.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_VFXFramework.generated.h"

UENUM(BlueprintType)
enum class E_EffectLifetimeMode : uint8{
    Temporary UMETA(DisplayName="Temporary"),
    Persistent UMETA(DisplayName="Persistent")
};
```

- **Temporary:** plays once and removes itself when the Niagara system finishes.
- **Persistent:** lives until its owner destroys it (or the world unloads).

---

## Step 5. Structs

**`Public/VFXFramework/01Structs/S_VFXFramework.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "VFXFramework/00Enums/E_VFXFramework.h"
#include "S_VFXFramework.generated.h"

class AActor;
class UNiagaraComponent;

// The handle a caller keeps. It is a ticket, not an owner: it never keeps the effect alive.
// An invalid handle (id 0) carries the reason tag when the request was refused (Doc02 section 6).
USTRUCT(BlueprintType)
struct FS_EffectHandle{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="VFX")
    int32 id = 0;

    UPROPERTY()
    TWeakObjectPtr<UNiagaraComponent> component;

    UPROPERTY(BlueprintReadOnly, Category="VFX")
    FGameplayTag failReason;

    bool isValid() const{
        return id != 0;
    }
};

// One cosmetic-channel trigger of an effect definition (Doc B21 A.4).
// "When this cosmetic event arrives, play this effect." Used by the bridge in Part 2, Step 16.
USTRUCT(BlueprintType)
struct FS_VFXCosmeticTrigger{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX", meta=(Categories="Cosmetic.Event"))
    FGameplayTag eventTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Source"))
    FGameplayTag sourceTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX")
    bool attachToInstigator = false;
};

// The subsystem's own record of one running effect. A plain struct: it is never saved,
// never replicated and holds only weak pointers.
struct FS_ActiveEffect{
    int32 id = 0;
    TWeakObjectPtr<UNiagaraComponent> component;
    FGameplayTag effectTag;
    FGameplayTag sourceTag;
    TWeakObjectPtr<const UObject> owner;
    bool hasOwner = false;
    E_EffectLifetimeMode lifetimeMode = E_EffectLifetimeMode::Temporary;

    // The actor this effect is attached to, if any. The effect is removed when that actor ends play.
    TWeakObjectPtr<AActor> attachedActor;
};
```

---

## Step 6. Tags

Tags the code names are native (`T_...`, Doc02 20.2). Tags only content uses (`VFX.Effect.*`, `VFX.Category.*`) go in the ini.

**`Public/VFXFramework/02Tags/T_VFXFramework.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Source tags (Doc R15 3.2). Nine, all kept.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Combat);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Ability);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Animation);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Building);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Items);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_AI);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Checkpoint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Weather);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_World);

// Fail reasons (Doc R15 section 4).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_FailReason_UnregisteredEffectTag);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_FailReason_NiagaraSystemUnresolved);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_FailReason_EffectBudgetExceeded);
```

**`Private/VFXFramework/02Tags/T_VFXFramework.cpp`**

```cpp
#include "VFXFramework/02Tags/T_VFXFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_VFX_Source_Combat, "VFX.Source.Combat");
UE_DEFINE_GAMEPLAY_TAG(T_VFX_Source_Ability, "VFX.Source.Ability");
UE_DEFINE_GAMEPLAY_TAG(T_VFX_Source_Animation, "VFX.Source.Animation");
UE_DEFINE_GAMEPLAY_TAG(T_VFX_Source_Building, "VFX.Source.Building");
UE_DEFINE_GAMEPLAY_TAG(T_VFX_Source_Items, "VFX.Source.Items");
UE_DEFINE_GAMEPLAY_TAG(T_VFX_Source_AI, "VFX.Source.AI");
UE_DEFINE_GAMEPLAY_TAG(T_VFX_Source_Checkpoint, "VFX.Source.Checkpoint");
UE_DEFINE_GAMEPLAY_TAG(T_VFX_Source_Weather, "VFX.Source.Weather");
UE_DEFINE_GAMEPLAY_TAG(T_VFX_Source_World, "VFX.Source.World");

UE_DEFINE_GAMEPLAY_TAG(T_VFX_FailReason_UnregisteredEffectTag, "VFX.FailReason.UnregisteredEffectTag");
UE_DEFINE_GAMEPLAY_TAG(T_VFX_FailReason_NiagaraSystemUnresolved, "VFX.FailReason.NiagaraSystemUnresolved");
UE_DEFINE_GAMEPLAY_TAG(T_VFX_FailReason_EffectBudgetExceeded, "VFX.FailReason.EffectBudgetExceeded");
```

**Content tags in `Config/DefaultGameplayTags.ini`.** Add these under the existing `[/Script/GameplayTags.GameplayTagsSettings]` section (or use *Project Settings > Gameplay Tags > Add New Tag*). The two `Test` effects are only for Step 13. Delete them when real effects exist.

```ini
+GameplayTagList=(Tag="VFX.Category.Test",DevComment="Test only")
+GameplayTagList=(Tag="VFX.Effect.Test.Burst",DevComment="Test one-shot effect (Step 13)")
+GameplayTagList=(Tag="VFX.Effect.Test.Loop",DevComment="Test persistent effect (Step 13)")
```

Real effects are one leaf per effect under `VFX.Effect.*` (for example `VFX.Effect.Building.PieceDust`). Which effects exist is content, not decided by R15.

---

## Step 7. Attach provider interface

An optional interface. A target that implements it says where an effect attaches. Targets that do not implement it get a sensible default (Step 10).

**`Public/VFXFramework/03Interfaces/BPI_VFXAttachProvider.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "BPI_VFXAttachProvider.generated.h"

class USceneComponent;

UINTERFACE(BlueprintType)
class UBPI_VFXAttachProvider : public UInterface{
    GENERATED_BODY()
};

class IBPI_VFXAttachProvider{
    GENERATED_BODY()

public:
    // The component the effect attaches to. Return null to use the default.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="VFX")
    USceneComponent* getVFXAttachComponent(FGameplayTag effectTag) const;

    // The socket on that component. Return None to use the caller's or the definition's socket.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="VFX")
    FName getVFXAttachSocket(FGameplayTag effectTag) const;
};
```

`Execute_getVFXAttachComponent` and `Execute_getVFXAttachSocket` are generated by Unreal (Doc02 20.5 exception). Step 10 calls them.

---

## Step 7a. Delegates placeholder

R15 declares no delegate type. Doc02 20.7 still asks for the full `00Enums` to `04Delegates` layout, so this file holds only a comment, the same as the Weather framework's placeholder. If your project already has an empty `D_VFXFramework.h` stub, paste this into it.

**`Public/VFXFramework/04Delegates/D_VFXFramework.h`**

```cpp
#pragma once

#include "CoreMinimal.h"

// Doc R15 declares no delegate type. This file keeps the Doc02 20.3 folder layout complete.
// Add FD_ delegate types here if the VFX framework ever needs one.
```

---

## Step 8. The effect definition (Data Asset)

One Primary Data Asset per authored effect (Doc02 19.8: a definition that points at an effect is a Primary Data Asset, the heavy asset is a soft reference).

Fields R15 lists: effect tag, Niagara system, category, lifetime mode, default socket, budget group (inert). Two optional fields are **added by this guide** (PROPOSED, see Appendix B): `cosmeticTriggers` (which cosmetic events play this effect) and `magnitudeParameter` (which Niagara float receives the event's magnitude).

The data check of Doc02 19.8 lives in `IsDataValid`. It fails on:

- an empty or wrong `effectTag`, and a tag used by another definition (duplicate);
- an empty `niagaraSystem`, **and a `niagaraSystem` path that points at no asset** (a reference to something that does not exist);
- a bad `category`, a Persistent effect with cosmetic triggers, and a trigger with a bad event or source tag.

`UDA_VFXWeatherParticles` (Step 17) has its own check, and uses `findDefinitionInEditor` below to confirm that its effect tags are registered and have the right lifetime mode.

**`Public/VFXFramework/DA_VFXEffectDefinition.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "VFXFramework/00Enums/E_VFXFramework.h"
#include "VFXFramework/01Structs/S_VFXFramework.h"
#include "DA_VFXEffectDefinition.generated.h"

class UNiagaraSystem;

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_VFXEffectDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    // The Asset Manager type name for every effect definition. Register it in Step 12.
    static FPrimaryAssetType getPrimaryAssetType();

    // The one leaf under VFX.Effect that callers use to ask for this effect.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Effect"))
    FGameplayTag effectTag;

    // Soft reference: the heavy asset is never loaded just because the definition is.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    TSoftObjectPtr<UNiagaraSystem> niagaraSystem;

    // Optional. A leaf under VFX.Category.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Category"))
    FGameplayTag category;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    E_EffectLifetimeMode lifetimeMode = E_EffectLifetimeMode::Temporary;

    // Used when the caller names no socket and the attach provider gives none.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName defaultSocket;

    // Inert hook (Doc R15 section 8). Nothing reads it yet. No budget is designed.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName budgetGroup;

    // PROPOSED addition: cosmetic events that play this effect (Part 2, Step 16). Temporary effects only.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    TArray<FS_VFXCosmeticTrigger> cosmeticTriggers;

    // PROPOSED addition: the Niagara user float that receives the cosmetic event's magnitude. None = ignore.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName magnitudeParameter;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
    // Editor only. Finds the definition that uses this tag by loading the definitions through the Asset Registry.
    // Used by the data checks. Null when no definition has the tag.
    static const UDA_VFXEffectDefinition* findDefinitionInEditor(const FGameplayTag& effectTag);

    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
```

**`Private/VFXFramework/DA_VFXEffectDefinition.cpp`**

```cpp
#include "VFXFramework/DA_VFXEffectDefinition.h"

#include "NiagaraSystem.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/DataValidation.h"
#endif

FPrimaryAssetType UDA_VFXEffectDefinition::getPrimaryAssetType(){
    return FPrimaryAssetType(FName(TEXT("VFXEffect")));
}

FPrimaryAssetId UDA_VFXEffectDefinition::GetPrimaryAssetId() const{
    if(HasAnyFlags(RF_ClassDefaultObject)){
        return Super::GetPrimaryAssetId();
    }

    return FPrimaryAssetId(getPrimaryAssetType(), GetFName());
}

#if WITH_EDITOR
const UDA_VFXEffectDefinition* UDA_VFXEffectDefinition::findDefinitionInEditor(const FGameplayTag& effectTag){
    if(!effectTag.IsValid()){
        return nullptr;
    }

    FAssetRegistryModule& registryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
    TArray<FAssetData> assets;
    registryModule.Get().GetAssetsByClass(UDA_VFXEffectDefinition::StaticClass()->GetClassPathName(), assets, true);

    for(const FAssetData& asset : assets){
        const UDA_VFXEffectDefinition* definition = Cast<UDA_VFXEffectDefinition>(asset.GetAsset());
        if(definition != nullptr && definition->effectTag == effectTag){
            return definition;
        }
    }

    return nullptr;
}

EDataValidationResult UDA_VFXEffectDefinition::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = CombineDataValidationResults(Super::IsDataValid(context), EDataValidationResult::Valid);

    FAssetRegistryModule& registryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));

    // Required: a tag under VFX.Effect.
    if(!effectTag.IsValid()){
        context.AddError(FText::FromString(TEXT("effectTag is empty.")));
        result = EDataValidationResult::Invalid;
    }else if(!effectTag.ToString().StartsWith(TEXT("VFX.Effect."))){
        context.AddError(FText::FromString(TEXT("effectTag must be a leaf under VFX.Effect.")));
        result = EDataValidationResult::Invalid;
    }

    // Required: the Niagara system, and it must exist.
    if(niagaraSystem.IsNull()){
        context.AddError(FText::FromString(TEXT("niagaraSystem is empty.")));
        result = EDataValidationResult::Invalid;
    }else{
        const FAssetData systemAsset = registryModule.Get().GetAssetByObjectPath(niagaraSystem.ToSoftObjectPath());
        if(!systemAsset.IsValid()){
            context.AddError(FText::FromString(FString::Printf(TEXT("niagaraSystem points to an asset that does not exist: %s."), *niagaraSystem.ToString())));
            result = EDataValidationResult::Invalid;
        }
    }

    // Optional, but if set it must be a category.
    if(category.IsValid() && !category.ToString().StartsWith(TEXT("VFX.Category."))){
        context.AddError(FText::FromString(TEXT("category must be a leaf under VFX.Category.")));
        result = EDataValidationResult::Invalid;
    }

    // Persistent effects come from an owner's state callback, never from a one-shot event (Doc R15 3.4).
    if(lifetimeMode == E_EffectLifetimeMode::Persistent && cosmeticTriggers.Num() > 0){
        context.AddError(FText::FromString(TEXT("A Persistent effect cannot have cosmetic triggers. Persistent effects are asked for by the owner's state callback.")));
        result = EDataValidationResult::Invalid;
    }

    for(const FS_VFXCosmeticTrigger& trigger : cosmeticTriggers){
        if(!trigger.eventTag.IsValid() || !trigger.eventTag.ToString().StartsWith(TEXT("Cosmetic.Event."))){
            context.AddError(FText::FromString(TEXT("A cosmetic trigger needs an eventTag under Cosmetic.Event.")));
            result = EDataValidationResult::Invalid;
        }

        if(!trigger.sourceTag.IsValid() || !trigger.sourceTag.ToString().StartsWith(TEXT("VFX.Source."))){
            context.AddError(FText::FromString(TEXT("A cosmetic trigger needs a sourceTag under VFX.Source.")));
            result = EDataValidationResult::Invalid;
        }
    }

    // Naming convention: DA_VFXEffect_*.
    if(!GetName().StartsWith(TEXT("DA_VFXEffect_"))){
        context.AddWarning(FText::FromString(TEXT("The asset name should start with DA_VFXEffect_.")));
    }

    // Duplicate tag: another definition may not use the same effectTag.
    if(effectTag.IsValid()){
        TArray<FAssetData> assets;
        registryModule.Get().GetAssetsByClass(UDA_VFXEffectDefinition::StaticClass()->GetClassPathName(), assets, true);

        for(const FAssetData& asset : assets){
            if(asset.GetSoftObjectPath() == FSoftObjectPath(this)){
                continue;
            }

            const UDA_VFXEffectDefinition* other = Cast<UDA_VFXEffectDefinition>(asset.GetAsset());
            if(other != nullptr && other->effectTag == effectTag){
                context.AddError(FText::FromString(FString::Printf(TEXT("effectTag %s is also used by %s."), *effectTag.ToString(), *asset.AssetName.ToString())));
                result = EDataValidationResult::Invalid;
            }
        }
    }

    return result;
}
#endif
```

Engine names used here (Doc02 20.5 exceptions): `GetPrimaryAssetId`, `IsDataValid`, `CombineDataValidationResults`, `AddError`, `AddWarning`, `GetAssetByObjectPath`.

---

## Step 9. The database library

Loads every effect definition through the Asset Manager and answers "which definition belongs to this tag". The subsystem keeps the result (Step 10).

**`Public/VFXFramework/BFL_VFXDatabase.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BFL_VFXDatabase.generated.h"

class UDA_VFXEffectDefinition;

UCLASS()
class THEAWAKEN_API UBFL_VFXDatabase : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    // Loads every definition of the VFXEffect asset type. The handle keeps them loaded.
    // Returns how many were loaded. Called once by UVFXSubsystem.
    static int32 loadDefinitions(TArray<UDA_VFXEffectDefinition*>& definitions, TSharedPtr<FStreamableHandle>& handle);

    // Tag to data asset lookup (Doc R15 section 4). Null when the tag has no definition.
    UFUNCTION(BlueprintPure, Category="VFX", meta=(WorldContext="worldContextObject"))
    static UDA_VFXEffectDefinition* findDefinition(const UObject* worldContextObject, FGameplayTag effectTag);

    UFUNCTION(BlueprintPure, Category="VFX", meta=(WorldContext="worldContextObject"))
    static bool isEffectRegistered(const UObject* worldContextObject, FGameplayTag effectTag);
};
```

**`Private/VFXFramework/BFL_VFXDatabase.cpp`**

```cpp
#include "VFXFramework/BFL_VFXDatabase.h"

#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "VFXFramework/DA_VFXEffectDefinition.h"
#include "VFXFramework/VFXLog.h"
#include "VFXFramework/VFXSubsystem.h"

int32 UBFL_VFXDatabase::loadDefinitions(TArray<UDA_VFXEffectDefinition*>& definitions, TSharedPtr<FStreamableHandle>& handle){
    definitions.Reset();
    handle.Reset();

    if(!UAssetManager::IsInitialized()){
        UE_LOG(LogAwakenVFX, Error, TEXT("The Asset Manager is not initialized. No effect definitions were loaded."));
        return 0;
    }

    UAssetManager& manager = UAssetManager::Get();

    TArray<FPrimaryAssetId> assetIds;
    manager.GetPrimaryAssetIdList(UDA_VFXEffectDefinition::getPrimaryAssetType(), assetIds);

    if(assetIds.Num() == 0){
        UE_LOG(LogAwakenVFX, Warning, TEXT("No effect definitions found. Register the VFXEffect primary asset type in Project Settings > Asset Manager (Step 12)."));
        return 0;
    }

    // Definitions are small: the Niagara systems inside them are soft references, so loading all is cheap.
    handle = manager.LoadPrimaryAssets(assetIds);
    if(handle.IsValid()){
        handle->WaitUntilComplete();
    }

    for(const FPrimaryAssetId& assetId : assetIds){
        UDA_VFXEffectDefinition* definition = manager.GetPrimaryAssetObject<UDA_VFXEffectDefinition>(assetId);
        if(definition != nullptr){
            definitions.Add(definition);
        }
    }

    return definitions.Num();
}

UDA_VFXEffectDefinition* UBFL_VFXDatabase::findDefinition(const UObject* worldContextObject, FGameplayTag effectTag){
    if(GEngine == nullptr){
        return nullptr;
    }

    UWorld* world = GEngine->GetWorldFromContextObject(worldContextObject, EGetWorldErrorMode::ReturnNull);
    if(world == nullptr){
        return nullptr;
    }

    UVFXSubsystem* subsystem = world->GetSubsystem<UVFXSubsystem>();
    if(subsystem == nullptr){
        return nullptr;
    }

    return subsystem->getDefinition(effectTag);
}

bool UBFL_VFXDatabase::isEffectRegistered(const UObject* worldContextObject, FGameplayTag effectTag){
    return findDefinition(worldContextObject, effectTag) != nullptr;
}
```

---

## Step 10. The subsystem

This is the framework. Read the notes first, they explain choices the spec leaves open.

**How each command behaves**

| Function | Kind | Behavior |
| --- | --- | --- |
| `requestEffect(effectTag, transform, attachTarget, socket, sourceTag, owner)` | Command | The one entry point. Looks the tag up, then calls `spawnEffect`. Returns a handle. A refused request returns an invalid handle whose `failReason` holds the reason tag, and logs the same tag at Warning level (Doc02 section 6, Doc B22 3.6). |
| `spawnEffect(definition, ...)` | Command | The lower-level call: checks the budget hook, resolves the Niagara system, spawns, records. Use it when you already hold a definition. |
| `destroyEffect(handle, immediate)` | Command | Graceful by default: the effect stops emitting and its particles fade out. `immediate` cuts it at once. |
| `attachEffect(handle, target, socket)` / `detachEffect(handle)` | Commands | Move a running effect. They keep the world position. An attached effect is removed when its target actor ends play. |
| `destroyAllForSource(sourceTag, owner)` | Command | Removes only the effects that **this owner** started with **this source**. Owner `nullptr` means "effects that have no owner". Returns how many it removed. |
| `destroyAllForSourceTag(sourceTag, immediate)` | Command | By tag alone, any owner. **Only for world teardown and dev tools.** |
| `setEffectFloat` / `setEffectVector` | Commands | Set a Niagara user parameter on a running effect (strength, shelter, magnitude). |
| `isEffectActive(handle)` | Query | True while the effect exists and is playing. |

**Rules in the code**

- On a dedicated server every function returns at once (an invalid handle, no reason).
- Attach order: the caller's socket wins, then the attach provider's socket, then the definition's default socket. If the socket does not exist on the component, the effect attaches to the component origin and a Warning is logged.
- Default attach target without a provider: a `ACharacter` uses its mesh, any other actor uses its root component.
- An attached effect is tied to the actor it is attached to: when that actor ends play, the effect is removed at once, whoever started it. This includes an effect attached later with `attachEffect`, which the target does not own.
- Attach, detach, destroy and set-parameter on a handle that is no longer active do nothing. A missing effect is cosmetic: nothing depends on it.
- The Niagara system loads synchronously the first time an effect is used, then stays loaded. Loading bundles are still open in Doc02 19.8.
- No pooling. A pooled component can be reused by another request and would make an old handle point at the wrong effect.

**`Public/VFXFramework/VFXSubsystem.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Engine/StreamableManager.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "VFXFramework/00Enums/E_VFXFramework.h"
#include "VFXFramework/01Structs/S_VFXFramework.h"
#include "VFXSubsystem.generated.h"

class AActor;
class UDA_VFXEffectDefinition;
class UNiagaraComponent;
class USceneComponent;

UCLASS()
class THEAWAKEN_API UVFXSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    // ---- Commands ----

    // The one entry point (Doc R15 section 4). owner is the object that started the effect:
    // it is what destroyAllForSource matches. Pass nullptr for a one-shot nobody will clean up.
    UFUNCTION(BlueprintCallable, Category="VFX", meta=(AdvancedDisplay="owner"))
    FS_EffectHandle requestEffect(FGameplayTag effectTag, const FTransform& transform, AActor* attachTarget, FName socket, FGameplayTag sourceTag, UObject* owner = nullptr);

    UFUNCTION(BlueprintCallable, Category="VFX", meta=(AdvancedDisplay="owner"))
    FS_EffectHandle spawnEffect(const UDA_VFXEffectDefinition* definition, const FTransform& transform, AActor* attachTarget, FName socket, FGameplayTag sourceTag, UObject* owner = nullptr);

    UFUNCTION(BlueprintCallable, Category="VFX")
    void destroyEffect(const FS_EffectHandle& handle, bool immediate = false);

    UFUNCTION(BlueprintCallable, Category="VFX")
    void attachEffect(const FS_EffectHandle& handle, AActor* target, FName socket);

    UFUNCTION(BlueprintCallable, Category="VFX")
    void detachEffect(const FS_EffectHandle& handle);

    // Owner-scoped cleanup (designer-approved, Index A112). Returns the number of effects removed.
    UFUNCTION(BlueprintCallable, Category="VFX")
    int32 destroyAllForSource(FGameplayTag sourceTag, UObject* owner);

    // Cleanup by tag alone. World teardown and dev tools only. Returns the number removed.
    UFUNCTION(BlueprintCallable, Category="VFX")
    int32 destroyAllForSourceTag(FGameplayTag sourceTag, bool immediate = true);

    UFUNCTION(BlueprintCallable, Category="VFX")
    void setEffectFloat(const FS_EffectHandle& handle, FName parameterName, float value);

    UFUNCTION(BlueprintCallable, Category="VFX")
    void setEffectVector(const FS_EffectHandle& handle, FName parameterName, FVector value);

    // ---- Queries ----

    UFUNCTION(BlueprintPure, Category="VFX")
    bool isEffectActive(const FS_EffectHandle& handle) const;

    UFUNCTION(BlueprintPure, Category="VFX")
    int32 getRegisteredEffectCount() const;

    UFUNCTION(BlueprintPure, Category="VFX")
    int32 getActiveEffectCount() const;

    // Tag to definition. Null when unregistered.
    UDA_VFXEffectDefinition* getDefinition(FGameplayTag effectTag) const;

    // Every definition that has a cosmetic trigger for this event tag (used by the bridge in Step 16).
    void getCosmeticDefinitions(FGameplayTag eventTag, TArray<UDA_VFXEffectDefinition*>& outDefinitions) const;

private:
    bool isDedicatedServer() const;
    FString getRoleName() const;
    FS_EffectHandle refuse(FGameplayTag reason, FGameplayTag effectTag, FGameplayTag sourceTag) const;
    bool wouldExceedBudget(const UDA_VFXEffectDefinition& definition) const;
    USceneComponent* resolveAttachComponent(AActor* target, FGameplayTag effectTag, FName& socket) const;
    void pruneInactive();
    void stopEffect(FS_ActiveEffect& active, bool immediate);
    void buildIndexes();
    void bindAttachedActor(FS_ActiveEffect& active, AActor* actor);

    // An attached effect lives and dies with the actor it is attached to.
    UFUNCTION()
    void onAttachedActorEndPlay(AActor* actor, EEndPlayReason::Type endPlayReason);

    // The loaded definitions by tag. Transient: rebuilt on every world start.
    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UDA_VFXEffectDefinition>> definitions;

    // Cosmetic event tag to the definitions that react to it. Weak: the map above keeps them alive.
    TMultiMap<FGameplayTag, TWeakObjectPtr<UDA_VFXEffectDefinition>> cosmeticIndex;

    // Running effects by handle id. Never saved, never replicated.
    TMap<int32, FS_ActiveEffect> activeEffects;

    // Keeps the definitions loaded.
    TSharedPtr<FStreamableHandle> definitionsHandle;

    int32 nextEffectId = 1;
};
```

**`Private/VFXFramework/VFXSubsystem.cpp`**

```cpp
#include "VFXFramework/VFXSubsystem.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/03Interfaces/BPI_VFXAttachProvider.h"
#include "VFXFramework/BFL_VFXDatabase.h"
#include "VFXFramework/DA_VFXEffectDefinition.h"
#include "VFXFramework/VFXLog.h"

bool UVFXSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    if(!Super::ShouldCreateSubsystem(outer)){
        return false;
    }

    // Game and play-in-editor worlds only. Never an editor preview world.
    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld();
}

void UVFXSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);

    // The subsystem exists on every machine (Doc B19), but does nothing on a dedicated server.
    if(isDedicatedServer()){
        UE_LOG(LogAwakenVFX, Log, TEXT("[%s] VFX subsystem is inert on a dedicated server."), *getRoleName());
        return;
    }

    buildIndexes();
}

void UVFXSubsystem::Deinitialize(){
    // World teardown: cleanup by tag alone is allowed here (Doc R15 3.1).
    for(TPair<int32, FS_ActiveEffect>& pair : activeEffects){
        stopEffect(pair.Value, true);
    }

    activeEffects.Reset();
    definitions.Reset();
    cosmeticIndex.Reset();
    definitionsHandle.Reset();

    Super::Deinitialize();
}

// ---------------------------------------------------------------- commands

FS_EffectHandle UVFXSubsystem::requestEffect(FGameplayTag effectTag, const FTransform& transform, AActor* attachTarget, FName socket, FGameplayTag sourceTag, UObject* owner){
    if(isDedicatedServer()){
        return FS_EffectHandle();
    }

    const UDA_VFXEffectDefinition* definition = getDefinition(effectTag);
    if(definition == nullptr){
        return refuse(T_VFX_FailReason_UnregisteredEffectTag, effectTag, sourceTag);
    }

    return spawnEffect(definition, transform, attachTarget, socket, sourceTag, owner);
}

FS_EffectHandle UVFXSubsystem::spawnEffect(const UDA_VFXEffectDefinition* definition, const FTransform& transform, AActor* attachTarget, FName socket, FGameplayTag sourceTag, UObject* owner){
    if(isDedicatedServer()){
        return FS_EffectHandle();
    }

    UWorld* world = GetWorld();
    if(world == nullptr || definition == nullptr){
        return refuse(T_VFX_FailReason_UnregisteredEffectTag, FGameplayTag(), sourceTag);
    }

    // Validate everything first, change state last (Doc02 section 6).
    if(wouldExceedBudget(*definition)){
        return refuse(T_VFX_FailReason_EffectBudgetExceeded, definition->effectTag, sourceTag);
    }

    UNiagaraSystem* system = definition->niagaraSystem.LoadSynchronous();
    if(system == nullptr){
        return refuse(T_VFX_FailReason_NiagaraSystemUnresolved, definition->effectTag, sourceTag);
    }

    if(!sourceTag.IsValid()){
        UE_LOG(LogAwakenVFX, Warning, TEXT("[%s] effect %s requested without a source tag. Cleanup by source will not find it."), *getRoleName(), *definition->effectTag.ToString());
    }

    pruneInactive();

    const bool autoDestroy = definition->lifetimeMode == E_EffectLifetimeMode::Temporary;

    // Attach: the caller's socket, then the provider's, then the definition's default.
    FName useSocket = socket;
    USceneComponent* attachComponent = nullptr;
    if(attachTarget != nullptr){
        attachComponent = resolveAttachComponent(attachTarget, definition->effectTag, useSocket);
    }

    if(useSocket.IsNone()){
        useSocket = definition->defaultSocket;
    }

    if(attachComponent != nullptr && !useSocket.IsNone() && !attachComponent->DoesSocketExist(useSocket)){
        UE_LOG(LogAwakenVFX, Warning, TEXT("[%s] socket %s does not exist on %s. Attaching to the component origin."), *getRoleName(), *useSocket.ToString(), *attachComponent->GetName());
        useSocket = NAME_None;
    }

    UNiagaraComponent* component = nullptr;
    if(attachComponent != nullptr){
        // The transform is an offset relative to the attach point.
        component = UNiagaraFunctionLibrary::SpawnSystemAttached(system, attachComponent, useSocket, transform.GetLocation(), transform.Rotator(), transform.GetScale3D(), EAttachLocation::KeepRelativeOffset, autoDestroy, ENCPoolMethod::None, true, autoDestroy);
    }else{
        // The transform is in world space.
        component = UNiagaraFunctionLibrary::SpawnSystemAtLocation(world, system, transform.GetLocation(), transform.Rotator(), transform.GetScale3D(), autoDestroy, true, ENCPoolMethod::None, autoDestroy);
    }

    if(component == nullptr){
        // A one-shot that the engine culled before it started (too far, not visible). Not an error.
        UE_LOG(LogAwakenVFX, Verbose, TEXT("[%s] effect %s was not spawned (culled)."), *getRoleName(), *definition->effectTag.ToString());
        return FS_EffectHandle();
    }

    FS_ActiveEffect active;
    active.id = nextEffectId;
    nextEffectId++;
    active.component = component;
    active.effectTag = definition->effectTag;
    active.sourceTag = sourceTag;
    active.owner = owner;
    active.hasOwner = owner != nullptr;
    active.lifetimeMode = definition->lifetimeMode;

    // An attached effect is tied to the actor it is attached to (see onAttachedActorEndPlay).
    if(attachComponent != nullptr){
        bindAttachedActor(active, attachComponent->GetOwner());
    }

    activeEffects.Add(active.id, active);

    UE_LOG(LogAwakenVFX, Verbose, TEXT("[%s] effect %s started (id %d, source %s)."), *getRoleName(), *definition->effectTag.ToString(), active.id, *sourceTag.ToString());

    FS_EffectHandle handle;
    handle.id = active.id;
    handle.component = component;
    return handle;
}

void UVFXSubsystem::destroyEffect(const FS_EffectHandle& handle, bool immediate){
    if(isDedicatedServer() || !handle.isValid()){
        return;
    }

    FS_ActiveEffect* active = activeEffects.Find(handle.id);
    if(active == nullptr){
        return;
    }

    stopEffect(*active, immediate);
    activeEffects.Remove(handle.id);
}

void UVFXSubsystem::attachEffect(const FS_EffectHandle& handle, AActor* target, FName socket){
    if(isDedicatedServer() || !handle.isValid() || target == nullptr){
        return;
    }

    FS_ActiveEffect* active = activeEffects.Find(handle.id);
    if(active == nullptr || !active->component.IsValid()){
        return;
    }

    FName useSocket = socket;
    USceneComponent* attachComponent = resolveAttachComponent(target, active->effectTag, useSocket);
    if(attachComponent == nullptr){
        UE_LOG(LogAwakenVFX, Warning, TEXT("[%s] attachEffect: %s has nothing to attach to."), *getRoleName(), *target->GetName());
        return;
    }

    if(useSocket.IsNone()){
        const UDA_VFXEffectDefinition* definition = getDefinition(active->effectTag);
        if(definition != nullptr){
            useSocket = definition->defaultSocket;
        }
    }

    if(!useSocket.IsNone() && !attachComponent->DoesSocketExist(useSocket)){
        useSocket = NAME_None;
    }

    active->component->AttachToComponent(attachComponent, FAttachmentTransformRules::KeepWorldTransform, useSocket);

    // An effect attached later is not owned by the target actor, so tie it to the actor here.
    bindAttachedActor(*active, attachComponent->GetOwner());
}

void UVFXSubsystem::detachEffect(const FS_EffectHandle& handle){
    if(isDedicatedServer() || !handle.isValid()){
        return;
    }

    FS_ActiveEffect* active = activeEffects.Find(handle.id);
    if(active == nullptr || !active->component.IsValid()){
        return;
    }

    active->component->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    active->attachedActor.Reset();
}

int32 UVFXSubsystem::destroyAllForSource(FGameplayTag sourceTag, UObject* owner){
    if(isDedicatedServer()){
        return 0;
    }

    TArray<int32> matching;
    for(const TPair<int32, FS_ActiveEffect>& pair : activeEffects){
        const FS_ActiveEffect& active = pair.Value;

        if(active.sourceTag != sourceTag){
            continue;
        }

        if(owner == nullptr){
            // nullptr means "the effects that have no owner". Effects of an owner are never touched.
            if(active.hasOwner){
                continue;
            }
        }else if(active.owner.Get() != owner){
            continue;
        }

        matching.Add(pair.Key);
    }

    for(const int32 id : matching){
        stopEffect(activeEffects[id], false);
        activeEffects.Remove(id);
    }

    return matching.Num();
}

int32 UVFXSubsystem::destroyAllForSourceTag(FGameplayTag sourceTag, bool immediate){
    if(isDedicatedServer()){
        return 0;
    }

    TArray<int32> matching;
    for(const TPair<int32, FS_ActiveEffect>& pair : activeEffects){
        if(pair.Value.sourceTag == sourceTag){
            matching.Add(pair.Key);
        }
    }

    for(const int32 id : matching){
        stopEffect(activeEffects[id], immediate);
        activeEffects.Remove(id);
    }

    return matching.Num();
}

void UVFXSubsystem::setEffectFloat(const FS_EffectHandle& handle, FName parameterName, float value){
    if(isDedicatedServer() || !handle.isValid()){
        return;
    }

    FS_ActiveEffect* active = activeEffects.Find(handle.id);
    if(active == nullptr || !active->component.IsValid()){
        return;
    }

    active->component->SetVariableFloat(parameterName, value);
}

void UVFXSubsystem::setEffectVector(const FS_EffectHandle& handle, FName parameterName, FVector value){
    if(isDedicatedServer() || !handle.isValid()){
        return;
    }

    FS_ActiveEffect* active = activeEffects.Find(handle.id);
    if(active == nullptr || !active->component.IsValid()){
        return;
    }

    active->component->SetVariableVec3(parameterName, value);
}

// ---------------------------------------------------------------- queries

bool UVFXSubsystem::isEffectActive(const FS_EffectHandle& handle) const{
    if(!handle.isValid()){
        return false;
    }

    const FS_ActiveEffect* active = activeEffects.Find(handle.id);
    if(active == nullptr){
        return false;
    }

    const UNiagaraComponent* component = active->component.Get();
    return component != nullptr && component->IsActive();
}

int32 UVFXSubsystem::getRegisteredEffectCount() const{
    return definitions.Num();
}

int32 UVFXSubsystem::getActiveEffectCount() const{
    int32 count = 0;
    for(const TPair<int32, FS_ActiveEffect>& pair : activeEffects){
        if(pair.Value.component.IsValid()){
            count++;
        }
    }

    return count;
}

UDA_VFXEffectDefinition* UVFXSubsystem::getDefinition(FGameplayTag effectTag) const{
    if(!effectTag.IsValid()){
        return nullptr;
    }

    const TObjectPtr<UDA_VFXEffectDefinition>* found = definitions.Find(effectTag);
    return found != nullptr ? found->Get() : nullptr;
}

void UVFXSubsystem::getCosmeticDefinitions(FGameplayTag eventTag, TArray<UDA_VFXEffectDefinition*>& outDefinitions) const{
    outDefinitions.Reset();

    TArray<TWeakObjectPtr<UDA_VFXEffectDefinition>> found;
    cosmeticIndex.MultiFind(eventTag, found);

    for(const TWeakObjectPtr<UDA_VFXEffectDefinition>& entry : found){
        UDA_VFXEffectDefinition* definition = entry.Get();
        if(definition != nullptr){
            outDefinitions.Add(definition);
        }
    }
}

// ---------------------------------------------------------------- private

bool UVFXSubsystem::isDedicatedServer() const{
    const UWorld* world = GetWorld();
    return world != nullptr && world->GetNetMode() == NM_DedicatedServer;
}

FString UVFXSubsystem::getRoleName() const{
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return TEXT("Offline");
    }

    switch(world->GetNetMode()){
        case NM_DedicatedServer:
            return TEXT("Server");
        case NM_ListenServer:
            return TEXT("Host");
        case NM_Client:
            return TEXT("Client");
        default:
            return TEXT("Offline");
    }
}

FS_EffectHandle UVFXSubsystem::refuse(FGameplayTag reason, FGameplayTag effectTag, FGameplayTag sourceTag) const{
    // A refusal always logs its reason tag (Doc B22 3.6).
    UE_LOG(LogAwakenVFX, Warning, TEXT("[%s] request refused: reason %s, effect %s, source %s."), *getRoleName(), *reason.ToString(), *effectTag.ToString(), *sourceTag.ToString());

    FS_EffectHandle handle;
    handle.failReason = reason;
    return handle;
}

bool UVFXSubsystem::wouldExceedBudget(const UDA_VFXEffectDefinition& definition) const{
    // INERT HOOK (Doc R15 section 8). No effect budget is designed, so nothing is ever refused here.
    // If a budget is set one day, count the running effects of definition.budgetGroup and compare.
    // A refused request fails with EffectBudgetExceeded, running effects are not removed,
    // and the owner may ask again from its state callback. No numbers are added.
    return false;
}

USceneComponent* UVFXSubsystem::resolveAttachComponent(AActor* target, FGameplayTag effectTag, FName& socket) const{
    USceneComponent* component = nullptr;

    // 1. The target says where (Doc R15 BPI_VFXAttachProvider).
    if(target->GetClass()->ImplementsInterface(UBPI_VFXAttachProvider::StaticClass())){
        component = IBPI_VFXAttachProvider::Execute_getVFXAttachComponent(target, effectTag);

        if(socket.IsNone()){
            const FName providedSocket = IBPI_VFXAttachProvider::Execute_getVFXAttachSocket(target, effectTag);
            if(!providedSocket.IsNone()){
                socket = providedSocket;
            }
        }
    }

    // 2. A character attaches to its mesh.
    if(component == nullptr){
        const ACharacter* character = Cast<ACharacter>(target);
        if(character != nullptr){
            component = character->GetMesh();
        }
    }

    // 3. Anything else attaches to its root.
    if(component == nullptr){
        component = target->GetRootComponent();
    }

    return component;
}

void UVFXSubsystem::pruneInactive(){
    // Temporary effects destroy their own component when they finish.
    // An effect whose attached actor ended play is removed by onAttachedActorEndPlay.
    // Anything else that lost its component leaves a stale record. Remove it.
    for(auto iterator = activeEffects.CreateIterator(); iterator; ++iterator){
        if(!iterator.Value().component.IsValid()){
            iterator.RemoveCurrent();
        }
    }
}

void UVFXSubsystem::stopEffect(FS_ActiveEffect& active, bool immediate){
    UNiagaraComponent* component = active.component.Get();
    if(component == nullptr){
        return;
    }

    if(immediate){
        component->DeactivateImmediate();
        component->DestroyComponent();
        return;
    }

    // Graceful: stop emitting, let the particles fade, then the component removes itself.
    component->SetAutoDestroy(true);
    component->Deactivate();
}

void UVFXSubsystem::bindAttachedActor(FS_ActiveEffect& active, AActor* actor){
    active.attachedActor = actor;

    if(actor != nullptr){
        actor->OnEndPlay.AddUniqueDynamic(this, &UVFXSubsystem::onAttachedActorEndPlay);
    }
}

void UVFXSubsystem::onAttachedActorEndPlay(AActor* actor, EEndPlayReason::Type endPlayReason){
    // The actor is going away. Every effect attached to it goes with it, whoever started the effect.
    TArray<int32> matching;
    for(const TPair<int32, FS_ActiveEffect>& pair : activeEffects){
        if(pair.Value.attachedActor.Get() == actor){
            matching.Add(pair.Key);
        }
    }

    for(const int32 id : matching){
        stopEffect(activeEffects[id], true);
        activeEffects.Remove(id);
    }
}

void UVFXSubsystem::buildIndexes(){
    definitions.Reset();
    cosmeticIndex.Reset();

    TArray<UDA_VFXEffectDefinition*> loaded;
    UBFL_VFXDatabase::loadDefinitions(loaded, definitionsHandle);

    for(UDA_VFXEffectDefinition* definition : loaded){
        if(!definition->effectTag.IsValid()){
            UE_LOG(LogAwakenVFX, Error, TEXT("[%s] definition %s has no effectTag. Skipped."), *getRoleName(), *definition->GetName());
            continue;
        }

        if(definitions.Contains(definition->effectTag)){
            UE_LOG(LogAwakenVFX, Error, TEXT("[%s] duplicate effectTag %s in %s. Skipped."), *getRoleName(), *definition->effectTag.ToString(), *definition->GetName());
            continue;
        }

        definitions.Add(definition->effectTag, definition);

        for(const FS_VFXCosmeticTrigger& trigger : definition->cosmeticTriggers){
            if(trigger.eventTag.IsValid()){
                cosmeticIndex.AddUnique(trigger.eventTag, TWeakObjectPtr<UDA_VFXEffectDefinition>(definition));
            }
        }
    }

    UE_LOG(LogAwakenVFX, Log, TEXT("[%s] %d effect definitions registered."), *getRoleName(), definitions.Num());
}
```

Engine names used here (Doc02 20.5 exceptions): `ShouldCreateSubsystem`, `Initialize`, `Deinitialize`, `IsGameWorld`, `GetNetMode`, `DoesSocketExist`, `SetAutoDestroy`, `Deactivate`, `DeactivateImmediate`, `SetVariableFloat`, `SetVariableVec3`, `OnEndPlay`, `AddUniqueDynamic`.

**Build now** (editor closed). If Niagara function signatures differ in your 5.8 build (`SpawnSystemAttached`, `SpawnSystemAtLocation`), send me the error.

---

## Step 11. Test console commands (non-shipping)

Doc B22 owns the dev tool list. R15 has no command there yet, so these four are a **PROPOSED test aid** that follows its `Awaken.<Domain>.<Verb>` naming. They are compiled out of shipping builds. The helpers sit in a named namespace, like the Weather cheat file, so unity builds cannot clash.

| Command | What it does |
| --- | --- |
| `Awaken.VFX.Play <effectTag> [sourceTag]` | Plays an effect 3 m in front of the player's view. Source defaults to `VFX.Source.World`. |
| `Awaken.VFX.Clear <sourceTag>` | Destroys every effect of that source, any owner (cleanup by tag alone: a dev tool use). |
| `Awaken.VFX.Stats` | Logs how many definitions are registered and how many effects are running. |
| `Awaken.VFX.SelfTest <effectTag>` | Checks the owner-scoped cleanup rule of R15 3.1, and that an effect attached later is removed with its target (see Step 13, test 5). Use a **Persistent** effect. |

**`Private/VFXFramework/VFXDevCommands.cpp`**

```cpp
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/Package.h"
#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/VFXLog.h"
#include "VFXFramework/VFXSubsystem.h"

namespace VFXDevCommands{

    UVFXSubsystem* getVFX(UWorld* world){
        if(world == nullptr){
            return nullptr;
        }

        return world->GetSubsystem<UVFXSubsystem>();
    }

    FGameplayTag parseTag(const FString& text){
        return FGameplayTag::RequestGameplayTag(FName(*text), false);
    }

    FVector getPointInFrontOfPlayer(UWorld* world){
        APlayerController* controller = UGameplayStatics::GetPlayerController(world, 0);
        if(controller == nullptr){
            return FVector::ZeroVector;
        }

        FVector viewLocation = FVector::ZeroVector;
        FRotator viewRotation = FRotator::ZeroRotator;
        controller->GetPlayerViewPoint(viewLocation, viewRotation);
        return viewLocation + viewRotation.Vector() * 300.0f;
    }

    void reportCheck(bool condition, const TCHAR* text, int32& failures){
        if(condition){
            UE_LOG(LogAwakenVFX, Log, TEXT("SelfTest PASS: %s"), text);
        }else{
            UE_LOG(LogAwakenVFX, Error, TEXT("SelfTest FAIL: %s"), text);
            failures++;
        }
    }

    void playEffect(const TArray<FString>& arguments, UWorld* world){
        UVFXSubsystem* vfx = getVFX(world);
        if(vfx == nullptr || arguments.Num() < 1){
            UE_LOG(LogAwakenVFX, Warning, TEXT("Usage: Awaken.VFX.Play <effectTag> [sourceTag]"));
            return;
        }

        const FGameplayTag effectTag = parseTag(arguments[0]);
        FGameplayTag sourceTag = T_VFX_Source_World;
        if(arguments.Num() > 1){
            sourceTag = parseTag(arguments[1]);
        }

        const FTransform transform(FRotator::ZeroRotator, getPointInFrontOfPlayer(world));
        const FS_EffectHandle handle = vfx->requestEffect(effectTag, transform, nullptr, NAME_None, sourceTag, nullptr);

        UE_LOG(LogAwakenVFX, Log, TEXT("Awaken.VFX.Play: handle id %d, failReason '%s'."), handle.id, *handle.failReason.ToString());
    }

    void clearSource(const TArray<FString>& arguments, UWorld* world){
        UVFXSubsystem* vfx = getVFX(world);
        if(vfx == nullptr || arguments.Num() < 1){
            UE_LOG(LogAwakenVFX, Warning, TEXT("Usage: Awaken.VFX.Clear <sourceTag>"));
            return;
        }

        const int32 removed = vfx->destroyAllForSourceTag(parseTag(arguments[0]), false);
        UE_LOG(LogAwakenVFX, Log, TEXT("Awaken.VFX.Clear: %d effects removed."), removed);
    }

    void printStats(const TArray<FString>& arguments, UWorld* world){
        UVFXSubsystem* vfx = getVFX(world);
        if(vfx == nullptr){
            UE_LOG(LogAwakenVFX, Warning, TEXT("Awaken.VFX.Stats: no VFX subsystem in this world."));
            return;
        }

        UE_LOG(LogAwakenVFX, Log, TEXT("Awaken.VFX.Stats: %d definitions registered, %d effects running."), vfx->getRegisteredEffectCount(), vfx->getActiveEffectCount());
    }

    // Two owners and one ownerless request share one source tag. Cleanup of one owner must leave the others alone.
    // Then an effect attached later to a target actor must be removed when that actor is destroyed.
    void runSelfTest(const TArray<FString>& arguments, UWorld* world){
        UVFXSubsystem* vfx = getVFX(world);
        if(vfx == nullptr || arguments.Num() < 1){
            UE_LOG(LogAwakenVFX, Warning, TEXT("Usage: Awaken.VFX.SelfTest <effectTag>"));
            return;
        }

        const FGameplayTag effectTag = parseTag(arguments[0]);
        const FGameplayTag sourceTag = T_VFX_Source_World;
        UObject* ownerA = NewObject<UObject>(GetTransientPackage());
        UObject* ownerB = NewObject<UObject>(GetTransientPackage());
        const FVector point = getPointInFrontOfPlayer(world);
        const FTransform transform(FRotator::ZeroRotator, point);
        int32 failures = 0;

        const FS_EffectHandle handleA = vfx->requestEffect(effectTag, transform, nullptr, NAME_None, sourceTag, ownerA);
        const FS_EffectHandle handleB = vfx->requestEffect(effectTag, transform, nullptr, NAME_None, sourceTag, ownerB);
        const FS_EffectHandle handleC = vfx->requestEffect(effectTag, transform, nullptr, NAME_None, sourceTag, nullptr);

        reportCheck(handleA.isValid() && handleB.isValid() && handleC.isValid(), TEXT("three requests return valid handles"), failures);
        reportCheck(vfx->isEffectActive(handleA) && vfx->isEffectActive(handleB) && vfx->isEffectActive(handleC), TEXT("all three effects are active"), failures);

        reportCheck(vfx->destroyAllForSource(sourceTag, ownerA) == 1, TEXT("cleanup of owner A removes exactly one effect"), failures);
        reportCheck(!vfx->isEffectActive(handleA), TEXT("owner A's effect is gone"), failures);
        reportCheck(vfx->isEffectActive(handleB) && vfx->isEffectActive(handleC), TEXT("owner B's and the ownerless effect are untouched"), failures);

        reportCheck(vfx->destroyAllForSource(sourceTag, ownerB) == 1, TEXT("cleanup of owner B removes exactly one effect"), failures);
        reportCheck(vfx->isEffectActive(handleC), TEXT("the ownerless effect is still untouched"), failures);

        reportCheck(vfx->destroyAllForSource(sourceTag, nullptr) == 1, TEXT("cleanup with no owner removes the ownerless effect"), failures);

        // An effect spawned at a world location and attached later is not owned by the target actor.
        // It must still be removed when the target ends play.
        AActor* targetActor = world->SpawnActor<AActor>(point, FRotator::ZeroRotator);
        if(targetActor != nullptr){
            USceneComponent* root = NewObject<USceneComponent>(targetActor, TEXT("Root"));
            targetActor->SetRootComponent(root);
            root->RegisterComponent();

            const FS_EffectHandle handleD = vfx->requestEffect(effectTag, transform, nullptr, NAME_None, sourceTag, nullptr);
            vfx->attachEffect(handleD, targetActor, NAME_None);
            reportCheck(vfx->isEffectActive(handleD), TEXT("an effect attached later is active"), failures);

            targetActor->Destroy();
            reportCheck(!vfx->isEffectActive(handleD), TEXT("the attached effect is removed when its target ends play"), failures);

            // Safety: nothing of this test may be left behind.
            vfx->destroyAllForSource(sourceTag, nullptr);
        }else{
            reportCheck(false, TEXT("the target actor could be spawned"), failures);
        }

        if(failures == 0){
            UE_LOG(LogAwakenVFX, Log, TEXT("Awaken.VFX.SelfTest: all checks passed."));
        }else{
            UE_LOG(LogAwakenVFX, Error, TEXT("Awaken.VFX.SelfTest: %d checks failed."), failures);
        }
    }

    FAutoConsoleCommandWithWorldAndArgs playEffectCommand(
        TEXT("Awaken.VFX.Play"),
        TEXT("Awaken.VFX.Play <effectTag> [sourceTag]. Plays an effect in front of the player."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&playEffect));

    FAutoConsoleCommandWithWorldAndArgs clearSourceCommand(
        TEXT("Awaken.VFX.Clear"),
        TEXT("Awaken.VFX.Clear <sourceTag>. Destroys every effect of that source, any owner."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&clearSource));

    FAutoConsoleCommandWithWorldAndArgs printStatsCommand(
        TEXT("Awaken.VFX.Stats"),
        TEXT("Awaken.VFX.Stats. Logs the definition and running effect counts."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&printStats));

    FAutoConsoleCommandWithWorldAndArgs runSelfTestCommand(
        TEXT("Awaken.VFX.SelfTest"),
        TEXT("Awaken.VFX.SelfTest <effectTag>. Checks owner-scoped cleanup and attached-effect removal."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runSelfTest));

}

#endif
```

---

## Step 12. Register the asset type and make the first content

### 12a. Register the Primary Asset type (once)

*Project Settings > Game > Asset Manager > Primary Asset Types to Scan > add one entry:*

| Field | Value |
| --- | --- |
| Primary Asset Type | `VFXEffect` (exactly this spelling) |
| Asset Base Class | `DA_VFXEffectDefinition` |
| Has Blueprint Classes | off |
| Is Editor Only | off |
| Directories | `/Game/VFX/Effects` |
| Rules > Cook Rule | Always Cook |

Without this entry the framework logs "No effect definitions found" and every request is refused with `UnregisteredEffectTag`.

Equivalent ini lines in `Config/DefaultGame.ini` (the editor route above is safer; use the ini only if you know the entry is missing):

```ini
[/Script/Engine.AssetManagerSettings]
+PrimaryAssetTypesToScan=(PrimaryAssetType="VFXEffect",AssetBaseClass="/Script/TheAwaken.DA_VFXEffectDefinition",bHasBlueprintClasses=False,bIsEditorOnly=False,Directories=((Path="/Game/VFX/Effects")),Rules=(Priority=-1,ChunkId=-1,bApplyRecursively=True,CookRule=AlwaysCook))
```

### 12b. Two test Niagara systems

In `/Game/VFX/Effects/` create two Niagara systems (*Add > FX > Niagara System*, start from a template):

- `NS_Test_Burst`: a one-shot that **finishes by itself** (Loop Behavior: Once). A temporary effect that never finishes is never removed.
- `NS_Test_Loop`: an effect that **loops forever** (Loop Behavior: Infinite).

### 12c. Two test definitions

*Add > Data > Data Asset*, choose `DA_VFXEffectDefinition`:

| Asset name | effectTag | niagaraSystem | lifetimeMode | category |
| --- | --- | --- | --- | --- |
| `DA_VFXEffect_TestBurst` | `VFX.Effect.Test.Burst` | `NS_Test_Burst` | Temporary | `VFX.Category.Test` |
| `DA_VFXEffect_TestLoop` | `VFX.Effect.Test.Loop` | `NS_Test_Loop` | Persistent | `VFX.Category.Test` |

Leave `defaultSocket`, `budgetGroup`, `cosmeticTriggers` and `magnitudeParameter` empty.

---

## Step 13. Test Part 1

Start *Play In Editor*, press `` ` `` for the console. Open the Output Log and filter on `LogAwakenVFX`.

| # | Do this | Expect |
| --- | --- | --- |
| 1 | `Awaken.VFX.Stats` | `2 definitions registered, 0 effects running.` If it says 0, redo Step 12a. |
| 2 | `Awaken.VFX.Play VFX.Effect.Test.Burst` | The burst appears in front of you. Log: `handle id 1, failReason ''`. After it finishes, `Awaken.VFX.Stats` shows 0 running. |
| 3 | `Awaken.VFX.Play VFX.Effect.Test.Loop` then `Awaken.VFX.Stats` | The loop keeps playing. Stats shows 1 running. |
| 4 | `Awaken.VFX.Clear VFX.Source.World` | The loop fades out. Log: `1 effects removed.` |
| 5 | `Awaken.VFX.Clear VFX.Source.World`, then `Awaken.VFX.SelfTest VFX.Effect.Test.Loop` (the self-test counts effects of that source, so none may be left from earlier tests) | Ten `PASS` lines and `all checks passed`. This proves the owner-scoped cleanup (Index A112), and that an effect attached later is removed when its target ends play. |
| 6 | `Awaken.VFX.Play VFX.Effect.Nothing.Here` | Nothing plays. Warning: `reason VFX.FailReason.UnregisteredEffectTag`. |
| 7 | Open `DA_VFXEffect_TestBurst`, clear `niagaraSystem`, then *Tools > Data Validation > Validate Assets* | The asset fails with `niagaraSystem is empty.` Restore it. |
| 8 | Duplicate `DA_VFXEffect_TestBurst`, keep the same `effectTag`, validate | Both assets fail with `effectTag ... is also used by ...`. Delete the copy. |
| 9 | *Play > Net Mode: Play As Client* and tick *Run Dedicated Server* (2 players is fine) | The server log shows `VFX subsystem is inert on a dedicated server.` The clients play effects. No errors on either side. |

When all nine pass, **Part 1 is finished** and the framework is usable.

---

# PART 2 — Connecting the callers

Part 1 plays any effect you ask for. Part 2 makes the other frameworks ask for them.

**Every step here adds new files. No Part 1 file changes.**

## Names used in Part 2

The names in the "Checked" rows were compared with your project's Weather, Cosmetic Events, Ability and Environment code. The "Confirm" rows were not seen and are marked `// ADAPT` in the code.

| Used in | Name in this guide | Status |
| --- | --- | --- |
| Steps 16, 17 | Headers `CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h` and `.../02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h`. They hold `FS_CosmeticEvent`, `FS_LightningFlashMessage`, `T_Cosmetic_Received` and `T_Environment_LightningFlash`. | Checked |
| Step 16 | `UCosmeticEventSubsystem::findInstigatorActor(const FS_CosmeticEvent&)`, public | Checked. Confirm the header file name `CosmeticEventSubsystem.h`. |
| Step 16 | `FS_CosmeticEvent` fields `eventTag`, `location`, `magnitude` | Confirm the field names |
| Step 17 | `FS_WeatherChangedMessage`, `T_Weather_Changed`, `E_WeatherType` (`Rain`, `Storm`, `Snow`, `Blizzard`), `UWeatherSubsystem` (`getCurrentWeather()`, `getRainStrength()`, `getSnowStrength()`) | Checked (Weather headers under `WeatherFramework/`) |
| Step 17 | `UShelterComponent::getShelterState().shelterValue`, header `WeatherFramework/ShelterComponent.h` | Checked |
| Step 17 | `FS_LightningFlashMessage` field names `direction`, `distance`. `distance` is in centimetres. | Centimetres checked. Confirm the field names. |
| Step 18 | R04 held cues (Block, Reload, WeaponCharge) use `K2_AddGameplayCue` with `holdsCue = true`. Dodge is an instant cue. | Checked |

---

## Step 14. The rules every caller follows

| Kind of effect | Who asks | When | Cleanup |
| --- | --- | --- | --- |
| **One-shot seen by other players** (hit, collapse, armor broken, splash) | The host raises a cosmetic event (Doc B21). The bridge (Step 16) plays it. | On `Cosmetic.Received`, on every machine | The effect removes itself (Temporary) |
| **One-shot on the machine that did it** (your own footstep dust) | The code that already runs there, or an animation notify (Step 19) | Where it happens | The effect removes itself |
| **Ability effect** | The GameplayCue (Step 18) | When the cue executes on each client | Temporary, or the cue's own removal |
| **Persistent effect** (lit fire, light, working station) | **The owning framework's state callback** (Step 15) | When the replicated state arrives, when the actor is created from stored data, when the state changes | The owner destroys it, and in `EndPlay` |
| **Weather** | `UVFXWeatherPresenter` (Step 17) | On `Weather.Changed` | The presenter destroys it |

Never do these:

- Never send a persistent effect through the cosmetic channel. A player who joins later gets no history (Doc B21 A.2). The data check in Step 8 already rejects a Persistent definition with cosmetic triggers.
- Never call `destroyAllForSourceTag` from gameplay code. Use `destroyAllForSource(sourceTag, this)`.
- Never decide gameplay from an effect. If an effect is missing, nothing else may change.

---

## Step 15. The persistent effect pattern (fire, lights, stations)

This is a **pattern, not a file to add**. Copy it into each owning framework when you wire it. The class below is illustrative. Use your real piece or station actor.

Rules the pattern enforces (Doc R15 3.4):

1. Ask from **three places**: `BeginPlay` (actor created from stored data, stream-in, late join, respawn), the replication callback (state arrives), and the setter on the authority (the host does not get the replication callback).
2. **Be idempotent.** Those three places can fire several times. Ask only if the effect is not already active.
3. **Destroy** when the state turns off, and in `EndPlay`, with this actor as the owner.
4. The effect tag is **data** on the piece or station definition, never a constant in code.

```cpp
// In the owning actor's header (illustrative actor):
//
//     UPROPERTY(Transient)
//     FS_EffectHandle flameHandle;
//
//     UPROPERTY(ReplicatedUsing=OnRep_isLit)
//     bool isLit = false;
//
//     FGameplayTag flameEffectTag;        // read from the piece definition (data)
//
//     void refreshFlames();
//     UFUNCTION()
//     void OnRep_isLit();
//
// In the owning actor's cpp:

#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/VFXSubsystem.h"

void AFirePieceActor::BeginPlay(){
    Super::BeginPlay();

    // Created from stored data, streamed in, joined late or respawned: ask from the current state.
    refreshFlames();
}

void AFirePieceActor::EndPlay(const EEndPlayReason::Type endPlayReason){
    UWorld* world = GetWorld();
    UVFXSubsystem* vfx = world != nullptr ? world->GetSubsystem<UVFXSubsystem>() : nullptr;
    if(vfx != nullptr){
        // Removes only the effects this actor started with this source (Index A112).
        vfx->destroyAllForSource(T_VFX_Source_Items, this);
    }

    Super::EndPlay(endPlayReason);
}

void AFirePieceActor::OnRep_isLit(){
    refreshFlames();
}

void AFirePieceActor::refreshFlames(){
    UWorld* world = GetWorld();
    UVFXSubsystem* vfx = world != nullptr ? world->GetSubsystem<UVFXSubsystem>() : nullptr;
    if(vfx == nullptr){
        return;
    }

    if(isLit){
        if(vfx->isEffectActive(flameHandle)){
            return;
        }

        flameHandle = vfx->requestEffect(flameEffectTag, FTransform::Identity, this, NAME_None, T_VFX_Source_Items, this);
    }else{
        vfx->destroyEffect(flameHandle);
        flameHandle = FS_EffectHandle();
    }
}
```

Also call `refreshFlames()` from the authority's code that changes `isLit` (the host never gets `OnRep_isLit` for its own change).

The effect's definition must be **Persistent** (Step 8). A looping fire is a Niagara system with infinite loop behavior.

---

## Step 16. The cosmetic channel bridge

**Needs first:** Doc B21 Part A (`UCosmeticEventSubsystem`, `FS_CosmeticEvent`, the `Cosmetic.Received` message). Your project has it.

**What it does.** When `Cosmetic.Received` arrives, it finds the effect definitions that list that event in `cosmeticTriggers`, and plays each one. A new effect for an existing event is one new data asset and no code. `Magnitude` goes to the Niagara float named in `magnitudeParameter`.

**`attachToInstigator`.** The bridge asks `UCosmeticEventSubsystem::findInstigatorActor` for the instigator's actor. That function already resolves players and NPCs from their stable ids. If it returns null (the actor is not loaded on this machine), the effect is played at the event location instead (Doc B21 A.5).

`GameplayMessageRuntime` is already in your Build.cs. No Build.cs change is needed.

**`Public/VFXFramework/VFXCosmeticBridge.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "VFXCosmeticBridge.generated.h"

struct FS_CosmeticEvent;

UCLASS()
class THEAWAKEN_API UVFXCosmeticBridge : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

private:
    void onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& cosmeticEvent);

    FGameplayMessageListenerHandle listenerHandle;
};
```

**`Private/VFXFramework/VFXCosmeticBridge.cpp`**

```cpp
#include "VFXFramework/VFXCosmeticBridge.h"

#include "Engine/World.h"
#include "VFXFramework/DA_VFXEffectDefinition.h"
#include "VFXFramework/VFXLog.h"
#include "VFXFramework/VFXSubsystem.h"

#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
// ADAPT: confirm the file name of the cosmetic event subsystem header.
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"

bool UVFXCosmeticBridge::ShouldCreateSubsystem(UObject* outer) const{
    if(!Super::ShouldCreateSubsystem(outer)){
        return false;
    }

    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld() && world->GetNetMode() != NM_DedicatedServer;
}

void UVFXCosmeticBridge::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);

    // Both subsystems must exist first.
    collection.InitializeDependency<UVFXSubsystem>();
    collection.InitializeDependency<UCosmeticEventSubsystem>();

    // Doc02 19.2: a message is local to the machine. Cosmetic.Received is raised on every machine by the channel.
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(this);
    listenerHandle = messages.RegisterListener(T_Cosmetic_Received.GetTag(), this, &UVFXCosmeticBridge::onCosmeticReceived);
}

void UVFXCosmeticBridge::Deinitialize(){
    listenerHandle.Unregister();

    Super::Deinitialize();
}

void UVFXCosmeticBridge::onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& cosmeticEvent){
    UWorld* world = GetWorld();
    UVFXSubsystem* vfx = world != nullptr ? world->GetSubsystem<UVFXSubsystem>() : nullptr;
    UCosmeticEventSubsystem* cosmetic = world != nullptr ? world->GetSubsystem<UCosmeticEventSubsystem>() : nullptr;
    if(vfx == nullptr){
        return;
    }

    TArray<UDA_VFXEffectDefinition*> matching;
    vfx->getCosmeticDefinitions(cosmeticEvent.eventTag, matching);

    for(const UDA_VFXEffectDefinition* definition : matching){
        for(const FS_VFXCosmeticTrigger& trigger : definition->cosmeticTriggers){
            if(trigger.eventTag != cosmeticEvent.eventTag){
                continue;
            }

            AActor* attachTarget = nullptr;
            if(trigger.attachToInstigator && cosmetic != nullptr){
                attachTarget = cosmetic->findInstigatorActor(cosmeticEvent);
            }

            // Attached: the offset is zero, the effect plays at the attach point.
            // Not attached (or the instigator is not loaded here): play at the event location (Doc B21 A.5).
            FTransform transform = FTransform(cosmeticEvent.location);
            if(attachTarget != nullptr){
                transform = FTransform::Identity;
            }

            // One-shots have no owner: nobody cleans them up, they remove themselves.
            const FS_EffectHandle handle = vfx->spawnEffect(definition, transform, attachTarget, NAME_None, trigger.sourceTag, nullptr);

            if(handle.isValid() && !definition->magnitudeParameter.IsNone()){
                vfx->setEffectFloat(handle, definition->magnitudeParameter, cosmeticEvent.magnitude);
            }
        }
    }
}
```

**Use it.** Open a definition, add an entry to `cosmeticTriggers`:

| Field | Example |
| --- | --- |
| eventTag | `Cosmetic.Event.Building.PiecePlaced` |
| sourceTag | `VFX.Source.Building` |
| attachToInstigator | off |

Set the definition's lifetime to **Temporary**. If the effect should scale with the event strength, set `magnitudeParameter` to the name of a Niagara user float (for example `Magnitude`). Which effect plays for which event is content, not decided by R15.

---

## Step 17. Weather particles and the lightning bolt

**Needs first:** Doc B14 (Weather) and Doc B21 Part B (the `Environment.LightningFlash` message). Your project has both.

**What it does** (Doc R15 3.4):

- **Weather particles** are one persistent effect attached to the **local player**. When `Weather.Changed` arrives, the effect for the new weather starts. If the new weather uses the **same** effect that is already playing, it is left alone, so the density does not double. A joiner gets the current weather because B14 raises `Weather.Changed` from the replicated carrier. After a respawn the effect is asked for again on the new pawn.
- A short timer (data, default 0.5 s) runs **only while the current weather has an effect**. It starts the effect if the pawn exists, and pushes the rain or snow strength (0 to 100, the B14 value, unscaled) and the local shelter value (0 to 1) into the Niagara system.
- **Lightning** is a one-shot at the direction and distance of `Environment.LightningFlash`, local, not synchronised. Doc B21 owns the light pulse. This framework owns only the bolt.
- No fog volumes (Doc B21 owns fog and visibility).

### 17a. Content rules for the Niagara systems

These two rules are content, but without them the code looks broken:

- **Weather systems must be world space** (Local Space off). The effect attaches to the character mesh, whose origin is at the feet and which rotates with the character. World space makes the particles ignore that. Lift the emitter with `attachOffset` (below), not with a mesh socket. If you would rather attach to another component (the camera), make the character implement `BPI_VFXAttachProvider` (Step 7).
- **The lightning bolt needs a large cull distance.** Bolts sit about 300 m to 3 km away, and a Temporary effect is checked for culling before it spawns. Give the bolt's Niagara system **no Effect Type**, or an Effect Type whose cull distance is larger than the farthest bolt. A culled bolt is logged only at Verbose (`Log LogAwakenVFX Verbose` shows `was not spawned (culled)`).

### 17b. The weather particles data asset

Which effect plays for which weather type is content. It lives in one data asset (PROPOSED, see Appendix B). The name is `DA_VFXWeatherParticles` so it cannot be confused with B21's `DA_WeatherPresentation`, which holds the sky look.

**`Public/VFXFramework/DA_VFXWeatherParticles.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "WeatherFramework/00Enums/E_WeatherFramework.h"
#include "DA_VFXWeatherParticles.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_VFXWeatherParticles : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType();

    // The Persistent effect the local player sees for each weather type.
    // A weather type with no entry has no effect (clear sky).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    TMap<E_WeatherType, FGameplayTag> effectByWeather;

    // The lightning bolt effect (a Temporary effect).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Effect"))
    FGameplayTag lightningEffectTag;

    // Niagara user parameters that receive the values.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName strengthParameter = FName(TEXT("Strength"));

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName shelterParameter = FName(TEXT("Shelter"));

    // How often the effect is checked and its parameters pushed. A starting value, tune in data.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    float updateIntervalSeconds = 0.5f;

    // Offset from the pawn's attach point, in the attach component's space. A starting value of zero, tune in data.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FVector attachOffset = FVector::ZeroVector;

    FGameplayTag getEffectTag(E_WeatherType weatherType) const;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
```

**`Private/VFXFramework/DA_VFXWeatherParticles.cpp`**

```cpp
#include "VFXFramework/DA_VFXWeatherParticles.h"

#include "UObject/Class.h"
#include "VFXFramework/00Enums/E_VFXFramework.h"
#include "VFXFramework/DA_VFXEffectDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

FPrimaryAssetType UDA_VFXWeatherParticles::getPrimaryAssetType(){
    return FPrimaryAssetType(FName(TEXT("VFXWeatherParticles")));
}

FPrimaryAssetId UDA_VFXWeatherParticles::GetPrimaryAssetId() const{
    if(HasAnyFlags(RF_ClassDefaultObject)){
        return Super::GetPrimaryAssetId();
    }

    return FPrimaryAssetId(getPrimaryAssetType(), GetFName());
}

FGameplayTag UDA_VFXWeatherParticles::getEffectTag(E_WeatherType weatherType) const{
    const FGameplayTag* found = effectByWeather.Find(weatherType);
    return found != nullptr ? *found : FGameplayTag();
}

#if WITH_EDITOR
EDataValidationResult UDA_VFXWeatherParticles::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = CombineDataValidationResults(Super::IsDataValid(context), EDataValidationResult::Valid);

    // Weather effects are Persistent: one effect follows the player for the whole weather period.
    for(const TPair<E_WeatherType, FGameplayTag>& pair : effectByWeather){
        const FString weatherName = UEnum::GetValueAsString(pair.Key);

        if(!pair.Value.IsValid()){
            context.AddError(FText::FromString(FString::Printf(TEXT("effectByWeather: %s has an empty tag. Remove the entry for a weather type with no effect."), *weatherName)));
            result = EDataValidationResult::Invalid;
            continue;
        }

        const UDA_VFXEffectDefinition* definition = UDA_VFXEffectDefinition::findDefinitionInEditor(pair.Value);
        if(definition == nullptr){
            context.AddError(FText::FromString(FString::Printf(TEXT("effectByWeather: %s uses %s, which no DA_VFXEffect_* defines."), *weatherName, *pair.Value.ToString())));
            result = EDataValidationResult::Invalid;
        }else if(definition->lifetimeMode != E_EffectLifetimeMode::Persistent){
            context.AddError(FText::FromString(FString::Printf(TEXT("effectByWeather: %s uses %s, which must be Persistent."), *weatherName, *pair.Value.ToString())));
            result = EDataValidationResult::Invalid;
        }
    }

    // The bolt is Temporary: a one-shot.
    if(lightningEffectTag.IsValid()){
        const UDA_VFXEffectDefinition* definition = UDA_VFXEffectDefinition::findDefinitionInEditor(lightningEffectTag);
        if(definition == nullptr){
            context.AddError(FText::FromString(FString::Printf(TEXT("lightningEffectTag %s is not defined by any DA_VFXEffect_*."), *lightningEffectTag.ToString())));
            result = EDataValidationResult::Invalid;
        }else if(definition->lifetimeMode != E_EffectLifetimeMode::Temporary){
            context.AddError(FText::FromString(FString::Printf(TEXT("lightningEffectTag %s must be Temporary."), *lightningEffectTag.ToString())));
            result = EDataValidationResult::Invalid;
        }
    }

    if(strengthParameter.IsNone() || shelterParameter.IsNone()){
        context.AddError(FText::FromString(TEXT("strengthParameter and shelterParameter must be set.")));
        result = EDataValidationResult::Invalid;
    }

    if(updateIntervalSeconds <= 0.0f){
        context.AddError(FText::FromString(TEXT("updateIntervalSeconds must be above 0.")));
        result = EDataValidationResult::Invalid;
    }

    if(!GetName().StartsWith(TEXT("DA_VFXWeatherParticles_"))){
        context.AddWarning(FText::FromString(TEXT("The asset name should start with DA_VFXWeatherParticles_.")));
    }

    return result;
}
#endif
```

### 17c. The presenter

**`Public/VFXFramework/VFXWeatherPresenter.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "VFXFramework/01Structs/S_VFXFramework.h"
#include "VFXWeatherPresenter.generated.h"

class APawn;
class UDA_VFXWeatherParticles;
class UWeatherSubsystem;
struct FS_LightningFlashMessage;
struct FS_WeatherChangedMessage;

UCLASS()
class THEAWAKEN_API UVFXWeatherPresenter : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

private:
    void loadParticles();
    void onWeatherChanged(FGameplayTag channel, const FS_WeatherChangedMessage& changed);
    void onLightningFlash(FGameplayTag channel, const FS_LightningFlashMessage& flash);
    void refreshForWeather();
    void updateEffect();
    float readStrength(UWeatherSubsystem& weather) const;
    float readLocalShelter(const APawn* pawn) const;

    UPROPERTY(Transient)
    TObjectPtr<UDA_VFXWeatherParticles> particles;

    TSharedPtr<FStreamableHandle> particlesHandle;
    FS_EffectHandle weatherHandle;
    FGameplayTag currentEffectTag;
    FTimerHandle updateTimer;
    FGameplayMessageListenerHandle weatherListener;
    FGameplayMessageListenerHandle lightningListener;
};
```

**`Private/VFXFramework/VFXWeatherPresenter.cpp`**

```cpp
#include "VFXFramework/VFXWeatherPresenter.h"

#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/DA_VFXWeatherParticles.h"
#include "VFXFramework/VFXLog.h"
#include "VFXFramework/VFXSubsystem.h"

#include "WeatherFramework/00Enums/E_WeatherFramework.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "WeatherFramework/02Tags/T_WeatherFramework.h"
#include "WeatherFramework/ShelterComponent.h"
#include "WeatherFramework/WeatherSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"

bool UVFXWeatherPresenter::ShouldCreateSubsystem(UObject* outer) const{
    if(!Super::ShouldCreateSubsystem(outer)){
        return false;
    }

    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld() && world->GetNetMode() != NM_DedicatedServer;
}

void UVFXWeatherPresenter::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);

    collection.InitializeDependency<UVFXSubsystem>();
    collection.InitializeDependency<UWeatherSubsystem>();

    loadParticles();
    if(particles == nullptr){
        UE_LOG(LogAwakenVFX, Warning, TEXT("No VFXWeatherParticles asset found. Weather effects and lightning are off. Register the VFXWeatherParticles asset type (Step 17d)."));
        return;
    }

    // Weather.Changed is raised on every machine from the replicated weather state (Doc B14),
    // so a player who joins later receives the current weather too.
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(this);
    weatherListener = messages.RegisterListener(T_Weather_Changed.GetTag(), this, &UVFXWeatherPresenter::onWeatherChanged);
    lightningListener = messages.RegisterListener(T_Environment_LightningFlash.GetTag(), this, &UVFXWeatherPresenter::onLightningFlash);

    // The weather may already be known when this world starts.
    refreshForWeather();
}

void UVFXWeatherPresenter::Deinitialize(){
    weatherListener.Unregister();
    lightningListener.Unregister();

    UWorld* world = GetWorld();
    if(world != nullptr){
        world->GetTimerManager().ClearTimer(updateTimer);

        UVFXSubsystem* vfx = world->GetSubsystem<UVFXSubsystem>();
        if(vfx != nullptr){
            vfx->destroyAllForSource(T_VFX_Source_Weather, this);
        }
    }

    particlesHandle.Reset();

    Super::Deinitialize();
}

void UVFXWeatherPresenter::loadParticles(){
    if(!UAssetManager::IsInitialized()){
        return;
    }

    UAssetManager& manager = UAssetManager::Get();

    TArray<FPrimaryAssetId> assetIds;
    manager.GetPrimaryAssetIdList(UDA_VFXWeatherParticles::getPrimaryAssetType(), assetIds);
    if(assetIds.Num() == 0){
        return;
    }

    if(assetIds.Num() > 1){
        UE_LOG(LogAwakenVFX, Warning, TEXT("More than one VFXWeatherParticles asset exists. Using %s."), *assetIds[0].PrimaryAssetName.ToString());
    }

    particlesHandle = manager.LoadPrimaryAsset(assetIds[0]);
    if(particlesHandle.IsValid()){
        particlesHandle->WaitUntilComplete();
    }

    particles = manager.GetPrimaryAssetObject<UDA_VFXWeatherParticles>(assetIds[0]);
}

void UVFXWeatherPresenter::onWeatherChanged(FGameplayTag channel, const FS_WeatherChangedMessage& changed){
    // The payload is not needed: the current weather is read from the Weather subsystem.
    refreshForWeather();
}

void UVFXWeatherPresenter::refreshForWeather(){
    UWorld* world = GetWorld();
    if(world == nullptr || particles == nullptr){
        return;
    }

    UVFXSubsystem* vfx = world->GetSubsystem<UVFXSubsystem>();
    UWeatherSubsystem* weather = world->GetSubsystem<UWeatherSubsystem>();
    if(vfx == nullptr || weather == nullptr){
        return;
    }

    const FGameplayTag newEffectTag = particles->getEffectTag(weather->getCurrentWeather());

    // The same effect is already playing (a new weather period of the same kind): keep it.
    // Restarting it would double the density while the old one fades out.
    if(newEffectTag.IsValid() && newEffectTag == currentEffectTag && vfx->isEffectActive(weatherHandle)){
        return;
    }

    // Remove only the weather effect this presenter started (owner = this).
    vfx->destroyAllForSource(T_VFX_Source_Weather, this);
    weatherHandle = FS_EffectHandle();
    currentEffectTag = newEffectTag;

    if(!currentEffectTag.IsValid()){
        // Clear sky: nothing to play, so the timer is not needed.
        world->GetTimerManager().ClearTimer(updateTimer);
        return;
    }

    world->GetTimerManager().SetTimer(updateTimer, this, &UVFXWeatherPresenter::updateEffect, particles->updateIntervalSeconds, true);
    updateEffect();
}

void UVFXWeatherPresenter::updateEffect(){
    UWorld* world = GetWorld();
    if(world == nullptr || particles == nullptr || !currentEffectTag.IsValid()){
        return;
    }

    UVFXSubsystem* vfx = world->GetSubsystem<UVFXSubsystem>();
    UWeatherSubsystem* weather = world->GetSubsystem<UWeatherSubsystem>();
    APawn* pawn = UGameplayStatics::GetPlayerPawn(world, 0);
    if(vfx == nullptr || weather == nullptr || pawn == nullptr){
        return;
    }

    // Starts the effect, or starts it again on a new pawn after a respawn or a stream-in.
    if(!vfx->isEffectActive(weatherHandle)){
        weatherHandle = vfx->requestEffect(currentEffectTag, FTransform(particles->attachOffset), pawn, NAME_None, T_VFX_Source_Weather, this);
        if(!weatherHandle.isValid()){
            return;
        }
    }

    vfx->setEffectFloat(weatherHandle, particles->strengthParameter, readStrength(*weather));
    vfx->setEffectFloat(weatherHandle, particles->shelterParameter, readLocalShelter(pawn));
}

void UVFXWeatherPresenter::onLightningFlash(FGameplayTag channel, const FS_LightningFlashMessage& flash){
    UWorld* world = GetWorld();
    if(world == nullptr || particles == nullptr || !particles->lightningEffectTag.IsValid()){
        return;
    }

    UVFXSubsystem* vfx = world->GetSubsystem<UVFXSubsystem>();
    APawn* pawn = UGameplayStatics::GetPlayerPawn(world, 0);
    if(vfx == nullptr || pawn == nullptr){
        return;
    }

    // The bolt is a one-shot at the direction and distance of the flash, local and not synchronised.
    // The distance is in centimetres (Unreal units).
    // ADAPT: confirm the field names direction and distance of FS_LightningFlashMessage.
    const FVector location = pawn->GetActorLocation() + flash.direction.GetSafeNormal() * flash.distance;
    vfx->requestEffect(particles->lightningEffectTag, FTransform(location), nullptr, NAME_None, T_VFX_Source_Weather, nullptr);
}

float UVFXWeatherPresenter::readStrength(UWeatherSubsystem& weather) const{
    // Rain and storm use the rain strength. Snow and blizzard use the snow strength (0 to 100, Doc B14 3.7).
    switch(weather.getCurrentWeather()){
        case E_WeatherType::Rain:
        case E_WeatherType::Storm:
            return weather.getRainStrength();
        case E_WeatherType::Snow:
        case E_WeatherType::Blizzard:
            return weather.getSnowStrength();
        default:
            return 0.0f;
    }
}

float UVFXWeatherPresenter::readLocalShelter(const APawn* pawn) const{
    // The local player's own shelter value, 0 to 1 (Doc B14 3.7). It is replicated to its owner only,
    // and the local pawn is that owner. The host reads its computed value.
    const UShelterComponent* shelter = pawn != nullptr ? pawn->FindComponentByClass<UShelterComponent>() : nullptr;
    return shelter != nullptr ? shelter->getShelterState().shelterValue : 0.0f;
}
```

### 17d. Register the weather asset type and make the asset

Add a second entry in *Project Settings > Game > Asset Manager > Primary Asset Types to Scan*:

| Field | Value |
| --- | --- |
| Primary Asset Type | `VFXWeatherParticles` |
| Asset Base Class | `DA_VFXWeatherParticles` |
| Directories | `/Game/VFX/Weather` |
| Rules > Cook Rule | Always Cook |

Create **one** asset in `/Game/VFX/Weather/`: *Add > Data > Data Asset > DA_VFXWeatherParticles*, name `DA_VFXWeatherParticles_Default`. Fill `effectByWeather` (one **Persistent** effect tag per weather type that has particles) and `lightningEffectTag` (a **Temporary** effect). The data check refuses a tag that no `DA_VFXEffect_*` defines, a weather effect that is not Persistent, and a bolt that is not Temporary. The effects themselves are content: author the Niagara systems (rules in 17a) and one `DA_VFXEffect_*` per effect, as in Step 12.

---

## Step 18. GameplayCue notifies (ability effects)

**Needs first:** Doc R04 Ability & Action (GAS). Abilities do not call VFX directly. The cue is the cosmetic path that already runs on every client (Doc02 19.2), and the cue calls `requestEffect`.

R04 uses two kinds of cue, so there are two classes. `GameplayAbilities` is already in your Build.cs.

| Cue kind | R04 abilities | Class | Effect lifetime |
| --- | --- | --- | --- |
| **Instant** (fires once) | Dodge | `UGCN_VFXEffect` (a static notify, `OnExecute`) | Temporary |
| **Held** (`K2_AddGameplayCue` with `holdsCue = true`: starts, stays, is removed) | Block, Reload, WeaponCharge | `AGCN_VFXHeldEffect` (an actor notify, `OnActive` and `OnRemove`) | Persistent |

A static notify only gets `OnExecute`. It would never play a held cue. The held class starts the effect in `OnActive`, owns it (itself as the owner), and removes it in `OnRemove`. `WhileActive` also starts it, so a client that becomes relevant while the cue is already active still gets the effect. The start is idempotent.

If your R04 code already has a cue base class, call `requestEffect` from it instead. The class names are suggestions.

### 18a. Instant cues

**`Public/VFXFramework/GCN_VFXEffect.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "GameplayTagContainer.h"
#include "GCN_VFXEffect.generated.h"

UCLASS()
class THEAWAKEN_API UGCN_VFXEffect : public UGameplayCueNotify_Static{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Effect"))
    FGameplayTag effectTag;

    // On: the effect attaches to the cue's target. Off: it plays where the cue happened.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    bool attachToTarget = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName socket;

    virtual bool OnExecute_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters) const override;
};
```

**`Private/VFXFramework/GCN_VFXEffect.cpp`**

```cpp
#include "VFXFramework/GCN_VFXEffect.h"

#include "Engine/World.h"
#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/VFXSubsystem.h"

bool UGCN_VFXEffect::OnExecute_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters) const{
    if(myTarget == nullptr){
        return false;
    }

    UWorld* world = myTarget->GetWorld();
    UVFXSubsystem* vfx = world != nullptr ? world->GetSubsystem<UVFXSubsystem>() : nullptr;
    if(vfx == nullptr){
        return false;
    }

    if(attachToTarget){
        vfx->requestEffect(effectTag, FTransform::Identity, myTarget, socket, T_VFX_Source_Ability, nullptr);
    }else{
        const FVector location = parameters.Location.IsNearlyZero() ? myTarget->GetActorLocation() : FVector(parameters.Location);
        vfx->requestEffect(effectTag, FTransform(location), nullptr, NAME_None, T_VFX_Source_Ability, nullptr);
    }

    return true;
}
```

Use it by making a Blueprint child of `GCN_VFXEffect` in your GameplayCue folder, giving it its `GameplayCue.*` tag, and setting `effectTag` to a **Temporary** effect.

### 18b. Held cues

**`Public/VFXFramework/GCN_VFXHeldEffect.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Actor.h"
#include "GameplayTagContainer.h"
#include "VFXFramework/01Structs/S_VFXFramework.h"
#include "GCN_VFXHeldEffect.generated.h"

UCLASS()
class THEAWAKEN_API AGCN_VFXHeldEffect : public AGameplayCueNotify_Actor{
    GENERATED_BODY()

public:
    // A Persistent effect.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Effect"))
    FGameplayTag effectTag;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName socket;

    virtual bool OnActive_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters) override;
    virtual bool WhileActive_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters) override;
    virtual bool OnRemove_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters) override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

private:
    void startEffect(AActor* myTarget);
    void stopEffect();

    FS_EffectHandle effectHandle;
};
```

**`Private/VFXFramework/GCN_VFXHeldEffect.cpp`**

```cpp
#include "VFXFramework/GCN_VFXHeldEffect.h"

#include "Engine/World.h"
#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/VFXSubsystem.h"

bool AGCN_VFXHeldEffect::OnActive_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters){
    startEffect(myTarget);
    return true;
}

bool AGCN_VFXHeldEffect::WhileActive_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters){
    // Also reached when this client becomes relevant while the cue is already active.
    startEffect(myTarget);
    return true;
}

bool AGCN_VFXHeldEffect::OnRemove_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters){
    stopEffect();
    return true;
}

void AGCN_VFXHeldEffect::EndPlay(const EEndPlayReason::Type endPlayReason){
    // A cue actor that is destroyed without OnRemove must not leave its effect behind.
    stopEffect();

    Super::EndPlay(endPlayReason);
}

void AGCN_VFXHeldEffect::startEffect(AActor* myTarget){
    if(myTarget == nullptr){
        return;
    }

    UWorld* world = myTarget->GetWorld();
    UVFXSubsystem* vfx = world != nullptr ? world->GetSubsystem<UVFXSubsystem>() : nullptr;
    if(vfx == nullptr){
        return;
    }

    // Idempotent: OnActive and WhileActive can both arrive.
    if(vfx->isEffectActive(effectHandle)){
        return;
    }

    // This cue actor is the owner, so removing the cue removes exactly this effect.
    effectHandle = vfx->requestEffect(effectTag, FTransform::Identity, myTarget, socket, T_VFX_Source_Ability, this);
}

void AGCN_VFXHeldEffect::stopEffect(){
    UWorld* world = GetWorld();
    UVFXSubsystem* vfx = world != nullptr ? world->GetSubsystem<UVFXSubsystem>() : nullptr;
    if(vfx != nullptr){
        vfx->destroyAllForSource(T_VFX_Source_Ability, this);
    }

    effectHandle = FS_EffectHandle();
}
```

Use it by making a Blueprint child of `AGCN_VFXHeldEffect` for each held cue (Block, Reload, WeaponCharge), giving it its `GameplayCue.*` tag, and setting `effectTag` to a **Persistent** effect. If the `OnActive_Implementation` signatures differ in your 5.8 build, send me the error.

---

## Step 19. Animation notify (footsteps, trails, impacts)

**Needs first:** Doc R07 animations. Every machine plays the notifies of every character it draws, so other players' notifies need no cosmetic event (Doc B21 A.6).

The effect attaches to the notify's owning actor (a character uses its mesh). For an effect on a different component (a weapon mesh), make that actor implement `BPI_VFXAttachProvider` (Step 7).

**`Public/VFXFramework/AnimNotify_VFX.h`**

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"
#include "AnimNotify_VFX.generated.h"

UCLASS()
class THEAWAKEN_API UAnimNotify_VFX : public UAnimNotify{
    GENERATED_BODY()

public:
    UAnimNotify_VFX();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Effect"))
    FGameplayTag effectTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Source"))
    FGameplayTag sourceTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX")
    FName socket;

    // Offset from the socket (or the actor root when there is no socket).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX")
    FVector locationOffset = FVector::ZeroVector;

    virtual void Notify(USkeletalMeshComponent* meshComponent, UAnimSequenceBase* animation, const FAnimNotifyEventReference& eventReference) override;
    virtual FString GetNotifyName_Implementation() const override;
};
```

**`Private/VFXFramework/AnimNotify_VFX.cpp`**

```cpp
#include "VFXFramework/AnimNotify_VFX.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/VFXSubsystem.h"

UAnimNotify_VFX::UAnimNotify_VFX(){
    sourceTag = T_VFX_Source_Animation;
}

void UAnimNotify_VFX::Notify(USkeletalMeshComponent* meshComponent, UAnimSequenceBase* animation, const FAnimNotifyEventReference& eventReference){
    Super::Notify(meshComponent, animation, eventReference);

    if(meshComponent == nullptr){
        return;
    }

    UWorld* world = meshComponent->GetWorld();
    UVFXSubsystem* vfx = world != nullptr ? world->GetSubsystem<UVFXSubsystem>() : nullptr;
    if(vfx == nullptr){
        // The animation editor preview has no VFX subsystem. Nothing to do.
        return;
    }

    // One-shot, no owner: it removes itself when it finishes.
    vfx->requestEffect(effectTag, FTransform(locationOffset), meshComponent->GetOwner(), socket, sourceTag, nullptr);
}

FString UAnimNotify_VFX::GetNotifyName_Implementation() const{
    return effectTag.IsValid() ? effectTag.ToString() : TEXT("VFX");
}
```

Add the notify to an animation in the animation editor: *Add Notify > AnimNotify VFX*, then set `effectTag` (and `socket`).

---

## Step 20. Test Part 2

| # | Setup | Do this | Expect |
| --- | --- | --- | --- |
| 1 | Step 16 built. A definition with a `cosmeticTriggers` entry for an event you can raise | *Play As Listen Server* with 2 players. Run `Awaken.Cosmetic.Fire <event tag>` (Doc B22) on the host | The effect plays on **both** windows, at the event location. A client far from the event (outside its radius) sees nothing, which is correct. |
| 2 | Same | Look at the log on the client | No `UnregisteredEffectTag` warning. If one appears, the trigger's `eventTag` and the raised tag differ. |
| 3 | Same, trigger with `attachToInstigator` on | Raise an event whose instigator is a loaded player or NPC | The effect follows the instigator. If the instigator is not loaded on a machine, the effect plays at the location there. |
| 4 | Step 17 built, `DA_VFXWeatherParticles_Default` filled for rain | `Awaken.Weather.Set rain 60`, then `Awaken.Weather.Set clear 0` | Rain particles follow the player. Clear removes them. The timer stops (`Awaken.VFX.Stats` shows 0 running). |
| 5 | Same | Run `Awaken.Weather.Set rain 60` again while it rains, or let one rain period roll into the next | The rain does **not** get denser for a moment. The running effect is kept. |
| 6 | Same, 2 players | Join the second player while it rains | The joining player sees rain without anything being pressed (the join gets `Weather.Changed`). |
| 7 | Same | Kill and respawn the player while it rains | The rain effect returns on the new pawn within one timer interval. |
| 8 | Same, a shelter in the level | Walk under the shelter | The `Shelter` value reaches the Niagara system and the rain reacts (the value is no longer stuck at 0). |
| 9 | Lightning effect set, bolt Niagara system without a small cull distance (17a) | `Awaken.Environment.Lightning` | A bolt appears at the flash direction. If none appears, run `Log LogAwakenVFX Verbose` and repeat: `was not spawned (culled)` means the cull distance is too small. |
| 10 | Step 15 pattern in one fire actor | Light it on the host. Join a client **after** it is lit. Unlight it | The client sees flames at join (state callback), and they stop on unlight. No double fire. |
| 11 | Step 18a, Dodge cue | Dodge | The effect plays on every client, not only the owner. |
| 12 | Step 18b, Block (or Reload, WeaponCharge) cue | Hold Block, then release | The effect plays while held, on every client, and is gone on release. Holding again plays it again. |
| 13 | Step 19 notify | Play an animation with the notify | The effect plays at the socket on every machine that draws that character. |
| 14 | Step 11 built | `Awaken.VFX.SelfTest VFX.Effect.Test.Loop` | Ten `PASS` lines, including the two attached-effect checks. |

---

# Appendix A — Who reaches VFX and how

Delivery comes from the owning doc (Doc02 19.2). **Server only** messages are never listened to by VFX.

| Caller | Message or event | Delivery | How VFX is reached | Source tag |
| --- | --- | --- | --- | --- |
| Combat (R03) | Hit, blood, death, weapon broke | Host raises `Cosmetic.Event.Combat.*` | Cosmetic trigger (Step 16) | `VFX.Source.Combat` |
| Ability (R04) | GameplayCue. Instant (Dodge) and held (Block, Reload, WeaponCharge). | Cue runs on every client | `UGCN_VFXEffect` for instant cues, `AGCN_VFXHeldEffect` for held cues (Step 18) | `VFX.Source.Ability` |
| Animation (R07) | Notifies: footsteps, trails, impacts | Local on every machine | `UAnimNotify_VFX` (Step 19) | `VFX.Source.Animation` |
| Building (B01) | `Building.Piece.Placed`, `Collapsed`, `Blueprint.Completed` | The one-shot needs the cosmetic channel: `Cosmetic.Event.Building.*` | Cosmetic trigger | `VFX.Source.Building` |
| Building (B01) | `Building.Light.Lit` / `Extinguished` | State of a placed piece | **Persistent pattern** (Step 15) | `VFX.Source.Building` |
| Equipment (R05) | `Equipment.ArmorBroken` | Server only; needs the cosmetic channel | `Cosmetic.Event.Combat.ArmorBroken` trigger | `VFX.Source.Items` |
| Carry (B07) | `Carry.Ended` (drop, throw) | Local on every machine | A small listener in the Carry code, or `Cosmetic.Event.Carry.Dropped` trigger | `VFX.Source.Items` |
| Harvest (B08) | `Harvest.CorpseSpawned` | Needs the cosmetic channel | Cosmetic trigger (confirm the event tag in B21 or B08) | `VFX.Source.Items` |
| Transport (B09) | `Transport.PacketSent` / `PacketArrived` | Server only; needs the cosmetic channel | `Cosmetic.Event.Building.PacketSent` trigger | `VFX.Source.Items` |
| Processing (B10) | `Processing.JobStarted` | Local on every machine | **Persistent pattern** on the station (working effect) | `VFX.Source.Items` |
| Interaction (B11, B18) | `Interaction.ToggleStateChanged` (fire lit) | Local on every machine | **Persistent pattern** on the fire | `VFX.Source.Items` |
| Crafting (R02) | `Crafting.ItemCrafted` | Local to the crafter; others through the cosmetic channel | `Cosmetic.Event.Craft.Finished` trigger | `VFX.Source.Items` |
| AI (B12) | `AI.Phase.Changed`, special abilities | Server only; needs the cosmetic channel | Cosmetic trigger (confirm the event tag in B12 or B21) | `VFX.Source.AI` |
| Checkpoint (B02) | Vibe scenes | Scene player (R17) | The scene's own sequence plays VFX. Nothing here. | `VFX.Source.Checkpoint` |
| Weather (B14) | `Weather.Changed` | Local on every machine | `UVFXWeatherPresenter` (Step 17) | `VFX.Source.Weather` |
| Environment (B21) | `Environment.LightningFlash` | Local on every machine | `UVFXWeatherPresenter` (Step 17) | `VFX.Source.Weather` |
| Cosmetic channel (B21) | `Cosmetic.Received` | Local on every machine | `UVFXCosmeticBridge` (Step 16) | Per trigger |

**A local-message listener for a caller** (for example Carry), when it is not worth a cosmetic trigger, is a few lines inside the caller's own code: register for the message, build a transform from the payload, call `requestEffect` with a `VFX.Source.*` tag. The effect tag stays data.

---

# Appendix B — Choices this guide made that R15 does not state

R15 leaves these open or contradicts itself. Doc00 2.6 says: do not pick silently. Each is **PROPOSED** and needs an entry in `TheAwaken_UnresolvedItemsIndex.md` in the same pass.

| # | Gap in R15 | What this guide did | Why |
| --- | --- | --- | --- |
| 1 | 3.1 says cleanup takes the source tag **and the owner**, but the `RequestEffect` signature in section 4 has no owner | Added a trailing optional `owner` parameter to `requestEffect` and `spawnEffect` | The owner cannot be recorded any other way. Cleanup cannot match it otherwise. |
| 2 | 3.1: "cleanup by tag alone" for world unload and dev tools, no function named | Added `destroyAllForSourceTag(sourceTag, immediate)`. `destroyAllForSource(tag, nullptr)` means "effects with no owner", never "all". | So no gameplay code can wipe another framework's effects by accident |
| 3 | Section 4 lists both `RequestEffect` and `SpawnEffect`, not how they differ | `requestEffect` = tag lookup + `spawnEffect`. `spawnEffect` takes a definition. | The two names then have two jobs |
| 4 | Doc02 section 6 wants a reason tag for a refusal, but `RequestEffect` returns a handle | `FS_EffectHandle` carries `failReason`; the same tag is logged at Warning | No signature change |
| 5 | `DestroyEffect` has no stated style | Graceful by default (particles fade). `immediate` cuts at once. | A fire that vanishes in one frame looks wrong |
| 6 | Attach, detach, destroy on a dead handle | Silent no-op | A missing effect is cosmetic (Doc B21 A.1). The `FailReason` set has three entries and none fits. |
| 7 | Magnitude (B21), rain strength and shelter (R15 3.4) must reach Niagara | Added `setEffectFloat` and `setEffectVector` | Niagara user parameters are the only door |
| 8 | Section 4 lists six definition fields | Added `cosmeticTriggers` and `magnitudeParameter` | Lets a new effect for an existing event be data only (Doc00 2.3). The data check rejects Persistent plus triggers. |
| 9 | Which effect plays for which weather is not placed anywhere (R15 8, "content") | `DA_VFXWeatherParticles` (named so it is not confused with B21's `DA_WeatherPresentation`), one Primary Data Asset with the effect per weather type, the bolt, the parameter names, the update interval and `attachOffset`. It has its own data check. A timer runs only while a weather effect is active. | The effect list is content, so it cannot sit in code. The shelter value changes about once per second. |
| 10 | Weather strength scale for Niagara | Passed raw, 0 to 100 (the B14 number) | No number invented. The Niagara system divides by 100 if it wants 0 to 1. |
| 11 | 3.4 says persistent effects are asked from "the owning framework's state callback"; R15 8 says the class each framework uses is for implementation | Step 15 is a pattern each owner copies. No shared helper class. | Smallest design that follows 3.4 |
| 12 | R15 3.4 calls the shelter query `GetLocalShelter()`. B14 and B21-IG-5 call it `getShelterState()` on `UShelterComponent`. | Step 17 reads `UShelterComponent::getShelterState().shelterValue` | B14 is the owner of the value |
| 13 | R15 9 puts all `VFX.*` tags in the ini. Doc02 20.2 gives code-named tags a `T_` variable. | Source and FailReason tags are native; Effect and Category tags are ini only | A tag must not be declared in both places |
| 14 | The Niagara system loads when? | Synchronously on first use of each effect | Loading bundles are still open (Doc02 19.8) |
| 15 | Pooling | None | A pooled component can be reused by another request, and an old handle would point at the wrong effect. R15 8 says scalability is not designed. |
| 16 | Source tag for cosmetic-driven effects | Written per trigger in the definition | The event root does not map one to one onto the nine sources (for example `Cosmetic.Event.Interaction.*` serves several) |
| 17 | R15 does not say what ends an attached effect when its target is destroyed | An attached effect is removed when the actor it is attached to ends play, whoever started it. This covers `attachEffect` too. | An effect attached later is not owned by the target actor, so it would otherwise float on as a leak. The self-test checks it. |
| 18 | R04 has instant cues (Dodge) and held cues (Block, Reload, WeaponCharge). R15 says only "the GameplayCue calls RequestEffect". | Two cue classes: `UGCN_VFXEffect` (instant) and `AGCN_VFXHeldEffect` (held, owns its effect) | A static notify never sees a held cue's `OnActive` and `OnRemove` |
| 19 | A weather period of the same kind restarts the particles? | No: if the tag is unchanged and the effect is active, it is kept | A restart would double the density while the old effect fades |

---

# Appendix C — Still open in R15 (not built, on purpose)

- **Effect budget and scalability.** Only the inert hook exists (`budgetGroup`, `wouldExceedBudget`, `VFX.FailReason.EffectBudgetExceeded`). If a budget is ever set: a request that would exceed it fails with `EffectBudgetExceeded`, running effects are not removed, the owner may ask again from its state callback, and no numbers are added (Index A112, S7-F28). **KNOWN-OPEN.**
- **Graphics option for effect quality** and who owns that setting (Doc B17).
- **The list of effects and how they look.** Content.
- **The exact class each framework uses to call `requestEffect`.** Confirmed per framework as it is wired. Appendix A is the starting list.
- **All `VFX.*` tag names are PROPOSED** (the source list itself was designer-accepted, Index A87, item 17).

---

# Appendix D — Doc02 20.7 checklist

- [x] No PascalCase variable or function declared by the project, no `b` prefix on any boolean (`isLit`, `immediate`, `hasOwner`, `attachToInstigator`, `attachToTarget`, `autoDestroy`)
- [x] Enum `E_EffectLifetimeMode`, structs `FS_EffectHandle`, `FS_VFXCosmeticTrigger`, `FS_ActiveEffect`, interface `UBPI_VFXAttachProvider` / `IBPI_VFXAttachProvider`, tag variables `T_VFX_...`
- [x] Enum values PascalCase (`Temporary`, `Persistent`). Tag strings unchanged.
- [x] Files laid out as 00Enums, 01Structs, 02Tags, 03Interfaces and 04Delegates, one file per category. `D_VFXFramework.h` is an empty placeholder because no delegate type exists.
- [x] Every block: `){` on one line, `}` alone on its line, `}else{` joined, braces always present
- [x] Engine-forced names used as exceptions (20.5): `ShouldCreateSubsystem`, `Initialize`, `Deinitialize`, `GetPrimaryAssetId`, `IsDataValid`, `OnExecute_Implementation`, `OnActive_Implementation`, `WhileActive_Implementation`, `OnRemove_Implementation`, `EndPlay`, `Notify`, `GetNotifyName_Implementation`, `Execute_getVFXAttachComponent`, `Execute_getVFXAttachSocket`, `OnRep_isLit`, and engine calls and macros

Not covered by 20.7 but worth checking: the replicated `isLit` in Step 15 also needs `GetLifetimeReplicatedProps` in your owning actor, with the replication condition its framework already uses.

---

# Appendix E — Every file

**Part 1** (eleven of these already exist as empty stubs; the three marked *new* do not)

```
Public/VFXFramework/00Enums/E_VFXFramework.h
Public/VFXFramework/01Structs/S_VFXFramework.h
Public/VFXFramework/02Tags/T_VFXFramework.h
Public/VFXFramework/03Interfaces/BPI_VFXAttachProvider.h
Public/VFXFramework/04Delegates/D_VFXFramework.h
Public/VFXFramework/DA_VFXEffectDefinition.h
Public/VFXFramework/BFL_VFXDatabase.h
Public/VFXFramework/VFXSubsystem.h
Public/VFXFramework/VFXLog.h                              (new)
Private/VFXFramework/02Tags/T_VFXFramework.cpp
Private/VFXFramework/DA_VFXEffectDefinition.cpp
Private/VFXFramework/BFL_VFXDatabase.cpp
Private/VFXFramework/VFXSubsystem.cpp
Private/VFXFramework/VFXLog.cpp                           (new)
Private/VFXFramework/VFXDevCommands.cpp                   (new)
Config/DefaultGameplayTags.ini          (Test tags; real VFX.Effect.* and VFX.Category.* leaves)
Config/DefaultGame.ini                  (Asset Manager entry, or set in Project Settings)
Content/VFX/Effects/DA_VFXEffect_*      (one per authored effect)
```

**Part 2**

```
Public/VFXFramework/VFXCosmeticBridge.h              Private/VFXFramework/VFXCosmeticBridge.cpp
Public/VFXFramework/DA_VFXWeatherParticles.h         Private/VFXFramework/DA_VFXWeatherParticles.cpp
Public/VFXFramework/VFXWeatherPresenter.h            Private/VFXFramework/VFXWeatherPresenter.cpp
Public/VFXFramework/GCN_VFXEffect.h                  Private/VFXFramework/GCN_VFXEffect.cpp
Public/VFXFramework/GCN_VFXHeldEffect.h              Private/VFXFramework/GCN_VFXHeldEffect.cpp
Public/VFXFramework/AnimNotify_VFX.h                 Private/VFXFramework/AnimNotify_VFX.cpp
Content/VFX/Weather/DA_VFXWeatherParticles_Default
```

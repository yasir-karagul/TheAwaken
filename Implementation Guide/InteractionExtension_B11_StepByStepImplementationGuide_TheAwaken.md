# The Awaken: Implementation Guide for the Interaction Framework Extension (Doc B11)

Target: Unreal Engine 5.8. Written against TheAwaken.zip (the code) and Framework\_v12.zip (the specs: B11, B18, Doc02 and the neighbours). Code follows Doc02 section 20. Anything marked **PROPOSED** is a suggestion of this guide, not a designer decision, and is listed again in the last step so it can be logged in the Index.

## 1. Where the project stands today

I read the Extension folder, the whole Interaction Core and every file that touches them. This is what exists.

| Piece | State | Evidence |
| --- | --- | --- |
| Tags (15 type tags, 4 messages) | **Done** | `T_InteractionFrameworkExtension.h/.cpp` declare Door, Window, Fence, Furniture, Container, FireSource, Machine, Generator, WorldObject, Throwable, Placeable, Escape, Revive, Climb, Rope and the messages HoldToActivateCompleted, ToggleStateChanged, GrabBegun, GrabEnded |
| `IBPI_InteractableHoldToActivate` | **Done and in use** | Used by `UInteractionComponent::beginHold/finishHold`, `ASavePoint`, `ATestHold` |
| `IBPI_InteractableToggle` | **Empty file (0 bytes)** | `Public/InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h` |
| `IBPI_InteractableGrabbable` | **Empty file (0 bytes)** | same folder |
| Grab branch of `runInteraction` | **Stub** | `InteractionComponent.cpp` logs "IBPI\_InteractableGrabbable is not built yet (Doc B11 pass)" |
| Extension enums and structs | **Missing** | no `00Enums` or `01Structs` folder under `InteractionFrameworkExtension` |
| Objects that implement the interfaces | **Only `ASavePoint`** | `BuildingPieceActor.h`, `HarvestableCorpseActor.h` and `ProcessingComponent.h` are empty files, so doors, windows, fences, furniture, fire sources and harvest do not exist yet |
| Things you can build on | **Ready** | the cosmetic channel (`UCosmeticEventSubsystem`, with `T_Cosmetic_Event_Interaction_Door/Grab/ToggleChanged` declared) and `UTimeSubsystem::requestSleepTimeSkip` / `cancelSleepWait` |

So B11's real remaining work is: the two empty interfaces, the Grab path inside the Core component, the messages and cosmetic events, and the tests. The concrete objects belong to the frameworks that own them (Building, Time and Survival, Harvest, Processing). This guide gives each of them its contract in Step 11.

**Two gaps found while reading**, both fixed in this guide:

- `getHoldDuration()` takes no instigator, but Fence cutting and Harvest need a duration that depends on the player's tool (B11 3.1 and 3.4, Index A103 S4-F38). Step 2.
- The Core's lock watch frees a lock when the player walks away but would leave a grab running. The grab must end in the same places a hold ends, except damage (section 14, question 2). Step 9.

The boundary of B11 is unchanged: climbing, swimming, diving and squeezing are not interactions (B11 3.5, Doc R07). Nothing here touches movement.

## 2. Files to create and change

The layout is the one of Doc02 20.3. Paths are under `Source/TheAwaken/`.

| Path | Action | Step |
| --- | --- | --- |
| `Public/InteractionFrameworkExtension/00Enums/E_InteractionFrameworkExtension.h` | NEW | 3 |
| `Public/InteractionFrameworkExtension/01Structs/S_InteractionFrameworkExtension.h` | NEW | 3 |
| `Public/InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h` and `Private/.../T_InteractionFrameworkExtension.cpp` | unchanged, verify | 1 |
| `Public/InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h` | FILL (empty today) | 4 |
| `Public/InteractionFrameworkExtension/03Interfaces/BPI_InteractableGrabbable.h` | FILL (empty today) | 5 |
| `Public/InteractionFrameworkExtension/03Interfaces/BPI_InteractableHoldToActivate.h` | CHANGE (instigator parameter) | 2 |
| `Public/InteractionFrameworkExtension/InteractionExtension.h` and `Private/.../InteractionExtension.cpp` | NEW (PROPOSED helper) | 6 |
| `Public/InteractionFrameworkExtension/InteractionGrabRules.h` and `Private/.../InteractionGrabRules.cpp` | NEW (pure rules, like `InteractionRules`) | 6 |
| `Public/InteractionFrameworkExtension/Testing/TestExtensionInteractables.h` and `Private/.../TestExtensionInteractables.cpp` | NEW, temporary | 7, 10 |
| `Public/InteractionCoreFramework/DA_InteractionSettings.h` and `Private/.../DA_InteractionSettings.cpp` | CHANGE (grab numbers, validation) | 8 |
| `Public/InteractionCoreFramework/InteractionComponent.h` and `Private/.../InteractionComponent.cpp` | CHANGE (grab path, `getHoldDuration` call) | 2, 9 |
| `Public/SaveFramework/SavePoint.h` and `Private/SaveFramework/SavePoint.cpp` | CHANGE (signature only) | 2 |
| `Private/InteractionCoreFramework/Testing/TestInteractables.h/.cpp` | CHANGE (`ATestHold` signature only) | 2 |
| `Private/InteractionFrameworkExtension/Tests/InteractionExtensionTest.cpp` | NEW | 12 |

`TheAwaken.Build.cs` needs no change: `GameplayMessageRuntime`, `NetCore`, `GameplayTags` and `EnhancedInput` are already listed.

Match the line endings of the neighbouring files (the existing sources use CRLF, some with a BOM), and switch format-on-save off for these files (Doc02 20.6).

## Step 1: Preflight

1. Build the project clean first. Every step below assumes a green build.
2. Open the editor's Gameplay Tag Manager and confirm `Interaction.Door` through `Interaction.Rope` and the four message tags are listed. They are native tags. **Do not add a `DefaultGameplayTags.ini`** (`T_InteractionCoreFramework.h` says so, and a second definition of the same C++ name will not link).
3. Tags that already exist elsewhere and must not be redeclared here: `T_Interaction_Save` (`T_SaveFramework`), `T_Player_State_Incapacitated`, `T_Carry_State_Active`.
4. B18 asks for a collision check on names. Search the project for `E_InteractionGrabEndReason`, `FS_InteractionToggleMessage`, `FS_InteractionGrabMessage`, `FS_ActiveGrab`, `FInteractionExtension`, `FInteractionGrabRules`. Today none exist.
5. Confirm the two interface files are empty (`wc -c` gives 0). If someone filled them since, stop and reconcile before continuing.

No new tag is needed for the work in this guide. Section 14 lists the three tags and reasons that other frameworks will need and that do not exist yet.

## Step 2: Give getHoldDuration an instigator (PROPOSED)

**Why.** B11 3.4 and Index A103 S4-F38 say harvesting and fence cutting run at full speed with a bladed tool and slower bare-handed. The duration therefore depends on who holds. The built signature is `float getHoldDuration() const`, so the object cannot know the player's tool. Doing this now costs four call sites. It grows with every hold object added later.

**Change the interface** (`BPI_InteractableHoldToActivate.h`):

```cpp
    // Seconds. Data on the object or its owner's asset, never a constant in the Interaction framework.
    // The instigator is the player holding the key: a harvest or a fence cut reads the equipped tool from it. Read once, when the hold starts.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    float getHoldDuration(AActor* instigator) const;
```

**Update the four places:**

1. `InteractionComponent.cpp`, `beginHold`:

```cpp
    const float duration = FMath::Max(IBPI_InteractableHoldToActivate::Execute_getHoldDuration(target, owner), 0.0f);
```

2. `SavePoint.h` and `SavePoint.cpp`:

```cpp
    virtual float getHoldDuration_Implementation(AActor* instigator) const override;
```

```cpp
float ASavePoint::getHoldDuration_Implementation(AActor* instigator) const{
    return UAwakenSaveSettings::get()->saveHoldSeconds;
}
```

3. `TestInteractables.h` and `.cpp`, `ATestHold`: the same parameter, body unchanged.

The duration is read once at the start. A player who swaps tools mid-hold keeps the end time that was set. This is safe because bare hands are always allowed, so `canActivate` at completion never fails for a tool reason. If a Blueprint implements this interface anywhere, recompile it and fix the node.

Also amend B11 3.4: `GetHoldDuration(Instigator)`.

## Step 3: Enums and structs

One file per category, holding every type of that category (Doc02 20.3).

`Public/InteractionFrameworkExtension/00Enums/E_InteractionFrameworkExtension.h`:

```cpp
// Public/InteractionFrameworkExtension/00Enums/E_InteractionFrameworkExtension.h
// Doc B11 3.3. Content grows through tags, not enum values (Doc02 20).
#pragma once

#include "CoreMinimal.h"
#include "E_InteractionFrameworkExtension.generated.h"

// Why a grab ended. Mirrors the hold reasons of Doc B18 3.8 where they apply. Never saved.
// Destroyed means the target is destroyed or collapsing (Doc B01 3.6): the component does NOT call endGrab on it.
// It is not the FailReason tag Interaction.FailReason.InUse, which refuses a request on an object another player holds.
UENUM(BlueprintType)
enum class E_InteractionGrabEndReason : uint8{
    Released UMETA(DisplayName = "Released"),
    OutOfRange UMETA(DisplayName = "Out Of Range"),
    NoLineOfSight UMETA(DisplayName = "No Line Of Sight"),
    Downed UMETA(DisplayName = "Downed"),
    Destroyed UMETA(DisplayName = "Destroyed"),
    Scene UMETA(DisplayName = "Scene"),
    Disconnected UMETA(DisplayName = "Disconnected")
};
```

There is no toggle enum: a toggle's state is a bool (see Step 4).

`Public/InteractionFrameworkExtension/01Structs/S_InteractionFrameworkExtension.h`:

```cpp
// Public/InteractionFrameworkExtension/01Structs/S_InteractionFrameworkExtension.h
// Doc B11 section 4. None of these are saved. Gameplay Messages are local to the machine that sends them (Doc02 19.2).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractionFrameworkExtension/00Enums/E_InteractionFrameworkExtension.h"
#include "S_InteractionFrameworkExtension.generated.h"

// Interaction.ToggleStateChanged. Delivery: local on every machine, raised from replicated state.
// B11 4 names ObjectID and NewState. object is added (PROPOSED) because the message is local, so the pointer is valid on the
// machine that receives it, and Audio, VFX and Animation need the actor to play at its location.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_InteractionToggleMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Interaction")
    TObjectPtr<AActor> object;

    // The stable id of Doc02 19.3 (a Building piece passes its PieceID). Empty when the object has none.
    UPROPERTY(BlueprintReadOnly, Category = "Interaction")
    FGuid objectId;

    // true = the active state: open, lit, on, broken.
    UPROPERTY(BlueprintReadOnly, Category = "Interaction")
    bool newState = false;
};

// Interaction.GrabBegun and Interaction.GrabEnded. Delivery: server only. endReason is only meaningful for GrabEnded.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_InteractionGrabMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Interaction")
    TObjectPtr<AActor> object;

    UPROPERTY(BlueprintReadOnly, Category = "Interaction")
    TObjectPtr<AActor> instigator;

    UPROPERTY(BlueprintReadOnly, Category = "Interaction")
    E_InteractionGrabEndReason endReason = E_InteractionGrabEndReason::Released;
};

// Runtime record of a player's grab (B18 3.7). One grab per player. Host only, never saved, never replicated.
USTRUCT()
struct FS_ActiveGrab{
    GENERATED_BODY()

    TWeakObjectPtr<AActor> target;
    FVector lastOffset = FVector::ZeroVector;   // where the held object was last allowed to be, as an offset from the host's eye (not a world position)
    double lastUpdateTime = 0.0;
};
```

## Step 4: IBPI\_InteractableToggle

B11 3.2: one shared interface for Doors, Windows, Fire Sources, Machines and Generators. A one-way object (Window) is a toggle whose request succeeds only once. It is not a different interface. B11 3.2 also names Fence as a one-way toggle; this guide makes Fence a Hold object instead, because its duration depends on the tool (Step 11, section 14 question 7).

Fill `Public/InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h`:

```cpp
// Public/InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h
// Doc B11 3.2. Door, Window, FireSource, Machine, Generator. A one-way object (Window) is a toggle whose request succeeds once.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GameplayTagContainer.h"
#include "BPI_InteractableToggle.generated.h"

UINTERFACE(BlueprintType)
class UBPI_InteractableToggle : public UInterface{
    GENERATED_BODY()
};

/**
 * Two-state objects. The Core never calls this interface: the object's own interact() calls requestToggle (Press kind, lock None).
 * Other systems call getCurrentState (Processing reads a lit fire, Weather reads warmth).
 */
class THEAWAKEN_API IBPI_InteractableToggle{
    GENERATED_BODY()
public:
    // Query. true = the active state: open, lit, on, broken. Reads replicated state, so it is valid on every machine.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    bool getCurrentState() const;

    // Command, server only. Flips the state and returns true. A refusal returns false with a reason tag in failReason (Doc02 6, never a bare
    // false): a one-way object that already changed, a fire with no fuel. State is applied last, after every check.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    bool requestToggle(AActor* instigator, FGameplayTag& failReason);
};
```

Rules for every implementer (Step 7 shows a full example):

- **One state, one owner.** A lit fire's `getCurrentState` must return the Building piece's own `isLit` field, never a second flag. B10 3.3 reads that same field directly.
- **Replicate the state with COND\_None** (Doc02 8: other players must see it), with a `ReplicatedUsing` notify.
- **Raise `Interaction.ToggleStateChanged` from the notify, and call the notify by hand on the host**, because Unreal does not run it on the machine that sets the value (B11 4: local on every machine).
- **Raise the cosmetic event on the host after the state is applied** (Step 6).
- The state is saved by the framework that owns the object (B18 section 8). Restoring from a save sets the state silently: no cosmetic event.
- `canInteract` should already refuse a one-way object that has changed, so the player gets no prompt. `requestToggle` repeats the check as the last guard.
- A toggle request carries no desired state. Two players pressing within one server frame toggle it twice. B18 3.7 accepts this for lock policy None.

## Step 5: IBPI\_InteractableGrabbable

B11 3.3 and Index A100: **the host simulates the grabbed object, the holding client predicts only the target position, authority is never handed to a client.** Furniture is a Building piece (Index A103 S4-F21), so a grab also updates the piece record and re-checks support when it ends.

Fill `Public/InteractionFrameworkExtension/03Interfaces/BPI_InteractableGrabbable.h`:

```cpp
// Public/InteractionFrameworkExtension/03Interfaces/BPI_InteractableGrabbable.h
// Doc B11 3.3 and Index A100. Furniture. The host simulates the object; a client only sends the target position of what it holds.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_InteractableGrabbable.generated.h"

UINTERFACE(BlueprintType)
class UBPI_InteractableGrabbable : public UInterface{
    GENERATED_BODY()
};

/**
 * Held-input, continuous manipulation. All three functions run on the server only, called by UInteractionComponent.
 * The object must return E_InteractionKind::Grab and E_InteractionLockPolicy::Exclusive and carry a UInteractionLockComponent (B18 3.7).
 */
class THEAWAKEN_API IBPI_InteractableGrabbable{
    GENERATED_BODY()
public:
    // The grab was accepted: all six checks passed and the Exclusive lock is taken. Start following updateGrabPosition.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    void beginGrab(AActor* instigator);

    // A target already validated by the host: inside reach of the host's eye and speed limited (Step 9). Move toward it. Never teleport.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    void updateGrabPosition(const FVector& newLocation);

    // The grab is over for any reason except Destroyed (the object is gone or collapsing). Stop, settle, write the record, re-check support.
    // The reason is on the message Interaction.GrabEnded, not here.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    void endGrab();
};
```

The `updateGrabPosition` and `endGrab` calls carry no instigator on purpose: the object is exclusive to one holder between `beginGrab` and `endGrab`, so it can remember who that is.

## Step 6: Shared helpers (PROPOSED)

Two small files. Neither is in B11's Files To Create, so log them in the Index.

**`FInteractionExtension`** holds the message and cosmetic calls that every Toggle and Grab object must make in exactly the same way. Written once, a door, a lamp and a bed cannot drift apart. It is static functions only: no state, no tick. Like FInteractionRules in the Core, FInteractionExtension and FInteractionGrabRules are plain static-function structs, not data structs, so they keep the F name without the FS\_ prefix of Doc02 20.2 (an exception, logged in section 14).

```cpp
// Public/InteractionFrameworkExtension/InteractionExtension.h
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "InteractionFrameworkExtension/00Enums/E_InteractionFrameworkExtension.h"

class AActor;

struct THEAWAKEN_API FInteractionExtension{
    // Local message Interaction.ToggleStateChanged. Call it from the OnRep of the replicated state, and on the host right after it sets the state.
    static void raiseToggleChanged(const AActor* object, const FGuid& objectId, bool newState);

    // Server only. The cosmetic event for the other players' view (B11 amendment A89). Raise it AFTER the state is applied.
    // eventTag: T_Cosmetic_Event_Interaction_Door for a door, T_Cosmetic_Event_Interaction_ToggleChanged for every other toggle.
    // magnitude is 1 for the active state and 0 for the other (PROPOSED convention: Audio and VFX read it).
    static void raiseToggleCosmetic(const AActor* object, AActor* instigator, const FGameplayTag& eventTag, bool newState);

    // Server only. Interaction.GrabBegun or Interaction.GrabEnded. Delivery is server only (B11 4).
    static void raiseGrabMessage(const UObject* worldContext, const FGameplayTag& channel, AActor* object, AActor* instigator, E_InteractionGrabEndReason endReason);

    // Server only. Cosmetic.Event.Interaction.Grab. magnitude 1 = began, 0 = ended (PROPOSED).
    static void raiseGrabCosmetic(const AActor* object, AActor* instigator, bool isBegin);
};
```

```cpp
// Private/InteractionFrameworkExtension/InteractionExtension.cpp
#include "InteractionFrameworkExtension/InteractionExtension.h"
#include "InteractionFrameworkExtension/01Structs/S_InteractionFrameworkExtension.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"

namespace{
    template<typename TPayload>
    void raiseMessage(const UObject* worldContext, const FGameplayTag& channel, const TPayload& payload){
        const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        UGameplayMessageSubsystem* messages = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
        if(messages == nullptr){
            return;
        }
        messages->BroadcastMessage(channel, payload);
    }

    void raiseCosmetic(const AActor* object, AActor* instigator, const FGameplayTag& eventTag, float magnitude){
        if(object == nullptr || !object->HasAuthority()){
            return;
        }
        UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(object);
        if(cosmetic == nullptr){
            return;
        }
        FS_CosmeticEvent event;
        event.eventTag = eventTag;
        event.location = object->GetActorLocation();
        event.instigator = UCosmeticEventSubsystem::makeInstigatorId(instigator);
        event.magnitude = magnitude;
        // The optional OwnerPlayer of Doc B21 A.3 is the VICTIM of an event, which a toggle or a grab does not have, so it stays empty (the player who pressed is inside the radius anyway).
        cosmetic->raiseCosmeticEvent(event, nullptr);
    }
}

void FInteractionExtension::raiseToggleChanged(const AActor* object, const FGuid& objectId, bool newState){
    FS_InteractionToggleMessage message;
    message.object = const_cast<AActor*>(object);
    message.objectId = objectId;
    message.newState = newState;
    raiseMessage(object, T_Interaction_ToggleStateChanged, message);
}

void FInteractionExtension::raiseToggleCosmetic(const AActor* object, AActor* instigator, const FGameplayTag& eventTag, bool newState){
    raiseCosmetic(object, instigator, eventTag, newState ? 1.0f : 0.0f);
}

void FInteractionExtension::raiseGrabMessage(const UObject* worldContext, const FGameplayTag& channel, AActor* object, AActor* instigator, E_InteractionGrabEndReason endReason){
    FS_InteractionGrabMessage message;
    message.object = object;
    message.instigator = instigator;
    message.endReason = endReason;
    raiseMessage(worldContext, channel, message);
}

void FInteractionExtension::raiseGrabCosmetic(const AActor* object, AActor* instigator, bool isBegin){
    raiseCosmetic(object, instigator, T_Cosmetic_Event_Interaction_Grab, isBegin ? 1.0f : 0.0f);
}
```

**`FInteractionGrabRules`** is the pure part of grab validation, with no world and no actors. It follows the pattern of `FInteractionRules`: the component calls it at runtime and the automation test (Step 12) calls the same functions. Both limits are inclusive (Doc02 19.9).

```cpp
// Public/InteractionFrameworkExtension/InteractionGrabRules.h
#pragma once

#include "CoreMinimal.h"

struct THEAWAKEN_API FInteractionGrabRules{
    // Doc02 19.6: a target must lie within maxReach of the host's eye. Beyond it the point is pulled back onto that distance.
    static FVector clampToReach(const FVector& eye, const FVector& point, float maxReach);

    // The target may move at most maxStep per update (maxGrabSpeed times the time since the last update): a client cannot teleport furniture. Step 9.3 applies it to the offset from the host's eye, so it limits how fast the held object moves relative to the player.
    static FVector limitStep(const FVector& from, const FVector& to, float maxStep);
};
```

```cpp
// Private/InteractionFrameworkExtension/InteractionGrabRules.cpp
#include "InteractionFrameworkExtension/InteractionGrabRules.h"

FVector FInteractionGrabRules::clampToReach(const FVector& eye, const FVector& point, float maxReach){
    const FVector offset = point - eye;
    const float length = static_cast<float>(offset.Size());
    if(length <= maxReach || length <= UE_KINDA_SMALL_NUMBER){
        return point;
    }
    return eye + offset * (maxReach / length);
}

FVector FInteractionGrabRules::limitStep(const FVector& from, const FVector& to, float maxStep){
    const FVector delta = to - from;
    const float length = static_cast<float>(delta.Size());
    if(length <= maxStep || length <= UE_KINDA_SMALL_NUMBER){
        return to;
    }
    return from + delta * (maxStep / length);
}
```

## Step 7: A Toggle object, end to end (reference implementer)

This is the pattern every real Toggle object follows: a Building door, a window, a fire, a machine. Building has not built its piece actor yet, so this temporary test actor proves the interface, the replication and the messages now. It reuses `ATestInteractableBase` from the Core's test file (visible cube, overlap box, the nine interface functions), which is why both test files are deleted together in Step 13.

`Public/InteractionFrameworkExtension/Testing/TestExtensionInteractables.h`:

```cpp
// Public/InteractionFrameworkExtension/Testing/TestExtensionInteractables.h (TEMPORARY, TEST ONLY)
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "InteractionCoreFramework/Testing/TestInteractables.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h"
#include "TestExtensionInteractables.generated.h"

// Press, lock None, replicated two-state object. Set toggleTag to Window and tick isOneWay to test the one-way pattern.
UCLASS(Blueprintable)
class THEAWAKEN_API ATestToggle : public ATestInteractableBase, public IBPI_InteractableToggle{
    GENERATED_BODY()
public:
    ATestToggle();
    // The parameter must be called OutLifetimeProps: the DOREPLIFETIME macros use that exact name (Doc02 20.5).
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // Door, Window, FireSource, Machine or Generator.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Test")
    FGameplayTag toggleTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Test")
    bool isOneWay = false;

    UPROPERTY(ReplicatedUsing = OnRep_isActive, BlueprintReadOnly, Category = "Test")
    bool isActive = false;

    UFUNCTION()
    void OnRep_isActive();

    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual void interact_Implementation(AActor* instigator) override;

    virtual bool getCurrentState_Implementation() const override;
    virtual bool requestToggle_Implementation(AActor* instigator, FGameplayTag& failReason) override;

private:
    void applyState(bool newState, AActor* instigator);
};
```

`Private/InteractionFrameworkExtension/Testing/TestExtensionInteractables.cpp`:

```cpp
// Private/InteractionFrameworkExtension/Testing/TestExtensionInteractables.cpp (TEMPORARY, TEST ONLY)
#include "InteractionFrameworkExtension/Testing/TestExtensionInteractables.h"
#include "InteractionFrameworkExtension/InteractionExtension.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "Net/UnrealNetwork.h"

// ---- Toggle ----

ATestToggle::ATestToggle(){
    toggleTag = T_Interaction_Door;
}

void ATestToggle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    // COND_None: every player must see the state, and a late joiner receives it (Doc02 8).
    DOREPLIFETIME(ATestToggle, isActive);
}

FGameplayTag ATestToggle::getInteractionTag_Implementation() const{
    return toggleTag.IsValid() ? toggleTag : T_Interaction_Door;
}

E_InteractionKind ATestToggle::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;
}

E_InteractionLockPolicy ATestToggle::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;
}

bool ATestToggle::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    if(!Super::canInteract_Implementation(instigator, failReason)){
        return false;
    }
    // A one-way object that has changed offers no prompt (B11 3.2).
    if(isOneWay && isActive){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    return true;
}

void ATestToggle::interact_Implementation(AActor* instigator){
    // The Core never calls the Toggle interface: the object's own interact does (Press kind).
    FGameplayTag failReason;
    if(!IBPI_InteractableToggle::Execute_requestToggle(this, instigator, failReason)){
        UE_LOG(LogAwakenInteraction, Log, TEXT("TEST %s refused toggle: %s"), *GetNameSafe(this), *failReason.ToString());
    }
}

bool ATestToggle::getCurrentState_Implementation() const{
    return isActive;
}

bool ATestToggle::requestToggle_Implementation(AActor* instigator, FGameplayTag& failReason){
    if(!HasAuthority() || (isOneWay && isActive)){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    // Every check is done: apply last (Doc02 6).
    applyState(!isActive, instigator);
    return true;
}

void ATestToggle::applyState(bool newState, AActor* instigator){
    isActive = newState;
    // Unreal does not run an OnRep on the machine that sets the value, so the host calls it by hand. Clients get it from replication.
    OnRep_isActive();
    const FGameplayTag cosmeticTag = getInteractionTag_Implementation() == T_Interaction_Door ? T_Cosmetic_Event_Interaction_Door : T_Cosmetic_Event_Interaction_ToggleChanged;
    FInteractionExtension::raiseToggleCosmetic(this, instigator, cosmeticTag, newState);
}

void ATestToggle::OnRep_isActive(){
    // Local message on every machine, raised from replicated state (B11 4). An empty id: this test actor has no stable id.
    FInteractionExtension::raiseToggleChanged(this, FGuid(), isActive);
}
```

Things to notice, because a real door repeats all of them:

- The state changes in exactly one function (`applyState`). Never write `isActive` from anywhere else.
- The cosmetic event is for the one-shot (the door creak heard from across the room). The replicated state and its message are for anything that must follow the state, including a late joiner (the fire crackle loop). Doc R09 chooses what plays from each.
- A late joiner gets `OnRep_isActive` on first replication only if the value differs from the default, which is consistent: nothing to announce when nothing changed.
- A real object also raises the noise through `getNoise` (a door, a generator, a lit fire, B18 3.9). The Core reads it and reports it after `interact` returns.

## Step 8: Grab settings (data, not code)

B18 section 10 says range and rates are data and are not chosen. The same holds for the grab numbers. They go in the asset the component already loads, `UDA_InteractionSettings`, so the component keeps one settings source (PROPOSED: log the new fields in the Index and amend B18).

Add to `DA_InteractionSettings.h`, after the `Interaction|Server` block:

```cpp
    // ---- Grab (Doc B11 3.3). TEST values: B11 does not choose them. ----

    // Seconds between the owning client's target updates while a grab runs. A timer, never a per-frame send (Doc02 5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction|Grab")
    float grabUpdateInterval = 0.05f;

    // Farthest a held object's target may be from the host's eye (centimetres). Keep it at or below interactionRange + rangeSlack,
    // or the lock watch ends the grab the moment the object is held far.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction|Grab")
    float maxGrabReach = 300.0f;

    // Nearest hold distance (centimetres), so a held object never sits inside the player.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction|Grab")
    float minGrabDistance = 80.0f;

    // Fastest the host lets a held object's target move relative to the player (centimetres per second). An anti-teleport cap, not a walking-speed limit: a walking player carries the target along. Camera turns use it up, so a very low value makes the object lag behind the aim.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction|Grab")
    float maxGrabSpeed = 300.0f;
```

Add to `IsDataValid` in `DA_InteractionSettings.cpp`, before `interactAction`'s check:

```cpp
    if(grabUpdateInterval <= 0.0f || maxGrabSpeed <= 0.0f){
        context.AddError(FText::FromString(TEXT("grabUpdateInterval and maxGrabSpeed must be greater than zero (a zero timer rate clears the timer).")));
        result = EDataValidationResult::Invalid;
    }
    if(minGrabDistance <= 0.0f || minGrabDistance > maxGrabReach){
        context.AddError(FText::FromString(TEXT("minGrabDistance must be greater than zero and not above maxGrabReach.")));
        result = EDataValidationResult::Invalid;
    }
    if(maxGrabReach > interactionRange + rangeSlack){
        context.AddError(FText::FromString(TEXT("maxGrabReach must not exceed interactionRange + rangeSlack: the lock watch would end every far grab at once.")));
        result = EDataValidationResult::Invalid;
    }
```

The last rule is the one that bites in practice. The watch checks the grabbed object against `interactionRange`, so a hold distance beyond range plus slack would cancel the grab on the first watch tick. Name the asset instance "TEST ONLY" until a grey-box pass picks real numbers, exactly as B18 requires for the other values. Before the first save, check the sum of interactionRange and rangeSlack in the existing asset: if it is below the TEST default of 300 for maxGrabReach, lower maxGrabReach to fit, or the asset fails this rule at once.

## Step 9: The Grab path in UInteractionComponent

B18 reserves the grab for this document, and the stub in `runInteraction` says so. The flow to build:

1. The player presses E on focused furniture. `serverRequestInteract` runs the six checks as for any interaction. A furniture tag is not in `allowedWhileCarrying`, so carrying something refuses the grab with `HandsFull`. Keep it out of that list.
2. The kind is Grab, so the host calls `beginGrab`: it takes the Exclusive lock, records the grab, calls the object's `beginGrab`, raises `Interaction.GrabBegun`, and tells the owning client.
3. While the key is held, the owning client sends the target position of the object on a timer. The host clamps it to reach and to speed, and calls the object's `updateGrabPosition`.
4. The grab ends on key release, out of range, lost line of sight, Downed or death, a scene start, a disconnect, or the object being destroyed. `endGrab` tells the object, frees the lock and raises `Interaction.GrabEnded`.

The grab must end in every place a hold ends, except damage (section 14, question 2). That is the fix for the second gap of section 1, and it is why Step 9.5 is a list of small edits to functions that already exist.

### 9.1 Header

Add to the includes of `InteractionComponent.h`:

```cpp
#include "Engine/NetSerialization.h"   // FVector_NetQuantize10. Verify the header against 5.8.
#include "InteractionFrameworkExtension/00Enums/E_InteractionFrameworkExtension.h"
#include "InteractionFrameworkExtension/01Structs/S_InteractionFrameworkExtension.h"
```

In the public section, after `clientHoldCompleted`:

```cpp
    // ---- Grabs (Doc B11 3.3, Index A100) ----

    // Server. Ends the player's grab: tells the object, frees the lock, raises Interaction.GrabEnded. No-op when nothing is grabbed.
    void endGrab(E_InteractionGrabEndReason reason);

    // Client to server, unreliable, every grabUpdateInterval while a grab runs: the TARGET position of the held object. The host validates
    // it (Doc02 19.6) and moves the object. Authority never moves to the client. A lost packet costs nothing: the next one replaces it.
    UFUNCTION(Server, Unreliable)
    void serverUpdateGrabTarget(FVector_NetQuantize10 targetLocation);

    UFUNCTION(Client, Reliable)
    void clientGrabStarted(AActor* target, float holdDistance);

    UFUNCTION(Client, Reliable)
    void clientGrabEnded(AActor* target, E_InteractionGrabEndReason reason);
```

In the private section:

```cpp
    // ---- Grabs (server) ----
    void beginGrab(AActor* target);
    void clearGrabState();
    bool hasGrab() const;

    // ---- Grabs (client) ----
    void sendGrabTarget();
```

And with the other state members:

```cpp
    // Host: one grab per player (B18 3.7).
    FS_ActiveGrab activeGrab;

    // Client: the grab the server told us about, and the distance in front of the eye the object is held at.
    TWeakObjectPtr<AActor> localGrabTarget;
    float localGrabDistance = 0.0f;
    FTimerHandle grabSendTimer;
```

### 9.2 The Grab case of runInteraction

Add three includes to `InteractionComponent.cpp`:

```cpp
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableGrabbable.h"
#include "InteractionFrameworkExtension/InteractionExtension.h"
#include "InteractionFrameworkExtension/InteractionGrabRules.h"
```

Replace the stub:

```cpp
        case E_InteractionKind::Grab:
            beginGrab(target);
            break;
```

### 9.3 Server functions

```cpp
// ---------------------------------------------------------------------------------------------------------------------------
// Grabs (Doc B11 3.3, Index A100). The host simulates the object; a client only sends the target position of what it holds.
// ---------------------------------------------------------------------------------------------------------------------------

bool UInteractionComponent::hasGrab() const{
    // IsExplicitlyNull is false for a target that was set and has since been destroyed, so a stale grab is still found and ended.
    return !activeGrab.target.IsExplicitlyNull();
}

void UInteractionComponent::beginGrab(AActor* target){
    UWorld* world = GetWorld();
    AActor* owner = GetOwner();
    if(world == nullptr || owner == nullptr){
        return;
    }
    if(!target->GetClass()->ImplementsInterface(UBPI_InteractableGrabbable::StaticClass())){
        UE_LOG(LogAwakenInteraction, Error, TEXT("%s is a Grab object but does not implement IBPI_InteractableGrabbable."), *GetNameSafe(target));
        clientInteractRefused(target, T_Interaction_FailReason_NotAllowedInState);
        return;
    }
    // B18 3.7: a grabbed object is Exclusive. Anything else would let two players pull one object.
    if(IBPI_Interactable::Execute_getLockPolicy(target) != E_InteractionLockPolicy::Exclusive){
        UE_LOG(LogAwakenInteraction, Error, TEXT("%s is a Grab object and must return an Exclusive lock policy (B18 3.7)."), *GetNameSafe(target));
        clientInteractRefused(target, T_Interaction_FailReason_NotAllowedInState);
        return;
    }
    // Read the noise before the object moves (PROPOSED: dragging furniture is loud, B18 3.9). Reported once the grab has begun.
    const FPendingNoise pendingNoise = capturePendingNoise(target);
    acquireLock(target);
    activeGrab.target = target;
    activeGrab.lastOffset = target->GetActorLocation() - getHostEyeLocation();
    activeGrab.lastUpdateTime = world->GetTimeSeconds();
    updateWatch();
    IBPI_InteractableGrabbable::Execute_beginGrab(target, owner);

    // The object is held where it is now, between the nearest and the farthest hold distance, in front of the eye. FVector::Dist is a double in UE5 and FMath::Clamp needs one type for all three arguments, hence the cast.
    const float holdDistance = FMath::Clamp(static_cast<float>(FVector::Dist(getHostEyeLocation(), target->GetActorLocation())), settings->minGrabDistance, settings->maxGrabReach);
    UE_LOG(LogAwakenInteraction, Log, TEXT("grab started: %s on %s (hold distance %.0f)"), *GetNameSafe(owner), *GetNameSafe(target), holdDistance);
    FInteractionExtension::raiseGrabMessage(this, T_Interaction_GrabBegun, target, owner, E_InteractionGrabEndReason::Released);
    FInteractionExtension::raiseGrabCosmetic(target, owner, true);
    reportNoise(pendingNoise);
    clientGrabStarted(target, holdDistance);
}

void UInteractionComponent::clearGrabState(){
    TWeakObjectPtr<AActor> grabTarget = activeGrab.target;
    activeGrab = FS_ActiveGrab();
    if(AActor* target = grabTarget.Get()){
        releaseLock(target);   // also updates the watch
    }else{
        lockedTargets.RemoveAll([](const TWeakObjectPtr<AActor>& entry){
            return !entry.IsValid();
        });
        updateWatch();
    }
}

void UInteractionComponent::endGrab(E_InteractionGrabEndReason reason){
    if(!hasGrab()){
        return;
    }
    AActor* target = activeGrab.target.Get();
    UE_LOG(LogAwakenInteraction, Log, TEXT("grab ended: %s on %s (reason %d)"), *GetNameSafe(GetOwner()), *GetNameSafe(target), static_cast<int32>(reason));
    // Destroyed means the target is destroyed or collapsing: it is not called. For every other reason the object settles and writes its
    // record while it is still Exclusive, and only then is the lock freed.
    if(target != nullptr && reason != E_InteractionGrabEndReason::Destroyed){
        IBPI_InteractableGrabbable::Execute_endGrab(target);
    }
    clearGrabState();
    FInteractionExtension::raiseGrabMessage(this, T_Interaction_GrabEnded, target, GetOwner(), reason);
    FInteractionExtension::raiseGrabCosmetic(target, GetOwner(), false);
    clientGrabEnded(target, reason);
}

void UInteractionComponent::serverUpdateGrabTarget_Implementation(FVector_NetQuantize10 targetLocation){
    UWorld* world = GetWorld();
    if(world == nullptr || !hasGrab() || !ensureSettings() || targetLocation.ContainsNaN()){
        return;
    }
    AActor* grabbed = activeGrab.target.Get();
    if(grabbed == nullptr){
        endGrab(E_InteractionGrabEndReason::Destroyed);
        return;
    }
    // Doc02 19.6: the target is checked against the HOST's eye, never the client's camera. A bad packet is pulled back, not obeyed,
    // and does not end the grab: the next packet replaces it.
    const double now = world->GetTimeSeconds();
    const float elapsed = static_cast<float>(FMath::Max(now - activeGrab.lastUpdateTime, 0.0));
    const FVector eye = getHostEyeLocation();
    const FVector reachable = FInteractionGrabRules::clampToReach(eye, FVector(targetLocation), settings->maxGrabReach);
    // The speed limit applies to the offset from the eye, not to the world position. The target is anchored to the player, so a player
    // who simply walks carries it along without using any of the limit. Limiting the world position would let the held object fall
    // behind a walking player until the lock watch ends the grab with OutOfRange.
    const FVector offset = FInteractionGrabRules::limitStep(activeGrab.lastOffset, reachable - eye, settings->maxGrabSpeed * elapsed);
    activeGrab.lastOffset = offset;
    activeGrab.lastUpdateTime = now;
    IBPI_InteractableGrabbable::Execute_updateGrabPosition(grabbed, eye + offset);
}
```

### 9.4 Client functions and input

The client sends the target from a timer at `grabUpdateInterval`, not from a tick (Doc02 5). The target is the aim origin plus the aim direction times the hold distance, read from the one aim of Doc B04 that the component already uses for focus.

```cpp
void UInteractionComponent::clientGrabStarted_Implementation(AActor* target, float holdDistance){
    localGrabTarget = target;
    localGrabDistance = holdDistance;
    UWorld* world = GetWorld();
    if(world != nullptr && ensureSettings()){
        // A zero rate would clear the timer, so the interval is kept above zero.
        world->GetTimerManager().SetTimer(grabSendTimer, this, &UInteractionComponent::sendGrabTarget, FMath::Max(settings->grabUpdateInterval, UE_KINDA_SMALL_NUMBER), true);
    }
}

void UInteractionComponent::clientGrabEnded_Implementation(AActor* target, E_InteractionGrabEndReason reason){
    localGrabTarget.Reset();
    localGrabDistance = 0.0f;
    releaseExpected = false;
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(grabSendTimer);
    }
}

void UInteractionComponent::sendGrabTarget(){
    if(!localGrabTarget.IsValid()){
        if(UWorld* world = GetWorld()){
            world->GetTimerManager().ClearTimer(grabSendTimer);
        }
        return;
    }
    serverUpdateGrabTarget(getAimTraceOrigin() + getAimTraceDirection() * localGrabDistance);
}
```

`onInteractPressed` must expect a key release for a Grab as it does for a Hold, and in press-once mode a second press must end the grab (PROPOSED, see section 14, question 1):

```cpp
    // Press-once mode: a second press while a hold or a grab runs is a cancel, sent for the target being held.
    if(pressOnceMode && (localHoldTarget.IsValid() || localGrabTarget.IsValid())){
        serverRequestInteract(localHoldTarget.IsValid() ? localHoldTarget.Get() : localGrabTarget.Get());
        return;
    }
    AActor* target = getFocusedTarget();
    if(target == nullptr){
        return;
    }
    const E_InteractionKind kind = IBPI_Interactable::Execute_getInteractionKind(target);
    releaseExpected = !pressOnceMode && (kind == E_InteractionKind::Hold || kind == E_InteractionKind::Grab);
    serverRequestInteract(target);
```

The host side of that second press, and the release:

```cpp
// in serverRequestInteract_Implementation, right after the hasHold() block:
    if(hasGrab()){
        if(target != nullptr && target == activeGrab.target.Get()){
            endGrab(E_InteractionGrabEndReason::Released);
        }
        return;   // another target is ignored and the grab continues
    }

void UInteractionComponent::serverReleaseInteract_Implementation(){
    cancelHold(E_InteractionHoldCancelReason::Released);
    endGrab(E_InteractionGrabEndReason::Released);
}
```

### 9.5 Edits to functions that already exist

Every edit is one or two lines. Do all of them: a grab that survives one of these events is a lock leak.

| Function | Edit |
| --- | --- |
| `onInteractReleased` | The condition becomes `if(releaseExpected \|\| localHoldTarget.IsValid() \|\| localGrabTarget.IsValid())` |
| `sendReleaseIfNeeded` | Add `localGrabTarget.IsValid()` to the condition, and `localGrabTarget.Reset();` plus clearing `grabSendTimer` where the hold target is reset |
| `onUnpossessed` | In the authority block, `endGrab(E_InteractionGrabEndReason::Disconnected);` before `cancelHold` |
| `onPlayerLeft` | `endGrab(E_InteractionGrabEndReason::Disconnected);` before `releaseLocksFor` |
| `setLockedIntoScene` | In the `isLocked` branch, `endGrab(E_InteractionGrabEndReason::Scene);` before `releaseLocksFor` |
| `onIncapacitatedChanged` | After the `count <= 0` return, `endGrab(E_InteractionGrabEndReason::Downed);` **before** `releaseLocksExceptEscapeTarget()`, so the object is told while it is still locked |
| `onHPChanged` | Add `if(data.NewValue <= 0.0f){ endGrab(E_InteractionGrabEndReason::Downed); }` (HP 0 is the death stand-in the Core already uses) |
| `notifyTargetDestroyed` | Add `if(hasGrab() && activeGrab.target.Get() == target){ endGrab(E_InteractionGrabEndReason::Destroyed); }` |
| `updateWatch` | `isNeeded` becomes `owner->HasAuthority() && (hasHold() \|\| hasGrab() \|\| !lockedTargets.IsEmpty())` |

And in `watchTick`, directly after the running-hold block and before the loop over locked targets:

```cpp
    // The running grab: range and line, the same check a hold gets (B18 3.8). Runs BEFORE the lock loop below, so the grab ends cleanly
    // instead of the loop freeing the lock under a grab that still runs.
    if(hasGrab()){
        AActor* grabbed = activeGrab.target.Get();
        if(grabbed == nullptr){
            endGrab(E_InteractionGrabEndReason::Destroyed);
        }else{
            FVector closest = FVector::ZeroVector;
            const float distance = measureDistance(grabbed, eye, closest);
            if(!FInteractionRules::isWithinRange(distance, settings->interactionRange, settings->rangeSlack)){
                endGrab(E_InteractionGrabEndReason::OutOfRange);
            }else if(!hasClearLine(eye, closest, grabbed)){
                endGrab(E_InteractionGrabEndReason::NoLineOfSight);
            }
        }
    }
```

Taking damage does not end a grab in this guide: B18 ties "damage cancels" to holds only. See section 14, question 2.

## Step 10: A Grab object, end to end (reference implementer)

Add `ATestGrabbable` to the same two test files. It is a plain actor moved by the host. A real furniture piece replaces the body of `Tick` with the Building framework's own movement.

Header, added after `ATestToggle` (plus `#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableGrabbable.h"` at the top and `class UInteractionLockComponent;` as a forward declaration):

```cpp
// Grab, lock Exclusive, moved by the host. The furniture pattern of B11 3.3.
UCLASS(Blueprintable)
class THEAWAKEN_API ATestGrabbable : public ATestInteractableBase, public IBPI_InteractableGrabbable{
    GENERATED_BODY()
public:
    ATestGrabbable();
    virtual void Tick(float deltaSeconds) override;

    // How fast the object chases its target (centimetres per second). Keep it at or above the player's fastest speed, or a running player outpaces the object and the lock watch ends the grab with OutOfRange.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Test")
    float followSpeed = 600.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Test")
    int32 grabEndings = 0;

    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;

    virtual void beginGrab_Implementation(AActor* instigator) override;
    virtual void updateGrabPosition_Implementation(const FVector& newLocation) override;
    virtual void endGrab_Implementation() override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UInteractionLockComponent> lock;

    FVector targetLocation = FVector::ZeroVector;
    bool isHeld = false;
};
```

Source, added to the `.cpp` (plus `#include "InteractionCoreFramework/InteractionLockComponent.h"`):

```cpp
// ---- Grab ----

ATestGrabbable::ATestGrabbable(){
    lock = CreateDefaultSubobject<UInteractionLockComponent>(TEXT("InteractionLock"));
    // Tick only while held (Doc02 5): enabled in beginGrab, disabled in endGrab.
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    // The host simulates, clients receive the replicated position (Doc02 19.7). The UE5 setter is SetReplicateMovement: verify against 5.8.
    SetReplicateMovement(true);
}

FGameplayTag ATestGrabbable::getInteractionTag_Implementation() const{
    return T_Interaction_Furniture;
}

E_InteractionKind ATestGrabbable::getInteractionKind_Implementation() const{
    return E_InteractionKind::Grab;
}

E_InteractionLockPolicy ATestGrabbable::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::Exclusive;
}

void ATestGrabbable::beginGrab_Implementation(AActor* instigator){
    targetLocation = GetActorLocation();
    isHeld = true;
    SetActorTickEnabled(true);
    UE_LOG(LogAwakenInteraction, Log, TEXT("TEST %s grabbed by %s"), *GetNameSafe(this), *GetNameSafe(instigator));
}

void ATestGrabbable::updateGrabPosition_Implementation(const FVector& newLocation){
    targetLocation = newLocation;
}

void ATestGrabbable::endGrab_Implementation(){
    isHeld = false;
    SetActorTickEnabled(false);
    ++grabEndings;
    // A real piece writes its record transform and re-checks support here (Doc B01 3.6, Index A103 S4-F21).
    UE_LOG(LogAwakenInteraction, Log, TEXT("TEST %s released (ending %d)"), *GetNameSafe(this), grabEndings);
}

void ATestGrabbable::Tick(float deltaSeconds){
    Super::Tick(deltaSeconds);
    if(!HasAuthority() || !isHeld){
        return;
    }
    // Chase the target; never teleport to it (B11 3.3). A real piece also sweeps so it cannot be pushed through a wall.
    SetActorLocation(FMath::VInterpConstantTo(GetActorLocation(), targetLocation, deltaSeconds, followSpeed));
}
```

What a real furniture piece does differently, all of it owned by Building (Doc B01 3.6):

- `endGrab` writes the new transform into the piece record and re-checks support. A grab may not leave a piece floating.
- Movement sweeps against the world, and the host moves the piece through whatever physics or kinematic path Building chooses. Clients only ever receive the replicated position. This is the rule of Doc02 19.7 and Index A100.
- Demolition is refused while the piece is grabbed (B01 3.6). Collapse or destruction calls `notifyTargetDestroyed`, which ends the grab with reason `Destroyed`. The holder gets no notice yet: B01 3.6 asks for a short one and no reason tag exists for it (section 14, question 8). `clientGrabEnded` already carries the reason for the B17 pass.

## Step 11: What the owning frameworks write on top of this

B11's job ends at the interfaces, the tags and the Grab path. The objects themselves belong to other frameworks, most of which are not built yet. Give each owner this table, and do not write their objects inside the Interaction folders.

| Owner and object | Kind and lock | What the owner writes |
| --- | --- | --- |
| **Building (B01)**: Door, Window | Press, None | Implements `IBPI_InteractableToggle`. State lives in the piece record and is restored silently on load (no cosmetic event). Door raises `T_Cosmetic_Event_Interaction_Door`, a window `ToggleChanged`. A window is one-way: `canInteract` refuses once broken. |
| **Building**: Fence | Hold, None | Implements `IBPI_InteractableHoldToActivate`. `getHoldDuration(instigator)` reads the equipped tool (PROPOSED: B11 3.2 calls Fence a one-way toggle, section 14 question 7): bladed is full speed, bare hands slower (Step 2, A103 S4-F38). Completion leaves through the demolition path with no refund (A103 S4-F21). |
| **Building**: Furniture | Grab, Exclusive | The Step 10 pattern. `endGrab` writes the record transform and re-checks support. Demolition is refused while the piece is grabbed. |
| **Building**: FireSource, Machine, Generator | Press, None | Toggle. `getCurrentState` returns the piece's own `isLit` field and nothing else (B01 3.7, B10 3.3). `requestToggle` refuses with a reason when there is no fuel. `IBPI_WarmthSource::isProvidingWarmth` in Weather must read the same state. Refuelling is an ordinary Press interaction. |
| **Building**: blueprint deposit | Press, Exclusive on the site | Allowed while carrying (B18 3.5), so its tag goes in `allowedWhileCarrying`. It needs a tag first (section 14). |
| **Time and Survival (B03, R12)**: Sleep | Hold, None (PROPOSED: several players may use one bed and the group counter belongs to R12, so no lock is needed) | `canActivate`: no aware enemy near the bed (B12 `isPlayerDetected`, refusal `EnemyAware`; `BPI_SaveGateSource` already maps it for Save). `onActivationComplete`: `UTimeSubsystem::requestSleepTimeSkip(playerState, GetActorLocation())`. If it returns a `Time.FailReason.*` tag, show it with `UInteractionComponent::clientInteractRefused(this, tag)` on the instigator's component (PROPOSED: the only existing path to the player's notice line until B17). The register radius is `sleepRegisterRadiusCm` in `DA_TimeSettings`, and the registration rules (move away, damage, aware enemy) are R12's: it calls `cancelSleepWait`. |
| **Harvest (B08)**: in-place harvest | Hold, None | `getHoldDuration(instigator)` from the tool and `DA_HarvestProfile`. Do the work in `onActivationComplete` (yield through `grantOrDrop`, Doc02 19.5, then `Cosmetic.Event.Interaction.Harvested`), **not** in a listener of `Interaction.HoldToActivateCompleted`: that message carries the tag and the instigator but not the target. |
| **Save (R13)**: Save Point | Hold, Exclusive | Already built (`ASavePoint`). Only the Step 2 signature change touches it. |
| **Checkpoint (B02)**: Escape, Revive | Hold | Tags exist (`T_Interaction_Escape`, `T_Interaction_Revive`). The 3 second Escape hold is data in B02's own asset, not here. The Core already lets Escape through the state check and exempts it from damage. |
| **Inventory (R01)**: Container | Press, Shared | Give its `UInteractionLockComponent` `keepsLockUntilReleased = true` (see `ATestShared`) and call `UInteractionComponent::releaseLock(target)` when the screen closes. |
| **Transport (B09), Character (R07)**: Rope, Climb | Press | Tags exist. They write the prompt and the action. Climb is the prompt only. |

`allowedWhileCarrying` (B18 3.5 and section 10) must list more than the blueprint deposit. Two groups work while carrying. First, the interactions that use the carried item: `Interaction.Placeable` (placing it), `Interaction.Rope` (sending it on a rope) and the deposit. Second, the hands-free interactions B18 names, doors and switches: `Interaction.Door` and the switch-like toggles (section 14, question 9). The Core matches the exact tag, so every tag is listed on its own. Everything not listed is refused with `HandsFull`.

Who listens to the messages this guide raises: Audio (R09) to `Interaction.ToggleStateChanged` and to the grab messages, VFX (R15) to `ToggleStateChanged`, Processing (B10) to a fire going lit or unlit, Physics and Animation to `GrabBegun` and `GrabEnded` on the host. Other players' view comes through the cosmetic channel, as Doc R09 says.

## Step 12: Tests

### 12.1 Automation tests

`Private/InteractionFrameworkExtension/Tests/InteractionExtensionTest.cpp`. They test the real rules and the tag registration. Anything with two machines stays manual.

```cpp
// Private/InteractionFrameworkExtension/Tests/InteractionExtensionTest.cpp
#include "Misc/AutomationTest.h"
#include "InteractionFrameworkExtension/InteractionGrabRules.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"

// *Verify* the flag names against 5.8, as in InteractionCoreTest.cpp.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInteractionExtensionTagsTest, "Awaken.InteractionExtension.Tags", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FInteractionExtensionTagsTest::RunTest(const FString& parameters){
    const TArray<FGameplayTag> tags = {
        T_Interaction_Door.GetTag(), T_Interaction_Window.GetTag(), T_Interaction_Fence.GetTag(), T_Interaction_Furniture.GetTag(),
        T_Interaction_Container.GetTag(), T_Interaction_FireSource.GetTag(), T_Interaction_Machine.GetTag(), T_Interaction_Generator.GetTag(),
        T_Interaction_WorldObject.GetTag(), T_Interaction_Throwable.GetTag(), T_Interaction_Placeable.GetTag(), T_Interaction_Escape.GetTag(),
        T_Interaction_Revive.GetTag(), T_Interaction_Climb.GetTag(), T_Interaction_Rope.GetTag(),
        T_Interaction_HoldToActivateCompleted.GetTag(), T_Interaction_ToggleStateChanged.GetTag(), T_Interaction_GrabBegun.GetTag(), T_Interaction_GrabEnded.GetTag()
    };
    for(const FGameplayTag& tag : tags){
        TestTrue(FString::Printf(TEXT("%s is registered"), *tag.ToString()), tag.IsValid());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInteractionGrabRulesTest, "Awaken.InteractionExtension.GrabRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FInteractionGrabRulesTest::RunTest(const FString& parameters){
    const FVector eye(0.0f, 0.0f, 160.0f);
    TestEqual(TEXT("a point inside reach is unchanged"), FInteractionGrabRules::clampToReach(eye, FVector(200.0f, 0.0f, 160.0f), 300.0f), FVector(200.0f, 0.0f, 160.0f));
    TestEqual(TEXT("exactly at reach is allowed (inclusive, Doc02 19.9)"), FInteractionGrabRules::clampToReach(eye, FVector(300.0f, 0.0f, 160.0f), 300.0f), FVector(300.0f, 0.0f, 160.0f));
    const FVector pulled = FInteractionGrabRules::clampToReach(eye, FVector(600.0f, 0.0f, 160.0f), 300.0f);
    TestTrue(TEXT("beyond reach is pulled back onto it"), FMath::IsNearlyEqual(FVector::Dist(eye, pulled), 300.0, 0.01));

    TestEqual(TEXT("a step inside the limit is allowed"), FInteractionGrabRules::limitStep(FVector::ZeroVector, FVector(10.0f, 0.0f, 0.0f), 15.0f), FVector(10.0f, 0.0f, 0.0f));
    TestEqual(TEXT("exactly the limit is allowed"), FInteractionGrabRules::limitStep(FVector::ZeroVector, FVector(15.0f, 0.0f, 0.0f), 15.0f), FVector(15.0f, 0.0f, 0.0f));
    const FVector limited = FInteractionGrabRules::limitStep(FVector::ZeroVector, FVector(100.0f, 0.0f, 0.0f), 15.0f);
    TestTrue(TEXT("a longer step is cut to the limit"), FMath::IsNearlyEqual(limited.X, 15.0, 0.01));
    TestTrue(TEXT("no time elapsed means no movement"), FInteractionGrabRules::limitStep(FVector::ZeroVector, FVector(100.0f, 0.0f, 0.0f), 0.0f).IsNearlyZero());
    return true;
}
```

### 12.2 Manual matrix

Run on a listen server with one client. Put in a test map: a door (`ATestToggle`, Door), a window (`ATestToggle`, Window, `isOneWay`), a fire (`ATestToggle`, FireSource), furniture (`ATestGrabbable`), plus the Core's `ATestShared` and `ATestHold`.

| # | Case | Expected |
| --- | --- | --- |
| T1 | Host presses the door | State flips. `Interaction.ToggleStateChanged` is raised once on the host and once on the client. The client receives one Door cosmetic event. |
| T2 | Client presses the door | Same result: the request goes through the host. |
| T3 | A client joins after the door opened | It gets the state message once for the open door and no cosmetic event. |
| T4 | One-way window | The first press works. Afterwards no prompt. A direct `requestToggle` returns false with `NotAllowedInState`. |
| T5 | Two players press the door in the same frame | It toggles twice (accepted for lock None, B18 3.7). |
| T6 | `testLoudness` above 0 | One hearing-stimulus log line per successful press on the host, none for a refused one. |
| G1 | Hold E on the furniture, move, release | `GrabBegun` on the host only, the object follows, release ends it with reason Released and the in-use flag clears. |
| G2 | A second player tries while it is held | Refused with `InUse` (the FailReason tag Interaction.FailReason.InUse, not a grab end reason). The first grab is unaffected. |
| G3 | Walk beyond range plus slack | The grab ends with OutOfRange within one `lockWatchInterval`. |
| G4 | Put a wall between the player and the object | The grab ends with NoLineOfSight. |
| G5 | Become Downed or reach 0 HP | The object's `endGrab` runs before the lock is freed. Reason Downed. |
| G6 | `setLockedIntoScene(true)` | The grab ends with Scene. |
| G7 | Disconnect the client mid-grab | Reason Disconnected, and the other player can grab at once. |
| G8 | Destroy the object while grabbed | Reason Destroyed, `endGrab` is not called on the object, no crash, the lock entry is gone. |
| G9 | Carry something, then press on the furniture | Refused with `HandsFull`. |
| G10 | `Awaken.Interaction.PressOnce 1`, then grab | The first press begins, the second ends. No key release is needed. |
| G11 | Temporarily multiply the sent target by 10 in `sendGrabTarget` | The object stays within `maxGrabReach` of the eye and moves away from the player no faster than `maxGrabSpeed`. The limit is relative to the player (Step 9.3). Remove the change after. |
| G12 | Watch the client log | `GrabBegun` is never raised on the client (server only). |
| G13 | Walk and sprint in a straight line while holding the furniture | The grab does not end, and the object stays about the same distance in front of the player. If it ends with OutOfRange, followSpeed of the test actor is below the player's speed. |
| H1 | Re-run the Core's cases with `ATestHold` and `ASavePoint` | Both still start, show progress and complete with the new `getHoldDuration(instigator)`. `Awaken.Interaction.*` automation tests still pass. |

## Step 13: Clean up and accept

1. When Building pieces implement these interfaces, delete `TestExtensionInteractables.h/.cpp` **and** the Core's `TestInteractables.h/.cpp` together, and remove the placed test actors from the test map. The Core's own header comment asks for exactly this.
2. Amend the specs:
   - B11 3.4: `GetHoldDuration(Instigator)`.
   - B11 3.2: Fence is a Hold, not a one-way toggle (PROPOSED, question 7): "(Window, Fence)" becomes "(Window)".
   - B11 section 4: `Interaction.GrabBegun` and `Interaction.GrabEnded` carry `object`, `instigator` and `endReason`, not an ObjectID. Harvest and Sleep are not listeners of `Interaction.HoldToActivateCompleted`, because it carries no target: they do their work in `onActivationComplete`.
   - B11 section 7 (Files To Create): the two enum and struct files, the helper and the grab rules.
   - B18 section 4: `endGrab` and `serverUpdateGrabTarget`.
   - B18 3.7 and 3.8: a grab ends in every place a hold ends, except damage (question 2).
   - B18 section 11: the Interaction tags are native C++ tags, not entries of `DefaultGameplayTags.ini`.
   - B18 3.5 and section 10: `allowedWhileCarrying` lists the hands-free tags (Door and the switch-like toggles, question 9) and the tags that use the carried item: the blueprint deposit, `Interaction.Placeable` and `Interaction.Rope`.
   - B21 A.4: for `Cosmetic.Event.Interaction.Door`, `ToggleChanged` and `Grab`, magnitude is 1 for the active state or grab begun and 0 for the other.
3. Log the PROPOSED items of section 14 in the Index.
4. Check Doc02 20.7: no PascalCase variable or function declared by the project and no `b` prefix on any boolean. Enums `E_`, structs `FS_` (the two static-function helper structs of Step 6 are the named exception), interfaces `UBPI_`/`IBPI_`, tag variables `T_`. Enum values PascalCase. `){` on one line, `}` alone, `}else{` joined, braces always. The names this guide keeps as Unreal defines them (Doc02 20.5): `OnRep_isActive`, `Tick`, `GetLifetimeReplicatedProps`, `SetReplicateMovement`, the `_Implementation` and `Execute_` forms of the interface events.
5. Acceptance: every row of the manual matrix passes, both automation tests are green, nothing is saved, no new tag was added, and the only tick is the test actor's, enabled while it is held.

## Step 14: Open questions and the PROPOSED list

### Questions for the designer

1. **Grabs and press-once mode.** B17 3.13 gives holds (Save, Sleep, Escape, Harvest) a press-once option. A grab is not named. Without a rule, a press-once player could never release furniture. This guide makes a second press end the grab. Confirm, or decide that grabs ignore the option.
2. **Does damage end a grab?** B18 3.8 limits "damage cancels" to holds. This guide says no. Confirm.
3. **Tags the specs imply and nobody declared.** Hold objects must return a tag from `getInteractionTag()`, and `Interaction.HoldToActivateCompleted` is filtered on it, but there is no tag for Sleep, Harvest or the blueprint deposit (the deposit needs one to be listed in `allowedWhileCarrying`). Suggested names: `Interaction.Sleep`, `Interaction.Harvest`, `Interaction.Deposit`. The **axe-cut verb** is the harder case: B11 says it owns it, but no tag, interface or file exists, and it is an equipped-tool action with an aim line rather than a press on a focused object. It needs its own design pass.
4. **A no-fuel reason.** A fire or generator toggle needs a refusal reason when out of fuel. None exists (searched the specs and the code). B01 3.7 should name one, with a `DT_ReasonText` row.
5. **What the holder sees while grabbing.** `GrabBegun` is server only (B11 4), so no local message reaches the holder's UI or animation. `clientGrabStarted` is the natural place to raise one in the B17 or R07 pass.
6. **The networking risk is still open** (B11 3.3, flagged there on purpose). The host moves the object, so the holder sees it a round trip late. Index A100 chose this knowingly. Playtest it with real latency before polishing furniture. If it feels bad, the lever is a local visual-only proxy for the held object, not handing authority to the client.
7. **Is Fence a Hold or a one-way toggle?** B11 3.2 names Fence as a one-way toggle whose request succeeds once. B11 3.1 says a fence is cut at full speed with a bladed tool and slower bare-handed, which needs a duration, so this guide makes Fence a Hold (Step 11, `getHoldDuration(instigator)`). Confirm, or decide that Fence is a toggle with one fixed speed and amend B11 3.1 and 3.4.
8. **A notice when the grabbed piece is destroyed.** B01 3.6 says a grab on a collapsing or destroyed piece is cancelled "with a short notice". `clientGrabEnded` receives the reason `Destroyed`, but no reason tag or `DT_ReasonText` row exists for it. Suggested name: `Interaction.FailReason.TargetDestroyed` (PROPOSED), shown in the B17 pass. Until then the grab ends without a notice.
9. **Which toggles are hands-free?** B18 3.5 and section 10 let doors and switches work while carrying, and the Core checks `allowedWhileCarrying` by exact tag. A Door is clearly in, and Machine and Generator are likely switches. FireSource (lighting a fire with full hands) and Window (breaking it) are not decided. Decide the list: everything not on it is refused with `HandsFull`.

### PROPOSED items to log in the Index

- `getHoldDuration(AActor* instigator)` (Step 2)
- `E_InteractionFrameworkExtension.h`, `S_InteractionFrameworkExtension.h`, the added `object` field on the toggle message, and the grab messages carrying `object`, `instigator` and `endReason` instead of an ObjectID (Step 3). The grab end reason `Destroyed` is not the FailReason `InUse`.
- `FInteractionExtension` helper and `FInteractionGrabRules`, as static-function structs without the `FS_` prefix (Step 6)
- Cosmetic magnitude convention: 1 for the active state or grab begun, 0 for the other (Step 6)
- Grab numbers in `DA_InteractionSettings` and their validation (Step 8). `maxGrabSpeed` limits the held object's speed relative to the player (Step 9.3)
- Noise reported when a grab begins, and a second press ending a grab in press-once mode (Step 9)
- `clientInteractRefused` as the path for a Time reason tag from Sleep, and Sleep with lock policy None (Step 11)
- Fence as a Hold object, not a one-way toggle (Step 11, question 7)
- `allowedWhileCarrying` also listing the hands-free tags, not only the tags that use the carried item (Step 11, question 9)

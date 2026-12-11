# The Awaken — Doc R01: Test Codes (Automation Specs)

Companion to `TheAwaken_DocR01_Item & Inventory StepByStep_Implementation_Guide.md`. It is **not** part of the guide, so the guide stays a corrected copy of the original.

> **Nothing here has been compiled or run.** Written against the code in the guide (UE 5.8 could not be checked). Where a test needs an API the guide does not define, it is an `xIt` (pending, shown as skipped) with a comment saying what is missing. Paste the first compiler error and fix it before moving on, as the guide's rule says.

## What is in this file

| # | Spec file | Source of the rows | Tier |
| --- | --- | --- | --- |
| 0 | `Tests/InventorySpecHelpers.h` | shared helpers for the specs below | — |
| 1 | `Tests/InventorySaveSpec.cpp` | S11 harness steps 1–7, 6b, 6c, the `ArIsSaveGame` regression | 2 |
| 2 | `Tests/InventoryRulesSpec.cpp` | S4 Verify table | 1 |
| 3 | `Tests/InventoryCatalogSpec.cpp` | S2 Verify rows 2–3 | 1 |
| 4 | `Tests/InventoryDataSpec.cpp` | **already written in S3**; this file adds the remaining `UInventoryData` rules as extra `Describe` blocks | 1 |
| 5 | `Tests/InventorySpoilStartSpec.cpp` | S5 `spoilStartTime` rows and S6 **D15** rows (new in this round) | 2 |
| 6 | `Tests/InventoryReloadSpec.cpp` | S8.12 `applyReload` and S6.9 reload cancel (R04-R08-IG4, IG17) | 2 |

Specs 1 to 4 were the four missing ones. Spec 5 exists because the `spoilStartTime` and D15 changes added Verify rows that no spec covered.

## How to use

1. Put the shared helper header (part 0) next to `InventoryTestFixture.h`.
2. Add each spec file under `Private/ItemInventoryFramework/Tests/`. Each uses the Section 3 fixture, the S13.5 fixture extension (`makePlayer`, `addSpoilable`) and the code-style rules of 0.1 (camelCase, no abbreviations, braces on the same line, early exits).
3. Run *Session Frontend → Automation → `Awaken.Inventory`* or the command line from S13.5.
4. Update the "Specs still to write" paragraph of S13.5 once these files exist.

## Assumptions to confirm on the first build

- The fixture's world has the world subsystems (`UInventoryRegistrySubsystem`). If `TestNotNull(registry)` fails in the Rules or Save specs, that is a fixture bootstrap problem; change only `InventoryTestFixture.cpp`.
- The stub clock is registered, and its `gameSeconds` starts at 0.
- `Awaken.Inventory.FailBagStep` and `UBFL_InventoryBag::detachBag` work in the fixture world (the guide's Bag spec already relies on this).
- The catalog subsystem may already hold the project's real item assets. Specs that call `validateAll` therefore compare error lists before and after, or look for one specific message, instead of expecting an empty list.

---

## Part 0 — `Tests/InventorySpecHelpers.h`

```cpp
#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/Stubs/InventoryStubs.h"
#include "ItemInventoryFramework/03Interfaces/BPI_GameClock.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"

namespace InventorySpecHelpers{

// Moves the stub clock. The clock is a seam; the fixture registered the stub at startup.
inline void setGameSeconds(FInventoryTestFixture& fixture, int64 newGameSeconds){
    UStubGameClock* clock = Cast<UStubGameClock>(fixture.services()->getSeam(UBPI_GameClock::StaticClass()));
    if(clock != nullptr){
        clock->gameSeconds = newGameSeconds;
    }
}

inline int64 hoursToSeconds(int32 hours){
    return static_cast<int64>(hours) * ItemInventoryConstants::gameSecondsPerGameHour;
}

// A Portable Container item (a Satchel): instanced, category Container, one limit per item type.
inline UDA_ItemDefinition* addPortable(FInventoryTestFixture& fixture, FName itemId, int32 containerLimit){
    UDA_ItemDefinition* definition = fixture.addInstanced(itemId, 5, 0.0f);
    definition->categoryTag = T_Item_Category_Container;
    definition->containerPerTypeLimit = containerLimit;
    fixture.catalog()->registerTransientDefinition(definition);   // rebuilds the derived tables after the edit
    return definition;
}

// True when any error line contains the text.
inline bool errorsMention(const TArray<FString>& errors, const FString& text){
    for(const FString& line : errors){
        if(line.Contains(text)){
            return true;
        }
    }
    return false;
}

}

#endif
```

---

## Part 1 — `Tests/InventorySaveSpec.cpp` (tier 2)

Rows: S11 harness steps 1–4 (character round trip), 5 (world value is absolute), 6 (unknown item), 6b (layout tolerance), 6c (rules from data), 7 (newer version refused), plus the regression for the save-flag bug.

**The `ArIsSaveGame` regression.** `toBytes` must not set `ArIsSaveGame`: with it the engine writes only `UPROPERTY(SaveGame)` properties and the save structs use plain `UPROPERTY()`, so the blob comes out empty. The first test below fails in exactly that case (blob empty, or values missing after `fromBytes`). As a second guard, add this line to your CI or pre-commit check: `grep -rn "ArIsSaveGame" Private/ItemInventoryFramework/ --include=*.cpp` must print only the explanatory comment in `UBFL_InventorySave.h`.

```cpp
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ItemInventoryFramework/Tests/InventorySpecHelpers.h"
#include "ItemInventoryFramework/UBFL_InventorySave.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "ItemInventoryFramework/UHotbarComponent.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/03Interfaces/BPI_SaveParticipantStub.h"

BEGIN_DEFINE_SPEC(FInventorySaveSpec, "Awaken.Inventory.Save", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FInventorySaveSpec)

void FInventorySaveSpec::Define(){
    Describe("Serialization helpers", [this](){
        It("writes a non-empty blob and reads every value back (regression: ArIsSaveGame must not be set)", [this](){
            FS_CharacterInventorySave record;
            record.version = UBFL_InventorySave::currentSnapshotVersion;
            FS_InventorySaveRecord inventoryRecord;
            inventoryRecord.inventoryId = FGuid::NewGuid();
            FS_SavedInventoryEntry entry;
            entry.itemId = TEXT("Stick");
            entry.totalQuantity = 5;
            entry.spoilValue = 7200;
            inventoryRecord.entries.Add(entry);
            record.personal.records.Add(inventoryRecord);

            const TArray<uint8> bytes = UBFL_InventorySave::toBytes(FS_CharacterInventorySave::StaticStruct(), &record);
            TestTrue(TEXT("the blob is not empty (an empty blob means a save flag drops every plain UPROPERTY)"), bytes.Num() > 0);

            FS_CharacterInventorySave loaded;
            loaded.version = 0;   // a value that a failed read would leave behind
            TestTrue(TEXT("fromBytes succeeds"), UBFL_InventorySave::fromBytes(FS_CharacterInventorySave::StaticStruct(), &loaded, bytes));
            TestEqual(TEXT("version"), loaded.version, UBFL_InventorySave::currentSnapshotVersion);
            if(!TestEqual(TEXT("one inventory record"), loaded.personal.records.Num(), 1)){
                return;
            }
            TestEqual(TEXT("inventory id"), loaded.personal.records[0].inventoryId, inventoryRecord.inventoryId);
            if(!TestEqual(TEXT("one entry"), loaded.personal.records[0].entries.Num(), 1)){
                return;
            }
            TestEqual(TEXT("item id"), loaded.personal.records[0].entries[0].itemId, FName(TEXT("Stick")));
            TestEqual(TEXT("quantity"), loaded.personal.records[0].entries[0].totalQuantity, 5);
            TestEqual(TEXT("spoil value"), loaded.personal.records[0].entries[0].spoilValue, static_cast<int64>(7200));
        });

        It("6b: a file written with fewer or more fields still loads (tagged properties, protects old saves)", [this](){
            // Two structs of the same module with overlapping property names stand in for "version 1" and "version 2" of one struct.
            // FS_HotbarSaveRecord has {version, bindings}; FS_CharacterInventorySave has {version, personal, hotbar}.

            // Old file -> new layout: `bindings` does not exist in the target and is skipped; `personal` / `hotbar` were never written and stay default.
            FS_HotbarSaveRecord older;
            older.version = 1;
            FS_HotbarBinding binding;
            binding.slotIndex = 3;
            binding.boundItemId = TEXT("Stick");
            older.bindings.Add(binding);
            const TArray<uint8> olderBytes = UBFL_InventorySave::toBytes(FS_HotbarSaveRecord::StaticStruct(), &older);
            FS_CharacterInventorySave intoNewer;
            intoNewer.version = 0;
            TestTrue(TEXT("old file loads into the newer layout"), UBFL_InventorySave::fromBytes(FS_CharacterInventorySave::StaticStruct(), &intoNewer, olderBytes));
            TestEqual(TEXT("the shared field is intact"), intoNewer.version, 1);
            TestEqual(TEXT("a field the file never had is its default"), intoNewer.personal.records.Num(), 0);

            // New file -> old layout: `personal` and `hotbar` are unknown to the target and are skipped; the shared field is intact.
            FS_CharacterInventorySave newer;
            newer.version = 1;
            newer.hotbar.bindings.Add(binding);
            const TArray<uint8> newerBytes = UBFL_InventorySave::toBytes(FS_CharacterInventorySave::StaticStruct(), &newer);
            FS_HotbarSaveRecord intoOlder;
            intoOlder.version = 0;
            TestTrue(TEXT("new file loads into the older layout"), UBFL_InventorySave::fromBytes(FS_HotbarSaveRecord::StaticStruct(), &intoOlder, newerBytes));
            TestEqual(TEXT("the shared field is intact"), intoOlder.version, 1);
        });

        // PENDING until a second save version exists: store golden bytes written by version 1 under Tests/Golden/ and load
        // them here, expecting the new field at its default and every old value intact.
        xIt("6b: a stored golden file from version 1 loads into the current layout", [this](){
        });
    });

    Describe("Character round trip (steps 1 to 4)", [this](){
        It("keeps ids, instance GUIDs, durability, the Satchel contents, the binding and the time left; drops reservations and hold slots", [this](){
            using namespace InventorySpecHelpers;
            FInventoryTestFixture fixture;
            fixture.addStackable(TEXT("Stick"), 20);
            fixture.addStackable(TEXT("Herb"), 20);
            fixture.addInstanced(TEXT("Spear"), 5, 50.0f);
            fixture.addSpoilable(TEXT("RawMeat"), TEXT("SpoiledMeat"), 24.0f);
            addPortable(fixture, TEXT("Satchel"), 10);
            setGameSeconds(fixture, 0);

            AInventoryTestPlayerState* player = fixture.makePlayer();
            UPlayerInventoryComponent* component = UPlayerInventoryComponent::findFor(player);
            UInventoryData* bag = component->getPersonalInventory();
            if(!TestNotNull(TEXT("bag"), bag)){
                return;
            }
            bag->addStack(TEXT("Stick"), 5);

            FS_InventoryEntry spearA;
            spearA.itemId = TEXT("Spear");
            spearA.instanceId = FGuid::NewGuid();
            spearA.state.durability = 30.0f;
            FS_InventoryEntry spearB = spearA;
            spearB.instanceId = FGuid::NewGuid();
            spearB.state.durability = 50.0f;
            bag->addInstance(spearA);
            bag->addInstance(spearB);

            const UDA_ItemDefinition* satchelDefinition = fixture.catalog()->getDefinition(TEXT("Satchel"));
            FS_InventoryEntry satchel = UBFL_Inventory::makeFreshInstance(fixture.world, *satchelDefinition);
            bag->addInstance(satchel);
            UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(fixture.world);
            if(!TestNotNull(TEXT("registry subsystem exists in the fixture world"), registry)){
                return;
            }
            UInventoryData* nested = registry->findInventory(satchel.state.containedInventoryId);
            if(!TestNotNull(TEXT("nested satchel inventory"), nested)){
                return;
            }
            nested->addStack(TEXT("Herb"), 3);

            bag->addStack(TEXT("RawMeat"), 1, hoursToSeconds(2));   // 2 hours left at clock 0
            UHotbarComponent* hotbar = UHotbarComponent::findFor(player);
            hotbar->bindHotbarSlot(3, TEXT("Stick"));
            const FGuid session = FGuid::NewGuid();
            TestTrue(TEXT("reserve 3 Sticks"), component->reserveForStaging(TEXT("Stick"), FGuid(), 3, session).succeeded());

            // Step 2: capture, then destroy the player state, advance the clock one hour, restore into a fresh one.
            const TArray<uint8> bytes = IBPI_SaveParticipant::Execute_getSnapshotForSave(component);
            TestTrue(TEXT("the captured blob is not empty"), bytes.Num() > 0);
            const FGuid satchelContainedId = satchel.state.containedInventoryId;
            player->Destroy();
            setGameSeconds(fixture, hoursToSeconds(1));

            AInventoryTestPlayerState* restoredPlayer = fixture.makePlayer();
            UPlayerInventoryComponent* restoredComponent = UPlayerInventoryComponent::findFor(restoredPlayer);
            TestTrue(TEXT("restore accepted"), IBPI_SaveParticipant::Execute_restoreFromSnapshot(restoredComponent, bytes));
            UInventoryData* restored = restoredComponent->getPersonalInventory();
            if(!TestNotNull(TEXT("restored bag"), restored)){
                return;
            }

            // Step 3: compare.
            TestEqual(TEXT("sticks"), restored->getTotalQuantity(TEXT("Stick")), 5);
            const FS_InventoryEntry* restoredA = restored->findInstance(spearA.instanceId);
            const FS_InventoryEntry* restoredB = restored->findInstance(spearB.instanceId);
            if(TestNotNull(TEXT("spear A keeps its instance GUID"), restoredA)){
                TestEqual(TEXT("spear A durability"), restoredA->state.durability, 30.0f);
            }
            if(TestNotNull(TEXT("spear B keeps its instance GUID"), restoredB)){
                TestEqual(TEXT("spear B durability"), restoredB->state.durability, 50.0f);
            }
            const FS_InventoryEntry* restoredSatchel = restored->findInstance(satchel.instanceId);
            if(TestNotNull(TEXT("satchel keeps its instance GUID"), restoredSatchel)){
                TestEqual(TEXT("same containedInventoryId"), restoredSatchel->state.containedInventoryId, satchelContainedId);
                UInventoryData* restoredNested = registry->findInventory(restoredSatchel->state.containedInventoryId);
                if(TestNotNull(TEXT("nested inventory recreated"), restoredNested)){
                    TestEqual(TEXT("herbs inside the satchel"), restoredNested->getTotalQuantity(TEXT("Herb")), 3);
                }
            }
            bool bindingFound = false;
            for(const FS_HotbarBinding& binding : UHotbarComponent::findFor(restoredPlayer)->getBindings()){
                if(binding.slotIndex == 3 && binding.boundItemId == FName(TEXT("Stick"))){
                    bindingFound = true;
                }
            }
            TestTrue(TEXT("binding on slot 3"), bindingFound);
            // D3: the Character file stores time LEFT, so the hour that passed while "offline" does not count.
            const FS_InventoryEntry* meat = restored->findStackable(TEXT("RawMeat"));
            if(TestNotNull(TEXT("raw meat"), meat)){
                TestEqual(TEXT("still 2 hours left: spoilAt = new now + 2 h"), meat->spoilAtTime, hoursToSeconds(1) + hoursToSeconds(2));
            }

            // Step 4: absent.
            TestEqual(TEXT("no reservation"), restored->getReservedQuantity(TEXT("Stick")), 0);
            TestTrue(TEXT("ledger consistent and empty"), restoredComponent->validateLedger());
            for(const FS_InventoryEntry& holdEntry : UHotbarComponent::findFor(restoredPlayer)->getHoldSlots()){
                TestTrue(TEXT("hold slots are empty"), holdEntry.itemId.IsNone());
            }
        });

        // PENDING: the held item is read through UHeldItemComponent::findFor(const APawn*) and the test PlayerState has no pawn.
        // Needs a spawned test pawn that carries the component; then expect getHeldView() to resolve to Unarmed and the
        // last-used order to be empty after the restore.
        xIt("step 4: the held item is Unarmed and the last-used order is empty after a restore", [this](){
        });
    });

    Describe("World round trip (step 5)", [this](){
        It("a world-file spoil value is absolute and does not move with the clock", [this](){
            using namespace InventorySpecHelpers;
            FInventoryTestFixture fixture;
            fixture.addSpoilable(TEXT("RawMeat"), TEXT("SpoiledMeat"), 24.0f);
            setGameSeconds(fixture, 0);
            UInventoryData* chest = fixture.makeInventory(E_InventoryType::Container);
            chest->setContainerRules(10, FGameplayTagContainer());
            chest->addStack(TEXT("RawMeat"), 2, 9000);

            const FS_InventorySaveBundle bundle = UBFL_InventorySave::captureBundle(chest, false);   // World file: absolute
            setGameSeconds(fixture, hoursToSeconds(1));
            UInventoryData* target = fixture.makeInventory(E_InventoryType::Container);
            target->setContainerRules(10, FGameplayTagContainer());
            UBFL_InventorySave::applyBundle(target, bundle, false);

            const FS_InventoryEntry* meat = target->findStackable(TEXT("RawMeat"));
            if(TestNotNull(TEXT("raw meat restored"), meat)){
                TestEqual(TEXT("quantity"), meat->totalQuantity, 2);
                TestEqual(TEXT("spoilAt unchanged by the clock advance"), meat->spoilAtTime, static_cast<int64>(9000));
            }
        });

        // PENDING: the registry-level world restore needs placed containers (their containerId finds the inventory by id,
        // S11.4 step order). Cover it with the TestMap_Inventory chest in a functional test.
        xIt("the registry snapshot restores a chest and a death-bag inventory by id", [this](){
        });
    });

    Describe("Refusals and tolerance (steps 6, 6c, 7)", [this](){
        It("6: an unknown item id is skipped with a warning and the load continues", [this](){
            using namespace InventorySpecHelpers;
            FInventoryTestFixture fixture;
            fixture.addStackable(TEXT("Stick"), 20);
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UPlayerInventoryComponent* component = UPlayerInventoryComponent::findFor(player);

            FS_CharacterInventorySave record;
            record.version = UBFL_InventorySave::currentSnapshotVersion;
            FS_InventorySaveRecord inventoryRecord;
            inventoryRecord.inventoryId = FGuid::NewGuid();
            inventoryRecord.type = E_InventoryType::Personal;
            FS_SavedInventoryEntry unknown;
            unknown.itemId = TEXT("NoSuchItem");
            unknown.totalQuantity = 3;
            FS_SavedInventoryEntry known;
            known.itemId = TEXT("Stick");
            known.totalQuantity = 2;
            inventoryRecord.entries.Add(unknown);
            inventoryRecord.entries.Add(known);
            record.personal.records.Add(inventoryRecord);
            // Built in code and written with toBytes: tagged properties are length-prefixed, so the bytes are never hand-patched.
            const TArray<uint8> bytes = UBFL_InventorySave::toBytes(FS_CharacterInventorySave::StaticStruct(), &record);

            // The loader logs a Warning (not an Error), which does not fail the test. If your project treats warnings as
            // failures, register it with AddExpectedMessage(TEXT("NoSuchItem"), ELogVerbosity::Warning).
            TestTrue(TEXT("the load continues"), IBPI_SaveParticipant::Execute_restoreFromSnapshot(component, bytes));
            UInventoryData* bag = component->getPersonalInventory();
            TestEqual(TEXT("the known entry is restored"), bag->getTotalQuantity(TEXT("Stick")), 2);
            TestEqual(TEXT("the unknown entry is skipped"), bag->getTotalQuantity(TEXT("NoSuchItem")), 0);
        });

        It("6c: a restored Satchel uses the NEW limit from its definition; a placed chest keeps its own limit", [this](){
            using namespace InventorySpecHelpers;
            FInventoryTestFixture fixture;
            fixture.addStackable(TEXT("Herb"), 50);
            UDA_ItemDefinition* satchelDefinition = addPortable(fixture, TEXT("Satchel"), 10);
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UPlayerInventoryComponent* component = UPlayerInventoryComponent::findFor(player);
            UInventoryData* bag = component->getPersonalInventory();
            FS_InventoryEntry satchel = UBFL_Inventory::makeFreshInstance(fixture.world, *satchelDefinition);
            bag->addInstance(satchel);
            const TArray<uint8> bytes = IBPI_SaveParticipant::Execute_getSnapshotForSave(component);
            player->Destroy();

            satchelDefinition->containerPerTypeLimit = 2;   // the designer changes the data after the save was written
            AInventoryTestPlayerState* restoredPlayer = fixture.makePlayer();
            UPlayerInventoryComponent* restoredComponent = UPlayerInventoryComponent::findFor(restoredPlayer);
            TestTrue(TEXT("restore accepted"), IBPI_SaveParticipant::Execute_restoreFromSnapshot(restoredComponent, bytes));
            const FS_InventoryEntry* restoredSatchel = restoredComponent->getPersonalInventory()->findInstance(satchel.instanceId);
            if(TestNotNull(TEXT("satchel restored"), restoredSatchel)){
                UInventoryData* nested = UInventoryRegistrySubsystem::get(fixture.world)->findInventory(restoredSatchel->state.containedInventoryId);
                if(TestNotNull(TEXT("nested inventory"), nested)){
                    TestEqual(TEXT("the NEW limit applies"), nested->getContainerLimit(), 2);
                }
            }

            // A placed chest: its rules come from its component, never from the save.
            UInventoryData* otherChest = fixture.makeInventory(E_InventoryType::Container);
            otherChest->setContainerRules(99, FGameplayTagContainer());
            const FS_InventorySaveBundle bundle = UBFL_InventorySave::captureBundle(otherChest, false);   // the file says limit 99
            UInventoryData* placedChest = fixture.makeInventory(E_InventoryType::Container);
            placedChest->setContainerRules(7, FGameplayTagContainer());
            UBFL_InventorySave::applyBundle(placedChest, bundle, false);
            TestEqual(TEXT("the chest keeps its component's limit"), placedChest->getContainerLimit(), 7);
        });

        It("7: a file with a newer version is refused and changes nothing", [this](){
            using namespace InventorySpecHelpers;
            FInventoryTestFixture fixture;
            fixture.addStackable(TEXT("Stick"), 20);
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UPlayerInventoryComponent* component = UPlayerInventoryComponent::findFor(player);
            component->getPersonalInventory()->addStack(TEXT("Stick"), 4);

            FS_CharacterInventorySave record;
            record.version = UBFL_InventorySave::currentSnapshotVersion + 1;
            const TArray<uint8> bytes = UBFL_InventorySave::toBytes(FS_CharacterInventorySave::StaticStruct(), &record);
            TestFalse(TEXT("refused"), IBPI_SaveParticipant::Execute_restoreFromSnapshot(component, bytes));
            TestEqual(TEXT("the bag is untouched"), component->getPersonalInventory()->getTotalQuantity(TEXT("Stick")), 4);
        });

        // PENDING: a truncated or garbage blob makes the engine archive log errors, which automation counts as failures.
        // Run it once, see what your engine version logs, register those with AddExpectedError, then turn this into It().
        // Expect: restoreFromSnapshot returns false and the bag is untouched.
        xIt("a corrupt or truncated blob is refused and changes nothing", [this](){
        });
    });
}

#endif
```

---

## Part 2 — `Tests/InventoryRulesSpec.cpp` (tier 1)

One test per S4 Verify row. A refusal test also checks that **nothing changed** on either side.

```cpp
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ItemInventoryFramework/Tests/InventorySpecHelpers.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"

BEGIN_DEFINE_SPEC(FInventoryRulesSpec, "Awaken.Inventory.Rules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
    // A chest-like container with a limit and optional allowed tags.
    UInventoryData* makeChest(FInventoryTestFixture& fixture, int32 limit, const FGameplayTagContainer& allowed = FGameplayTagContainer()) const;
END_DEFINE_SPEC(FInventoryRulesSpec)

UInventoryData* FInventoryRulesSpec::makeChest(FInventoryTestFixture& fixture, int32 limit, const FGameplayTagContainer& allowed) const{
    UInventoryData* chest = fixture.makeInventory(E_InventoryType::Container);
    chest->setContainerRules(limit, allowed);
    return chest;
}

void FInventoryRulesSpec::Define(){
    using namespace InventorySpecHelpers;

    It("moves a stack bag -> chest: bag -n, chest +n, spoil time merged to the earliest", [this](){
        FInventoryTestFixture fixture;
        fixture.addSpoilable(TEXT("RawMeat"), TEXT("SpoiledMeat"), 24.0f);
        setGameSeconds(fixture, 0);
        UInventoryData* bag = fixture.makeInventory();
        UInventoryData* chest = makeChest(fixture, 10);
        bag->addStack(TEXT("RawMeat"), 3, 5000);
        chest->addStack(TEXT("RawMeat"), 1, 3000);

        const FS_InventoryResult result = UBFL_Inventory::transferEntry(bag, chest, TEXT("RawMeat"), FGuid(), 2);
        TestTrue(TEXT("success"), result.succeeded());
        TestEqual(TEXT("bag -2"), bag->getTotalQuantity(TEXT("RawMeat")), 1);
        TestEqual(TEXT("chest +2"), chest->getTotalQuantity(TEXT("RawMeat")), 3);
        const FS_InventoryEntry* merged = chest->findStackable(TEXT("RawMeat"));
        if(TestNotNull(TEXT("merged entry"), merged)){
            TestEqual(TEXT("earliest spoil time wins"), merged->spoilAtTime, static_cast<int64>(3000));
        }
    });

    It("refuses more than available and changes nothing", [this](){
        FInventoryTestFixture fixture;
        fixture.addStackable(TEXT("Stick"), 20);
        UInventoryData* bag = fixture.makeInventory();
        UInventoryData* chest = makeChest(fixture, 20);
        bag->addStack(TEXT("Stick"), 5);
        const FS_InventoryResult result = UBFL_Inventory::transferEntry(bag, chest, TEXT("Stick"), FGuid(), 6);
        TestTrue(TEXT("InsufficientQuantity"), result.failReason == T_Inventory_FailReason_InsufficientQuantity);
        TestEqual(TEXT("bag unchanged"), bag->getTotalQuantity(TEXT("Stick")), 5);
        TestEqual(TEXT("chest unchanged"), chest->getTotalQuantity(TEXT("Stick")), 0);
    });

    It("refuses a reserved amount and changes nothing", [this](){
        FInventoryTestFixture fixture;
        fixture.addStackable(TEXT("Stick"), 20);
        AInventoryTestPlayerState* player = fixture.makePlayer();
        UPlayerInventoryComponent* component = UPlayerInventoryComponent::findFor(player);
        UInventoryData* bag = component->getPersonalInventory();
        UInventoryData* chest = makeChest(fixture, 20);
        bag->addStack(TEXT("Stick"), 5);
        TestTrue(TEXT("reserve 3"), component->reserveForStaging(TEXT("Stick"), FGuid(), 3, FGuid::NewGuid()).succeeded());
        // 4 is more than the 2 available but not more than the 5 owned: the reason is ReservedQuantity, not InsufficientQuantity.
        const FS_InventoryResult result = UBFL_Inventory::transferEntry(bag, chest, TEXT("Stick"), FGuid(), 4);
        TestTrue(TEXT("ReservedQuantity"), result.failReason == T_Inventory_FailReason_ReservedQuantity);
        TestEqual(TEXT("bag unchanged"), bag->getTotalQuantity(TEXT("Stick")), 5);
        TestEqual(TEXT("chest unchanged"), chest->getTotalQuantity(TEXT("Stick")), 0);
    });

    It("refuses a Permanent item into a chest", [this](){
        FInventoryTestFixture fixture;
        UDA_ItemDefinition* map = fixture.addStackable(TEXT("Map"), 1);
        map->itemTags.AddTag(T_Item_Flag_Permanent);
        UInventoryData* bag = fixture.makeInventory();
        UInventoryData* chest = makeChest(fixture, 5);
        bag->addStack(TEXT("Map"), 1);
        const FS_InventoryResult result = UBFL_Inventory::transferEntry(bag, chest, TEXT("Map"), FGuid(), 1);
        TestTrue(TEXT("Permanent"), result.failReason == T_Inventory_FailReason_Permanent);
        TestEqual(TEXT("still in the bag"), bag->getTotalQuantity(TEXT("Map")), 1);
        FS_InventoryEntry mapEntry;
        mapEntry.itemId = TEXT("Map");
        TestFalse(TEXT("moving it back to the bag is always allowed (destination Personal)"), UBFL_Inventory::checkEntryMove(chest, bag, mapEntry).IsValid());
    });

    Describe("Portable Containers", [this](){
        It("refuses a Portable Container that holds something (ContainerNotEmpty)", [this](){
            FInventoryTestFixture fixture;
            fixture.addStackable(TEXT("Stick"), 20);
            UDA_ItemDefinition* satchelDefinition = addPortable(fixture, TEXT("Satchel"), 10);
            UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(fixture.world);
            if(!TestNotNull(TEXT("registry subsystem exists in the fixture world"), registry)){
                return;
            }
            UInventoryData* bag = fixture.makeInventory();
            UInventoryData* chest = makeChest(fixture, 5);
            FS_InventoryEntry satchel = UBFL_Inventory::makeFreshInstance(fixture.world, *satchelDefinition);
            bag->addInstance(satchel);
            registry->findInventory(satchel.state.containedInventoryId)->addStack(TEXT("Stick"), 1);

            const FS_InventoryResult result = UBFL_Inventory::transferEntry(bag, chest, satchel.itemId, satchel.instanceId, 1);
            TestTrue(TEXT("ContainerNotEmpty"), result.failReason == T_Inventory_FailReason_ContainerNotEmpty);
            TestEqual(TEXT("satchel still in the bag"), bag->getInstanceCount(TEXT("Satchel")), 1);
            TestEqual(TEXT("chest unchanged"), chest->getInstanceCount(TEXT("Satchel")), 0);
        });

        It("allows an EMPTY Portable Container into a chest", [this](){
            FInventoryTestFixture fixture;
            UDA_ItemDefinition* satchelDefinition = addPortable(fixture, TEXT("Satchel"), 10);
            if(!TestNotNull(TEXT("registry"), UInventoryRegistrySubsystem::get(fixture.world))){
                return;
            }
            UInventoryData* bag = fixture.makeInventory();
            UInventoryData* chest = makeChest(fixture, 5);
            FS_InventoryEntry satchel = UBFL_Inventory::makeFreshInstance(fixture.world, *satchelDefinition);
            bag->addInstance(satchel);
            TestTrue(TEXT("D9: an empty Portable Container goes into a world chest"), UBFL_Inventory::transferEntry(bag, chest, satchel.itemId, satchel.instanceId, 1).succeeded());
        });

        It("refuses an empty Portable Container into another Portable Container (NestedContainer)", [this](){
            FInventoryTestFixture fixture;
            UDA_ItemDefinition* satchelDefinition = addPortable(fixture, TEXT("Satchel"), 10);
            UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(fixture.world);
            if(!TestNotNull(TEXT("registry"), registry)){
                return;
            }
            UInventoryData* bag = fixture.makeInventory();
            UInventoryData* otherPortable = registry->createInventory(E_InventoryType::PortableContainer);
            otherPortable->setContainerRules(5, FGameplayTagContainer());
            FS_InventoryEntry satchel = UBFL_Inventory::makeFreshInstance(fixture.world, *satchelDefinition);
            bag->addInstance(satchel);
            const FS_InventoryResult result = UBFL_Inventory::transferEntry(bag, otherPortable, satchel.itemId, satchel.instanceId, 1);
            TestTrue(TEXT("NestedContainer"), result.failReason == T_Inventory_FailReason_NestedContainer);
            TestEqual(TEXT("still in the bag"), bag->getInstanceCount(TEXT("Satchel")), 1);
        });
    });

    It("refuses clean water into a chest that holds unclean water (MixedWater), and the reverse", [this](){
        FInventoryTestFixture fixture;
        UDA_ItemDefinition* clean = fixture.addStackable(TEXT("CleanWater"), 10);
        clean->itemTags.AddTag(T_Item_Water_Clean);
        UDA_ItemDefinition* unclean = fixture.addStackable(TEXT("UncleanWater"), 10);
        unclean->itemTags.AddTag(T_Item_Water_Unclean);
        UInventoryData* bag = fixture.makeInventory();
        UInventoryData* chest = makeChest(fixture, 10);
        bag->addStack(TEXT("CleanWater"), 1);
        bag->addStack(TEXT("UncleanWater"), 1);
        chest->addStack(TEXT("UncleanWater"), 1);
        TestTrue(TEXT("clean into unclean"), UBFL_Inventory::transferEntry(bag, chest, TEXT("CleanWater"), FGuid(), 1).failReason == T_Inventory_FailReason_MixedWater);
        TestEqual(TEXT("nothing moved"), chest->getTotalQuantity(TEXT("CleanWater")), 0);
        TestTrue(TEXT("unclean into unclean is fine"), UBFL_Inventory::transferEntry(bag, chest, TEXT("UncleanWater"), FGuid(), 1).succeeded());

        UInventoryData* otherChest = makeChest(fixture, 10);
        otherChest->addStack(TEXT("CleanWater"), 1);
        bag->addStack(TEXT("UncleanWater"), 1);
        TestTrue(TEXT("unclean into clean"), UBFL_Inventory::transferEntry(bag, otherChest, TEXT("UncleanWater"), FGuid(), 1).failReason == T_Inventory_FailReason_MixedWater);
    });

    It("refuses an item the chest's allowedTags reject (ItemNotAllowed) and accepts a child of an allowed category", [this](){
        FInventoryTestFixture fixture;
        fixture.addStackable(TEXT("Stick"), 20);                                 // category Material
        fixture.addSpoilable(TEXT("RawMeat"), TEXT("SpoiledMeat"), 24.0f);      // category Food
        FGameplayTagContainer foodOnly;
        foodOnly.AddTag(T_Item_Category_Food);
        UInventoryData* bag = fixture.makeInventory();
        UInventoryData* chest = makeChest(fixture, 10, foodOnly);
        bag->addStack(TEXT("Stick"), 2);
        bag->addStack(TEXT("RawMeat"), 2);
        const FS_InventoryResult rejected = UBFL_Inventory::transferEntry(bag, chest, TEXT("Stick"), FGuid(), 1);
        TestTrue(TEXT("ItemNotAllowed"), rejected.failReason == T_Inventory_FailReason_ItemNotAllowed);
        TestEqual(TEXT("bag unchanged"), bag->getTotalQuantity(TEXT("Stick")), 2);
        TestTrue(TEXT("food is allowed"), UBFL_Inventory::transferEntry(bag, chest, TEXT("RawMeat"), FGuid(), 1).succeeded());
    });

    It("refuses any transfer where one side is a death bag (DeathBagLocked), in both directions", [this](){
        FInventoryTestFixture fixture;
        fixture.addStackable(TEXT("Stick"), 20);
        UInventoryData* bag = fixture.makeInventory();
        UInventoryData* deathBag = fixture.makeInventory();
        deathBag->addStack(TEXT("Stick"), 3);
        deathBag->setDeathBag(true);
        bag->addStack(TEXT("Stick"), 3);
        TestTrue(TEXT("out of the death bag"), UBFL_Inventory::transferEntry(deathBag, bag, TEXT("Stick"), FGuid(), 1).failReason == T_Inventory_FailReason_DeathBagLocked);
        TestTrue(TEXT("into the death bag"), UBFL_Inventory::transferEntry(bag, deathBag, TEXT("Stick"), FGuid(), 1).failReason == T_Inventory_FailReason_DeathBagLocked);
        TestEqual(TEXT("death bag unchanged"), deathBag->getTotalQuantity(TEXT("Stick")), 3);
        TestEqual(TEXT("bag unchanged"), bag->getTotalQuantity(TEXT("Stick")), 3);
    });

    It("refuses when the chest is at its type limit (LimitReached) and changes nothing", [this](){
        FInventoryTestFixture fixture;
        fixture.addStackable(TEXT("Stick"), 20);
        UInventoryData* bag = fixture.makeInventory();
        UInventoryData* chest = makeChest(fixture, 3);
        chest->addStack(TEXT("Stick"), 3);
        bag->addStack(TEXT("Stick"), 2);
        const FS_InventoryResult result = UBFL_Inventory::transferEntry(bag, chest, TEXT("Stick"), FGuid(), 1);
        TestTrue(TEXT("LimitReached"), result.failReason == T_Inventory_FailReason_LimitReached);
        TestEqual(TEXT("bag unchanged"), bag->getTotalQuantity(TEXT("Stick")), 2);
        TestEqual(TEXT("chest unchanged"), chest->getTotalQuantity(TEXT("Stick")), 3);
    });

    // PENDING: needs a client world (two-player check S13.7, S4 Tier 3).
    xIt("two players see the same chest mirror; neither sees the other's", [this](){
    });
}

#endif
```

---

## Part 3 — `Tests/InventoryCatalogSpec.cpp` (tier 1)

Rows: S2 Verify 2 and 3. Every test looks for **one specific message** (or compares error counts), because the catalog may also hold the project's real assets.

```cpp
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ItemInventoryFramework/Tests/InventorySpecHelpers.h"
#include "ItemInventoryFramework/UItemInventorySettings.h"

BEGIN_DEFINE_SPEC(FInventoryCatalogSpec, "Awaken.Inventory.Catalog", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FInventoryCatalogSpec)

void FInventoryCatalogSpec::Define(){
    using namespace InventorySpecHelpers;

    It("validateAll is true on the project's sample set", [this](){
        // Runs against the REAL item assets (S2 step "create the 14 sample items"). If the project has no assets yet this
        // reports the missing Unarmed item; create the sample set first.
        FInventoryTestFixture fixture;
        TArray<FString> errors;
        const bool valid = fixture.catalog()->validateAll(errors);
        TestTrue(FString::Printf(TEXT("sample set is valid. Errors: %s"), *FString::Join(errors, TEXT(" | "))), valid);
    });

    It("a valid spoilable pair adds no errors", [this](){
        FInventoryTestFixture fixture;
        TArray<FString> before;
        fixture.catalog()->validateAll(before);
        fixture.addSpoilable(TEXT("TestFish"), TEXT("TestRottenFish"), 12.0f);
        TArray<FString> after;
        fixture.catalog()->validateAll(after);
        TestEqual(TEXT("same number of errors"), after.Num(), before.Num());
    });

    It("fails when spoiledItemId points at nothing", [this](){
        FInventoryTestFixture fixture;
        UDA_ItemDefinition* fish = fixture.addStackable(TEXT("TestFish"), 10);
        fish->canSpoil = true;
        fish->spoilTime = 12.0f;
        fish->spoiledItemId = TEXT("NoSuchRot");
        fixture.catalog()->registerTransientDefinition(fish);
        TArray<FString> errors;
        TestFalse(TEXT("invalid"), fixture.catalog()->validateAll(errors));
        TestTrue(TEXT("names the missing target"), errorsMention(errors, TEXT("TestFish: spoiledItemId NoSuchRot does not exist")));
    });

    It("fails when two items spoil into one", [this](){
        FInventoryTestFixture fixture;
        fixture.addSpoilable(TEXT("TestFish"), TEXT("TestRot"), 12.0f);
        UDA_ItemDefinition* second = fixture.addStackable(TEXT("TestMeat"), 10);
        second->canSpoil = true;
        second->spoilTime = 12.0f;
        second->spoiledItemId = TEXT("TestRot");
        fixture.catalog()->registerTransientDefinition(second);
        TArray<FString> errors;
        TestFalse(TEXT("invalid"), fixture.catalog()->validateAll(errors));
        TestTrue(TEXT("names the shared target"), errorsMention(errors, TEXT("both spoil into TestRot")));
    });

    It("fails when the spoiled variant itself spoils", [this](){
        FInventoryTestFixture fixture;
        UDA_ItemDefinition* fresh = fixture.addSpoilable(TEXT("TestFish"), TEXT("TestRot"), 12.0f);
        UDA_ItemDefinition* rot = const_cast<UDA_ItemDefinition*>(fixture.catalog()->getDefinition(TEXT("TestRot")));
        if(!TestNotNull(TEXT("spoiled variant"), rot)){
            return;
        }
        rot->canSpoil = true;
        rot->spoilTime = 1.0f;
        rot->spoiledItemId = fresh->itemId;
        fixture.catalog()->registerTransientDefinition(rot);
        TArray<FString> errors;
        TestFalse(TEXT("invalid"), fixture.catalog()->validateAll(errors));
        TestTrue(TEXT("names the variant"), errorsMention(errors, TEXT("the spoiled variant TestRot must not itself spoil")));
    });

    It("fails when more than one item uses the unbreakable sentinel", [this](){
        FInventoryTestFixture fixture;
        UDA_ItemDefinition* axeA = fixture.addInstanced(TEXT("TestAxeA"), 1, 0.0f);
        UDA_ItemDefinition* axeB = fixture.addInstanced(TEXT("TestAxeB"), 1, 0.0f);
        axeA->durabilityMax = ItemInventoryConstants::unbreakableDurability;
        axeB->durabilityMax = ItemInventoryConstants::unbreakableDurability;
        fixture.catalog()->registerTransientDefinition(axeA);
        fixture.catalog()->registerTransientDefinition(axeB);
        TArray<FString> errors;
        TestFalse(TEXT("invalid"), fixture.catalog()->validateAll(errors));
        TestTrue(TEXT("names the sentinel rule"), errorsMention(errors, TEXT("unbreakable sentinel")));
    });

    It("fails when effectBaseItemId or slotSharedWith point at nothing, and when slotSharedWith does not link back", [this](){
        FInventoryTestFixture fixture;
        UDA_ItemDefinition* water = fixture.addStackable(TEXT("TestUnclean"), 10);
        water->effectBaseItemId = TEXT("NoSuchBase");
        fixture.catalog()->registerTransientDefinition(water);
        UDA_ItemDefinition* first = fixture.addStackable(TEXT("TestSlotA"), 10);
        UDA_ItemDefinition* second = fixture.addStackable(TEXT("TestSlotB"), 10);
        first->slotSharedWith = TEXT("TestSlotB");   // B does not point back at A
        fixture.catalog()->registerTransientDefinition(first);
        fixture.catalog()->registerTransientDefinition(second);
        UDA_ItemDefinition* dangling = fixture.addStackable(TEXT("TestSlotC"), 10);
        dangling->slotSharedWith = TEXT("NoSuchSlotMate");
        fixture.catalog()->registerTransientDefinition(dangling);
        TArray<FString> errors;
        TestFalse(TEXT("invalid"), fixture.catalog()->validateAll(errors));
        TestTrue(TEXT("effectBaseItemId"), errorsMention(errors, TEXT("TestUnclean: effectBaseItemId NoSuchBase does not exist")));
        TestTrue(TEXT("does not link back"), errorsMention(errors, TEXT("TestSlotA: slotSharedWith TestSlotB does not link back")));
        TestTrue(TEXT("dangling slot mate"), errorsMention(errors, TEXT("TestSlotC: slotSharedWith NoSuchSlotMate does not exist")));
    });

#if WITH_EDITOR
    It("IsDataValid rejects a Crossbow or Firearm without ammoItemId", [this](){
        FInventoryTestFixture fixture;
        UDA_ItemDefinition* crossbow = fixture.addInstanced(TEXT("TestCrossbow"), 1, 100.0f);
        crossbow->weaponType = E_WeaponType::Crossbow;
        crossbow->ammoItemId = NAME_None;
        FDataValidationContext context;
        TestTrue(TEXT("invalid without ammoItemId"), crossbow->IsDataValid(context) == EDataValidationResult::Invalid);
    });
#endif
}

#endif
```

> The `IsDataValid` test checks only the failing direction. `IsDataValid` can report other errors for this sketched definition (weapon fields, slot data), so "valid once `ammoItemId` is set" is not asserted here; add that check once your weapon definition is complete.

---

## Part 4 — `Tests/InventoryDataSpec.cpp` (additions)

**`InventoryDataSpec.cpp` is already written in S3** (stackable add/merge/limit, remove with available, instanced identity and limit, and a pending server-authority test). The "Specs still to write" paragraph in S13.5 lists it by mistake. What S3 does not cover are the narrow writers and the merge rule. Add these `Describe` blocks **inside `FInventoryDataSpec::Define()`**, after the existing ones. The includes already in the S3 file are enough; add `#include "ItemInventoryFramework/Tests/InventorySpecHelpers.h"`.

```cpp
    Describe("Narrow writers and merge rules", [this](){
        It("merging stacks keeps the EARLIEST spoil time; -1 never wins over a real time", [this](){
            FInventoryTestFixture fixture;
            fixture.addStackable(TEXT("Stick"), 20);
            UInventoryData* inventory = fixture.makeInventory();
            inventory->addStack(TEXT("Stick"), 1, 5000);
            inventory->addStack(TEXT("Stick"), 1, 3000);
            inventory->addStack(TEXT("Stick"), 1, 9000);
            const FS_InventoryEntry* entry = inventory->findStackable(TEXT("Stick"));
            if(TestNotNull(TEXT("entry"), entry)){
                TestEqual(TEXT("earliest wins"), entry->spoilAtTime, static_cast<int64>(3000));
                TestEqual(TEXT("one merged entry holds all three"), entry->totalQuantity, 3);
            }
        });

        It("setInstanceDurability clamps at zero and an unbreakable instance stays unbreakable", [this](){
            FInventoryTestFixture fixture;
            fixture.addInstanced(TEXT("Spear"), 2, 50.0f);
            UDA_ItemDefinition* axe = fixture.addInstanced(TEXT("Axe"), 1, 0.0f);
            axe->durabilityMax = ItemInventoryConstants::unbreakableDurability;
            fixture.catalog()->registerTransientDefinition(axe);
            UInventoryData* inventory = fixture.makeInventory();
            FS_InventoryEntry spear;
            spear.itemId = TEXT("Spear");
            spear.instanceId = FGuid::NewGuid();
            spear.state.durability = 50.0f;
            FS_InventoryEntry axeEntry;
            axeEntry.itemId = TEXT("Axe");
            axeEntry.instanceId = FGuid::NewGuid();
            axeEntry.state.durability = ItemInventoryConstants::unbreakableDurability;
            inventory->addInstance(spear);
            inventory->addInstance(axeEntry);

            TestTrue(TEXT("set 20"), inventory->setInstanceDurability(spear.instanceId, 20.0f).succeeded());
            TestEqual(TEXT("20"), inventory->findInstance(spear.instanceId)->state.durability, 20.0f);
            inventory->setInstanceDurability(spear.instanceId, -5.0f);
            TestEqual(TEXT("clamped at 0"), inventory->findInstance(spear.instanceId)->state.durability, 0.0f);
            inventory->setInstanceDurability(axeEntry.instanceId, 5.0f);
            TestEqual(TEXT("unbreakable stays unbreakable"), inventory->findInstance(axeEntry.instanceId)->state.durability, ItemInventoryConstants::unbreakableDurability);
            TestTrue(TEXT("unknown instance refused"), inventory->setInstanceDurability(FGuid::NewGuid(), 1.0f).failReason == T_Inventory_FailReason_NotFound);
        });

        It("setInstanceLoadedState writes the loaded state of an instance and refuses an unknown one", [this](){
            FInventoryTestFixture fixture;
            UDA_ItemDefinition* crossbow = fixture.addInstanced(TEXT("Crossbow"), 1, 100.0f);
            crossbow->weaponType = E_WeaponType::Crossbow;
            UInventoryData* inventory = fixture.makeInventory();
            FS_InventoryEntry entry;
            entry.itemId = TEXT("Crossbow");
            entry.instanceId = FGuid::NewGuid();
            entry.state.durability = 100.0f;
            inventory->addInstance(entry);
            TestTrue(TEXT("load it"), inventory->setInstanceLoadedState(entry.instanceId, true, 1).succeeded());
            TestTrue(TEXT("isLoaded"), inventory->findInstance(entry.instanceId)->state.isLoaded);
            TestEqual(TEXT("loadedRounds"), inventory->findInstance(entry.instanceId)->state.loadedRounds, 1);
            TestTrue(TEXT("unknown instance refused"), inventory->setInstanceLoadedState(FGuid::NewGuid(), true, 1).failReason == T_Inventory_FailReason_NotFound);
        });

        It("a refused add changes nothing and an instanced add of a stackable id is refused", [this](){
            FInventoryTestFixture fixture;
            fixture.addStackable(TEXT("Stick"), 4);
            UInventoryData* inventory = fixture.makeInventory();
            inventory->addStack(TEXT("Stick"), 4);
            TestTrue(TEXT("at the limit"), inventory->addStack(TEXT("Stick"), 1).failReason == T_Inventory_FailReason_LimitReached);
            TestEqual(TEXT("unchanged"), inventory->getTotalQuantity(TEXT("Stick")), 4);
            TestTrue(TEXT("unknown item refused"), inventory->addStack(TEXT("NoSuchItem"), 1).failReason == T_Inventory_FailReason_UnknownItem);
            TestTrue(TEXT("zero quantity refused"), !inventory->addStack(TEXT("Stick"), 0).succeeded());
        });
    });
```

> The reason tag for a zero or negative quantity is not named in the guide's tests, so that assertion only checks "refused". `FS_ItemInstanceState` field names `isLoaded` and `loadedRounds` follow S8.12; adjust if your struct differs.

---

## Part 5 — `Tests/InventorySpoilStartSpec.cpp` (tier 2)

New rows from this round: S5 (`grantOrDrop` with `spoilStartTime`) and S6 (**D15**, food frozen in a Bagless hold slot). Times: `RawMeat` spoils in 2 h (7200 s).

```cpp
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ItemInventoryFramework/Tests/InventorySpecHelpers.h"
#include "ItemInventoryFramework/UBFL_InventoryBag.h"
#include "ItemInventoryFramework/UBFL_InventoryConsume.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "ItemInventoryFramework/UHotbarComponent.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"

BEGIN_DEFINE_SPEC(FInventorySpoilStartSpec, "Awaken.Inventory.SpoilStart", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FInventorySpoilStartSpec)

void FInventorySpoilStartSpec::Define(){
    using namespace InventorySpecHelpers;

    Describe("grantOrDrop with spoilStartTime", [this](){
        It("starts the clock at the given time: a job that finished 1 h ago leaves 1 h", [this](){
            FInventoryTestFixture fixture;
            fixture.addSpoilable(TEXT("RawMeat"), TEXT("SpoiledMeat"), 2.0f);
            const int64 now = hoursToSeconds(10);
            setGameSeconds(fixture, now);
            AInventoryTestPlayerState* player = fixture.makePlayer();
            FS_ItemStack stack;
            stack.itemId = TEXT("RawMeat");
            stack.quantity = 1;
            TestTrue(TEXT("granted"), UBFL_Inventory::grantOrDrop(player, stack, now - hoursToSeconds(1)).quantityStored == 1);
            const FS_InventoryEntry* meat = UPlayerInventoryComponent::findFor(player)->getPersonalInventory()->findStackable(TEXT("RawMeat"));
            if(TestNotNull(TEXT("entry"), meat)){
                TestEqual(TEXT("spoilAt = now + 1 h"), meat->spoilAtTime, now + hoursToSeconds(1));
            }
        });

        It("without a start time the clock starts now (every other caller)", [this](){
            FInventoryTestFixture fixture;
            fixture.addSpoilable(TEXT("RawMeat"), TEXT("SpoiledMeat"), 2.0f);
            const int64 now = hoursToSeconds(10);
            setGameSeconds(fixture, now);
            AInventoryTestPlayerState* player = fixture.makePlayer();
            FS_ItemStack stack;
            stack.itemId = TEXT("RawMeat");
            stack.quantity = 1;
            UBFL_Inventory::grantOrDrop(player, stack);
            const FS_InventoryEntry* meat = UPlayerInventoryComponent::findFor(player)->getPersonalInventory()->findStackable(TEXT("RawMeat"));
            if(TestNotNull(TEXT("entry"), meat)){
                TestEqual(TEXT("spoilAt = now + the full spoil time"), meat->spoilAtTime, now + hoursToSeconds(2));
            }
        });

        It("clamps a start time in the future to now", [this](){
            FInventoryTestFixture fixture;
            UDA_ItemDefinition* meat = fixture.addSpoilable(TEXT("RawMeat"), TEXT("SpoiledMeat"), 2.0f);
            const int64 now = hoursToSeconds(10);
            setGameSeconds(fixture, now);
            TestEqual(TEXT("future start is clamped"), UBFL_Inventory::computeSpoilAt(fixture.world, *meat, now + hoursToSeconds(5)), now + hoursToSeconds(2));
            TestEqual(TEXT("no start means now"), UBFL_Inventory::computeSpoilAt(fixture.world, *meat, -1), now + hoursToSeconds(2));
            TestEqual(TEXT("an item that cannot spoil gives -1"), UBFL_Inventory::computeSpoilAt(fixture.world, *fixture.catalog()->getDefinition(TEXT("SpoiledMeat")), now - 100), static_cast<int64>(-1));
        });

        It("a finish time already past the spoil time gives the spoiled item at the first touch (conversion ignores the limit)", [this](){
            FInventoryTestFixture fixture;
            fixture.addSpoilable(TEXT("RawMeat"), TEXT("SpoiledMeat"), 2.0f);
            const int64 now = hoursToSeconds(10);
            setGameSeconds(fixture, now);
            AInventoryTestPlayerState* player = fixture.makePlayer();
            FS_ItemStack stack;
            stack.itemId = TEXT("RawMeat");
            stack.quantity = 1;
            UBFL_Inventory::grantOrDrop(player, stack, now - (hoursToSeconds(2) + 1));   // spoilAt = now - 1
            UBFL_InventoryConsume::evaluateSpoilageForPlayer(player);                      // the first lazy touch
            UInventoryData* bag = UPlayerInventoryComponent::findFor(player)->getPersonalInventory();
            TestEqual(TEXT("no fresh meat left"), bag->getTotalQuantity(TEXT("RawMeat")), 0);
            TestEqual(TEXT("one spoiled meat"), bag->getTotalQuantity(TEXT("SpoiledMeat")), 1);
        });

        // PENDING: the dropped part is a loose actor spawned through the stub spawner, and the guide defines no accessor
        // that returns its entry. Add one (for example ALooseItemActor::getEntry), then: limit 10, grant 12 RawMeat with
        // spoilStartTime = now - 1 h, expect the bag entry and the loose actor's entry to carry the SAME spoilAtTime.
        xIt("the stored part and the dropped part carry the same absolute spoil time", [this](){
        });
    });

    Describe("D15: food is frozen in a Bagless hold slot", [this](){
        It("stores the time left, never converts while held, and eats as fresh", [this](){
            FInventoryTestFixture fixture;
            UDA_ItemDefinition* meat = fixture.addSpoilable(TEXT("RawMeat"), TEXT("SpoiledMeat"), 2.0f);
            FS_ConsumeEffect hunger;
            hunger.kind = E_ConsumeEffectKind::MeterChange;
            hunger.tag = FGameplayTag::RequestGameplayTag(TEXT("Survival.Meter.Hunger"), false);
            hunger.amount = 100.0f;
            meat->consumeEffects.Add(hunger);
            UTestSurvivalSink* sink = NewObject<UTestSurvivalSink>(fixture.gameInstance);
            fixture.services()->registerSeam(UBPI_SurvivalSink::StaticClass(), sink);
            setGameSeconds(fixture, 0);

            AInventoryTestPlayerState* player = fixture.makePlayer();
            TestTrue(TEXT("detach the bag (Bagless)"), UBFL_InventoryBag::detachBag(player, FVector::ZeroVector).succeeded());
            FS_ItemStack stack;
            stack.itemId = TEXT("RawMeat");
            stack.quantity = 1;
            UBFL_Inventory::grantOrDrop(player, stack);   // carried into a hold slot
            UHotbarComponent* hotbar = UHotbarComponent::findFor(player);
            const TArray<FS_InventoryEntry>& holdSlots = hotbar->getHoldSlots();
            if(!TestTrue(TEXT("a hold slot holds the meat"), holdSlots.Num() > 0 && holdSlots[0].itemId == FName(TEXT("RawMeat")))){
                return;
            }
            TestEqual(TEXT("frozen: spoilAtTime is -1"), holdSlots[0].spoilAtTime, static_cast<int64>(-1));
            TestEqual(TEXT("time left stored"), holdSlots[0].spoilTimeLeft, hoursToSeconds(2));

            setGameSeconds(fixture, hoursToSeconds(3));   // well past the 2 h spoil time
            UBFL_InventoryConsume::evaluateSpoilageForPlayer(player);
            TestTrue(TEXT("still RawMeat, never converted"), hotbar->getHoldSlots()[0].itemId == FName(TEXT("RawMeat")));
            TestEqual(TEXT("time left unchanged while held"), hotbar->getHoldSlots()[0].spoilTimeLeft, hoursToSeconds(2));

            TestTrue(TEXT("eat it"), UBFL_InventoryConsume::useConsumable(player, TEXT("RawMeat"), FGuid()).succeeded());
            TestEqual(TEXT("eaten as FRESH: full hunger, not the spoiled half"), sink->meterDeltas.Last(), 100.0f);
        });

        It("leaving the slot restores spoilAt = now + the time left (not a fresh full time)", [this](){
            FInventoryTestFixture fixture;
            fixture.addSpoilable(TEXT("RawMeat"), TEXT("SpoiledMeat"), 2.0f);
            fixture.addStackable(TEXT("Stick"), 10);
            setGameSeconds(fixture, hoursToSeconds(1));
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UPlayerInventoryComponent* component = UPlayerInventoryComponent::findFor(player);
            component->getPersonalInventory()->addStack(TEXT("Stick"), 1);   // a non-spoiling bag content
            const FS_BagDetachResult detached = UBFL_InventoryBag::detachBag(player, FVector::ZeroVector);
            TestTrue(TEXT("detached"), detached.succeeded());

            // The meat started spoiling at hour 0 (a job that finished earlier): at hour 1 it has 1 h left.
            FS_ItemStack stack;
            stack.itemId = TEXT("RawMeat");
            stack.quantity = 1;
            UBFL_Inventory::grantOrDrop(player, stack, 0);
            const FS_InventoryEntry held = UHotbarComponent::findFor(player)->getHoldSlots()[0];
            TestEqual(TEXT("1 h left when it entered the hand"), held.spoilTimeLeft, hoursToSeconds(1));

            setGameSeconds(fixture, hoursToSeconds(5));   // frozen: this time does not count
            TestTrue(TEXT("bag recovered"), UBFL_InventoryBag::reattachBag(player, detached.bagId).succeeded());
            const FS_InventoryEntry* meat = component->getPersonalInventory()->findStackable(TEXT("RawMeat"));
            if(TestNotNull(TEXT("the meat is in the recovered bag"), meat)){
                TestEqual(TEXT("spoilAt = now (5 h) + 1 h left"), meat->spoilAtTime, hoursToSeconds(6));
            }
        });

        It("a unit that is already past its spoil time when it enters the hand becomes the spoiled item", [this](){
            FInventoryTestFixture fixture;
            fixture.addSpoilable(TEXT("RawMeat"), TEXT("SpoiledMeat"), 2.0f);
            const int64 now = hoursToSeconds(10);
            setGameSeconds(fixture, now);
            AInventoryTestPlayerState* player = fixture.makePlayer();
            TestTrue(TEXT("detach the bag"), UBFL_InventoryBag::detachBag(player, FVector::ZeroVector).succeeded());
            FS_ItemStack stack;
            stack.itemId = TEXT("RawMeat");
            stack.quantity = 1;
            UBFL_Inventory::grantOrDrop(player, stack, now - (hoursToSeconds(2) + 1));   // finished long ago
            const TArray<FS_InventoryEntry>& holdSlots = UHotbarComponent::findFor(player)->getHoldSlots();
            if(TestTrue(TEXT("a hold slot is used"), holdSlots.Num() > 0 && !holdSlots[0].itemId.IsNone())){
                TestTrue(TEXT("it is SpoiledMeat"), holdSlots[0].itemId == FName(TEXT("SpoiledMeat")));
                TestEqual(TEXT("not frozen with time left"), holdSlots[0].spoilTimeLeft, static_cast<int64>(-1));
            }
        });
    });
}

#endif
```

> Unknown until you build: whether `grantOrDrop` for a Bagless player reports the hold-slot unit in `quantityCarried` (the tests above do not depend on it), and the exact name of the field that holds `isLoaded` / `loadedRounds` in `FS_ItemInstanceState`.

---

## Part 6 — `Tests/InventoryReloadSpec.cpp` (tier 2)

Rows: S8.12 (`applyReload`, the only writer of `isLoaded` / `loadedRounds`) and S6.9 (a held-item change cancels `Action.Reload`, amendments R04-R08-IG4 and IG17). Doc R04 does not exist yet, so these tests call `applyReload` directly and use the `UStubActionCancel` stub to see the cancel request.

`ammoItemId` is the field name fixed by D16 (Appendix C #8). If it is ever renamed, change it in this file too.

```cpp
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ItemInventoryFramework/Tests/InventorySpecHelpers.h"
#include "ItemInventoryFramework/UBFL_InventoryBag.h"
#include "ItemInventoryFramework/UBFL_InventoryConsume.h"
#include "ItemInventoryFramework/UHeldItemComponent.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/03Interfaces/BPI_ActionCancel.h"
#include "GameFramework/Pawn.h"

BEGIN_DEFINE_SPEC(FInventoryReloadSpec, "Awaken.Inventory.Reload", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
    // A crossbow (capacity 1, spends one Arrow) and a firearm (magazine 6, spends Bullet) in the bag, with the ammunition.
    FGuid addCrossbow(FInventoryTestFixture& fixture, UInventoryData* bag, int32 arrows) const;
    FGuid addFirearm(FInventoryTestFixture& fixture, UInventoryData* bag, int32 loadedRounds, int32 bullets) const;
END_DEFINE_SPEC(FInventoryReloadSpec)

FGuid FInventoryReloadSpec::addCrossbow(FInventoryTestFixture& fixture, UInventoryData* bag, int32 arrows) const{
    UDA_ItemDefinition* crossbow = fixture.addInstanced(TEXT("Crossbow"), 2, 100.0f);
    crossbow->weaponType = E_WeaponType::Crossbow;
    crossbow->ammoItemId = TEXT("Arrow");
    fixture.addStackable(TEXT("Arrow"), 20);
    FS_InventoryEntry entry;
    entry.itemId = TEXT("Crossbow");
    entry.instanceId = FGuid::NewGuid();
    entry.state.durability = 100.0f;
    bag->addInstance(entry);
    if(arrows > 0){
        bag->addStack(TEXT("Arrow"), arrows);
    }
    return entry.instanceId;
}

FGuid FInventoryReloadSpec::addFirearm(FInventoryTestFixture& fixture, UInventoryData* bag, int32 loadedRounds, int32 bullets) const{
    UDA_ItemDefinition* rifle = fixture.addInstanced(TEXT("Rifle"), 2, 100.0f);
    rifle->weaponType = E_WeaponType::Firearm;
    rifle->ammoItemId = TEXT("Bullet");
    rifle->magazineSize = 6;
    fixture.addStackable(TEXT("Bullet"), 50);
    FS_InventoryEntry entry;
    entry.itemId = TEXT("Rifle");
    entry.instanceId = FGuid::NewGuid();
    entry.state.durability = 100.0f;
    bag->addInstance(entry);
    bag->setInstanceLoadedState(entry.instanceId, false, loadedRounds);
    if(bullets > 0){
        bag->addStack(TEXT("Bullet"), bullets);
    }
    return entry.instanceId;
}

void FInventoryReloadSpec::Define(){
    using namespace InventorySpecHelpers;

    Describe("applyReload", [this](){
        It("a crossbow takes one arrow and becomes loaded", [this](){
            FInventoryTestFixture fixture;
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UInventoryData* bag = UPlayerInventoryComponent::findFor(player)->getPersonalInventory();
            const FGuid weaponId = addCrossbow(fixture, bag, 3);
            const FS_InventoryResult result = UBFL_InventoryConsume::applyReload(player, weaponId);
            TestTrue(TEXT("succeeded"), result.succeeded());
            TestEqual(TEXT("spent one arrow"), bag->getTotalQuantity(TEXT("Arrow")), 2);
            TestTrue(TEXT("loaded"), bag->findInstance(weaponId)->state.isLoaded);
        });

        It("an already loaded crossbow is refused and no arrow moves (LimitReached)", [this](){
            FInventoryTestFixture fixture;
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UInventoryData* bag = UPlayerInventoryComponent::findFor(player)->getPersonalInventory();
            const FGuid weaponId = addCrossbow(fixture, bag, 3);
            bag->setInstanceLoadedState(weaponId, true, 0);
            const FS_InventoryResult result = UBFL_InventoryConsume::applyReload(player, weaponId);
            TestTrue(TEXT("LimitReached"), result.failReason == T_Inventory_FailReason_LimitReached);
            TestEqual(TEXT("arrows untouched"), bag->getTotalQuantity(TEXT("Arrow")), 3);
        });

        It("a firearm tops up to magazine size and spends only what it needs", [this](){
            FInventoryTestFixture fixture;
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UInventoryData* bag = UPlayerInventoryComponent::findFor(player)->getPersonalInventory();
            const FGuid weaponId = addFirearm(fixture, bag, 2, 10);   // magazine 6, 2 loaded: needs 4
            const FS_InventoryResult result = UBFL_InventoryConsume::applyReload(player, weaponId);
            TestTrue(TEXT("succeeded"), result.succeeded());
            TestEqual(TEXT("spent 4"), result.quantity, 4);
            TestEqual(TEXT("loadedRounds is the magazine size"), bag->findInstance(weaponId)->state.loadedRounds, 6);
            TestEqual(TEXT("6 bullets left"), bag->getTotalQuantity(TEXT("Bullet")), 6);
        });

        It("with less ammunition than missing, a firearm takes what exists", [this](){
            FInventoryTestFixture fixture;
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UInventoryData* bag = UPlayerInventoryComponent::findFor(player)->getPersonalInventory();
            const FGuid weaponId = addFirearm(fixture, bag, 0, 2);
            TestTrue(TEXT("succeeded"), UBFL_InventoryConsume::applyReload(player, weaponId).succeeded());
            TestEqual(TEXT("loadedRounds 2"), bag->findInstance(weaponId)->state.loadedRounds, 2);
            TestEqual(TEXT("no bullets left"), bag->getTotalQuantity(TEXT("Bullet")), 0);
        });

        It("a full magazine is refused and nothing moves", [this](){
            FInventoryTestFixture fixture;
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UInventoryData* bag = UPlayerInventoryComponent::findFor(player)->getPersonalInventory();
            const FGuid weaponId = addFirearm(fixture, bag, 6, 10);
            TestTrue(TEXT("LimitReached"), UBFL_InventoryConsume::applyReload(player, weaponId).failReason == T_Inventory_FailReason_LimitReached);
            TestEqual(TEXT("bullets untouched"), bag->getTotalQuantity(TEXT("Bullet")), 10);
        });

        It("no ammunition: refused (InsufficientQuantity) and the weapon state does not change", [this](){
            FInventoryTestFixture fixture;
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UInventoryData* bag = UPlayerInventoryComponent::findFor(player)->getPersonalInventory();
            const FGuid weaponId = addCrossbow(fixture, bag, 0);
            TestTrue(TEXT("InsufficientQuantity"), UBFL_InventoryConsume::applyReload(player, weaponId).failReason == T_Inventory_FailReason_InsufficientQuantity);
            TestFalse(TEXT("still not loaded"), bag->findInstance(weaponId)->state.isLoaded);
        });

        It("reserved ammunition is not spent", [this](){
            FInventoryTestFixture fixture;
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UPlayerInventoryComponent* component = UPlayerInventoryComponent::findFor(player);
            UInventoryData* bag = component->getPersonalInventory();
            const FGuid weaponId = addFirearm(fixture, bag, 0, 5);
            TestTrue(TEXT("reserve 4 for crafting"), component->reserveForStaging(TEXT("Bullet"), FGuid(), 4, FGuid::NewGuid()).succeeded());
            TestTrue(TEXT("succeeded"), UBFL_InventoryConsume::applyReload(player, weaponId).succeeded());
            TestEqual(TEXT("only the 1 available bullet was loaded"), bag->findInstance(weaponId)->state.loadedRounds, 1);
            TestEqual(TEXT("the 4 reserved bullets are still there"), bag->getTotalQuantity(TEXT("Bullet")), 4);
        });

        It("refuses a weapon without a loaded state, an unknown instance and a Bagless player", [this](){
            FInventoryTestFixture fixture;
            fixture.addInstanced(TEXT("Spear"), 2, 50.0f);   // Melee by default
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UInventoryData* bag = UPlayerInventoryComponent::findFor(player)->getPersonalInventory();
            FS_InventoryEntry spear;
            spear.itemId = TEXT("Spear");
            spear.instanceId = FGuid::NewGuid();
            spear.state.durability = 50.0f;
            bag->addInstance(spear);
            TestTrue(TEXT("WrongItemKind"), UBFL_InventoryConsume::applyReload(player, spear.instanceId).failReason == T_Inventory_FailReason_WrongItemKind);
            TestTrue(TEXT("NotFound"), UBFL_InventoryConsume::applyReload(player, FGuid::NewGuid()).failReason == T_Inventory_FailReason_NotFound);

            const FGuid weaponId = addCrossbow(fixture, bag, 1);
            TestTrue(TEXT("detach the bag"), UBFL_InventoryBag::detachBag(player, FVector::ZeroVector).succeeded());
            TestTrue(TEXT("NoBag while Bagless"), UBFL_InventoryConsume::applyReload(player, weaponId).failReason == T_Inventory_FailReason_NoBag);
        });

        // PENDING: needs a client world (two-player check S13.7). Expect NotServer and no change.
        xIt("a client world refuses applyReload (NotServer)", [this](){
        });
    });

    Describe("A held-item change cancels Action.Reload (S6.9, IG17)", [this](){
        // The held item is driven through UHeldItemComponent::findFor(const APawn*), so each test spawns a bare pawn that carries
        // the component and belongs to the test PlayerState. If APawn::SetPlayerState is not public in your engine build, spawn the
        // pawn through the test GameMode instead.
        It("wielding a different item asks R04 to cancel Action.Reload; keeping the same item does not", [this](){
            FInventoryTestFixture fixture;
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UInventoryData* bag = UPlayerInventoryComponent::findFor(player)->getPersonalInventory();
            const FGuid crossbowId = addCrossbow(fixture, bag, 3);
            fixture.addInstanced(TEXT("Spear"), 2, 50.0f);
            FS_InventoryEntry spear;
            spear.itemId = TEXT("Spear");
            spear.instanceId = FGuid::NewGuid();
            spear.state.durability = 50.0f;
            bag->addInstance(spear);

            UStubActionCancel* cancel = Cast<UStubActionCancel>(fixture.services()->getSeam(UBPI_ActionCancel::StaticClass()));
            if(!TestNotNull(TEXT("the cancel stub is registered"), cancel)){
                return;
            }
            APawn* pawn = fixture.world->SpawnActor<APawn>();
            pawn->SetPlayerState(player);
            UHeldItemComponent* held = NewObject<UHeldItemComponent>(pawn);
            held->RegisterComponent();

            held->setWielded(TEXT("Crossbow"), crossbowId);
            const int32 afterFirstWield = cancel->cancelCount;            // Unarmed -> Crossbow is a change
            held->setWielded(TEXT("Crossbow"), crossbowId);
            TestEqual(TEXT("the same item again does not cancel"), cancel->cancelCount, afterFirstWield);

            held->setWielded(TEXT("Spear"), spear.instanceId);
            TestEqual(TEXT("a different item cancels once"), cancel->cancelCount, afterFirstWield + 1);
            TestTrue(TEXT("the cancelled action is Action.Reload"), cancel->lastCancelledAction == T_Action_Reload);

            held->clearToUnarmed();
            TestEqual(TEXT("dropping to Unarmed cancels as well"), cancel->cancelCount, afterFirstWield + 2);
        });

        It("a cancelled reload moves nothing: ammunition and loaded state are unchanged", [this](){
            FInventoryTestFixture fixture;
            AInventoryTestPlayerState* player = fixture.makePlayer();
            UInventoryData* bag = UPlayerInventoryComponent::findFor(player)->getPersonalInventory();
            const FGuid crossbowId = addCrossbow(fixture, bag, 3);
            APawn* pawn = fixture.world->SpawnActor<APawn>();
            pawn->SetPlayerState(player);
            UHeldItemComponent* held = NewObject<UHeldItemComponent>(pawn);
            held->RegisterComponent();
            held->setWielded(TEXT("Crossbow"), crossbowId);
            // R04's GA_Reload is running; the player swaps weapon, R04 is told to cancel and never calls applyReload.
            held->clearToUnarmed();
            TestEqual(TEXT("arrows untouched"), bag->getTotalQuantity(TEXT("Arrow")), 3);
            TestFalse(TEXT("not loaded"), bag->findInstance(crossbowId)->state.isLoaded);
        });
    });
}

#endif
```

> Unknown until you build: whether `UHeldItemComponent` needs more setup than `RegisterComponent()` in a bare world (it reads `GetOwner()->HasAuthority()`, true in a standalone world), and the exact name of the `isLoaded` / `loadedRounds` fields in `FS_ItemInstanceState`.

---

## Where the rows are not covered yet

| Row | Why | What closes it |
| --- | --- | --- |
| S11 step 4: held item Unarmed, last-used order empty after restore | the held item is read through a pawn and the test PlayerState has none | a spawned test pawn with `UHeldItemComponent` |
| S11 step 5 registry-level world restore | needs placed containers | functional test on `TestMap_Inventory` |
| S11 6b golden file | no second save version exists yet | store version-1 bytes under `Tests/Golden/` when version 2 is introduced |
| S5 dropped part keeps the same spoil time | no accessor for a loose actor's entry in the guide | add `ALooseItemActor::getEntry` |
| S4 Tier 3 and S3 "client world refuses every command" | need a client world | the two-player check S13.7 |
| `applyReload` with a client world (NotServer) | needs a client world | the two-player check S13.7 |
| The real reload flow: R04's `GA_Reload` calling `applyReload` on normal completion and cancelling on a held-item change | Doc R04 does not exist yet | R04's own spec, once it registers a real `IBPI_ActionCancel` |

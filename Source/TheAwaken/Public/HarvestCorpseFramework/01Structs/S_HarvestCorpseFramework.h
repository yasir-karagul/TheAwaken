#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "HarvestCorpseFramework/00Enums/E_HarvestCorpseFramework.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "S_HarvestCorpseFramework.generated.h"

class AActor;
class APlayerState;

// B08 §6. One line of a deterministic harvest table: always exactly this, for this archetype (3.1).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HarvestYieldEntry{
    GENERATED_BODY()

    // An R01 item id. The harvest only grants a reference to it (§0.2).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest") FName itemId;
    // Before the tool or bare-handed multiplier (3.2, A98).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = "1")) int32 quantity = 1;
};

// ---- Message payloads (B08 §8, HD12). Gameplay Messages are local to the machine that sends them (Doc02 19.2). ----

// Harvest.CorpseSpawned. Server only on the host, and local on every machine from the corpse's replicated archetype (HD12).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HarvestCorpseSpawnedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Harvest") FGameplayTag archetypeTag;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") FVector location = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") TObjectPtr<AActor> corpse = nullptr;
};

// Harvest.Completed. Server, then local to the owning player (B08 §8). itemsGranted is what the profile gave, after rounding;
// the three counts say where it went (R01 FS_GrantResult: bag, ground, hands).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HarvestCompletedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Harvest") TObjectPtr<APlayerState> player = nullptr;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") FGameplayTag archetypeTag;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") TArray<FS_ItemStack> itemsGranted;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") int32 quantityStored = 0;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") int32 quantityDropped = 0;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") int32 quantityCarried = 0;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") E_HarvestToolKind toolKind = E_HarvestToolKind::BareHanded;
};

// Harvest.Tree.Changed (PROPOSED, HD12). Local on every machine, raised from the cut-tree carrier.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HarvestTreeChangedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Harvest") FGuid treeId;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") E_TreeState state = E_TreeState::Standing;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") int32 stage = 0;
};

// ---- Trees (B08 3.5, 3.6) ----

// B08 3.6 "the record". Host only; saved in the World save (HD23). Only trees that are not standing have one.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TreeRecord{
    GENERATED_BODY()

    // Kind 3 id (Doc02 19.3, A102 ST-12): type + position on the grid. Never renamed (Doc02 19.8 rule 5).
    UPROPERTY(SaveGame) FGuid treeId;
    UPROPERTY(SaveGame) FName treeTypeId;
    // Kept so the regrowth box can be built while the area is unloaded (HD21).
    UPROPERTY(SaveGame) FVector location = FVector::ZeroVector;
    UPROPERTY(SaveGame) float yaw = 0.0f;
    UPROPERTY(SaveGame) E_TreeState state = E_TreeState::Stump;
    // 0 = a bare stump; stageCount = standing (the record is then removed).
    UPROPERTY(SaveGame) int32 stage = 0;
    // 3.5: "the game time at which it was cut is saved with the tree". Absolute R12 game seconds (Doc02 19.4).
    UPROPERTY(SaveGame) int64 cutGameTime = 0;
    // The R12 day count at the cut: where the day-by-day evaluation starts (HD24). The counting itself uses cutGameTime (HD20).
    UPROPERTY(SaveGame) int64 cutDay = 0;
    // Rolled once, when the tree was cut (A106 S3-F20).
    UPROPERTY(SaveGame) int32 regrowDays = 0;
    // Days a blocked spot postponed the regrowth (HD21).
    UPROPERTY(SaveGame) int32 postponedDays = 0;
    // The last day this record was evaluated (HD24).
    UPROPERTY(SaveGame) int64 lastEvaluatedDay = 0;

    bool isWaitingToRegrow() const{
        return state == E_TreeState::Stump;
    }
};

// The snapshot of the World participant Harvest.Trees, version 1 (HD23).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HarvestTreesSaveSnapshot{
    GENERATED_BODY()

    UPROPERTY(SaveGame) TArray<FS_TreeRecord> trees;
};

// What every machine knows about a cut tree (HD22). Replicated in UCutTreesCarrierComponent. A standing tree has no entry.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_CutTreeView{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Harvest") FGuid treeId;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") E_TreeState state = E_TreeState::Stump;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") int32 stage = 0;
};

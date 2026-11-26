// Difficulty Framework (Doc B13 3.2): one Primary Data Asset per difficulty.
// Numbers and flags only, never runtime state. Four assets exist:
// DA_Difficulty_Normal, DA_Difficulty_Hard, DA_Difficulty_Survival, DA_Difficulty_Peaceful.
// Every value lives in those assets and nowhere else (Doc00 2.7).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DifficultyFramework/00Enums/E_DifficultyFramework.h"
#include "DifficultyProfile.generated.h"

class FDataValidationContext;

UCLASS(BlueprintType)
class THEAWAKEN_API UDifficultyProfile : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    // Which difficulty this asset describes. Used for asset lookup. PROPOSED field.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty", meta=(Categories="Difficulty"))
    FGameplayTag difficultyTag;

    // Scales enemy maximum health, guards included.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Enemies")
    float enemyHealthMultiplier = 1.0f;

    // Scales damage enemies deal. Applied once, by Doc R03 damage step 5, and nowhere else.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Enemies")
    float enemyDamageMultiplier = 1.0f;

    // Scales enemy population and garrison counts. Never applied to guards.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Enemies")
    float enemyCountMultiplier = 1.0f;

    // Guards spawned when a player respawns at a clear enemy base. This is the whole count.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Enemies")
    int32 guardCount = 0;

    // How dead friendly NPCs return.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Friendly NPCs")
    E_NPCRespawnRule friendlyNPCRespawnRule = E_NPCRespawnRule::AfterNSleeps;

    // Sleeps before a friendly NPC returns. Used with AfterNSleeps only.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Friendly NPCs")
    int32 sleepCount = 0;

    // False on Peaceful: no hostile spawns (harmless wildlife stays).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Rules")
    bool enemiesExist = true;

    // False on Peaceful.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Rules")
    bool deathAllowed = true;

    // Minimum health where death is not allowed: the player on Peaceful, and an
    // Essential NPC on every difficulty. 1 of 100 on all four profiles.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Rules")
    float healthFloor = 1.0f;

    // Survival meters that tick (leaf tags Survival.Meter.Hunger, .Thirst, .Fatigue, .Illness).
    // On Peaceful the player's options filter this list further.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Rules", meta=(Categories="Survival.Meter"))
    FGameplayTagContainer activeMeters;

    // Grants every Blueprint, Recipe and Ability unlock and all helper NPCs.
    // Never a Progression.Story.* tag.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Rules")
    bool unlockEverything = false;

    // Collected items skip hauling. False on all four difficulties.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Rules")
    bool directToInventory = false;

    // Whether story parts are active. False on Peaceful.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Rules")
    bool questsEnabled = true;

    // How many days earlier late-game enemies and bosses spawn. PLACEHOLDER 0 on all four.
    // It only moves the minimum day; escalation by DaysPassed stays in Doc R12 3.3.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Difficulty|Rules")
    int32 lateGameSpawnDayShift = 0;

    // The Asset Manager type of every profile. The default type of a native Primary Data
    // Asset is its class name without the U ("DifficultyProfile"), so add that type under
    // Project Settings > Asset Manager > Primary Asset Types to Scan (Doc02 19.8).
    static FPrimaryAssetType getPrimaryAssetType();

    // Reads difficultyTag and returns which E_Difficulty it names.
    // Returns false when the tag is empty or is not one of the four identifier tags.
    bool tryGetDifficulty(E_Difficulty& outDifficulty) const;

    // Set-level data check (Doc02 19.8): exactly one profile for each E_Difficulty.
    // Returns true when the set is fine; otherwise fills errors, one sentence each.
    // Pure function, so an editor validator or a test can call it too.
    static bool validateProfileSet(const TArray<const UDifficultyProfile*>& profileList, TArray<FString>& errors);

#if WITH_EDITOR
    // Per-asset data check (Doc02 19.8; rules PROPOSED, guide step 5).
    // IsDataValid is a name Unreal defines (Doc02 20.5).
    virtual EDataValidationResult IsDataValid(FDataValidationContext& context) const override;
#endif
};

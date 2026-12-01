// Public/AINPCFramework/DA_GroupProfile.h
// Doc B12 8.2, guide Step 13. What morale does is data per group profile: there is no "50 percent casualties triggers flee" in code (3.8).
// Primary asset type GroupProfile.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "DA_GroupProfile.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_GroupProfile : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Morale") E_GroupMoraleProfile moraleProfile = E_GroupMoraleProfile::Normal;
    // The morale deltas per event (3.8). Negative lowers morale. Values are grey-box.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Morale") float casualtyMoraleDelta = -0.15f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Morale") float woundedMemberMoraleDelta = -0.05f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Morale") float leaderDeathMoraleDelta = -0.3f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Morale") float outnumberedMoraleDelta = -0.1f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Morale") float wonMoraleDelta = 0.2f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Morale") float lostMoraleDelta = -0.2f;
    // At or below this morale the group gets a Retreat command; at or below panicBelowMorale each member's fear rises (inclusive). -1 = never.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Morale") float retreatAtOrBelowMorale = 0.3f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Morale") float panicAtOrBelowMorale = -1.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0")) float panicFearIncrease = 1.0f;

    // 3.7: the outcomes of a leader's death as a weighted list.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Leadership") TArray<FS_LeaderDeathOutcomeRow> leaderDeathOutcomes;
    // The commands the leader may issue (an AI.Command.* container).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Leadership", meta = (Categories = "AI.Command")) FGameplayTagContainer allowedCommands;
};

// Public/AINPCFramework/DA_DutyDefinition.h
// PROPOSED (guide, problem 34). 3.10: duties are data-driven definitions, not one hardcoded AI class per duty. Primary asset type DutyDefinition.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "StateTreeReference.h"
#include "DA_DutyDefinition.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_DutyDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Duty", meta = (Categories = "AI.Duty")) FGameplayTag dutyTag;
    // The subtree linked into the root tree's AI.Duty.Current state (UStateTreeComponent::AddLinkedStateTreeOverrides).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Duty") FStateTreeReference subtree;
    // The duty's parameters (read by the duty subtree through UGoalComponent).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Parameters") FGameplayTag workSpotQueryTag;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Parameters") FGameplayTag patrolRouteTag;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Parameters") FGameplayTag gatherResourceTag;
};

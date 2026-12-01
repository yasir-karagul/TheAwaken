// Public/AINPCFramework/DA_FactionDefinition.h
// Doc B12 8.2. One asset per faction. Exactly one asset has factionTag Faction.Player (3.5). A pair that is missing reads Neutral; the relation is
// read from both sides and the data check fails when the two sides disagree. Primary asset type FactionDefinition.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "DA_FactionDefinition.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_FactionDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Faction", meta = (Categories = "Faction")) FGameplayTag factionTag;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Faction") TArray<FS_FactionRelation> relations;

    // The relation this asset states toward another faction, or false when it states none.
    bool findRelation(const FGameplayTag& otherFactionTag, E_FactionRelationship& outRelation) const;
};

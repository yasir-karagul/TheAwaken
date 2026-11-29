#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "BuildingFramework/00Enums/E_BuildingFramework.h"
#include "BPI_Buildable.generated.h"

class UDA_BuildingPieceDefinition;

UINTERFACE(BlueprintType)
class UBPI_Buildable : public UInterface{
    GENERATED_BODY()
};

// B01 6.1. Implemented by ABuildingPieceActor. Combat (Doc R03) calls applyDamage when a piece is hit, so Building never needs
// to know how the hit was resolved.
class THEAWAKEN_API IBPI_Buildable{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") E_BuildPieceCategory getPieceCategory() const;
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") const UDA_BuildingPieceDefinition* getDefinition() const;
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") float getCurrentDurability() const;
    // Command, server only. Translates combat damage into durability loss (B01 6.1). sourceTag is the DamageType.* tag.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") void applyDamage(float amount, FGameplayTag sourceTag);
};

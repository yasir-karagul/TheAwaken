#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_StructuralNode.generated.h"

UINTERFACE(BlueprintType)
class UBPI_StructuralNode : public UInterface{
    GENERATED_BODY()
};

// B01 6.2. The narrow view of one node of the support graph. ABuildingPieceActor implements it by asking UBuildingSubsystem,
// which owns the graph (the graph itself is FBuildingSupportGraph, BU2, and works on records, not actors: 3.14).
class THEAWAKEN_API IBPI_StructuralNode{
    GENERATED_BODY()

public:
    // The pieces that hold this one up (its parents in the graph).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") TArray<FGuid> getSupportedBy() const;
    // The pieces this one holds up (its children).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") TArray<FGuid> getSupporting() const;
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") bool isAnchor() const;
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") float getIntegrityScore() const;
};

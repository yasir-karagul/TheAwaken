#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ItemTransportFramework/00Enums/E_ItemTransportFramework.h"
#include "DA_TransportLinkDefinition.generated.h"

class UStaticMesh;

// B09 §6: one line type. A new line type is a new asset (plus its B01 piece), never new code (Doc02 19.8).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_TransportLinkDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("TransportLink"));
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), lineDefinitionId);
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& context) const override;
#endif

    // TD2: the B01 piece id of this line (Rope, Slider, AdvancedSlider). The line record stores it. Never rename after release.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName lineDefinitionId;
    // §5: cosmetic only (3.1).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") E_TransportPresentation presentation = E_TransportPresentation::Rope;

    // A104 (B09-06): the traversal time is the length divided by this, in centimetres per second. Slope ignored (version one).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "1")) float travelSpeed = 500.0f;
    // §6 Capacity: units in one packet (TD5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "1")) int32 capacity = 10;
    // Q1-Q21 amendment MaxDistance (rope 3000, slider 6000). Must equal the B01 piece's maxLineDistance (TD2).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "100")) float maxDistance = 3000.0f;
    // 3.6: an advanced line runs both ways whatever the height difference.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel") bool runsBothWays = false;
    // 3.10 (X-15), TD6: packets in transit on one line at the same time.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "1")) int32 maxPacketsInTransit = 4;

    // TD9: the landing spot is this far back from an end point along the line, then down onto the ground.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Landing", meta = (ClampMin = "0")) float landingInset = 150.0f;

    // TD27: what a packet looks like (a basket, a crate). Empty = the engine cube.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") TSoftObjectPtr<UStaticMesh> packetMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") FVector packetMeshScale = FVector(0.3f);

    // 3.1: TraversalDuration of a line of this type and this length, in seconds.
    float getTraversalDuration(float length) const{
        return length / FMath::Max(1.0f, travelSpeed);
    }
};

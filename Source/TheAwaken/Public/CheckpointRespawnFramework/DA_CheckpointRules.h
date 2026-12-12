#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFrameworkClassTable/AwakenNetRestComponent.h"   // E_NetRestMode (FIX-4)
#include "DA_CheckpointRules.generated.h"

// Every number of Doc B02 (CD21). One asset, set in Project Settings -> Awaken Checkpoint. All values PROPOSED unless noted.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_CheckpointRules : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("CheckpointRules"));
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), GetFName());
    }

    // Loaded from the settings; never null in a configured project. Logs an error once and returns the defaults otherwise.
    static const UDA_CheckpointRules* get();

    // ---- Downed (3.5) ----
    // Real time (S2-F06). Must be shorter than UAwakenSaveSettings::awayHoldSeconds (S2-F07).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed", meta = (ClampMin = "1", Units = "s")) float bleedOutSeconds = 60.0f;
    // Percent of max HP after a revive (3.5). A revive keeps this; the respawn percents do not apply.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed", meta = (ClampMin = "1", ClampMax = "100")) float downedRevivePercent = 30.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed", meta = (ClampMin = "0.1", Units = "s")) float reviveHoldSeconds = 5.0f;

    // ---- respawn (3.2, designer-approved names, A98; minimums, S2-F16) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (ClampMin = "0", ClampMax = "100")) float respawnHealthPercent = 50.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (ClampMin = "0", ClampMax = "100")) float respawnMeterPercent = 50.0f;
    // CD8: how long the dead body stays after the new pawn is spawned.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (ClampMin = "0", Units = "s")) float deadBodyLingerSeconds = 5.0f;
    // CD12: distance between players Restrained at the same checkpoint.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (ClampMin = "30")) float restrainSpacing = 120.0f;

    // ---- Arriving (3.6) ----
    // ArrivalWaitSeconds: the limit per rung of the ladder.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arriving", meta = (ClampMin = "1", Units = "s")) float arrivalWaitSeconds = 20.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arriving", meta = (ClampMin = "0.05", Units = "s")) float arrivalCheckInterval = 0.25f;
    // After the last rung: released free and immune this long (3.6 "immune for a short data time").
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arriving", meta = (ClampMin = "0", Units = "s")) float releaseImmuneSeconds = 5.0f;

    // ---- the bag (3.6, 4.3, 10.2) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bag", meta = (ClampMin = "0.1", Units = "s")) float bagPickupHoldSeconds = 2.0f;
    // 10.2 S2-F04: a failed detach is retried on the next server steps up to this limit.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bag", meta = (ClampMin = "0")) int32 bagDetachRetryLimit = 3;
    // 3.6: a bag whose ground went away settles; over water or lava it moves to valid ground within this radius.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bag", meta = (ClampMin = "0")) float bagResettleRadius = 500.0f;
    // D2 (FIX-4, OPT-CHK-001): Sleep = dormant once placed (a bag only moves when resettled); LowRate = never dormant, bagLowRateHz.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bag") E_NetRestMode bagRestMode = E_NetRestMode::Sleep;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bag", meta = (ClampMin = "1", Units = "Hz")) float bagLowRateHz = 2.0f;
    // D3: net cull distance of a death bag. Starting value 80 m: the top of the loose-item and corpse band, since a bag is what a
    // player walks back to find. 0 = the engine default (150 m). To be confirmed by testing like every D3 number.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bag", meta = (ClampMin = "0", Units = "cm")) float bagCullDistanceCm = 8000.0f;

    // The run-time data check (Doc02 19.8). Returns the errors; empty = valid.
    TArray<FString> validate() const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& context) const override;
#endif
};

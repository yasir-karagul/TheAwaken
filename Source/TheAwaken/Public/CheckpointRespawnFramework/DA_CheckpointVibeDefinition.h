#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DA_CheckpointVibeDefinition.generated.h"

class UAnimMontage;

// B02 3.3 / 8.1: how a respawn at a checkpoint looks. A new flavour is a new asset, never new code.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_CheckpointVibeDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vibe", meta = (Categories = "Checkpoint.Vibe")) FGameplayTag vibeTag;
    // Round-4 amendment: the intro is a Doc R17 scene, played with source Cinematic.Source.Checkpoint. Empty = no scene.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vibe", meta = (Categories = "Cinematic.Scene")) FGameplayTag sceneTag;
    // 8.1 SpawnTransformOverride: relative to the checkpoint (a burrow mesh of a monster nest). Identity = the checkpoint itself.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vibe") FTransform spawnOffset;
    // Enemy checkpoints only: the restraint pose and the escape animation (Doc R07 plays them).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restrained") TSoftObjectPtr<UAnimMontage> restrainPose;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restrained") TSoftObjectPtr<UAnimMontage> escapeAnimation;
    // Designer-confirmed 3 seconds, a tuning value (4.5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restrained", meta = (ClampMin = "0.1", Units = "s")) float escapeHoldSeconds = 3.0f;
    // 3.2 / 3.6 (S2-F28): exempt from the over-water rule, and never gets guards.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vibe") bool isUnderwater = false;
};

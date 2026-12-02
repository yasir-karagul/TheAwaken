#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DA_CharacterMeshPool.generated.h"

class USkeletalMesh;
class USkeleton;

// R07 3.1: the cosmetic meshes a player may get. The host picks one at random on every join; nothing is saved.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_CharacterMeshPool : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(TEXT("CharacterMeshPool"), GetFName());
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    // Every mesh uses the one project skeleton (R07 0.1).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meshes") TArray<TSoftObjectPtr<USkeletalMesh>> meshes;
    // The project skeleton. A mesh on any other skeleton fails the data check.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meshes") TSoftObjectPtr<USkeleton> projectSkeleton;
};

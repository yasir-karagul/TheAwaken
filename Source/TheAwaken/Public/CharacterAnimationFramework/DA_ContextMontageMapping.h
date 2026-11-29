#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CharacterAnimationFramework/01Structs/S_CharacterAnimationFramework.h"
#include "DA_ContextMontageMapping.generated.h"

// PROPOSED (guide, Step 15.1): the context montages (sleep, harvest, the build gesture, the escape hold, a weapon break).
// The AnimInstance subscribes to every source message and plays; it never decides when (R07 3.10).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_ContextMontageMapping : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(TEXT("ContextMontageMapping"), GetFName());
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mapping") TArray<FS_ContextMontageRow> rows;
};

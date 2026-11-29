#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "DA_CheckpointList.generated.h"

// B02 3.6 (PROPOSED): every checkpoint of one map as data, so the host knows them all without loading them.
// Filled by Awaken.Checkpoint.BuildList in the editor (CP10.1). Listed in Project Settings -> Awaken Checkpoint.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_CheckpointList : public UDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoints") TSoftObjectPtr<UWorld> map;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoints") TArray<FS_CheckpointRecord> records;

#if WITH_EDITOR
    // S2-F15: "a build without one fails the check". Data validation runs this on every list (UBFL_CheckpointValidation).
    virtual EDataValidationResult IsDataValid(FDataValidationContext& context) const override;
#endif
};

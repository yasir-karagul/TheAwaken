#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "AudioFramework/01Structs/S_AudioFramework.h"
#include "DA_SurfaceMap.generated.h"

class UPhysicalMaterial;

// Physical material to surface tag (Doc R09 3.6, Step 10).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_SurfaceMap : public UDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FS_SurfaceEntry> entries;

    // Used when the trace hits nothing or hits a material that is not in the list.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Categories="Audio.Surface"))
    FGameplayTag defaultSurface;

    // The entry for a material, or null. Compares asset paths, so the material need not be loaded by the map.
    const FS_SurfaceEntry* findEntry(const UPhysicalMaterial* material) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};

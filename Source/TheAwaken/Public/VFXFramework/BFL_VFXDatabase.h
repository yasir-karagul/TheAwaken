#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BFL_VFXDatabase.generated.h"

class UDA_VFXEffectDefinition;

UCLASS()
class THEAWAKEN_API UBFL_VFXDatabase : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    // Loads every definition of the VFXEffect asset type. The handle keeps them loaded.
    // Returns how many were loaded. Called once by UVFXSubsystem.
    static int32 loadDefinitions(TArray<UDA_VFXEffectDefinition*>& definitions, TSharedPtr<FStreamableHandle>& handle);

    // Tag to data asset lookup (Doc R15 section 4). Null when the tag has no definition.
    UFUNCTION(BlueprintPure, Category="VFX", meta=(WorldContext="worldContextObject"))
    static UDA_VFXEffectDefinition* findDefinition(const UObject* worldContextObject, FGameplayTag effectTag);

    UFUNCTION(BlueprintPure, Category="VFX", meta=(WorldContext="worldContextObject"))
    static bool isEffectRegistered(const UObject* worldContextObject, FGameplayTag effectTag);
};

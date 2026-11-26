#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "BPI_VFXAttachProvider.generated.h"

class USceneComponent;

UINTERFACE(BlueprintType)
class UBPI_VFXAttachProvider : public UInterface{
    GENERATED_BODY()
};

class IBPI_VFXAttachProvider{
    GENERATED_BODY()

public:
    // The component the effect attaches to. Return null to use the default.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="VFX")
    USceneComponent* getVFXAttachComponent(FGameplayTag effectTag) const;

    // The socket on that component. Return None to use the caller's or the definition's socket.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="VFX")
    FName getVFXAttachSocket(FGameplayTag effectTag) const;
};

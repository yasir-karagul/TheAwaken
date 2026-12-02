// Public/CharacterAnimationFramework/03Interfaces/BPI_LookTargetSource.h
// PROPOSED edit to R07 by the Doc R16 guide (Step 9, problem 19). The AnimInstance asks its owner what to look at, so R07 does not depend on R16.
// Presentation only (R07 4.2): nothing on the host decides from it. ANPC_Base answers the player it talks to.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_LookTargetSource.generated.h"

UINTERFACE(BlueprintType)
class UBPI_LookTargetSource : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_LookTargetSource{
    GENERATED_BODY()

public:
    // The actor the head and upper body turn toward, or null. Called every animation update on every machine: keep it cheap.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Character")
    AActor* getLookTarget() const;
};

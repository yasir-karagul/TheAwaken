#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CharacterAnimationFramework/01Structs/S_CharacterAnimationFramework.h"
#include "BPI_Climbable.generated.h"

class ACharacter;

UINTERFACE(BlueprintType)
class UBPI_Climbable : public UInterface{
    GENERATED_BODY()
};

// R07 4.3 (problem 4: the IBPI_ name). Implemented by AClimbPointActor (placed in a level) and AClimbablePieceActor (B01's ladders and
// climbing ropes).
class THEAWAKEN_API IBPI_Climbable{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Character")
    FS_ClimbRoute getClimbRoute() const;

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Character")
    bool isOccupied() const;

    // Host only.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Character")
    void setOccupant(ACharacter* character);

    // Host only.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Character")
    void clearOccupant();
};

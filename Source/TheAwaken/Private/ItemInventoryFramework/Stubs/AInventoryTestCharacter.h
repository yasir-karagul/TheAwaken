// TEMPORARY STUB — owners: Doc B19 (class table) and Doc R07 (the real Character). The real Character carries the same component.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AInventoryTestCharacter.generated.h"

class UCarryComponent;
class UCraftingComponent;
class UHeldItemComponent;
class UDownedComponent;
class UTransportRiderComponent;

UCLASS()
class AInventoryTestCharacter : public ACharacter{
    GENERATED_BODY()

public:
    AInventoryTestCharacter();

    UPROPERTY(VisibleAnywhere) TObjectPtr<UHeldItemComponent> heldItemComponent;
    // Doc B07 guide C3.8. The real Character (AAwakenCharacter) carries the same component.
    UPROPERTY(VisibleAnywhere) TObjectPtr<UCarryComponent> carryComponent;
    // Doc R02 guide CR5.7. The real Character (AAwakenCharacter) carries the same component.
    UPROPERTY(VisibleAnywhere) TObjectPtr<UCraftingComponent> craftingComponent;
    // Doc B02 guide CP10.4: Downed and the bleed-out, as on AAwakenCharacter.
    UPROPERTY(VisibleAnywhere) TObjectPtr<UDownedComponent> downedComponent;
    // Doc B09 guide TR11.2. The real Character (AAwakenCharacter) carries the same component.
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTransportRiderComponent> transportRiderComponent;
};

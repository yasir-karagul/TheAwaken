// TEMPORARY STUB — owners: Docs B19, R07.
#include "ItemInventoryFramework/Stubs/AInventoryTestCharacter.h"
#include "ItemInventoryFramework/UHeldItemComponent.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CraftingFramework/UCraftingComponent.h"
#include "CheckpointRespawnFramework/DownedComponent.h"
#include "ItemTransportFramework/TransportRiderComponent.h"

AInventoryTestCharacter::AInventoryTestCharacter(){
    heldItemComponent = CreateDefaultSubobject<UHeldItemComponent>(TEXT("HeldItem"));
    carryComponent = CreateDefaultSubobject<UCarryComponent>(TEXT("Carry"));
    craftingComponent = CreateDefaultSubobject<UCraftingComponent>(TEXT("Crafting"));
    downedComponent = CreateDefaultSubobject<UDownedComponent>(TEXT("Downed"));   // Doc B02 guide CP10.4
    transportRiderComponent = CreateDefaultSubobject<UTransportRiderComponent>(TEXT("TransportRider"));   // Doc B09 guide TR11.2
}

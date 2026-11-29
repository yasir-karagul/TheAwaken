#include "UIHUDSettingsFramework/BagOpenCheck.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
#include "UIHUDSettingsFramework/AwakenUISettings.h"
#include "UIHUDSettingsFramework/DA_UIConfig.h"
#include "UIHUDSettingsFramework/BagBlockVolume.h"
#include "UIHUDSettingsFramework/BagAllowVolume.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystemComponent.h"
#include "ItemInventoryFramework/UBFL_InventoryBag.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "CarryEncumbranceFramework/02Tags/T_CarryEncumbranceFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/WaterRegistrySubsystem.h"

// ---------------------------------------------------------------------------
// OWNER WIRING. Wired to the real code of this project:
//   ownerIsBagless          -> UBFL_InventoryBag::hasBag (Doc R01)                     WIRED
//   ownerIsCarryingHeavy    -> Carry.State.Active on the ability system (Doc B07)      WIRED
//   ownerIsWaterAt          -> UWaterRegistrySubsystem::isLocationInWater (Doc B21)    WIRED
// Still stubs, because the owner code does not exist in the project yet (each logs a warning):
//   ownerIsInBlockedState   -> Doc R07  locomotion state in DA_UIConfig.bagBlockedLocomotionStates,
//                                       plus "airborne jump"
//   ownerIsDropAhead        -> Doc R07  IsDropAhead (PROPOSED), using bagDropAheadDistanceCentimeters
//                                       and bagDropDepthCentimeters from DA_UIConfig
// ---------------------------------------------------------------------------
static bool ownerIsBagless(ACharacter* character){
    return !UBFL_InventoryBag::hasBag(character->GetPlayerState());
}

static bool ownerIsCarryingHeavy(ACharacter* character){
    const IAbilitySystemInterface* abilityOwner = Cast<IAbilitySystemInterface>(character);
    const UAbilitySystemComponent* abilitySystem = abilityOwner != nullptr ? abilityOwner->GetAbilitySystemComponent() : nullptr;
    return abilitySystem != nullptr && abilitySystem->HasMatchingGameplayTag(T_Carry_State_Active);
}

static bool ownerIsInBlockedState(ACharacter* character){
    UE_LOG(LogAwakenUI, Warning, TEXT("[%s] canOpenBag: locomotion state query not wired yet (Doc R07)"), *getUIRoleName(character->GetWorld()));
    return false;
}

static bool ownerIsWaterAt(UWorld* world, const FVector& location){
    const UWaterRegistrySubsystem* registry = UWaterRegistrySubsystem::get(world);
    return registry != nullptr && registry->isLocationInWater(location);
}

static bool ownerIsDropAhead(ACharacter* character){
    UE_LOG(LogAwakenUI, Warning, TEXT("[%s] canOpenBag: IsDropAhead not wired yet (Doc R07, PROPOSED)"), *getUIRoleName(character->GetWorld()));
    return false;
}

static bool isInsideAnyVolume(UWorld* world, TSubclassOf<AVolume> volumeClass, const FVector& location){
    TArray<AActor*> volumes;
    UGameplayStatics::GetAllActorsOfClass(world, volumeClass, volumes);
    for(int32 index = 0; index < volumes.Num(); index++){
        AVolume* volume = Cast<AVolume>(volumes[index]);
        if(volume != nullptr && volume->EncompassesPoint(location)){
            return true;
        }
    }
    return false;
}

bool UBagOpenCheck::canOpenBag(ACharacter* character, bool fromStation, FGameplayTag& refusalReason){
    refusalReason = FGameplayTag();
    if(character == nullptr){
        return false;
    }

    const UDA_UIConfig* config = GetDefault<UAwakenUISettings>()->config.LoadSynchronous();
    UWorld* world = character->GetWorld();

    if(ownerIsBagless(character)){
        refusalReason = T_Interaction_FailReason_Bagless;
        return false;
    }

    if(ownerIsCarryingHeavy(character)){
        refusalReason = T_Interaction_FailReason_HandsFull;
        return false;
    }

    if(fromStation){
        return true;
    }

    const FVector location = character->GetActorLocation();
    const FVector forward = character->GetActorForwardVector();

    bool automaticBlock = ownerIsInBlockedState(character) || ownerIsDropAhead(character);
    if(!automaticBlock && config != nullptr){
        for(int32 index = 0; index < config->bagWaterProbeForwardCentimeters.Num(); index++){
            const FVector probe = location + forward * config->bagWaterProbeForwardCentimeters[index];
            if(ownerIsWaterAt(world, probe)){
                automaticBlock = true;
                break;
            }
        }
    }

    const bool insideAllow = isInsideAnyVolume(world, ABagAllowVolume::StaticClass(), location);
    const bool insideBlock = isInsideAnyVolume(world, ABagBlockVolume::StaticClass(), location);

    // An allow box overrides the automatic checks, never a block box.
    if(insideAllow){
        automaticBlock = false;
    }
    if(insideBlock || automaticBlock){
        refusalReason = T_Inventory_FailReason_CannotOpenHere;
        return false;
    }
    return true;
}

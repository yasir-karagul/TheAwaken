#include "CheckpointRespawnFramework/CheckpointServices.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/DeathBagSubsystem.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_AwayDeathResolver.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_CheckpointGuardService.h"
#include "CheckpointRespawnFramework/Stubs/CheckpointStubs.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UBFL_InventoryBag.h"
#include "SaveFramework/SaveSubsystem.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

// ---------------------------------------------------------------- bridges

UDeathBagSubsystem* UDeathBagServiceBridge::getBags() const{
    const UGameInstance* gameInstance = Cast<UGameInstance>(GetOuter() != nullptr ? GetOuter()->GetOuter() : nullptr);
    return gameInstance != nullptr ? UDeathBagSubsystem::get(gameInstance->GetWorld()) : nullptr;
}

bool UDeathBagServiceBridge::createBag_Implementation(FGuid bagId, FGuid ownerCharacterId, FVector location){
    UDeathBagSubsystem* bags = getBags();
    return bags != nullptr && bags->createBag(bagId, ownerCharacterId, location);
}

void UDeathBagServiceBridge::setBagContents_Implementation(FGuid bagId, const FS_BagContents& contents){
    if(UDeathBagSubsystem* bags = getBags()){
        bags->setBagContents(bagId, contents);
    }
}

FS_BagInfo UDeathBagServiceBridge::findBag_Implementation(FGuid bagId){
    const UDeathBagSubsystem* bags = getBags();
    return bags != nullptr ? bags->findBag(bagId) : FS_BagInfo();
}

FS_BagInfo UDeathBagServiceBridge::findBagOwnedBy_Implementation(FGuid ownerCharacterId){
    const UDeathBagSubsystem* bags = getBags();
    return bags != nullptr ? bags->findBagOwnedBy(ownerCharacterId) : FS_BagInfo();
}

void UDeathBagServiceBridge::deleteBag_Implementation(FGuid bagId){
    if(UDeathBagSubsystem* bags = getBags()){
        bags->deleteBag(bagId);
    }
}

TArray<FGuid> UDeathBagServiceBridge::removeBagsOwnedBy_Implementation(FGuid ownerCharacterId){
    UDeathBagSubsystem* bags = getBags();
    return bags != nullptr ? bags->removeBagsOwnedBy(ownerCharacterId) : TArray<FGuid>();
}

UDeathBagSubsystem* UDeathBagSaveBridge::getBags() const{
    const UGameInstance* gameInstance = Cast<UGameInstance>(GetOuter() != nullptr ? GetOuter()->GetOuter() : nullptr);
    return gameInstance != nullptr ? UDeathBagSubsystem::get(gameInstance->GetWorld()) : nullptr;
}

void UDeathBagSaveBridge::getBagRecordsForSave_Implementation(TArray<FS_BagRecord>& bags) const{
    if(const UDeathBagSubsystem* registry = getBags()){
        registry->getBagRecordsForSave(bags);
    }
}

void UDeathBagSaveBridge::restoreBagRecords_Implementation(const TArray<FS_BagRecord>& bags){
    if(UDeathBagSubsystem* registry = getBags()){
        registry->restoreBagRecords(bags);
    }
}

void UDeathBagSaveBridge::removeBagRecord_Implementation(FGuid bagID){
    if(UDeathBagSubsystem* registry = getBags()){
        registry->deleteBag(bagID);   // "saved state wins" (R13): the record and its view go; R01 handles the inventory
    }
}

int32 UDeathBagSaveBridge::removeBagsOwnedBy_Implementation(FGuid ownerCharacterID){
    UDeathBagSubsystem* registry = getBags();
    return registry != nullptr ? registry->removeBagsOwnedBy(ownerCharacterID).Num() : 0;
}

// ---------------------------------------------------------------- services

void UCheckpointServices::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<UInventoryServices>();
    collection.InitializeDependency<USaveSubsystem>();
    // Outer chain: bridge -> services -> game instance (the bridges find the current world through it).
    bagService = NewObject<UDeathBagServiceBridge>(this);
    bagSaveProvider = NewObject<UDeathBagSaveBridge>(this);
    registerSeams();
    if(USaveSubsystem* save = GetGameInstance()->GetSubsystem<USaveSubsystem>()){
        save->setBagProvider(bagSaveProvider);
        save->registerGateSource(this);   // registration is server only inside Save; harmless on a client
    }
    CHECKPOINT_LOG(Log, this, "Checkpoint services started");
}

void UCheckpointServices::Deinitialize(){
    if(USaveSubsystem* save = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr){
        save->unregisterGateSource(this);
    }
    Super::Deinitialize();
}

void UCheckpointServices::registerSeams(){
    UInventoryServices* registry = GetGameInstance()->GetSubsystem<UInventoryServices>();
    if(registry == nullptr){
        CHECKPOINT_LOG(Error, this, "UInventoryServices is missing: B02 seams not registered");
        return;
    }
    registry->registerSeam(UBPI_PlayerStateQuery::StaticClass(), this);    // replaces R01's UStubPlayerStateQuery
    registry->registerSeam(UBPI_BagActorService::StaticClass(), bagService); // replaces R01's UStubBagActorService
    // The outgoing seams default to their stubs unless the owner registered first (B12/R14, B20).
    if(registry->getSeam(UBPI_CheckpointGuardService::StaticClass()) == nullptr){
        registry->registerSeam(UBPI_CheckpointGuardService::StaticClass(), NewObject<UStubCheckpointGuardService>(this));
    }
    if(registry->getSeam(UBPI_AwayDeathResolver::StaticClass()) == nullptr){
        registry->registerSeam(UBPI_AwayDeathResolver::StaticClass(), NewObject<UStubAwayDeathResolver>(this));
    }
}

UCheckpointServices* UCheckpointServices::get(const UObject* worldContext){
    UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(worldContext);
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UCheckpointServices>() : nullptr;
}

bool UCheckpointServices::isIncapacitated_Implementation(APlayerState* player){
    if(UPlayerLifeComponent::getLifeStateOf(player) != E_PlayerLifeState::Healthy){
        return true;
    }
    // A scene lock (Doc R17) and the post-release immunity also carry the tag.
    const UAbilitySystemComponent* abilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(player);
    return abilitySystem != nullptr && abilitySystem->HasMatchingGameplayTag(T_Player_State_Incapacitated);
}

FGameplayTag UCheckpointServices::getSaveRefusalReason_Implementation(APlayerState* requester) const{
    if(UPlayerLifeComponent::getLifeStateOf(requester) != E_PlayerLifeState::Healthy){
        return T_Interaction_FailReason_NotAllowedInState;   // Downed, Restrained, Arriving, Dead
    }
    if(requester != nullptr && !UBFL_InventoryBag::hasBag(requester)){
        return T_Interaction_FailReason_Bagless;   // a Bagless player cannot save (Index A85)
    }
    return FGameplayTag();
}

bool UCheckpointServices::shouldKeepPreviousCharacterFile_Implementation(APlayerState* player) const{
    // Doc R13 3.3: a Bagless, Downed or Restrained player keeps their previous Character file.
    // Arriving and Dead too (CD19): their HP may still be 0 and must not reach the file.
    return UPlayerLifeComponent::getLifeStateOf(player) != E_PlayerLifeState::Healthy || (player != nullptr && !UBFL_InventoryBag::hasBag(player));
}

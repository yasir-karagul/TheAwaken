#include "CharacterAnimationFramework/CharacterVisualsComponent.h"
#include "CharacterAnimationFramework/CharacterAnimationLog.h"
#include "CharacterAnimationFramework/DA_MovementTuning.h"
#include "CharacterAnimationFramework/UCharacterAnimationSettings.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "EquipmentFramework/UDA_ArmorStackLayout.h"
#include "EquipmentFramework/UEquipmentComponent.h"
#include "EquipmentFramework/UEquipmentSettings.h"
#include "EquipmentFramework/01Structs/S_EquipmentFramework.h"
#include "EquipmentFramework/02Tags/T_EquipmentFramework.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UHeldItemComponent.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"

UCharacterVisualsComponent::UCharacterVisualsComponent(){
    PrimaryComponentTick.bCanEverTick = false;
}

void UCharacterVisualsComponent::setOutfitMesh(USkeletalMeshComponent* newOutfitMesh){
    outfitMesh = newOutfitMesh;
}

void UCharacterVisualsComponent::BeginPlay(){
    Super::BeginPlay();
    if(GetNetMode() == NM_DedicatedServer){
        return;   // presentation only
    }
    if(UHeldItemComponent* held = GetOwner()->FindComponentByClass<UHeldItemComponent>()){
        held->onHeldItemChanged.AddUniqueDynamic(this, &UCharacterVisualsComponent::onHeldItemChanged);   // a dynamic delegate (problem 39)
    }
    if(UMessageFanOutSubsystem* fanOut = UMessageFanOutSubsystem::get(this)){
        // FIX-9: keyed by the message player's pawn, so a change on one player refreshes only that player's body.
        const FS_FanOutKey self = FS_FanOutKey::ofObject(GetOwner());
        auto armorKey = [](const FS_ArmorChangedMessage& message){ return FS_FanOutKey::ofObject(message.player != nullptr ? message.player->GetPawn() : nullptr); };
        armorEquippedHandle = fanOut->listen<FS_ArmorChangedMessage>(T_Equipment_ArmorEquipped.GetTag(), self, this, &UCharacterVisualsComponent::onArmorMessage, armorKey);
        // A broken piece also leaves as ArmorUnequipped on every machine (R05 E11), so ArmorBroken needs no listener here.
        armorUnequippedHandle = fanOut->listen<FS_ArmorChangedMessage>(T_Equipment_ArmorUnequipped.GetTag(), self, this, &UCharacterVisualsComponent::onArmorMessage, armorKey);
        clothesHandle = fanOut->listen<FS_ClothesChangedMessage>(T_Equipment_ClothesChanged.GetTag(), self, this, &UCharacterVisualsComponent::onClothesMessage,
            [](const FS_ClothesChangedMessage& message){ return FS_FanOutKey::ofObject(message.player != nullptr ? message.player->GetPawn() : nullptr); });
    }
    refreshAll();
}

void UCharacterVisualsComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    armorEquippedHandle.Unregister();
    armorUnequippedHandle.Unregister();
    clothesHandle.Unregister();
    Super::EndPlay(endPlayReason);
}

APlayerState* UCharacterVisualsComponent::getOwnerPlayerState() const{
    const APawn* pawn = Cast<APawn>(GetOwner());
    return pawn != nullptr ? pawn->GetPlayerState() : nullptr;
}

USkeletalMeshComponent* UCharacterVisualsComponent::getBodyMesh() const{
    const ACharacter* character = Cast<ACharacter>(GetOwner());
    return character != nullptr ? character->GetMesh() : nullptr;
}

void UCharacterVisualsComponent::refreshAll(){
    refreshClothes();
    refreshArmor();
    refreshHeldItem();
}

void UCharacterVisualsComponent::onArmorMessage(FGameplayTag channel, const FS_ArmorChangedMessage& message){
    if(message.player != nullptr && message.player == getOwnerPlayerState()){
        refreshArmor();
    }
}

void UCharacterVisualsComponent::onClothesMessage(FGameplayTag channel, const FS_ClothesChangedMessage& message){
    if(message.player != nullptr && message.player == getOwnerPlayerState()){
        refreshClothes();
    }
}

void UCharacterVisualsComponent::refreshClothes(){
    if(outfitMesh == nullptr){
        return;
    }
    // One outfit mesh, in one piece (problem 2): the outfitMesh of the worn clothes item.
    const UEquipmentComponent* equipment = UEquipmentComponent::findFor(getOwnerPlayerState());
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const FName itemId = equipment != nullptr ? equipment->getWornClothes().itemId : NAME_None;
    const UDA_ItemDefinition* definition = (catalog != nullptr && !itemId.IsNone()) ? catalog->getDefinition(itemId) : nullptr;
    USkeletalMesh* mesh = definition != nullptr ? definition->outfitMesh.LoadSynchronous() : nullptr;
    outfitMesh->SetSkeletalMesh(mesh);
    outfitMesh->SetVisibility(mesh != nullptr);
    onBodyMeshChanged();
}

void UCharacterVisualsComponent::refreshArmor(){
    USkeletalMeshComponent* body = getBodyMesh();
    const UEquipmentComponent* equipment = UEquipmentComponent::findFor(getOwnerPlayerState());
    const UDA_ArmorStackLayout* layout = UEquipmentSettings::get()->armorStackLayout.LoadSynchronous();
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    for(UStaticMeshComponent* part : armorMeshes){
        if(part != nullptr){
            part->SetStaticMesh(nullptr);
            part->SetVisibility(false);
        }
    }
    if(body == nullptr || equipment == nullptr || layout == nullptr || catalog == nullptr){
        return;
    }
    // One static mesh per stack position, at that position's socket and offset (R05 layout, problem 32).
    for(const FS_EquippedArmorState& piece : equipment->getArmorStack()){
        if(!layout->positions.IsValidIndex(piece.stackIndex)){
            continue;
        }
        while(armorMeshes.Num() <= piece.stackIndex){
            UStaticMeshComponent* part = NewObject<UStaticMeshComponent>(GetOwner());
            part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            part->RegisterComponent();
            armorMeshes.Add(part);
        }
        const FS_ArmorStackPosition& position = layout->positions[piece.stackIndex];
        UStaticMeshComponent* part = armorMeshes[piece.stackIndex];
        const UDA_ItemDefinition* definition = catalog->getDefinition(piece.itemId);
        part->AttachToComponent(body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, position.socketName);
        part->SetRelativeTransform(position.offset);
        part->SetStaticMesh(definition != nullptr ? definition->armorMesh.LoadSynchronous() : nullptr);
        part->SetVisibility(true);
    }
}

void UCharacterVisualsComponent::onHeldItemChanged(){
    refreshHeldItem();
}

void UCharacterVisualsComponent::refreshHeldItem(){
    USkeletalMeshComponent* body = getBodyMesh();
    const UHeldItemComponent* held = GetOwner()->FindComponentByClass<UHeldItemComponent>();
    const UDA_MovementTuning* tuning = UCharacterAnimationSettings::get()->loadMovementTuning();
    if(body == nullptr || held == nullptr){
        return;
    }
    if(heldItemMesh == nullptr){
        heldItemMesh = NewObject<UStaticMeshComponent>(GetOwner());
        heldItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        heldItemMesh->RegisterComponent();
    }
    // Problem 33: any held item, wielded or not; null for an empty hand. Carry draws its own carried meshes.
    const UDA_ItemDefinition* shown = held->getShownDefinition();
    UStaticMesh* mesh = shown != nullptr ? shown->worldMesh.LoadSynchronous() : nullptr;
    heldItemMesh->AttachToComponent(body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, tuning != nullptr ? tuning->handSocketName : NAME_None);
    heldItemMesh->SetStaticMesh(mesh);
    heldItemMesh->SetVisibility(mesh != nullptr);
}

void UCharacterVisualsComponent::addHeadAttachedPart(UPrimitiveComponent* part){
    if(part != nullptr){
        headAttachedParts.AddUnique(part);
        onBodyMeshChanged();
    }
}

void UCharacterVisualsComponent::onBodyMeshChanged(){
    USkeletalMeshComponent* body = getBodyMesh();
    if(outfitMesh != nullptr && body != nullptr){
        outfitMesh->SetLeaderPoseComponent(body);   // both meshes use the one skeleton (Step 3)
    }
    const ACharacter* character = Cast<ACharacter>(GetOwner());
    if(character == nullptr || !character->IsLocallyControlled()){
        return;   // other machines keep the head
    }
    // The Camera owns the head bone (problem 24); the outfit overload is the PROPOSED Camera edit.
    if(UFirstPersonCameraComponent* camera = character->FindComponentByClass<UFirstPersonCameraComponent>()){
        camera->applyOwnerHeadHidingToMeshes(body, outfitMesh);
    }
    for(UPrimitiveComponent* part : headAttachedParts){
        if(part != nullptr){
            part->SetOwnerNoSee(true);
        }
    }
}

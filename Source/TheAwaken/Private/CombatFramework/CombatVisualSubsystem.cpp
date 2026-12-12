#include "CombatFramework/CombatVisualSubsystem.h"
#include "CombatFramework/AwakenProjectile.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

bool UCombatVisualSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UCombatVisualSubsystem::OnWorldBeginPlay(UWorld& inWorld){
    Super::OnWorldBeginPlay(inWorld);
    if(inWorld.GetNetMode() == NM_DedicatedServer){
        return;
    }
    if(UGameInstance* gameInstance = inWorld.GetGameInstance()){
        if(UGameplayMessageSubsystem* router = gameInstance->GetSubsystem<UGameplayMessageSubsystem>()){
            cosmeticListener = router->RegisterListener(T_Cosmetic_Received.GetTag(), this, &UCombatVisualSubsystem::onCosmeticReceived);
        }
    }
}

void UCombatVisualSubsystem::Deinitialize(){
    cosmeticListener.Unregister();
    Super::Deinitialize();
}

void UCombatVisualSubsystem::onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& event){
    UWorld* world = GetWorld();
    if(world == nullptr || world->bIsTearingDown){
        return;
    }
    if(event.eventTag == T_Cosmetic_Event_Combat_ArrowLaunched){
        const UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(this);
        AActor* shooter = cosmetic != nullptr ? cosmetic->findInstigatorActor(event) : nullptr;
        AAwakenProjectile::spawnCosmetic(world, event, shooter);
    }else if(event.eventTag == T_Cosmetic_Event_Combat_ArrowBroken){
        showBrokenArrow(event);
    }
}

void UCombatVisualSubsystem::showBrokenArrow(const FS_CosmeticEvent& event){
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* ammo = (catalog != nullptr && !event.detailId.IsNone()) ? catalog->getDefinition(event.detailId) : nullptr;
    if(tuning == nullptr || ammo == nullptr || tuning->brokenArrowLifetimeSeconds <= 0.0f){
        return;
    }
    UStaticMesh* mesh = ammo->worldMesh.LoadSynchronous();
    if(mesh == nullptr){
        return;
    }
    // Stuck along its flight direction, a little into the surface.
    const FVector direction = FVector(event.detailVector).GetSafeNormal();
    const FRotator rotation = direction.IsNearlyZero() ? FRotator(0.0f, event.detailYaw, 0.0f) : direction.Rotation();
    FActorSpawnParameters parameters;
    parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AStaticMeshActor* brokenArrow = GetWorld()->SpawnActor<AStaticMeshActor>(event.location, rotation, parameters);
    if(brokenArrow == nullptr){
        return;
    }
    brokenArrow->SetReplicates(false);
    UStaticMeshComponent* meshComponent = brokenArrow->GetStaticMeshComponent();
    meshComponent->SetMobility(EComponentMobility::Movable);
    meshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    meshComponent->SetCanEverAffectNavigation(false);
    meshComponent->SetStaticMesh(mesh);
    brokenArrow->SetLifeSpan(tuning->brokenArrowLifetimeSeconds);
}

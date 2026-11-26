#include "CombatFramework/CombatServices.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/DA_HitZoneMultipliers.h"
#include "CombatFramework/UCombatSettings.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/03Interfaces/BPI_CombatFaction.h"
#include "CombatFramework/03Interfaces/BPI_CombatNoise.h"
#include "CombatFramework/Stubs/CombatStubs.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "StatsFramework/StatsLibrary.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

void UCombatServices::Initialize(FSubsystemCollectionBase& Collection){
    Super::Initialize(Collection);
    // R01's services must exist first: its Initialize registers its own stubs, and this one replaces one of them.
    Collection.InitializeDependency<UInventoryServices>();

    UInventoryServices* registry = getRegistry();
    if(registry == nullptr){
        UE_LOG(LogAwakenCombat, Error, TEXT("Combat framework: UInventoryServices is missing"));
        return;
    }
    // Default each outgoing seam to its stub, unless a real framework registered first.
    if(registry->getSeam(UBPI_CombatFaction::StaticClass()) == nullptr){
        registry->registerSeam(UBPI_CombatFaction::StaticClass(), NewObject<UStubCombatFaction>(this));
    }
    if(registry->getSeam(UBPI_CombatNoise::StaticClass()) == nullptr){
        registry->registerSeam(UBPI_CombatNoise::StaticClass(), NewObject<UStubCombatNoise>(this));
    }
    // Replace R01's UStubHealthService with the real implementation.
    registry->registerSeam(UBPI_HealthService::StaticClass(), this);

    // Load the data once and hold it. An asset that is not set stays null here, and UCombatLibrary then warns once and uses the built-in defaults.
    const UCombatSettings* settings = UCombatSettings::get();
    if(settings != nullptr){
        tuningAsset = settings->tuning.LoadSynchronous();
        hitZonesAsset = settings->hitZones.LoadSynchronous();
        damageTypeTableAsset = settings->damageTypeTable.LoadSynchronous();
    }
    UE_LOG(LogAwakenCombat, Log, TEXT("Combat framework started"));
}

UCombatServices* UCombatServices::get(const UObject* worldContext){
    UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(worldContext);
    if(gameInstance == nullptr){
        return nullptr;
    }
    return gameInstance->GetSubsystem<UCombatServices>();
}

UInventoryServices* UCombatServices::getRegistry() const{
    const UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UInventoryServices>() : nullptr;
}

void UCombatServices::healPlayer_Implementation(APlayerState* player, float amount, FGameplayTag sourceTag){
    if(player == nullptr || amount <= 0.0f){
        return;
    }
    // Positive delta is healing (R08 S2). The Ability System Component lives on the PlayerState.
    UStatsLibrary::modifyHP(player, amount, sourceTag, nullptr);
}

void UCombatServices::damagePlayer_Implementation(APlayerState* player, float amount, FGameplayTag damageTypeTag){
    AActor* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(pawn == nullptr || amount <= 0.0f){
        return;
    }
    // R01 3.2a: the normal damage path of R03 3.7, so the dialogue refusal and the Peaceful floor apply.
    FS_DamageEvent damageEvent;
    damageEvent.victim = pawn;
    damageEvent.amountBefore = amount;
    damageEvent.damageTypeTag = damageTypeTag;
    damageEvent.hitLocation = pawn->GetActorLocation();
    UCombatLibrary::applyDamage(pawn, damageEvent);
}

bool UCombatServices::isFriendlyNpc(AActor* actor) const{
    const UInventoryServices* registry = getRegistry();
    UObject* seam = registry != nullptr ? registry->getSeam(UBPI_CombatFaction::StaticClass()) : nullptr;
    return seam != nullptr && IBPI_CombatFaction::Execute_isFriendlyNpc(seam, actor);
}

bool UCombatServices::isEnemy(AActor* actor) const{
    const UInventoryServices* registry = getRegistry();
    UObject* seam = registry != nullptr ? registry->getSeam(UBPI_CombatFaction::StaticClass()) : nullptr;
    return seam != nullptr && IBPI_CombatFaction::Execute_isEnemy(seam, actor);
}

void UCombatServices::reportNoise(const FVector& location, float loudness, const FGameplayTag& noiseTag, AActor* instigator) const{
    const UInventoryServices* registry = getRegistry();
    UObject* seam = registry != nullptr ? registry->getSeam(UBPI_CombatNoise::StaticClass()) : nullptr;
    if(seam != nullptr){
        IBPI_CombatNoise::Execute_reportNoise(seam, location, loudness, noiseTag, instigator);
    }
}

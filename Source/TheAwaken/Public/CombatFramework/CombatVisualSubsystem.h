#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "CombatVisualSubsystem.generated.h"

struct FS_CosmeticEvent;

// D9 (FIX-18): draws arrows on each machine from cosmetic events, so no projectile actor replicates.
//  - Cosmetic.Event.Combat.ArrowLaunched: a local copy of the arrow flies the host's path (AAwakenProjectile::spawnCosmetic).
//  - Cosmetic.Event.Combat.ArrowBroken: the ammo mesh lies where it landed for brokenArrowLifetimeSeconds, then is gone.
// A dedicated server draws nothing.
UCLASS()
class THEAWAKEN_API UCombatVisualSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void OnWorldBeginPlay(UWorld& inWorld) override;
    virtual void Deinitialize() override;

private:
    void onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& event);
    void showBrokenArrow(const FS_CosmeticEvent& event);

    FGameplayMessageListenerHandle cosmeticListener;
};

// Public/AINPCFramework/EnemyZoneCarrierComponent.h
// PROPOSED (guide, problem 31). On AAwakenGameState beside the Time, Weather and Difficulty carriers. The cleared state's carrier (§11) for the
// base-cleared feedback. It is not the saved state: the zone records are.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AINPCFramework/04Delegates/D_AINPCFramework.h"
#include "EnemyZoneCarrierComponent.generated.h"

UCLASS(ClassGroup = (Awaken))
class THEAWAKEN_API UEnemyZoneCarrierComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UEnemyZoneCarrierComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& outLifetimeProps) const override;

    static UEnemyZoneCarrierComponent* find(const UObject* worldContext);

    // Server. Raises onClearedZonesChanged on the host directly (a listen server gets no OnRep).
    void setCleared(FName zoneId, bool isCleared);
    void setAll(const TArray<FName>& zoneIds);
    // Any machine (UI).
    bool isZoneClearedLocal(FName zoneId) const{
        return clearedZoneIds.Contains(zoneId);
    }
    const TArray<FName>& getClearedZoneIds() const{
        return clearedZoneIds;
    }

    FD_ClearedZonesChanged onClearedZonesChanged;

private:
    UFUNCTION() void OnRep_clearedZoneIds();

    UPROPERTY(ReplicatedUsing = OnRep_clearedZoneIds) TArray<FName> clearedZoneIds;
};

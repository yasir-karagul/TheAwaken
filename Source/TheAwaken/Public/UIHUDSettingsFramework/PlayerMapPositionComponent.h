#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "PlayerMapPositionComponent.generated.h"

// Step 7.13: where this player stands, for the minimap of the OTHER players.
// A client has no pawn for a player who is far away (network relevancy), and a PlayerState carries no position, so a friend who is out
// of range could not be pinned to the rim of the minimap. This component lives on the PlayerState (always replicated). The host copies
// the pawn location into one quantized vector a few times per second. It is a map hint only: never saved, never read by gameplay.
UCLASS(ClassGroup=(Awaken))
class THEAWAKEN_API UPlayerMapPositionComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UPlayerMapPositionComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // True once the host has written a position (the player has a pawn).
    bool hasLocation() const{
        return located;
    }

    FVector getLocation() const{
        return mapLocation;
    }

    // How often the host reads the pawn (PROPOSED starting data).
    UPROPERTY(EditDefaultsOnly, Category="Map", meta=(ClampMin="0.1"))
    float updateSeconds = 0.5f;

    // The host writes a new value only when the pawn moved at least this far, so a standing player costs no traffic.
    UPROPERTY(EditDefaultsOnly, Category="Map", meta=(ClampMin="0.0"))
    float minMoveCentimeters = 100.0f;

private:
    void updateFromPawn();

    UPROPERTY(Replicated)
    FVector_NetQuantize10 mapLocation = FVector_NetQuantize10(0.0, 0.0, 0.0);

    UPROPERTY(Replicated)
    bool located = false;

    FTimerHandle updateHandle;
};

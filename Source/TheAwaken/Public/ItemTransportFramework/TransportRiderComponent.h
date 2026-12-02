#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "ItemTransportFramework/00Enums/E_ItemTransportFramework.h"
#include "TransportRiderComponent.generated.h"

class ATransportLinkActor;

// On the Character (Doc B19). The two Transport requests that are not the Interaction.Rope press: jump to let go (127b)
// and Send from a line end's storage (3.2, TD21). The owning client calls them; on the host they run directly.
// No replicated properties, no tick, nothing saved.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UTransportRiderComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UTransportRiderComponent();

    static UTransportRiderComponent* findOn(const AActor* actor);

    // TD26: Doc R04 / B17 bind the jump key to this while Transport.State.Riding is set.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Transport") void requestReleaseRide();
    // TD21: Doc B17's Send button on the storage screen of a line end.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Transport") void requestSendFromStorage(ATransportLinkActor* line, E_LineEnd fromEnd);
    UFUNCTION(BlueprintPure, Category = "Awaken|Transport") bool isRiding() const;

protected:
    UFUNCTION(Server, Reliable)
    void serverReleaseRide();
    UFUNCTION(Server, Reliable)
    void serverSendFromStorage(ATransportLinkActor* line, E_LineEnd fromEnd);

    // Logs and tells only the requester (Doc02 §6), through R01's request component.
    void refuse(const FGameplayTag& reason, const TCHAR* operation) const;
};

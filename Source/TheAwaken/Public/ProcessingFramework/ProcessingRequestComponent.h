#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "ProcessingFramework/00Enums/E_ProcessingFramework.h"
#include "ProcessingRequestComponent.generated.h"

// On the Character (Doc B19). The insert and collect requests of the station screen (Doc B17 reuses the container screen,
// A89 review B10-04). A campfire is used through these: its own press lights it (PD12). No replicated properties.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UProcessingRequestComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UProcessingRequestComponent();

    // Owning client (or host). quantity < 1 = as much as the recipe takes. ref is ignored for Hands.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Processing") void requestInsert(AActor* stationActor, E_ProcessingInputSource source, const FS_ItemRef& ref, int32 quantity);
    UFUNCTION(BlueprintCallable, Category = "Awaken|Processing") void requestCollect(AActor* stationActor);

protected:
    UFUNCTION(Server, Reliable)
    void serverInsert(AActor* stationActor, E_ProcessingInputSource source, const FS_ItemRef& ref, int32 quantity);
    UFUNCTION(Server, Reliable)
    void serverCollect(AActor* stationActor);

    // R01's gate (rate limit, state, hands); tells only the requester (Doc02 §6).
    bool passGate(bool needsHands, const TCHAR* operation) const;
    void refuse(const FGameplayTag& reason, const TCHAR* operation) const;
    APlayerState* getPlayerState() const;
};

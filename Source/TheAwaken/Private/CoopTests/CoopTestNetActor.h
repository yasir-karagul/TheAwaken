// Private/CoopTests/CoopTestNetActor.h
// Co-op tests only (SIM-TEST-002, FIX-5). The smallest replicated actor: one value and an id, always relevant, so a test can put it to sleep on
// the network and show that a write without AwakenNet::wakeForWrite never reaches a guest, and a write after it does. Spawned by tests only.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CoopTestNetActor.generated.h"

UCLASS(NotBlueprintable, NotPlaceable, Transient)
class THEAWAKEN_API ACoopTestNetActor : public AActor{
    GENERATED_BODY()
public:
    ACoopTestNetActor();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(Replicated) FGuid testId;
    UPROPERTY(Replicated) int32 value = 0;
};

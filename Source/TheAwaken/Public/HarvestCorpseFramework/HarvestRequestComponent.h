#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"
#include "HarvestRequestComponent.generated.h"

class AHarvestableCorpseActor;

// HD13. On the Character (Doc B19, HV11.3). The owning client owns its pawn, so it may call the server RPC.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UHarvestRequestComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UHarvestRequestComponent();

    static UHarvestRequestComponent* findOn(const AActor* actor);

    // Local: what an input binding (Doc B17 / R04) or a UI button calls. Sends the request to the host.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Harvest") void requestCarryCorpse(AHarvestableCorpseActor* corpse);

    // B08 3.2 BeginCarryCorpse. The host validates (Doc02 19.6: range from its own eye, state, the R01 request gate).
    UFUNCTION(Server, Reliable) void serverRequestCarryCorpse(AHarvestableCorpseActor* corpse);

    // Host: the same checks, callable without an RPC (dev command, tests). Empty tag = accepted.
    FGameplayTag handleCarryCorpseRequest(AHarvestableCorpseActor* corpse);

    // B08 §8: Harvest.Completed "server, then local to the owning player".
    UFUNCTION(Client, Reliable) void clientHarvestCompleted(const FS_HarvestCompletedMessage& message);
};

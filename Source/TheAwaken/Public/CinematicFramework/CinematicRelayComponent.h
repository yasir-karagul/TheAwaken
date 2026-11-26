#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CinematicRelayComponent.generated.h"

// The calls between the host and one player's machine for a scene (Doc R17 5). Lives on the PlayerController.
// PROPOSED (decision 5): Doc B19 3.4 gets one row for it, like UCosmeticEventRelayComponent.
UCLASS(ClassGroup=(Awaken))
class THEAWAKEN_API UCinematicRelayComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UCinematicRelayComponent();

    // Host to the player's machine: start playback.
    UFUNCTION(Client, Reliable)
    void clientPlayScene(FGameplayTag sceneTag, FGameplayTag sourceTag);

    // Host to the player's machine: stop at once (safety limit, player-leave handler, any other host stop).
    UFUNCTION(Client, Reliable)
    void clientStopScene();

    // The player's machine to the host: the sequence is loaded and playing. Starts the host safety clock (decision 21).
    UFUNCTION(Server, Reliable)
    void serverReportScenePlaying(FGameplayTag sceneTag);

    // The player's machine to the host: the sequence ended, or it could not play (failed, decision 18). The host validates it (Doc02 19.6).
    UFUNCTION(Server, Reliable)
    void serverReportSceneEnded(FGameplayTag sceneTag, bool failed);
};

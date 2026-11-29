#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "SessionRelayComponent.generated.h"

/** One component on the PlayerController, like UCinematicRelayComponent (add a row to B19 3.4).
 *  It carries every call between the host and one player's machine. Each _Implementation is a short forward to USessionSubsystem. */
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API USessionRelayComponent : public UActorComponent{
    GENERATED_BODY()

public:
    USessionRelayComponent();

    // ---- guest to host ----
    UFUNCTION(Server, Reliable) void serverAnnounceLeave();                  // Exit Server: a leave by choice, not a lost connection
    UFUNCTION(Server, Reliable) void serverSendChat(const FString& text);    // Step 17
    UFUNCTION(Server, Reliable) void serverRespondHandover(bool accept);     // Step 18
    UFUNCTION(Server, Reliable) void serverHandoverReady(bool hasRoom);      // disk space of the chosen player
    UFUNCTION(Server, Reliable) void serverHandoverAck(int32 fileIndex, int32 nextOffset);
    UFUNCTION(Server, Reliable) void serverHandoverDone(bool verified);

    // ---- host to guest ----
    UFUNCTION(Client, Reliable) void clientPlayerRestoreFinished();          // G6
    UFUNCTION(Client, Reliable) void clientReceiveChat(const FString& senderName, const FString& text);
    UFUNCTION(Client, Reliable) void clientHandoverRequested(const FString& fromIdentityId, const FString& fromDisplayName);
    UFUNCTION(Client, Reliable) void clientHandoverOffer(const FS_HandoverManifest& manifest);
    UFUNCTION(Client, Reliable) void clientHandoverChunk(int32 fileIndex, int32 offset, const TArray<uint8>& bytes);

private:
    class APlayerController* getOwnerController() const;
};

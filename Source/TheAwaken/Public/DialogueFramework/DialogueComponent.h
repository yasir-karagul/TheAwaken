// Public/DialogueFramework/DialogueComponent.h
// Doc R11 (Dialogue). Lives on the PlayerController (Doc B19 3.4). The session is run only on the host (Doc R11 2): the host holds the NPC
// lock, sets Dialogue.State.Active, grants unlocks and sends the talking player's machine a presentation snapshot (owner only).
// Clients send intent, the host decides (Doc02 19.6). Nothing is applied partially (Doc02 6). Nothing here is saved (Doc00 section 9).
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "TimerManager.h"
#include "DialogueFramework/00Enums/E_DialogueFramework.h"
#include "DialogueFramework/01Structs/S_DialogueFramework.h"
#include "DialogueComponent.generated.h"

class AActor;
class AController;
class APlayerState;
class UAbilitySystemComponent;
class UDA_DialogueTree;
struct FS_GameFlowLoadStartedMessage;

// Doc B22 3.6 assigns this category to R11.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenDialogue, Log, All);

UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UDialogueComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UDialogueComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    // ---- Finders. This framework never includes the Class Table (Doc00 section 7). ----
    // Accepts a pawn or a controller. nullptr on a client for a pawn it does not control.
    static UDialogueComponent* findForPlayer(const AActor* pawnOrController);
    static UDialogueComponent* findForPlayerState(const APlayerState* playerState);

    // ---- Queries (never mutate, Doc02 4) ----

    // R11 3.3a CanStartDialogue. Host: every check. Client: only the checks it has data for (the lock, the cooldown and
    // the awareness are host state; the tree is used only if it is already loaded), so the prompt is right and the host still decides.
    // First failure wins. Takes a const actor: a query never changes the NPC.
    bool canStartDialogue(const AActor* npc, FGameplayTag& outReason) const;

    // R11 4 IsTalking. True while a conversation is open for this player on this machine.
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    bool isTalking() const;

    // R11 4 GetPresentation. The snapshot the screen draws. isOpen is false when nothing is open.
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    FS_DialoguePresentation getPresentation() const;

    // R11 4 IsTalking(Player), readable on EVERY machine: it reads the replicated loose tag Dialogue.State.Active.
    static bool isPlayerTalking(const APlayerState* playerState);

    // R11 4 IsNPCBusy. Host: true while the NPC lock is held.
    static bool isNpcBusy(const AActor* npc);

    // R11 3.6: the tag that matches an end cause. Public so the test can check every value has one.
    static FGameplayTag endReasonTag(E_DialogueEndReason reason);

    // ---- Commands, host only ----

    // R11 3.3. The one entry for a Talk and for a volume start (G1). Runs the start checks, takes the lock, sets the tag, shows the entry node.
    FS_DialogueResult startDialogue(AActor* npc);

    // R11 4 AdvanceDialogue / SelectResponse / CloseDialogue.
    FS_DialogueResult advanceDialogue();
    FS_DialogueResult selectResponse(FName responseId);
    void closeDialogue(E_DialogueEndReason reason);

    // Ends the conversation held with this NPC, whoever is talking. For R16 (NPCDied) and R17 (SceneTookNPC). No-op when nobody talks to it.
    static void endConversationOfNpc(AActor* npc, E_DialogueEndReason reason);

    // ---- Owning machine: the screen calls these. Each sends a server request; the host validates it (Doc02 19.6). ----
    void requestAdvance();
    void requestChoose(FName responseId);
    void requestClose();

    // Local, every machine. A host change, a load, a join or a travel clears the local dialogue state (R11 3.6 SessionEnded).
    void clearLocalState();

    // ---- RPCs. Unreal forces the _Implementation names (Doc02 20.5). ----
    UFUNCTION(Server, Reliable)
    void serverRequestAdvance();

    UFUNCTION(Server, Reliable)
    void serverRequestChoose(FName responseId);

    UFUNCTION(Server, Reliable)
    void serverRequestClose();

    // Host to the owning client only: the node to draw.
    UFUNCTION(Client, Reliable)
    void clientShowNode(const FS_DialoguePresentation& presentation);

    // Host to the owning client only: the conversation is over. The client closes its screen through the local message.
    UFUNCTION(Client, Reliable)
    void clientEnded(FGameplayTag endReason, FGuid npcId);

private:
    // ---- Helpers ----
    APlayerState* getPlayerState() const;
    UAbilitySystemComponent* getAbilitySystem() const;
    bool isHostPlayer() const;
    bool isLocalOwner() const;
    const FS_DialogueNode* findCurrentNode() const;

    // ---- Host: steps ----
    bool reachNode(FName nodeId);
    void grantForNode(const FS_DialogueNode& node, bool& outMarkSeen);
    FS_DialogueResult applyStep(E_DialogueStepKind kind, FName next);
    void endConversation(E_DialogueEndReason reason, bool shouldNotify);
    void armIdleTimer();
    void onIdleElapsed();
    void onMaxElapsed();

    // Host. The NPC left the world (destroyed, streamed out, level change) while the conversation was open.
    UFUNCTION()
    void onNpcEndPlay(AActor* actor, EEndPlayReason::Type reason);

    // Backstop for the request paths: ends the conversation if the NPC pointer went stale. True when it ended it.
    bool endIfNpcGone();

    // ---- Messages (Doc02 11, 19.2). G9: the host raises them only for a remote talker; a local talker raises them in the client call. ----
    void raiseNodeReached(const FGuid& npcId, FName nodeId) const;
    void raiseCompleted(const FGuid& npcId, const FGameplayTag& reasonTag) const;
    void onLoadStarted(FGameplayTag channel, const FS_GameFlowLoadStartedMessage& message);

    // ---- Host state of the open conversation. Never replicated, never saved. ----
    bool isSessionOpen = false;

    // Keeps the tree alive while the conversation runs.
    UPROPERTY(Transient)
    TObjectPtr<UDA_DialogueTree> activeTree;

    TWeakObjectPtr<AActor> activeNpc;
    FGuid activeNpcId;
    FName currentNodeId;

    FTimerHandle idleTimer;
    FTimerHandle maxTimer;

    // Real seconds (UWorld::GetRealTimeSeconds) of the last end, for the cooldown (G4). Far in the past means no cooldown.
    double lastEndRealSeconds = -1.0e9;

    // ---- Owning machine state ----
    FS_DialoguePresentation localPresentation;
    FGameplayMessageListenerHandle loadStartedHandle;
};

// Public/NPCFramework/NPC_Base.h
// Doc R16 §2, 3.3-3.6 and the R16 guide Steps 3-9. The base of every friendly NPC: a thin layer on B12's ABaseAICharacter (problem 2).
// Behavior is B12's, content R11's, sound R09's, spawning R14's. R16 owns the Talk hand-off, the talk lock, the scene hand-off and barks.
// One Blueprint child per individual NPC (BP_NPC_<Name>) holds its tree and name as class defaults, so R14's copies keep them (problem 28).
#pragma once

#include "CoreMinimal.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "DialogueFramework/03Interfaces/BPI_DialogueNpc.h"
#include "CharacterAnimationFramework/03Interfaces/BPI_LookTargetSource.h"
#include "NPCFramework/01Structs/S_NPCFramework.h"
#include "NPC_Base.generated.h"

class UDA_DialogueTree;
class UNPCAmbientVoiceComponent;
struct FS_CinematicSceneMessage;

UCLASS(Blueprintable)
class THEAWAKEN_API ANPC_Base : public ABaseAICharacter, public IBPI_Interactable, public IBPI_DialogueNpc, public IBPI_LookTargetSource{
    GENERATED_BODY()

public:
    ANPC_Base(const FObjectInitializer& objectInitializer);

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // ---- B12 hooks ----
    virtual bool shouldExistInWorld() const override;          // a story-only NPC when quests are off: no (problem 13)
    virtual void onDeathConfirmed(AActor* instigator) override; // ends the conversation with NPCDied first (problem 10)
    virtual bool ownsSceneHandOff() const override{            // B12's own scene listener steps aside (problem 30)
        return true;
    }

    // ---- IBPI_Interactable (Step 4) ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

    // ---- IBPI_DialogueNpc (Step 5) ----
    virtual FGuid getNpcId_Implementation() const override;
    virtual TSoftObjectPtr<UDA_DialogueTree> getDialogueTree_Implementation() const override;
    virtual bool isNpcAlive_Implementation() const override;
    virtual APlayerState* getTalkingPlayer_Implementation() const override;
    virtual bool tryTakeTalkLock_Implementation(APlayerState* player) override;
    virtual void releaseTalkLock_Implementation(APlayerState* player) override;

    // ---- IBPI_LookTargetSource (R07, Step 9) ----
    virtual AActor* getLookTarget_Implementation() const override;

    // ---- the scene hand-off (Step 6), host. The message handlers and Awaken.NPC.TakeScene / ReleaseScene call these. ----
    bool takeByScene(const FGameplayTag& sceneTag, APlayerState* player);
    bool releaseByScene(const FGameplayTag& sceneTag, const APlayerState* player);

    // ---- state ----
    bool isHeldByScene() const{
        return sceneControls.Num() > 0;
    }
    int32 getSceneControlCount() const{
        return sceneControls.Num();
    }
    APawn* getTalkingPawn() const{
        return talkingPawn.Get();
    }
    UNPCAmbientVoiceComponent* getAmbientVoice() const{
        return ambientVoice;
    }
    // Problem 11: core vitals above 0 and B12's wounded state not Dead. Any machine.
    bool isAliveNow() const;
    // Any machine: the replicated wounded state is Dead (or the host's death flag).
    bool isDeadForBarks() const;

    // ---- the Peaceful story rule (problem 13) ----
    // Quests are off: the difficulty profile's questsEnabled, or Peaceful when Mohamed's profile assets are missing.
    static bool areQuestsEnabled(const UObject* worldContext);
    // A story-only tree (whoCanTalk HostOnly) while quests are off: the NPC must not exist.
    static bool isRemovedAsStoryOnly(const UObject* worldContext, const UDA_DialogueTree* tree);
    // R14's Peaceful start asks this for a roster row's unit class (the class default tree, problem 28).
    static bool shouldClassExist(const UObject* worldContext, const UClass* actorClass);

    // Tests: forces questsEnabled (unset = read the difficulty).
    static void setQuestsEnabledOverrideForTest(TOptional<bool> value);

    // Per individual NPC, as class defaults of its own Blueprint child, so R14's spawned copies keep them (problem 28).
    // Empty tree: no Talk option, barks only (3.4).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Awaken|NPC") TSoftObjectPtr<UDA_DialogueTree> dialogueTree;
    // The NPC's name text key (R10 3.3, problem 22).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Awaken|NPC") FName displayNameKey;

protected:
    UPROPERTY(VisibleAnywhere, Category = "Awaken|NPC") TObjectPtr<UNPCAmbientVoiceComponent> ambientVoice;

private:
    UFUNCTION() void OnRep_talkingPawn();
    void setTalkingPawn(APawn* pawn);
    void clearTalkLock();
    void endConversationBeforeLeaving(E_DialogueEndReason reason);
    void registerSceneListeners();
    void unregisterSceneListeners();
    void onSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message);
    void onSceneEnded(FGameplayTag channel, const FS_CinematicSceneMessage& message);

    UPROPERTY(Transient) TObjectPtr<UDA_DialogueTree> loadedTree;      // host: R11 G12
    TWeakObjectPtr<APlayerState> talkingPlayer;                         // host only, never replicated: the lock (R11 3.2)
    // PROPOSED (problem 15): who this NPC talks to, for barks and facing on every machine. TObjectPtr (the guide's verify note): the pawn replicates.
    UPROPERTY(ReplicatedUsing = OnRep_talkingPawn) TObjectPtr<APawn> talkingPawn;
    TArray<FS_SceneControlRecord> sceneControls;                        // host only (Step 6)
    FGameplayMessageListenerHandle sceneStartedHandle;
    FGameplayMessageListenerHandle sceneEndedHandle;
};

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "AreaTriggerVolumeFramework/00Enums/E_AreaTriggerVolumeFramework.h"
#include "AreaTriggerVolume.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenTrigger, Log, All);

class APawn;

// A designer-placed volume of any shape that grants one Progression unlock when a qualifying player is inside (Doc B15).
// Static level content: no registry, no tick, no save data. It is spent when isUnlocked(unlockTag) is true.
// Host only: it is not loaded on a client, and every entry point returns at once without authority.
UCLASS()
class THEAWAKEN_API AAreaTriggerVolume : public AVolume{
    GENERATED_BODY()

public:
    AAreaTriggerVolume();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual void PostActorCreated() override;

#if WITH_EDITOR
    virtual void PostEditImport() override;
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    // Stable id, kind 1: designer-placed (Doc02 19.3). The editor assigns it, so it sits under Advanced and designers leave it alone.
    // The data check fails the build on an empty or duplicate id.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category="Trigger")
    FGuid triggerId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trigger")
    E_TriggerKind kind = E_TriggerKind::Discovery;

    // The Progression tag to grant. Required: a volume without one does nothing.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trigger", meta=(Categories="Progression"))
    FGameplayTag unlockTag;

    // Every tag here must already be unlocked. Empty means none.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trigger", meta=(Categories="Progression"))
    FGameplayTagContainer prerequisiteTags;

    // Query. True when unlockTag is already unlocked: the volume is spent and does nothing.
    bool isSpent() const;

    // Command, host only. Evaluates every volume the pawn is inside. For a player who was placed inside without an overlap event
    // (world restore, respawn) or who returned to Healthy inside a volume (Doc B15 3.4, Index A108 S6-F14).
    static void recheckPlayer(const UObject* worldContextObject, APawn* pawn);

private:
    UFUNCTION()
    void onBeginOverlap(AActor* overlappedActor, AActor* otherActor);

    void onPlayerEntered(APawn* pawn);
    void onUnlockMessage(const FGameplayTag& grantedTag);
    void recheckAfterUnlock();
    void evaluateAndGrant();
    bool isInside(const APawn& pawn) const;
    bool isQualifyingPlayer(const APawn& pawn) const;
    bool hasQualifyingPlayerInside() const;

    // Host only. Released in EndPlay.
    FGameplayMessageListenerHandle unlockListener;

    // Host only, Story volumes only (Step 13). Released in EndPlay.
    FGameplayMessageListenerHandle dayListener;

    void onDayPassed();
};

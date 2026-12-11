// Public/AINPCFramework/AISimulationSubsystem.h
// PROPOSED (guide, problem 33). Doc B12 3.13, guide Steps 18 and 22. Tiers, the unattended-base rule, the sleep freeze and the difficulty
// rescale. Server only, one repeating timer, never per frame.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/04Delegates/D_AINPCFramework.h"
#include "AISimulationSubsystem.generated.h"

class ABaseAICharacter;
struct FS_BuildPieceMessage;
struct FS_DifficultyChanged;
struct FS_TimeSkipEndedMessage;
struct FS_TimeSkipStartedMessage;
struct FS_TimeHourChangedMessage;
struct FS_TimePhaseChangedMessage;

UCLASS()
class THEAWAKEN_API UAISimulationSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void OnWorldBeginPlay(UWorld& inWorld) override;
    virtual void Deinitialize() override;

    static UAISimulationSubsystem* get(const UObject* worldContext);

    void registerAI(ABaseAICharacter* character);
    void unregisterAI(ABaseAICharacter* character);
    TArray<ABaseAICharacter*> getRegistered() const;
    E_SimulationTier getTier(const ABaseAICharacter* character) const;

    // One tier pass (public for tests and Awaken.AI.Tiers).
    void updateTiers();

    // ---- the unattended-base rule (3.13): one distance, so targeting and freezing never disagree ----
    bool isBaseAttendedAt(const FVector& location) const;
    // A PlayerBase piece, or a friendly NPC whose basePost lies within baseAttendedDistanceCm of a PlayerBase piece.
    bool isBaseTarget(const AActor* target, FVector& outBaseLocation) const;
    // A hostile may not acquire a base target of an unattended base (Step 7 item 3, Step 15 item 1).
    bool mayTarget(const ABaseAICharacter* hostile, const AActor* target) const;

    // ---- sleep skip (A87 item 26) ----
    void beginSleepFreeze();
    void endSleepFreeze();
    bool isSleepFreezeActive() const{
        return sleepFreezeActive;
    }

    // ---- difficulty (3.20, Step 22) ----
    void rescaleEnemiesForDifficulty();

    // ---- navigation (Step 17) ----
    void replanNear(const FVector& location, const AActor* removedPiece);

    // Tests: the player locations the tier pass uses instead of the player pawns.
    void setPlayerLocationsOverrideForTest(const TArray<FVector>& locations){
        playerLocationsOverride = locations;
        hasPlayerLocationsOverride = true;
    }

    FD_SimulationTierChanged onSimulationTierChanged;

private:
    void applyTier(ABaseAICharacter& character, E_SimulationTier tier);
    void applyUnattendedRule(ABaseAICharacter& character);
    TArray<FVector> getPlayerLocations() const;
    float distanceToNearestPlayer(const FVector& location, const TArray<FVector>& players) const;
    void registerListeners(UWorld& world);
    void unregisterListeners();

    TMap<TWeakObjectPtr<ABaseAICharacter>, E_SimulationTier> tiers;
    TArray<FVector> playerLocationsOverride;
    bool hasPlayerLocationsOverride = false;
    bool sleepFreezeActive = false;
    FTimerHandle tierTimer;
    FGameplayMessageListenerHandle skipStartedHandle;
    FGameplayMessageListenerHandle skipEndedHandle;
    FGameplayMessageListenerHandle hourHandle;
    FGameplayMessageListenerHandle phaseHandle;
    FGameplayMessageListenerHandle difficultyHandle;
    FGameplayMessageListenerHandle piecePlacedHandle;
    FGameplayMessageListenerHandle pieceCollapsedHandle;
    FGameplayMessageListenerHandle pieceDestroyedHandle;
    // The router the listeners were registered on (game instance scope, outlives the world). Unregister through it: the world lookup
    // returns null while the world tears down, which left the lambdas registered (SIM-AI-001).
    TWeakObjectPtr<UGameplayMessageSubsystem> listenerRouter;
    // FIX-8 (OPT-AI-003): "is this base post in a player base", per post, for baseTargetCacheSeconds. Cleared when a piece is placed or removed.
    struct FBaseTargetCacheEntry{
        double time = 0.0;
        bool isBase = false;
    };
    mutable TMap<FIntVector, FBaseTargetCacheEntry> baseTargetCache;
    // FIX-8 (OPT-AI-004): piece messages of one frame are collected and handled once on the next tick (one re-plan per AI per frame).
    struct FPendingPieceChange{
        FVector location = FVector::ZeroVector;
        FGameplayTag definitionTag;
        bool isRemoval = false;
    };
    TArray<FPendingPieceChange> pendingPieceChanges;
    bool pieceFlushQueued = false;
    void queuePieceChange(FGameplayTag channel, const struct FS_BuildPieceMessage& message);
    void flushPieceChanges();
};

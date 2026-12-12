// Public/GameFrameworkClassTable/RelevanceSubsystem.h
// D6 (FIX-10, OPT-ALL-002, OPT-AI-005, OPT-ANI-001): the one owner of "how relevant is this character to the players". Every game world has
// one, on the host and on every client. Players, AI and corpses register; one timer at URelevanceSettings::updateIntervalSeconds assigns each
// a tier (E_SimulationTier) from its distance to the nearest player, and broadcasts the changes. Readers (the AI simulation, the footstep
// gate) ask this subsystem instead of measuring distances themselves.
//
// Which players count:
// - host (and standalone): every player's pawn. The AI rows decide gameplay cost (perception, think rate), so an AI near any guest stays Near.
// - client: only this machine's own players. A client applies presentation only (the pose and footsteps), so what matters is its own view.
//
// Who applies a tier:
// - AI on the host: UAISimulationSubsystem (it listens to onTierChanged and applies the whole AI row: perception, think rate, movement,
//   net rate, pose).
// - Everything else (players, corpses, AI on a client): this subsystem, the pose columns of the row (applyPoseRow).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "RelevanceSubsystem.generated.h"

class USkeletalMeshComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenRelevance, Log, All);

// Which table a registered actor reads its rows from.
UENUM(BlueprintType)
enum class E_RelevanceKind : uint8{
    Player,   // URelevanceSettings::playerTierSettings
    AI,       // UAINPCSettings hostile or friendly rows (hostility read at every pass)
    Corpse    // URelevanceSettings::corpseTierSettings
};

// actor, previous tier, new tier
DECLARE_MULTICAST_DELEGATE_ThreeParams(FD_RelevanceTierChanged, AActor*, E_SimulationTier, E_SimulationTier);

UCLASS()
class THEAWAKEN_API URelevanceSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void OnWorldBeginPlay(UWorld& inWorld) override;
    virtual void Deinitialize() override;

    static URelevanceSubsystem* get(const UObject* worldContext);

    // Picks the tier now and applies it (except AI on the host, which UAISimulationSubsystem applies). Returns the tier. No broadcast.
    E_SimulationTier registerActor(AActor* actor, E_RelevanceKind kind);
    void unregisterActor(const AActor* actor);
    bool isRegistered(const AActor* actor) const;
    // Near for an actor that is not registered: nothing unknown is ever skipped.
    E_SimulationTier getTier(const AActor* actor) const;
    // The row of the actor's current tier (a default row, everything on, when not registered).
    const FS_TierSettings& getTierSettings(const AActor* actor) const;
    int32 getRegisteredCount() const{
        return entries.Num();
    }

    // FIX-21 / D6: may this walker's footstep notify play a sound and trace? True when nothing says otherwise.
    static bool areFootstepsAllowed(const AActor* walker);

    // One pass over every registered actor (the timer; public for tests and Awaken.AI.Tiers).
    void updateTiers();
    // Re-applies the actor's current tier, for example after its controller changed (the local player's own body runs at full rate).
    void reapply(AActor* actor);

    // The pose columns of a row on one mesh: tick on or off, tick interval, skip the pose when not drawn.
    static void applyPoseRow(USkeletalMeshComponent* mesh, const FS_TierSettings& row);
    // The full-rate pose of the local player's own body.
    static void applyFullRatePose(USkeletalMeshComponent* mesh);

    // Tests: the player locations a pass uses instead of the player pawns.
    void setPlayerLocationsOverrideForTest(const TArray<FVector>& locations){
        playerLocationsOverride = locations;
        hasPlayerLocationsOverride = true;
    }
    void clearPlayerLocationsOverrideForTest(){
        playerLocationsOverride.Reset();
        hasPlayerLocationsOverride = false;
    }

    FD_RelevanceTierChanged onTierChanged;

private:
    struct FRelevanceEntry{
        E_RelevanceKind kind = E_RelevanceKind::Player;
        E_SimulationTier tier = E_SimulationTier::Near;
    };
    struct FPlayerPoint{
        FVector location = FVector::ZeroVector;
        const AActor* pawn = nullptr;   // the player's own pawn: never measured against itself
    };

    TArray<FPlayerPoint> getPlayerPoints() const;
    float distanceToNearestPlayer(const AActor& actor, const TArray<FPlayerPoint>& players) const;
    E_SimulationTier pickTier(const AActor& actor, E_RelevanceKind kind, const TArray<FPlayerPoint>& players) const;
    static const FS_TierSettings& rowFor(const AActor& actor, E_RelevanceKind kind, E_SimulationTier tier);
    static bool isLocalPlayerBody(const AActor& actor, E_RelevanceKind kind);
    // What this subsystem applies itself (see the header comment).
    void applyLocal(AActor& actor, E_RelevanceKind kind, E_SimulationTier tier) const;

    TMap<TWeakObjectPtr<AActor>, FRelevanceEntry> entries;
    TArray<FVector> playerLocationsOverride;
    bool hasPlayerLocationsOverride = false;
    FTimerHandle updateTimer;
};

// Public/AINPCFramework/UAINPCSettings.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "UAINPCSettings.generated.h"

class UDA_EnemyZoneList;

// Project Settings -> Game -> Awaken AI (Doc B12 §16, guide Step 3). Every distance, interval and threshold is data. Only two values are decided:
// the nearby distance (30 m, A95) and the Essential recovery (one in-game hour, A100). Every other default is a grey-box placeholder (§14.1, A100).
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken AI"))
class THEAWAKEN_API UAINPCSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UAINPCSettings();

    static const UAINPCSettings* get(){
        return GetDefault<UAINPCSettings>();
    }

    // ---- awareness (3.22) ----
    // A95: 30 m. Inclusive: exactly 30 m counts (S5-F36). Read only by the awareness registry.
    UPROPERTY(Config, EditAnywhere, Category = "Awareness", meta = (ClampMin = "0")) float nearbyDistanceCm = 3000.0f;
    // S5-F24 (grey-box): a remembered record counts as detected while it is at most this old.
    UPROPERTY(Config, EditAnywhere, Category = "Awareness", meta = (ClampMin = "0")) float rememberedDetectionAgeSeconds = 10.0f;

    // ---- memory (3.3) ----
    // PROPOSED (guide, grey-box): the decay of a record type the profile does not list, in confidence per second.
    UPROPERTY(Config, EditAnywhere, Category = "Memory", meta = (ClampMin = "0")) float defaultMemoryDecayPerSecond = 0.1f;
    // PROPOSED (guide, grey-box): the memory timer of a Near NPC. Lower tiers use their stateTreeTickInterval when it is longer.
    UPROPERTY(Config, EditAnywhere, Category = "Memory", meta = (ClampMin = "0.05")) float memoryUpdateIntervalSeconds = 0.5f;

    // ---- Essential (3.21) ----
    // A100: one in-game hour.
    UPROPERTY(Config, EditAnywhere, Category = "Essential", meta = (ClampMin = "0")) float essentialRecoveryGameSeconds = 3600.0f;

    // ---- navigation (3.17, 3.19) ----
    UPROPERTY(Config, EditAnywhere, Category = "Navigation", meta = (ClampMin = "0")) float unreachableGiveUpSeconds = 20.0f;          // grey-box (S5-F20)
    UPROPERTY(Config, EditAnywhere, Category = "Navigation", meta = (ClampMin = "0")) float unreachableResidentLostSeconds = 120.0f;   // grey-box (S5-F20)
    // FIX-8 (OPT-AI-002): a chasing AI asks for a new path at most this often, or sooner when the target moved this far. B12 3.2: never per frame.
    UPROPERTY(Config, EditAnywhere, Category = "Navigation", meta = (ClampMin = "0.05", Units = "s")) float pathRequeryIntervalSeconds = 0.5f;
    UPROPERTY(Config, EditAnywhere, Category = "Navigation", meta = (ClampMin = "0", Units = "cm")) float pathRequeryDistanceCm = 200.0f;
    // FIX-8 (OPT-AI-003): how long the "is this post in a player base" answer is kept per post.
    UPROPERTY(Config, EditAnywhere, Category = "Simulation", meta = (ClampMin = "0", Units = "s")) float baseTargetCacheSeconds = 1.0f;
    // PROPOSED (guide, grey-box): the AI whose path passes within this distance of a placed or removed piece plans again (Step 17).
    UPROPERTY(Config, EditAnywhere, Category = "Navigation", meta = (ClampMin = "0")) float replanRadiusCm = 1500.0f;

    // ---- tiers and the unattended-base rule (3.13) ----
    // The one distance of the unattended-base rule: targeting and freezing can never disagree (grey-box).
    UPROPERTY(Config, EditAnywhere, Category = "Simulation", meta = (ClampMin = "0")) float baseAttendedDistanceCm = 5000.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Simulation", meta = (ClampMin = "0.1")) float tierUpdateIntervalSeconds = 1.0f;   // grey-box
    // Per tier, separately for hostile and friendly AI (grey-box values). A tier applies up to its maxDistanceCm; Dormant beyond Far.
    UPROPERTY(Config, EditAnywhere, Category = "Simulation") TMap<E_SimulationTier, FS_TierSettings> hostileTierSettings;
    UPROPERTY(Config, EditAnywhere, Category = "Simulation") TMap<E_SimulationTier, FS_TierSettings> friendlyTierSettings;

    // ---- noise (A87 item 82) ----
    // One row per Noise.* tag including Noise.Firearm. The heard range is radiusCm x the caller's loudness (problem 10).
    UPROPERTY(Config, EditAnywhere, Category = "Noise") TArray<FS_NoiseRow> noiseList;

    // ---- threat response (3.11) ----
    // The four rows of 3.11 as data. A profile replaces rows with its threatResponseOverrides.
    UPROPERTY(Config, EditAnywhere, Category = "Threat") TArray<FS_ThreatResponseRow> threatResponseDefaults;
    // PROPOSED (guide, grey-box): an NPC within this distance of its basePost counts as inside its base (AI.Situation.InsideBase).
    UPROPERTY(Config, EditAnywhere, Category = "Threat", meta = (ClampMin = "0")) float insideBaseRadiusCm = 2000.0f;
    // PROPOSED (guide, grey-box): friendly NPCs within this distance of a warning's sender receive it (Step 12 item 4).
    UPROPERTY(Config, EditAnywhere, Category = "Threat", meta = (ClampMin = "0")) float warningRadiusCm = 2500.0f;
    // PROPOSED (guide, grey-box): how long a fear source stays active after it was last felt (Step 13 item 1).
    UPROPERTY(Config, EditAnywhere, Category = "Threat", meta = (ClampMin = "0")) float fearSourceSeconds = 15.0f;

    // ---- factions (3.5) ----
    UPROPERTY(Config, EditAnywhere, Category = "Factions", meta = (Categories = "Faction")) FGameplayTag playerFactionTag;

    // ---- orders, bodies ----
    UPROPERTY(Config, EditAnywhere, Category = "Orders", meta = (ClampMin = "0.1")) float followCheckIntervalSeconds = 1.0f;   // grey-box (problem 50)
    // Problem 23 (grey-box): a dead AI character with no harvest source is removed after this time.
    UPROPERTY(Config, EditAnywhere, Category = "Bodies", meta = (ClampMin = "0")) float bodyRemovalDelaySeconds = 30.0f;

    // ---- budgets (§14.1) ----
    UPROPERTY(Config, EditAnywhere, Category = "Budgets", meta = (ClampMin = "0")) int32 maxPerceptionUpdatesPerSecond = 0;   // 0 = unlimited (grey-box)

    // ---- zones (3.19, problem 29) ----
    // One baked list per map (Awaken.AI.BuildZoneList). The zone subsystem seeds from the list whose mapName matches the world.
    UPROPERTY(Config, EditAnywhere, Category = "Zones") TArray<TSoftObjectPtr<UDA_EnemyZoneList>> zoneLists;
    // PROPOSED (guide): where Awaken.AI.BuildZoneList saves a new list (one asset per map, named after the map).
    UPROPERTY(Config, EditAnywhere, Category = "Zones") FString zoneListFolder = TEXT("/Game/Awaken/AI/Zones");

    // ---- queries ----
    float findNoiseRadius(const FGameplayTag& noiseTag) const;
    E_ThreatResponse findDefaultResponse(const FGameplayTag& situationTag) const;
    // The tier for this distance; hostile and friendly AI have their own rows.
    E_SimulationTier pickTier(float distanceCm, bool isHostile) const;
    const FS_TierSettings& getTierSettings(E_SimulationTier tier, bool isHostile) const;
    FGameplayTag getPlayerFaction() const;
};

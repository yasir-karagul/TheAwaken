// Public/AINPCFramework/01Structs/S_AINPCFramework.h
// Doc B12 §7 and the guide's Steps 2, 3, 13, 20, 21 and 23. Spec structs S_X are FS_X here (Doc02 20.2).
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "StateTreeReference.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "S_AINPCFramework.generated.h"

class AActor;
class APawn;

// ---------------------------------------------------------------------------------------------------------------------------
// §7: the four spec structs (renamed per guide problem 5)
// ---------------------------------------------------------------------------------------------------------------------------

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_PerceptionRecord{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag senseTag;          // Perception.Sense.*; empty for a record written by damage
    UPROPERTY(BlueprintReadOnly) float confidence = 0.0f;        // 0 to 1, at the moment of the last refresh
    UPROPERTY(BlueprintReadOnly) FVector location = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) float decayRate = 0.0f;         // confidence lost per second, from the record type's data
    UPROPERTY(BlueprintReadOnly) double timestamp = 0.0;         // world seconds of the last refresh (a short timer, Doc02 19.4)
    // PROPOSED (guide): what the record is about, and its kind (an AI.Memory.* tag: Enemy, Noise, Body, WoundedAlly, Structure, Resource).
    // A subjectless record (a noise the listener could not place) has no subject.
    UPROPERTY(BlueprintReadOnly) TWeakObjectPtr<AActor> subject;
    UPROPERTY(BlueprintReadOnly) FGameplayTag recordTypeTag;
    // PROPOSED (guide, Step 7 item 3): the subject was located by damage it dealt, so it may be acquired although no sense placed it.
    UPROPERTY(BlueprintReadOnly) bool locatedByDamage = false;
    // PROPOSED (guide, Step 6 item 6): a friendly noise is a low-importance record that never becomes a threat.
    UPROPERTY(BlueprintReadOnly) float importance = 1.0f;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ThreatWarning{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FVector location = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) FGameplayTag knownFactionTag;   // optional: empty when the sender did not see who it was
    UPROPERTY(BlueprintReadOnly) int32 approximateSize = 0;      // 0 = unknown
    UPROPERTY(BlueprintReadOnly) float confidence = 0.0f;
    UPROPERTY(BlueprintReadOnly) FVector direction = FVector::ZeroVector;   // from the sender toward the threat
    UPROPERTY(BlueprintReadOnly) FGameplayTag detectionType;     // Perception.Sense.*
    UPROPERTY(BlueprintReadOnly) TWeakObjectPtr<AActor> sender;  // PROPOSED (guide)
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_WeaponPriorityList{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) TArray<FName> orderedItemIds;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) bool isPlayerAssigned = false;
};

// §7. Runtime only: refs, never saved (Doc02 19.8). groupId is PROPOSED (guide).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GroupState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName groupId;
    UPROPERTY(BlueprintReadOnly) float moraleValue = 1.0f;
    UPROPERTY() TWeakObjectPtr<APawn> leaderRef;
    UPROPERTY() TArray<TWeakObjectPtr<APawn>> memberRefs;
};

// ---------------------------------------------------------------------------------------------------------------------------
// Spawn context, zone and NPC records (Steps 4, 21, 23)
// ---------------------------------------------------------------------------------------------------------------------------

// PROPOSED (guide): what R14 hands over at spawn (R14 3.7, 3.12). Read by ABaseAICharacter::initializeFromSpawn.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_NPCSpawnContext{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) FGameplayTag sourceTag;         // Spawn.Source.* (R14 3.2); empty = not a spawn (a placed actor)
    UPROPERTY(BlueprintReadWrite) FName zoneId;                   // None = no zone
    UPROPERTY(BlueprintReadWrite) FGameplayTag dutyTag;           // empty = the profile's default duty
    UPROPERTY(BlueprintReadWrite) float healthMultiplier = 1.0f;  // R14 3.7: passed in, applied here
    UPROPERTY(BlueprintReadWrite) FGuid npcId;                    // kind 2, assigned by R14 at acceptance (3.23)
    UPROPERTY(BlueprintReadWrite) int32 guardPointIndex = INDEX_NONE;
};

// 3.23 + S5-F07: the zone record B12 owns and saves. PROPOSED (guide) field names.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ZoneRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FName zoneId;
    UPROPERTY(SaveGame) TSet<FGuid> residentIds;
    UPROPERTY(SaveGame) TMap<FGuid, int32> pendingResidents;    // id -> guard point index (INDEX_NONE for a garrison entry)
    UPROPERTY(SaveGame) TMap<FGuid, int32> residentGuardPoints; // the guard point of a created guard, for the reload (S5-F06)
    UPROPERTY(SaveGame) TSet<FGuid> deadIds;                    // emptied by a re-garrison (S5-F09)
    UPROPERTY(SaveGame) TSet<FGuid> retiredPlacedIds;           // killed placed residents: never emptied, keeps the level actor dead (problem 56)
    UPROPERTY(SaveGame) TSet<FGuid> lostIds;                    // unreachable too long (S5-F20): still residents, not counted for clearing
    UPROPERTY(SaveGame) E_ZoneState state = E_ZoneState::Unoccupied;
};

// Step 23: the AI.Zones snapshot.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ZoneSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame) TArray<FS_ZoneRecord> zones;
};

// §12, S5-F18: what a friendly NPC saves. PROPOSED (guide) field names.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_NPCRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FGuid npcId;
    UPROPERTY(SaveGame) FTransform transform;
    UPROPERTY(SaveGame) FGameplayTag dutyTag;
    UPROPERTY(SaveGame) FGameplayTag orderTag;                  // the last order (AI.Duty.*), empty = none
    UPROPERTY(SaveGame) FString orderingPlayerIdentity;         // Follow Player binds to this player (PlayerIdentity, Doc B19)
    UPROPERTY(SaveGame) FVector basePost = FVector::ZeroVector; // where Standby returns
    UPROPERTY(SaveGame) FS_WeaponPriorityList weaponPriority;   // the player-assigned list only
    UPROPERTY(SaveGame) float currentHP = -1.0f;                // -1 = full
    UPROPERTY(SaveGame) int64 essentialFloorSinceGameTime = -1; // 3.21, S5-F27: the hour counts across unloaded areas and saves
};

// Step 23: the AI.NPCs snapshot.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_NPCSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame) TArray<FS_NPCRecord> records;
    UPROPERTY(SaveGame) TSet<FGuid> deadFriendlyIds;            // problem 55
    UPROPERTY(SaveGame) TSet<FGuid> relocatedPlacedIds;         // retirePlacedCopy (R14): never emptied
};

// ---------------------------------------------------------------------------------------------------------------------------
// Message payloads (§10). One struct per payload shape. zoneId replaces "ZoneRef" (ids, Doc02 19.3).
// ---------------------------------------------------------------------------------------------------------------------------

// AI.Perception.Detected, AI.Target.Acquired, AI.Target.Lost
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AIPerceptionMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> npc = nullptr;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> target = nullptr;
    UPROPERTY(BlueprintReadOnly) FGameplayTag senseTag;
};

// AI.Wounded, AI.Recovered
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AIWoundedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> npc = nullptr;
    UPROPERTY(BlueprintReadOnly) E_NPCWoundedState newState = E_NPCWoundedState::Healthy;
};

// AI.Ally.Wounded, AI.Ally.Died, AI.Leader.Died
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AINpcMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> npc = nullptr;
    UPROPERTY(BlueprintReadOnly) FName groupId;   // PROPOSED (guide): which group must react
};

// AI.Group.MoraleChanged
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AIMoraleMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName groupId;
    UPROPERTY(BlueprintReadOnly) float newMoraleValue = 1.0f;
};

// AI.Retreat, AI.Command.Received
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AICommandMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> npc = nullptr;
    UPROPERTY(BlueprintReadOnly) FGameplayTag commandTag;
    // PROPOSED (guide, Step 13 item 3): the command's target or location (intent level, never a movement order).
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> targetActor = nullptr;
    UPROPERTY(BlueprintReadOnly) FVector targetLocation = FVector::ZeroVector;
};

// AI.Phase.Changed
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AIPhaseMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> boss = nullptr;
    UPROPERTY(BlueprintReadOnly) int32 newPhase = 0;
};

// AI.Duty.Changed
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AIDutyMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> npc = nullptr;
    UPROPERTY(BlueprintReadOnly) FGameplayTag newDutyTag;
};

// AI.Zone.Cleared
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AIZoneMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName zoneId;
};

// ---------------------------------------------------------------------------------------------------------------------------
// Data rows (Step 3, written beside the assets that hold them)
// ---------------------------------------------------------------------------------------------------------------------------

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_FearEntry{
    GENERATED_BODY()

    // A tag for the source: Faction.* (a creature), a damage type (DamageType.Burning = fire), AI.Event.* (leader death),
    // or one of the PROPOSED (guide) situation tags AI.Fear.Outnumbered, AI.Fear.Wounded, AI.Fear.Water, AI.Fear.Weapon.<type>.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag sourceTag;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) E_FearReaction reaction = E_FearReaction::Ignore;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float weight = 1.0f;   // how much this source adds to the fear value
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_WoundedThreshold{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) E_NPCWoundedState state = E_NPCWoundedState::Injured;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "1")) float atOrBelowHealthFraction = 1.0f;   // inclusive (Doc02 19.9)
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_CarriedWeapon{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName itemId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ammoCount = 0;            // ignored for melee; -1 = unlimited (grey-box only)
    // PROPOSED (guide, Step 14 item 2.4): a ranged weapon is skipped while the target is closer than this.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float minRangeCm = 0.0f;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_NoiseRow{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "Noise")) FGameplayTag noiseTag;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float radiusCm = 0.0f;
};

// 3.11: one row of the response table. situationTag is an AI.Situation.* tag (PROPOSED).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ThreatResponseRow{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "AI.Situation")) FGameplayTag situationTag;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) E_ThreatResponse response = E_ThreatResponse::Ignore;
};

// 3.13: what one simulation tier allows.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TierSettings{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float maxDistanceCm = 0.0f;   // the tier applies up to this distance (inclusive)
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool perceptionEnabled = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float stateTreeTickInterval = 0.0f;   // 0 = every frame
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool movementAllowed = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float netUpdateFrequency = 10.0f;
    // ---- D6 (FIX-10, OPT-AI-005, OPT-ANI-001): how much a far character costs on every machine. Starting values, to be tested. ----
    /** Actor and controller tick interval in seconds. 0 = every frame. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", Units = "s")) float actorTickInterval = 0.0f;
    /** The movement component ticks at all (off for Dormant). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool movementTickEnabled = true;
    /** Movement component tick interval in seconds. 0 = every frame. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", Units = "s")) float movementTickInterval = 0.0f;
    /** The skeletal mesh (the pose) ticks at all. Off = no pose update; montages stop too. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool poseTickEnabled = true;
    /** Pose tick interval in seconds (0.033 = every 2nd frame at 60 fps, 0.1 = every 6th). 0 = every frame. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", Units = "s")) float poseTickInterval = 0.0f;
    /** A character not on screen skips its pose (montages still tick). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool skipPoseWhenNotRendered = true;
    /** Footstep notifies play sounds and traces. Off for far characters (FIX-21). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool footstepsEnabled = true;
};

// 3.5, 8.2: one side of a faction pair.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_FactionRelation{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "Faction")) FGameplayTag otherFactionTag;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) E_FactionRelationship relation = E_FactionRelationship::Neutral;
};

// 3.7: one weighted leader-death outcome of a group profile.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_LeaderDeathOutcomeRow{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) E_LeaderDeathOutcome outcome = E_LeaderDeathOutcome::Continue;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float weight = 1.0f;
};

// 3.15: one trigger of a boss phase. value is the fraction or seconds or count; tag is the environment tag, the piece tag or the channel.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BossPhaseTriggerRow{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) E_BossPhaseTrigger kind = E_BossPhaseTrigger::SecondsInPhase;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float value = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag tag;
};

// 3.15: one phase. Phase 0 is the first entry.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BossPhase{
    GENERATED_BODY()

    // The triggers that move the boss INTO this phase (OR-ed unless requireAllTriggers). Phase 0 has none.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FS_BossPhaseTriggerRow> triggers;
    // PROPOSED (guide, Step 20 item 2): every trigger must have fired.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool requireAllTriggers = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "AI.Capability")) FGameplayTagContainer addedCapabilities;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "AI.Command")) FGameplayTagContainer extraCommands;
    // Optional: replaces the combat subtree (the linked state tagged combatStateTag) in this phase.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FStateTreeReference combatSubtree;
};

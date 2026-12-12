// Public/GameFrameworkClassTable/RelevanceSettings.h
// D6 (FIX-10): the project-wide relevance table. Project Settings -> Game -> Awaken Relevance, saved in DefaultGame.ini. The AI rows stay in
// UAINPCSettings (hostileTierSettings, friendlyTierSettings); this class holds the update rate and the rows of players and corpses. Every
// value is a starting value, to be tested.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "RelevanceSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Relevance"))
class THEAWAKEN_API URelevanceSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    URelevanceSettings();

    static const URelevanceSettings* get(){
        return GetDefault<URelevanceSettings>();
    }

    /** How often URelevanceSubsystem assigns every registered character a tier. One timer per world, on the host and on every client. */
    UPROPERTY(Config, EditAnywhere, Category = "Relevance", meta = (ClampMin = "0.05", Units = "s")) float updateIntervalSeconds = 0.25f;

    /** Rows of a player character that is not controlled on this machine (the local player's own body always runs at full rate). Only the
     *  pose columns (poseTickEnabled, poseTickInterval, skipPoseWhenNotRendered) and footstepsEnabled are used: a remote player's movement
     *  is driven by its own machine, and no player is ever frozen at a distance. The AI-only columns are ignored. */
    UPROPERTY(Config, EditAnywhere, Category = "Relevance") TMap<E_SimulationTier, FS_TierSettings> playerTierSettings;

    /** Rows of a harvestable corpse (B08). Only the pose columns are used (the corpse body is a ragdoll with no animation). */
    UPROPERTY(Config, EditAnywhere, Category = "Relevance") TMap<E_SimulationTier, FS_TierSettings> corpseTierSettings;

    // A tier applies up to its maxDistanceCm (inclusive); Dormant beyond Far. Same rule as UAINPCSettings::pickTier.
    static E_SimulationTier pickTierFromRows(const TMap<E_SimulationTier, FS_TierSettings>& rows, float distanceCm);
    static const FS_TierSettings& getRow(const TMap<E_SimulationTier, FS_TierSettings>& rows, E_SimulationTier tier);
};

// Private/AINPCFramework/UAINPCSettings.cpp
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"

namespace AINPCSettingsDefaults{
    FS_TierSettings makeTier(float maxDistanceCm, bool perceptionEnabled, float tickInterval, bool movementAllowed, float netUpdateFrequency){
        FS_TierSettings tier;
        tier.maxDistanceCm = maxDistanceCm;
        tier.perceptionEnabled = perceptionEnabled;
        tier.stateTreeTickInterval = tickInterval;
        tier.movementAllowed = movementAllowed;
        tier.netUpdateFrequency = netUpdateFrequency;
        return tier;
    }

    // D6 columns (starting values from DECISIONS.md D6, to be tested).
    FS_TierSettings withCost(FS_TierSettings tier, float actorTick, bool movementOn, float movementTick, bool poseOn, float poseTick, bool footsteps){
        tier.actorTickInterval = actorTick;
        tier.movementTickEnabled = movementOn;
        tier.movementTickInterval = movementTick;
        tier.poseTickEnabled = poseOn;
        tier.poseTickInterval = poseTick;
        tier.skipPoseWhenNotRendered = true;
        tier.footstepsEnabled = footsteps;
        return tier;
    }

    FS_NoiseRow makeNoise(const FGameplayTag& tag, float radiusCm){
        FS_NoiseRow row;
        row.noiseTag = tag;
        row.radiusCm = radiusCm;
        return row;
    }

    FS_ThreatResponseRow makeResponse(const FGameplayTag& situation, E_ThreatResponse response){
        FS_ThreatResponseRow row;
        row.situationTag = situation;
        row.response = response;
        return row;
    }
}

UAINPCSettings::UAINPCSettings(){
    using namespace AINPCSettingsDefaults;
    CategoryName = TEXT("Game");
    playerFactionTag = T_Faction_Player;

    // Grey-box tiers (§14.1, A100): the measurement belongs to the grey-box performance test of D1.
    // D6 columns: actor tick, movement on, movement tick, pose on, pose tick, footsteps. Near every frame; Medium pose every 2nd frame; Far
    // movement 0.1 s, pose every 6th frame, no footsteps; Dormant movement and pose off (the character still exists and replicates).
    hostileTierSettings.Add(E_SimulationTier::Near, withCost(makeTier(5000.0f, true, 0.0f, true, 30.0f), 0.0f, true, 0.0f, true, 0.0f, true));
    hostileTierSettings.Add(E_SimulationTier::Medium, withCost(makeTier(12000.0f, true, 0.25f, true, 10.0f), 0.0f, true, 0.0f, true, 0.033f, true));
    hostileTierSettings.Add(E_SimulationTier::Far, withCost(makeTier(25000.0f, false, 1.0f, true, 2.0f), 0.1f, true, 0.1f, true, 0.1f, false));
    hostileTierSettings.Add(E_SimulationTier::Dormant, withCost(makeTier(0.0f, false, 5.0f, false, 1.0f), 0.5f, false, 0.0f, false, 0.0f, false));
    friendlyTierSettings.Add(E_SimulationTier::Near, withCost(makeTier(5000.0f, true, 0.1f, true, 20.0f), 0.0f, true, 0.0f, true, 0.0f, true));
    friendlyTierSettings.Add(E_SimulationTier::Medium, withCost(makeTier(12000.0f, true, 0.5f, true, 5.0f), 0.0f, true, 0.0f, true, 0.033f, true));
    friendlyTierSettings.Add(E_SimulationTier::Far, withCost(makeTier(25000.0f, false, 2.0f, true, 1.0f), 0.1f, true, 0.1f, true, 0.1f, false));
    friendlyTierSettings.Add(E_SimulationTier::Dormant, withCost(makeTier(0.0f, false, 5.0f, false, 1.0f), 0.5f, false, 0.0f, false, 0.0f, false));

    // A87 item 82: radii are B12's data (grey-box). The caller's loudness multiplies them.
    noiseList.Add(makeNoise(T_Noise_Walk, 600.0f));
    noiseList.Add(makeNoise(T_Noise_Crouch, 150.0f));
    noiseList.Add(makeNoise(T_Noise_Sprint, 1500.0f));
    noiseList.Add(makeNoise(T_Noise_Fight, 2000.0f));
    noiseList.Add(makeNoise(T_Noise_Build, 2000.0f));
    noiseList.Add(makeNoise(T_Noise_Break, 2500.0f));
    noiseList.Add(makeNoise(T_Noise_ItemDropped, 500.0f));
    noiseList.Add(makeNoise(T_Noise_Firearm, 8000.0f));

    // 3.11: the four default rows, as data.
    threatResponseDefaults.Add(makeResponse(T_AI_Situation_AwayOnDuty, E_ThreatResponse::Flee));
    threatResponseDefaults.Add(makeResponse(T_AI_Situation_FollowingPlayer, E_ThreatResponse::Defend));
    threatResponseDefaults.Add(makeResponse(T_AI_Situation_OnStandby, E_ThreatResponse::Defend));
    threatResponseDefaults.Add(makeResponse(T_AI_Situation_InsideBase, E_ThreatResponse::Defend));
}

float UAINPCSettings::findNoiseRadius(const FGameplayTag& noiseTag) const{
    if(!noiseTag.IsValid()){
        return 0.0f;
    }
    for(const FS_NoiseRow& row : noiseList){
        if(row.noiseTag == noiseTag){
            return row.radiusCm;
        }
    }
    return 0.0f;
}

E_ThreatResponse UAINPCSettings::findDefaultResponse(const FGameplayTag& situationTag) const{
    for(const FS_ThreatResponseRow& row : threatResponseDefaults){
        if(row.situationTag == situationTag){
            return row.response;
        }
    }
    return E_ThreatResponse::Ignore;
}

E_SimulationTier UAINPCSettings::pickTier(float distanceCm, bool isHostile) const{
    const TMap<E_SimulationTier, FS_TierSettings>& tiers = isHostile ? hostileTierSettings : friendlyTierSettings;
    for(E_SimulationTier tier : {E_SimulationTier::Near, E_SimulationTier::Medium, E_SimulationTier::Far}){
        const FS_TierSettings* found = tiers.Find(tier);
        if(found != nullptr && distanceCm <= found->maxDistanceCm){
            return tier;   // inclusive (Doc02 19.9)
        }
    }
    return E_SimulationTier::Dormant;
}

const FS_TierSettings& UAINPCSettings::getTierSettings(E_SimulationTier tier, bool isHostile) const{
    static const FS_TierSettings fallback;
    const TMap<E_SimulationTier, FS_TierSettings>& tiers = isHostile ? hostileTierSettings : friendlyTierSettings;
    const FS_TierSettings* found = tiers.Find(tier);
    return found != nullptr ? *found : fallback;
}

FGameplayTag UAINPCSettings::getPlayerFaction() const{
    return playerFactionTag.IsValid() ? playerFactionTag : T_Faction_Player.GetTag();
}

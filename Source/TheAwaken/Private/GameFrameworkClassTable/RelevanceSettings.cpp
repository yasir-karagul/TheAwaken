// Private/GameFrameworkClassTable/RelevanceSettings.cpp
#include "GameFrameworkClassTable/RelevanceSettings.h"

namespace RelevanceSettingsDefaults{
    // The pose and footstep columns only: players and corpses read nothing else.
    FS_TierSettings makeRow(float maxDistanceCm, float poseTickInterval, bool footsteps){
        FS_TierSettings row;
        row.maxDistanceCm = maxDistanceCm;
        row.poseTickEnabled = true;
        row.poseTickInterval = poseTickInterval;
        row.skipPoseWhenNotRendered = true;
        row.footstepsEnabled = footsteps;
        return row;
    }
}

URelevanceSettings::URelevanceSettings(){
    using namespace RelevanceSettingsDefaults;
    CategoryName = TEXT("Game");
    // D6 example table (starting values). A remote player is never frozen: its Dormant row still updates the pose, at 4 Hz.
    playerTierSettings.Add(E_SimulationTier::Near, makeRow(4000.0f, 0.0f, true));
    playerTierSettings.Add(E_SimulationTier::Medium, makeRow(10000.0f, 0.033f, true));
    playerTierSettings.Add(E_SimulationTier::Far, makeRow(20000.0f, 0.1f, false));
    playerTierSettings.Add(E_SimulationTier::Dormant, makeRow(0.0f, 0.25f, false));
    // A corpse is a ragdoll: the pose tick syncs its bones to the bodies. Never off (the host replicates the body's place from it), only slower.
    corpseTierSettings.Add(E_SimulationTier::Near, makeRow(5000.0f, 0.0f, false));
    corpseTierSettings.Add(E_SimulationTier::Medium, makeRow(12000.0f, 0.033f, false));
    corpseTierSettings.Add(E_SimulationTier::Far, makeRow(25000.0f, 0.1f, false));
    corpseTierSettings.Add(E_SimulationTier::Dormant, makeRow(0.0f, 0.25f, false));
}

E_SimulationTier URelevanceSettings::pickTierFromRows(const TMap<E_SimulationTier, FS_TierSettings>& rows, float distanceCm){
    for(E_SimulationTier tier : {E_SimulationTier::Near, E_SimulationTier::Medium, E_SimulationTier::Far}){
        const FS_TierSettings* found = rows.Find(tier);
        if(found != nullptr && distanceCm <= found->maxDistanceCm){
            return tier;   // inclusive (Doc02 19.9)
        }
    }
    return E_SimulationTier::Dormant;
}

const FS_TierSettings& URelevanceSettings::getRow(const TMap<E_SimulationTier, FS_TierSettings>& rows, E_SimulationTier tier){
    static const FS_TierSettings fallback;
    const FS_TierSettings* found = rows.Find(tier);
    return found != nullptr ? *found : fallback;
}

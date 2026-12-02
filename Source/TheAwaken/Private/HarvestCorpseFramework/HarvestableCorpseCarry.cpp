#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CarryEncumbranceFramework/02Tags/T_CarryEncumbranceFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "Engine/World.h"
#include "TimerManager.h"

// ---------- BeginCarryCorpse (host) ----------

FS_CarryBeginResult AHarvestableCorpseActor::beginCarryCorpse(AActor* instigator){
    FS_CarryBeginResult refused;
    if(!HasAuthority()){
        refused.failReason = T_Interaction_FailReason_NotAllowedInState;
        return refused;
    }
    if(corpseState == E_CorpseState::Harvesting){
        refused.failReason = T_Harvest_FailReason_BeingHarvested;   // HD25: carry and harvest stay separate
        return refused;
    }
    UCarryComponent* carry = UCarryComponent::findOn(instigator);
    if(carry == nullptr){
        refused.failReason = T_Carry_FailReason_NotCarryable;
        return refused;
    }
    // B07 checks everything else: hands full, a carry already attached elsewhere, the carrier's state (B07 C8.1).
    const FS_CarryBeginResult result = carry->beginCarryActor(this);
    HARVEST_LOG(Log, this, "carry corpse %s by %s: %s", *GetName(), *GetNameSafe(instigator), result.succeeded() ? TEXT("accepted") : *result.failReason.ToString());
    return result;
}

// ---------- IBPI_CarryableActor (B07 C8.2) ----------

int32 AHarvestableCorpseActor::getCarrySlotCost_Implementation(){
    // 0 = "not carryable right now": mid-harvest, or already in somebody's hands.
    if(corpseState != E_CorpseState::Lying){
        return 0;
    }
    const UDA_HarvestProfile* found = getProfile();
    return found != nullptr ? found->carrySlotCost : 0;
}

FName AHarvestableCorpseActor::getCarryLabel_Implementation(){
    const UDA_HarvestProfile* found = getProfile();
    return found != nullptr ? found->carryLabel : FName(TEXT("Corpse"));
}

void AHarvestableCorpseActor::onCarryBegan_Implementation(AActor* carrier){
    // B07 calls this before it attaches the body: physics must already be off.
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(settleTimer);
    }
    hasSettled = false;
    setCorpseState(E_CorpseState::Carried);   // physics and collision off on every machine (applyPhysicsForState)
    pauseDespawn();                           // 3.4
    HARVEST_LOG(Log, this, "corpse %s carried by %s", *GetName(), *GetNameSafe(carrier));
}

void AHarvestableCorpseActor::onCarryEnded_Implementation(AActor* carrier, E_EndCarryReason reason){
    // B07 has detached it and moved it where it was put down: an ordinary corpse where it lies (A93).
    setCorpseState(E_CorpseState::Lying);   // physics back on; it settles again
    startSettleChecks();
    resumeDespawn();
    HARVEST_LOG(Log, this, "corpse %s put down by %s (reason %d)", *GetName(), *GetNameSafe(carrier), static_cast<int32>(reason));
}

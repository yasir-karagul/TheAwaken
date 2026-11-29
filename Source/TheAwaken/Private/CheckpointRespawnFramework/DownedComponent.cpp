#include "CheckpointRespawnFramework/DownedComponent.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/DeathBagSubsystem.h"
#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "TimeFramework/TimeSubsystem.h"
#include "CheckpointRespawnFramework/DA_CheckpointRules.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_AwayDeathResolver.h"
#include "AbilityActionFramework/TimedEffectLibrary.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CarryEncumbranceFramework/02Tags/T_CarryEncumbranceFramework.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/CombatLibrary.h"
#include "CraftingFramework/UBFL_Crafting.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "SaveFramework/03Interfaces/BPI_SavePlayerSubject.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UDownedComponent::UDownedComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UDownedComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UDownedComponent, isCurrentlyDowned);
    DOREPLIFETIME(UDownedComponent, bleedOutEndServerSeconds);
}

UDownedComponent* UDownedComponent::findOn(const AActor* pawn){
    return pawn != nullptr ? pawn->FindComponentByClass<UDownedComponent>() : nullptr;
}

double UDownedComponent::getServerSeconds() const{
    const UWorld* world = GetWorld();
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    return gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : (world != nullptr ? world->GetTimeSeconds() : 0.0);
}

void UDownedComponent::enterDownedState(AActor* instigator, const FGameplayTag& damageTypeTag, float bleedOutSeconds){
    APawn* pawn = Cast<APawn>(GetOwner());
    UWorld* world = GetWorld();
    if(pawn == nullptr || world == nullptr || !pawn->HasAuthority() || isCurrentlyDowned){
        return;
    }
    APlayerState* player = pawn->GetPlayerState();
    const UDA_CheckpointRules* rules = UDA_CheckpointRules::get();
    lethalInstigator = instigator;
    lethalDamageType = damageTypeTag;
    // Classify NOW, while the killer still exists (finding: a weak pointer read 60 s later may be null).
    if(const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this)){
        FName dungeonId;
        const E_CheckpointType checkpointType = checkpoints->classifyDeath(pawn, instigator, pawn->GetActorLocation(), dungeonId);
        setClassification(checkpointType, dungeonId);
    }
    ownerIdentity = player != nullptr && player->Implements<UBPI_SavePlayerSubject>() ? IBPI_SavePlayerSubject::Execute_getPlayerIdentity(player) : FString();

    // CD24: what the player was doing ends first (the B07 and R02 handoffs). Holds end on the tag by themselves (B18).
    if(UCarryComponent* carry = UCarryComponent::findOn(pawn)){
        carry->interruptCarry(T_Carry_InterruptCause_Downed);
    }
    UBFL_Crafting::closeSession(pawn, E_CraftingCloseReason::Downed);

    isCurrentlyDowned = true;
    const float duration = bleedOutSeconds > 0.0f ? bleedOutSeconds : rules->bleedOutSeconds;
    bleedOutEndServerSeconds = getServerSeconds() + duration;
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Downed);   // the tag first, so nothing can hit the player between the two lines
    }
    // R04-R08-IG27: Stats left HP at 0 and reported it once; this framework raises it to 1.
    if(const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(pawn)){
        UStatsLibrary::modifyHP(pawn, 1.0f - vitals->getCurrentHP(), T_Checkpoint_Source_Downed, nullptr);
    }
    // A short gameplay timer on real time (S2-F06): a sleep skip does not shorten it; nothing pauses in co-op.
    world->GetTimerManager().SetTimer(bleedOutTimer, this, &UDownedComponent::onBleedOutEnded, duration, false);
    CHECKPOINT_LOG(Log, this, "%s Downed by %s (%s), bleed-out %.0f s", *GetNameSafe(pawn), *GetNameSafe(instigator), *damageTypeTag.ToString(), duration);
}

bool UDownedComponent::canBeRevivedBy(const AActor* reviver, FGameplayTag& failReason) const{
    if(!isCurrentlyDowned){
        failReason = T_Checkpoint_FailReason_NotDowned;
        return false;
    }
    if(reviver == nullptr || reviver == GetOwner()){
        failReason = T_Checkpoint_FailReason_NotDowned;   // nobody revives themselves (3.5 DESIGN DECISION: no self-revive in v1)
        return false;
    }
    // XQ-S3-06: no revive can finish during a group sleep skip.
    if(const UTimeSubsystem* time = UTimeSubsystem::get(this)){
        if(time->isGroupSleepSkipRunning()){
            failReason = T_Checkpoint_FailReason_SleepSkip;
            return false;
        }
    }
    // CD15: the bleed-out wins a tie in the same server step (S2-F08).
    if(getServerSeconds() >= bleedOutEndServerSeconds){
        failReason = T_Checkpoint_FailReason_BleedOutEnded;
        return false;
    }
    // A Downed or Restrained reviver is already refused by Doc B18 (the Incapacitated tag); a Bagless one may revive (3.5).
    return true;
}

float UDownedComponent::getReviveHoldSeconds() const{
    return UDA_CheckpointRules::get()->reviveHoldSeconds;
}

bool UDownedComponent::reviveFromDowned(AActor* reviver){
    FGameplayTag failReason;
    APawn* pawn = Cast<APawn>(GetOwner());
    if(pawn == nullptr || !pawn->HasAuthority() || !canBeRevivedBy(reviver, failReason)){
        return false;
    }
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(bleedOutTimer);
    }
    isCurrentlyDowned = false;
    hasClassification = false;
    APlayerState* player = pawn->GetPlayerState();
    if(player == nullptr){
        // CD16: the player is away. The pawn stands up; Doc B20 applies the revive to the held state on their return.
        FS_PendingAwayDeath outcome;
        outcome.playerIdentity = ownerIdentity;
        outcome.deathLocation = pawn->GetActorLocation();
        outcome.wasRevived = true;
        if(UObject* resolver = UInventoryServices::get(this) != nullptr ? UInventoryServices::get(this)->getSeam(UBPI_AwayDeathResolver::StaticClass()) : nullptr){
            IBPI_AwayDeathResolver::Execute_storeAwayOutcome(resolver, outcome);
        }
        return true;
    }
    // 3.5: HP to DownedRevivePercent of the maximum (the respawn percents do not apply to a revive).
    if(const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(pawn)){
        const float target = vitals->getMaxHP() * UDA_CheckpointRules::get()->downedRevivePercent / 100.0f;
        UStatsLibrary::modifyHP(pawn, target - vitals->getCurrentHP(), T_Checkpoint_Source_Revive, reviver);
    }
    // S2-F33: timed damage an enemy started is cleared so the player is not Downed again at once. Doc R04 has only
    // clearTimedEffects (every duration effect but the tier debuffs) today: see Appendix C (a selective clear is R04's).
    UTimedEffectLibrary::clearTimedEffects(pawn);
    if(UCombatComponent* combat = UCombatLibrary::findCombat(pawn)){
        combat->resetLifeState();   // the next death can be confirmed (R03)
    }
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Healthy, reviver);   // Checkpoint.PlayerRevived on every machine
    }
    CHECKPOINT_LOG(Log, this, "%s revived by %s", *GetNameSafe(pawn), *GetNameSafe(reviver));
    return true;
}

void UDownedComponent::onBleedOutEnded(){
    APawn* pawn = Cast<APawn>(GetOwner());
    if(pawn == nullptr || !isCurrentlyDowned){
        return;
    }
    isCurrentlyDowned = false;
    APlayerState* player = pawn->GetPlayerState();
    if(player == nullptr){
        // CD16: bled out while the player is away. The classification was made at the lethal moment; the bag is left now on the
        // held inventory (S2-F07); the respawn happens when the player returns inside the hold (resolveReturnedPlayer, CP9).
        const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this);
        FS_PendingAwayDeath outcome;
        outcome.playerIdentity = ownerIdentity;
        outcome.deathLocation = pawn->GetActorLocation();
        if(!getClassification(outcome.checkpointType, outcome.dungeonId) && checkpoints != nullptr){
            outcome.checkpointType = checkpoints->classifyDeath(pawn, lethalInstigator.Get(), outcome.deathLocation, outcome.dungeonId);
        }
        // S2-F07: the death resolves NOW, on the held inventory: Doc B20 moves the held bag into a bag record at the death spot.
        UObject* resolver = UInventoryServices::get(this) != nullptr ? UInventoryServices::get(this)->getSeam(UBPI_AwayDeathResolver::StaticClass()) : nullptr;
        if(resolver != nullptr && checkpoints != nullptr){
            const FS_GameFlowSpotResult spot = FGameFlowSafeSpot::resolve(GetWorld(), true, outcome.deathLocation, checkpoints->getGameStartTransform().GetLocation());
            outcome.bagDetached = IBPI_AwayDeathResolver::Execute_detachHeldBag(resolver, ownerIdentity, UDeathBagSubsystem::snapToGround(GetWorld(), spot.location));
        }
        if(resolver != nullptr){
            IBPI_AwayDeathResolver::Execute_storeAwayOutcome(resolver, outcome);
        }
        CHECKPOINT_LOG(Log, this, "%s bled out while away: bag %s, respawn on the return", *GetNameSafe(pawn), outcome.bagDetached ? TEXT("left at the death spot") : TEXT("NOT detached (B20 seam missing)"));
        return;
    }
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Dead);
    }
    // 3.5: "this framework calls ConfirmDeath, and Combat.Death fires". Section 6 listens to Combat.Death.
    UCombatLibrary::confirmDeath(pawn, lethalInstigator.Get(), lethalDamageType);
}

void UDownedComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    // A removed or banned player, Start Again, or a character given by the system: the pawn goes with no bleed-out (3.5, S1-F17, S7-F06).
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(bleedOutTimer);
    }
    Super::EndPlay(endPlayReason);
}

bool UDownedComponent::isDowned() const{
    return isCurrentlyDowned;
}

float UDownedComponent::getBleedOutTimeRemaining() const{
    return isCurrentlyDowned ? static_cast<float>(FMath::Max(0.0, bleedOutEndServerSeconds - getServerSeconds())) : 0.0f;
}

FS_DownedState UDownedComponent::getDownedState() const{
    FS_DownedState state;
    state.isDowned = isCurrentlyDowned;
    state.bleedOutTimeRemaining = getBleedOutTimeRemaining();
    state.downedRevivePercent = UDA_CheckpointRules::get()->downedRevivePercent;
    return state;
}

AActor* UDownedComponent::getLethalInstigator() const{
    return lethalInstigator.Get();
}

double UDownedComponent::getBleedOutEndServerSeconds() const{
    return bleedOutEndServerSeconds;
}

void UDownedComponent::setClassification(E_CheckpointType checkpointType, FName dungeonId){
    hasClassification = true;
    classifiedType = checkpointType;
    classifiedDungeonId = dungeonId;
}

bool UDownedComponent::getClassification(E_CheckpointType& outType, FName& outDungeonId) const{
    outType = classifiedType;
    outDungeonId = classifiedDungeonId;
    return hasClassification;
}

FGameplayTag UDownedComponent::getLethalDamageType() const{
    return lethalDamageType;
}

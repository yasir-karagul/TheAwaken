// Private/GameFrameworkClassTable/RelevanceSubsystem.cpp
#include "GameFrameworkClassTable/RelevanceSubsystem.h"
#include "GameFrameworkClassTable/RelevanceSettings.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogAwakenRelevance);

bool URelevanceSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

URelevanceSubsystem* URelevanceSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<URelevanceSubsystem>() : nullptr;
}

void URelevanceSubsystem::OnWorldBeginPlay(UWorld& inWorld){
    Super::OnWorldBeginPlay(inWorld);
    // One timer at a data rate, never per frame (Doc02 5).
    inWorld.GetTimerManager().SetTimer(updateTimer, this, &URelevanceSubsystem::updateTiers, URelevanceSettings::get()->updateIntervalSeconds, true);
}

void URelevanceSubsystem::Deinitialize(){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(updateTimer);
    }
    entries.Reset();
    onTierChanged.Clear();
    Super::Deinitialize();
}

// ---------- registration ----------

E_SimulationTier URelevanceSubsystem::registerActor(AActor* actor, E_RelevanceKind kind){
    if(actor == nullptr){
        return E_SimulationTier::Near;
    }
    if(const FRelevanceEntry* existing = entries.Find(actor)){
        return existing->tier;
    }
    FRelevanceEntry entry;
    entry.kind = kind;
    entry.tier = pickTier(*actor, kind, getPlayerPoints());
    entries.Add(actor, entry);
    applyLocal(*actor, kind, entry.tier);   // FIX-3: a tier is applied at registration, not only on the first change
    UE_LOG(LogAwakenRelevance, Verbose, TEXT("%s registered (%s), tier %s"), *actor->GetName(), *UEnum::GetValueAsString(kind), *UEnum::GetValueAsString(entry.tier));
    return entry.tier;
}

void URelevanceSubsystem::unregisterActor(const AActor* actor){
    entries.Remove(const_cast<AActor*>(actor));
}

bool URelevanceSubsystem::isRegistered(const AActor* actor) const{
    return entries.Contains(const_cast<AActor*>(actor));
}

E_SimulationTier URelevanceSubsystem::getTier(const AActor* actor) const{
    const FRelevanceEntry* found = entries.Find(const_cast<AActor*>(actor));
    return found != nullptr ? found->tier : E_SimulationTier::Near;
}

const FS_TierSettings& URelevanceSubsystem::getTierSettings(const AActor* actor) const{
    static const FS_TierSettings everythingOn;
    const FRelevanceEntry* found = entries.Find(const_cast<AActor*>(actor));
    return (found != nullptr && actor != nullptr) ? rowFor(*actor, found->kind, found->tier) : everythingOn;
}

bool URelevanceSubsystem::areFootstepsAllowed(const AActor* walker){
    const URelevanceSubsystem* relevance = walker != nullptr ? get(walker) : nullptr;
    if(relevance == nullptr || !relevance->isRegistered(walker)){
        return true;
    }
    const FRelevanceEntry& entry = relevance->entries.FindChecked(const_cast<AActor*>(walker));
    return isLocalPlayerBody(*walker, entry.kind) || rowFor(*walker, entry.kind, entry.tier).footstepsEnabled;
}

// ---------- the pass ----------

TArray<URelevanceSubsystem::FPlayerPoint> URelevanceSubsystem::getPlayerPoints() const{
    TArray<FPlayerPoint> result;
    if(hasPlayerLocationsOverride){
        for(const FVector& location : playerLocationsOverride){
            FPlayerPoint point;
            point.location = location;
            result.Add(point);
        }
        return result;
    }
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return result;
    }
    if(world->GetNetMode() != NM_Client){
        // Host: every player's pawn (the AI's gameplay rows must keep an AI near any guest at full cost).
        const AGameStateBase* gameState = world->GetGameState();
        if(gameState != nullptr){
            for(const TObjectPtr<APlayerState>& player : gameState->PlayerArray){
                const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
                if(pawn != nullptr){
                    FPlayerPoint point;
                    point.location = pawn->GetActorLocation();
                    point.pawn = pawn;
                    result.Add(point);
                }
            }
        }
        return result;
    }
    // Client: only this machine's own view (presentation only). Between lives the camera stands in for the pawn.
    for(FConstPlayerControllerIterator iterator = world->GetPlayerControllerIterator(); iterator; ++iterator){
        const APlayerController* controller = iterator->Get();
        if(controller == nullptr || !controller->IsLocalController()){
            continue;
        }
        FPlayerPoint point;
        if(const APawn* pawn = controller->GetPawn()){
            point.location = pawn->GetActorLocation();
            point.pawn = pawn;
        }else if(controller->PlayerCameraManager != nullptr){
            point.location = controller->PlayerCameraManager->GetCameraLocation();
        }else{
            continue;
        }
        result.Add(point);
    }
    return result;
}

float URelevanceSubsystem::distanceToNearestPlayer(const AActor& actor, const TArray<FPlayerPoint>& players) const{
    const FVector location = actor.GetActorLocation();
    float bestSquared = TNumericLimits<float>::Max();
    for(const FPlayerPoint& player : players){
        if(player.pawn == &actor){
            continue;   // a player is never relevant because of itself
        }
        bestSquared = FMath::Min(bestSquared, static_cast<float>(FVector::DistSquared(location, player.location)));
    }
    return bestSquared == TNumericLimits<float>::Max() ? bestSquared : FMath::Sqrt(bestSquared);
}

E_SimulationTier URelevanceSubsystem::pickTier(const AActor& actor, E_RelevanceKind kind, const TArray<FPlayerPoint>& players) const{
    if(isLocalPlayerBody(actor, kind)){
        return E_SimulationTier::Near;
    }
    const float distance = distanceToNearestPlayer(actor, players);
    switch(kind){
        case E_RelevanceKind::AI:{
            const ABaseAICharacter* ai = Cast<ABaseAICharacter>(&actor);
            return UAINPCSettings::get()->pickTier(distance, ai != nullptr && ai->isHostileToPlayersNow());
        }
        case E_RelevanceKind::Corpse:{
            return URelevanceSettings::pickTierFromRows(URelevanceSettings::get()->corpseTierSettings, distance);
        }
        case E_RelevanceKind::Player:
        default:{
            return URelevanceSettings::pickTierFromRows(URelevanceSettings::get()->playerTierSettings, distance);
        }
    }
}

const FS_TierSettings& URelevanceSubsystem::rowFor(const AActor& actor, E_RelevanceKind kind, E_SimulationTier tier){
    switch(kind){
        case E_RelevanceKind::AI:{
            const ABaseAICharacter* ai = Cast<ABaseAICharacter>(&actor);
            return UAINPCSettings::get()->getTierSettings(tier, ai != nullptr && ai->isHostileToPlayersNow());
        }
        case E_RelevanceKind::Corpse:{
            return URelevanceSettings::getRow(URelevanceSettings::get()->corpseTierSettings, tier);
        }
        case E_RelevanceKind::Player:
        default:{
            return URelevanceSettings::getRow(URelevanceSettings::get()->playerTierSettings, tier);
        }
    }
}

bool URelevanceSubsystem::isLocalPlayerBody(const AActor& actor, E_RelevanceKind kind){
    const APawn* pawn = Cast<APawn>(&actor);
    return kind == E_RelevanceKind::Player && pawn != nullptr && pawn->IsLocallyControlled();
}

void URelevanceSubsystem::updateTiers(){
    const TArray<FPlayerPoint> players = getPlayerPoints();
    struct FChange{
        TWeakObjectPtr<AActor> actor;
        E_SimulationTier previous = E_SimulationTier::Near;
        E_SimulationTier tier = E_SimulationTier::Near;
    };
    TArray<FChange> changes;
    for(auto iterator = entries.CreateIterator(); iterator; ++iterator){
        AActor* actor = iterator->Key.Get();
        if(actor == nullptr){
            iterator.RemoveCurrent();
            continue;
        }
        FRelevanceEntry& entry = iterator->Value;
        const E_SimulationTier tier = pickTier(*actor, entry.kind, players);
        if(tier != entry.tier){
            changes.Add({actor, entry.tier, tier});
            entry.tier = tier;
            applyLocal(*actor, entry.kind, tier);
        }
    }
    // After the loop: a listener may register or unregister actors.
    for(const FChange& change : changes){
        if(AActor* actor = change.actor.Get()){
            UE_LOG(LogAwakenRelevance, Verbose, TEXT("%s tier %s -> %s"), *actor->GetName(), *UEnum::GetValueAsString(change.previous), *UEnum::GetValueAsString(change.tier));
            onTierChanged.Broadcast(actor, change.previous, change.tier);
        }
    }
}

void URelevanceSubsystem::reapply(AActor* actor){
    FRelevanceEntry* entry = actor != nullptr ? entries.Find(actor) : nullptr;
    if(entry == nullptr){
        return;
    }
    const E_SimulationTier tier = pickTier(*actor, entry->kind, getPlayerPoints());
    const E_SimulationTier previous = entry->tier;
    entry->tier = tier;
    applyLocal(*actor, entry->kind, tier);
    if(tier != previous){
        onTierChanged.Broadcast(actor, previous, tier);
    }
}

// ---------- applying ----------

void URelevanceSubsystem::applyPoseRow(USkeletalMeshComponent* mesh, const FS_TierSettings& row){
    if(mesh == nullptr){
        return;
    }
    mesh->SetComponentTickEnabled(row.poseTickEnabled);
    mesh->SetComponentTickInterval(row.poseTickInterval);
    mesh->VisibilityBasedAnimTickOption = row.skipPoseWhenNotRendered ? EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered
        : EVisibilityBasedAnimTickOption::AlwaysTickPose;
}

void URelevanceSubsystem::applyFullRatePose(USkeletalMeshComponent* mesh){
    if(mesh == nullptr){
        return;
    }
    mesh->SetComponentTickEnabled(true);
    mesh->SetComponentTickInterval(0.0f);
    mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;   // OPT-ANI-001: the local body always animates
}

void URelevanceSubsystem::applyLocal(AActor& actor, E_RelevanceKind kind, E_SimulationTier tier) const{
    if(kind == E_RelevanceKind::AI && actor.HasAuthority()){
        return;   // the host's AI: UAISimulationSubsystem applies the whole AI row (perception, think rate, movement, net rate, pose)
    }
    USkeletalMeshComponent* mesh = nullptr;
    if(const ACharacter* character = Cast<ACharacter>(&actor)){
        mesh = character->GetMesh();
    }else{
        mesh = actor.FindComponentByClass<USkeletalMeshComponent>();
    }
    if(isLocalPlayerBody(actor, kind)){
        applyFullRatePose(mesh);
        return;
    }
    applyPoseRow(mesh, rowFor(actor, kind, tier));
}

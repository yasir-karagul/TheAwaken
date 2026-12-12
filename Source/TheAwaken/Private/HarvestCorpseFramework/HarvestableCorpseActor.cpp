#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "GameFrameworkClassTable/RelevanceSubsystem.h"
#include "GameFrameworkClassTable/AwakenNetWake.h"
#include "GameFrameworkClassTable/AwakenNetRestComponent.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/UHarvestSettings.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "InteractionCoreFramework/InteractionLockComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AHarvestableCorpseActor::AHarvestableCorpseActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicateMovement(true);
    // HD5: low rate on purpose; ForceNetUpdate() is called on every state change.
    SetNetUpdateFrequency(UHarvestSettings::get()->corpseNetUpdateFrequency);

    body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
    SetRootComponent(body);
    body->SetCollisionProfileName(TEXT("Ragdoll"));
    // B18 finds the corpse with its focus sweep: interactables overlap the interaction channel.
    body->SetCollisionResponseToChannel(UHarvestSettings::get()->interactionChannel, ECR_Overlap);
    body->SetGenerateOverlapEvents(false);

    interactionLock = CreateDefaultSubobject<UInteractionLockComponent>(TEXT("InteractionLock"));
    netRest = CreateDefaultSubobject<UAwakenNetRestComponent>(TEXT("NetRest"));
}

void AHarvestableCorpseActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    // The mesh and the archetype never change after spawn: initial only.
    DOREPLIFETIME_CONDITION(AHarvestableCorpseActor, meshAsset, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(AHarvestableCorpseActor, archetypeTag, COND_InitialOnly);
    DOREPLIFETIME(AHarvestableCorpseActor, corpseState);
    DOREPLIFETIME(AHarvestableCorpseActor, hasSettled);
    DOREPLIFETIME_CONDITION(AHarvestableCorpseActor, spawnServerSeconds, COND_InitialOnly);
}

void AHarvestableCorpseActor::initializeCorpse(const UDA_HarvestProfile* chosenProfile, const FGameplayTag& resolvedArchetypeTag, USkeletalMesh* victimMeshAsset,
                                               FName victimWeaponItemId, const FVector& victimVelocity){
    profile = chosenProfile;
    archetypeTag = resolvedArchetypeTag;
    meshAsset = victimMeshAsset;
    carriedWeaponItemId = victimWeaponItemId;
    inheritedVelocity = victimVelocity;
    if(const UWorld* world = GetWorld()){
        spawnServerSeconds = world->GetTimeSeconds();
    }
    applyMeshAsset();
}

const UDA_HarvestProfile* AHarvestableCorpseActor::getProfile() const{
    if(profile != nullptr){
        return profile;
    }
    const UHarvestServices* services = UHarvestServices::get(this);
    return services != nullptr ? services->findProfile(archetypeTag) : nullptr;
}

void AHarvestableCorpseActor::BeginPlay(){
    Super::BeginPlay();
    applyMeshAsset();
    applyPhysicsForState();
    if(HasAuthority()){
        if(profile == nullptr){
            profile = getProfile();
        }
        if(!inheritedVelocity.IsNearlyZero()){
            body->SetAllPhysicsLinearVelocity(inheritedVelocity);
        }
        startDespawnTimer(profile != nullptr ? profile->despawnSeconds : 60.0f);
        // FIX-4 / OPT-HRV-001: the moving rate stays corpseNetUpdateFrequency; the corpse goes dormant once settled (checkSettled).
        const UHarvestSettings* settings = UHarvestSettings::get();
        netRest->configure(settings->corpseRestMode, settings->corpseNetUpdateFrequency, settings->corpseLowRateHz, settings->corpseCullDistanceCm, false);
        startSettleChecks();
        HARVEST_LOG(Log, this, "corpse spawned: %s (%s) at %s", *GetName(), *archetypeTag.ToString(), *GetActorLocation().ToString());
    }
    // FIX-10 (D6): a far corpse syncs its ragdoll bones less often, and skips them when not drawn. Every machine, from its own view.
    if(URelevanceSubsystem* relevance = URelevanceSubsystem::get(this)){
        relevance->registerActor(this, E_RelevanceKind::Corpse);
    }
    // HD12: Harvest.CorpseSpawned is raised once on every machine, the host included, from the replicated archetype.
    raiseSpawnedLocally();
}

void AHarvestableCorpseActor::EndPlay(const EEndPlayReason::Type EndPlayReason){
    // First: clearHarvestHold may resume the lifetime, and the timers are cleared after it, so nothing is re-armed on a dying actor.
    clearHarvestHold();
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(despawnTimer);
        world->GetTimerManager().ClearTimer(settleTimer);
    }
    if(URelevanceSubsystem* relevance = URelevanceSubsystem::get(this)){
        relevance->unregisterActor(this);
    }
    Super::EndPlay(EndPlayReason);
}

// ---------- Mesh and physics (HD5) ----------

void AHarvestableCorpseActor::applyMeshAsset(){
    if(meshAsset != nullptr && body->GetSkeletalMeshAsset() != meshAsset){
        body->SetSkeletalMeshAsset(meshAsset);
        // A corpse plays no animation: the physics asset of the mesh drives every bone.
        body->SetAnimInstanceClass(nullptr);
    }
}

void AHarvestableCorpseActor::applyPhysicsForState(){
    if(body->GetSkeletalMeshAsset() == nullptr){
        return;
    }
    if(corpseState == E_CorpseState::Carried){
        // B07 attaches the body to the carrier's hands: no physics, no collision with the carrier (B07 C8.2).
        body->SetSimulatePhysics(false);
        body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        return;
    }
    body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    // Every machine simulates while the body moves (clients for looks only, HD5). A settled body sleeps.
    body->SetSimulatePhysics(true);
    if(hasSettled){
        body->PutAllRigidBodiesToSleep();
    }
}

void AHarvestableCorpseActor::setCorpseState(E_CorpseState newState){
    if(corpseState == newState){
        return;
    }
    AwakenNet::wakeForWrite(this, true);   // FIX-5: harvest, carry and pick-up change a settled (dormant) corpse
    corpseState = newState;
    applyPhysicsForState();
    if(corpseState == E_CorpseState::Carried){
        netRest->notifyMoving();   // carried: its place changes every frame until it is dropped and settles again
    }
}

void AHarvestableCorpseActor::OnRep_meshAsset(){
    applyMeshAsset();
    applyPhysicsForState();
}

void AHarvestableCorpseActor::OnRep_corpseState(){
    applyPhysicsForState();
}

void AHarvestableCorpseActor::OnRep_hasSettled(){
    if(!hasSettled || corpseState == E_CorpseState::Carried){
        return;
    }
    // HD5: the engine's physics replication has already moved the root body to the host's. Do NOT teleport the actor to
    // GetReplicatedMovement(): for a simulating skeletal root that is the pelvis body's transform, not the actor's origin.
    body->PutAllRigidBodiesToSleep();
}

void AHarvestableCorpseActor::startSettleChecks(){
    UWorld* world = GetWorld();
    if(world == nullptr || !HasAuthority()){
        return;
    }
    hasSettled = false;
    netRest->notifyMoving();
    world->GetTimerManager().SetTimer(settleTimer, this, &AHarvestableCorpseActor::checkSettled, UHarvestSettings::get()->settleCheckSeconds, true);
}

void AHarvestableCorpseActor::checkSettled(){
    if(corpseState == E_CorpseState::Carried || body->IsAnyRigidBodyAwake()){
        return;
    }
    hasSettled = true;
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(settleTimer);
    }
    netRest->notifyRested();   // sends hasSettled, then sleeps (FIX-4)
    HARVEST_LOG(Verbose, this, "corpse %s settled at %s", *GetName(), *GetActorLocation().ToString());
}

// ---------- The lifetime (3.4, HD14) ----------

void AHarvestableCorpseActor::startDespawnTimer(float seconds){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    despawnPaused = false;
    despawnRemainingSeconds = FMath::Max(seconds, 0.1f);
    world->GetTimerManager().SetTimer(despawnTimer, this, &AHarvestableCorpseActor::onDespawnDue, despawnRemainingSeconds, false);
}

void AHarvestableCorpseActor::pauseDespawn(){
    UWorld* world = GetWorld();
    if(world == nullptr || despawnPaused){
        return;
    }
    const float remaining = world->GetTimerManager().GetTimerRemaining(despawnTimer);
    despawnRemainingSeconds = remaining > 0.0f ? remaining : despawnRemainingSeconds;
    world->GetTimerManager().ClearTimer(despawnTimer);
    despawnPaused = true;
}

void AHarvestableCorpseActor::resumeDespawn(){
    if(!despawnPaused){
        return;
    }
    startDespawnTimer(despawnRemainingSeconds);
}

float AHarvestableCorpseActor::getDespawnRemainingSeconds() const{
    const UWorld* world = GetWorld();
    if(!HasAuthority() || world == nullptr){
        return -1.0f;
    }
    return despawnPaused ? despawnRemainingSeconds : world->GetTimerManager().GetTimerRemaining(despawnTimer);
}

void AHarvestableCorpseActor::onDespawnDue(){
    // A hold whose player is gone without a HoldCancelled reaching us (a destroyed pawn) is stale: free the corpse.
    if(corpseState == E_CorpseState::Harvesting && !harvester.IsValid()){
        clearHarvestHold();
    }
    // HD14 safety: a lifetime never ends under a running hold or in somebody's hands.
    const bool held = corpseState != E_CorpseState::Lying || GetAttachParentActor() != nullptr || harvester.IsValid();
    if(held){
        startDespawnTimer(UHarvestSettings::get()->despawnRetrySeconds);
        return;
    }
    HARVEST_LOG(Log, this, "corpse %s despawned (lifetime over)", *GetName());
    Destroy();
}

// ---------- Messages and helpers ----------

void AHarvestableCorpseActor::raiseSpawnedLocally() const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    const AGameStateBase* gameState = world->GetGameState();
    const double serverNow = gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : world->GetTimeSeconds();
    if(serverNow - spawnServerSeconds > UHarvestSettings::get()->spawnedMessageWindowSeconds){
        return;   // an old corpse seen for the first time here (late joiner, relevancy): no spawn effects
    }
    FS_HarvestCorpseSpawnedMessage message;
    message.archetypeTag = archetypeTag;
    message.location = GetActorLocation();
    message.corpse = const_cast<AHarvestableCorpseActor*>(this);
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Harvest_CorpseSpawned, message);
}

APlayerState* AHarvestableCorpseActor::getPlayerStateOf(const AActor* actor){
    if(const APawn* pawn = Cast<APawn>(actor)){
        return pawn->GetPlayerState();
    }
    return const_cast<APlayerState*>(Cast<APlayerState>(actor));
}

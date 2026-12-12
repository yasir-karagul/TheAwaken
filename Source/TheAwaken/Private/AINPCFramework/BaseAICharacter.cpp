// Private/AINPCFramework/BaseAICharacter.cpp
#include "AINPCFramework/BaseAICharacter.h"
#include "GameFrameworkClassTable/RelevanceSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/AIMemoryComponent.h"
#include "AINPCFramework/PerceptionComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/AIServices.h"
#include "AINPCFramework/AIGroupSubsystem.h"
#include "AINPCFramework/AISimulationSubsystem.h"
#include "AINPCFramework/AwarenessRegistry.h"
#include "AINPCFramework/BossPhaseComponent.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/EnemyZoneSubsystem.h"
#include "AINPCFramework/FactionComponent.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/GroupComponent.h"
#include "AINPCFramework/NPCRecordSubsystem.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/WeaponSelectionComponent.h"
#include "AINPCFramework/WoundedComponent.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "AINPCFramework/03Interfaces/BPI_AIPopulationService.h"
#include "AINPCFramework/DA_GroupProfile.h"
#include "AINPCFramework/DA_BossPhaseDefinition.h"
#include "AbilityActionFramework/AbilityLibrary.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CombatFramework/CombatComponent.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"
#include "GameFrameworkClassTable/AwakenGameMode.h"
#include "HarvestCorpseFramework/HarvestSourceComponent.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "TimeFramework/TimeSubsystem.h"
#include "AbilitySystemComponent.h"
#include "AINPCFramework/AIMessages.h"
#include "CarryEncumbranceFramework/UCarrySettings.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

ABaseAICharacter::ABaseAICharacter(const FObjectInitializer& objectInitializer)
    : Super(objectInitializer.SetDefaultSubobjectClass<UAwakenMovementComponent>(ACharacter::CharacterMovementComponentName)){
    abilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
    abilitySystem->SetIsReplicated(true);
    // OPT-ANI-001: an NPC off screen ticks only its montages, with update rate optimization on. The simulation tier (D6) throttles further.
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered;
    GetMesh()->bEnableUpdateRateOptimizations = true;
    abilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);   // Doc02 D5
    // An attribute set that is a default subobject of the owner is added to its Ability System Component automatically.
    coreVitals = CreateDefaultSubobject<UAS_CoreVitals>(TEXT("CoreVitals"));
    combat = CreateDefaultSubobject<UCombatComponent>(TEXT("Combat"));
    faction = CreateDefaultSubobject<UFactionComponent>(TEXT("Faction"));
    goal = CreateDefaultSubobject<UGoalComponent>(TEXT("Goal"));
    wounded = CreateDefaultSubobject<UWoundedComponent>(TEXT("Wounded"));
    weaponSelection = CreateDefaultSubobject<UWeaponSelectionComponent>(TEXT("WeaponSelection"));
    carry = CreateDefaultSubobject<UCarryComponent>(TEXT("Carry"));
    AIControllerClass = ABaseAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    bUseControllerRotationYaw = false;
    if(GetCharacterMovement() != nullptr){
        GetCharacterMovement()->bOrientRotationToMovement = true;   // the character turns with its path
    }
}

void ABaseAICharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ABaseAICharacter, npcId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABaseAICharacter, profile, COND_InitialOnly);
    DOREPLIFETIME(ABaseAICharacter, enemyAwareState);
    DOREPLIFETIME(ABaseAICharacter, isPhaseHidden);
}

UAbilitySystemComponent* ABaseAICharacter::GetAbilitySystemComponent() const{
    return abilitySystem;
}

#if WITH_EDITOR
void ABaseAICharacter::PostDuplicate(bool bDuplicateForPIE){
    Super::PostDuplicate(bDuplicateForPIE);
    if(!bDuplicateForPIE){
        npcId = FGuid::NewGuid();   // a copy is a new NPC; a PIE copy keeps the level's id so the baked zone list still matches
    }
}

void ABaseAICharacter::PostEditImport(){
    Super::PostEditImport();
    npcId = FGuid::NewGuid();   // pasted
}

void ABaseAICharacter::OnConstruction(const FTransform& transform){
    Super::OnConstruction(transform);
    const UWorld* world = GetWorld();
    if(!npcId.IsValid() && world != nullptr && !world->IsGameWorld() && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject)){
        npcId = FGuid::NewGuid();   // kind 1: editor-assigned
    }
}
#endif

// ---------------------------------------------------------------------------------------------------------------------------
// Initialization (Step 4, problem 52)
// ---------------------------------------------------------------------------------------------------------------------------

void ABaseAICharacter::BeginPlay(){
    Super::BeginPlay();
    // SIM-AI-002: an NPC that is neither placed in the editor nor created by R14 (a Blueprint SpawnActor, a scene, summon) used to keep the
    // all-zero id, so every such NPC shared one id and one death removed them all. The host gives it its own id before anything reads it.
    if(HasAuthority() && !isSpawnPending && !npcId.IsValid()){
        npcId = FGuid::NewGuid();
        AI_LOG(Warning, this, "%s began play with no npcId (spawned outside R14): given %s", *GetName(), *npcId.ToString());
    }
    abilitySystem->InitAbilityActorInfo(this, this);   // every machine: the ASC needs its actor info for tags and cues
    if(UAwakenMovementComponent* movement = Cast<UAwakenMovementComponent>(GetCharacterMovement())){
        movement->bindAbilitySystem(abilitySystem);    // R07: an NPC binds its own component here (problem 39)
    }
    UAIServices::registerLoadedAI(this);               // the npcId lookup, every machine
    if(isPhaseHidden){
        applyPhaseHidden();
    }
    // FIX-10 (D6): a client applies the presentation part of the tier (pose, footsteps) from its own view. The host registers the AI through
    // UAISimulationSubsystem::registerAI (initializeFromProfile), which applies the whole AI row.
    if(!HasAuthority()){
        if(URelevanceSubsystem* relevance = URelevanceSubsystem::get(this)){
            relevance->registerActor(this, E_RelevanceKind::AI);
        }
    }
    if(!HasAuthority() || isSpawnPending){
        return;   // a spawned actor is initialized by initializeFromSpawn
    }
    const AAwakenGameMode* gameMode = GetWorld()->GetAuthGameMode<AAwakenGameMode>();
    if(gameMode != nullptr && !gameMode->isWorldRestored()){
        waitForWorldRestored();   // problem 52: listens once to GameFlow.WorldRestored, then initializeFromProfile
        return;
    }
    initializeFromProfile(FS_NPCSpawnContext());
}

void ABaseAICharacter::waitForWorldRestored(){
    UGameplayMessageSubsystem* router = AIMessages::findRouter(this);
    if(router == nullptr){
        initializeFromProfile(FS_NPCSpawnContext());   // no router: nothing will ever be raised
        return;
    }
    worldRestoredHandle = router->RegisterListener<FS_GameFlowEmptyMessage>(T_GameFlow_WorldRestored, this, &ABaseAICharacter::onWorldRestored);
    AI_LOG(Verbose, this, "%s waits for GameFlow.WorldRestored", *GetName());
}

void ABaseAICharacter::onWorldRestored(FGameplayTag channel, const FS_GameFlowEmptyMessage& message){
    stopWaitingForWorldRestored();
    initializeFromProfile(FS_NPCSpawnContext());
}

void ABaseAICharacter::stopWaitingForWorldRestored(){
    if(!worldRestoredHandle.IsValid()){
        return;
    }
    if(UGameplayMessageSubsystem* router = AIMessages::findRouter(this)){
        router->UnregisterListener(worldRestoredHandle);
    }
    worldRestoredHandle = FGameplayMessageListenerHandle();
}

void ABaseAICharacter::prepareSpawn(UDA_NPCProfile* newProfile, const FS_NPCSpawnContext& context){
    profile = newProfile;
    npcId = context.npcId.IsValid() ? context.npcId : FGuid::NewGuid();   // kind 2: assigned at creation
    if(!context.zoneId.IsNone()){
        zoneId = context.zoneId;
    }
    guardPointIndex = context.guardPointIndex;
    isSpawnPending = true;
}

// ---- IBPI_SpawnLifecycle (Doc R14) ----

void ABaseAICharacter::onPreSpawn_Implementation(const FS_NPCSpawnContext& context, UDA_NPCProfile* newProfile){
    prepareSpawn(newProfile, context);   // profile, npcId, zoneId, guard point, isSpawnPending: before BeginPlay registers the id
}

void ABaseAICharacter::onPostSpawn_Implementation(const FS_NPCSpawnContext& context){
    initializeFromSpawn(context);
}

void ABaseAICharacter::onPreDespawn_Implementation(E_SpawnDespawnReason reason){
    // Streamed is not a death (3.11): EndPlay only drops the loaded view. A friendly NPC writes its record first, as on a stream-out.
    if(reason == E_SpawnDespawnReason::Streamed && HasAuthority() && isInitialized && !isDead && isFriendlyToPlayersNow()){
        if(UNPCRecordSubsystem* records = UNPCRecordSubsystem::get(this)){
            records->writeFrom(*this);
        }
    }
}

void ABaseAICharacter::initializeFromSpawn(const FS_NPCSpawnContext& context){
    if(!npcId.IsValid()){
        npcId = context.npcId.IsValid() ? context.npcId : FGuid::NewGuid();
        UAIServices::registerLoadedAI(this);
    }
    isSpawnPending = true;
    // R14 respawned a friendly NPC: it starts from its profile defaults, and its id leaves the dead set (problem 55).
    if(UNPCRecordSubsystem* records = UNPCRecordSubsystem::get(this)){
        records->clearDeath(npcId);
    }
    initializeFromProfile(context);
}

void ABaseAICharacter::initializeFromProfile(const FS_NPCSpawnContext& context){
    if(!HasAuthority() || isInitialized){
        return;
    }
    if(profile == nullptr){
        AI_LOG(Error, this, "%s has no NPC profile: not initialized", *GetName());
        return;
    }
    // 0. R16's story-only NPC when quests are off.
    if(!shouldExistInWorld()){
        Destroy();
        return;
    }
    // 1. Peaceful: no hostile NPC exists (3.20, problem 46).
    const bool isEnemy = UAINPCLibrary::isFactionHostileToPlayers(this, profile->factionTag);
    const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
    if(isEnemy && difficulty != nullptr && difficulty->getDifficulty() == E_Difficulty::Peaceful){
        AI_LOG(Log, this, "%s removed: hostile on Peaceful (3.20)", *npcId.ToString());
        Destroy();
        return;
    }
    // 2. A killed placed actor never comes back (problems 30, 55, 56). A spawned actor skips this check.
    if(!isSpawnPending){
        const UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(this);
        const UNPCRecordSubsystem* records = UNPCRecordSubsystem::get(this);
        if((zones != nullptr && zones->isDeadResident(npcId)) || (records != nullptr && records->isDeadFriendly(npcId))){
            AI_LOG(Log, this, "%s removed: dead or retired placed actor", *npcId.ToString());
            Destroy();
            return;
        }
    }
    isInitialized = true;
    // 3. Vitals. The multiplier: the context's for a spawned enemy, the Difficulty value for a placed one, 1 for everyone else (problem 15).
    appliedHealthMultiplier = isEnemy ? (context.sourceTag.IsValid() ? context.healthMultiplier : UDifficultySubsystem::getEnemyHealthMultiplier(this)) : 1.0f;
    UStatsLibrary::initializeNpcVitals(this, profile, appliedHealthMultiplier);   // R08 edit: the multiplier is a parameter
    // 4. Abilities (problem 16).
    UAbilityLibrary::grantNpcLoadout(this, profile);
    // 5. The components read their part of the profile.
    faction->initialize(profile->factionTag);
    goal->setBasePost(GetActorLocation());
    goal->initialize(*profile, context.dutyTag);
    wounded->initialize(*profile);
    weaponSelection->initialize(*profile);
    if(!groupId.IsNone()){
        UGroupComponent* group = UGroupComponent::findOn(this);
        if(group == nullptr){
            group = NewObject<UGroupComponent>(this, TEXT("Group"));
            group->RegisterComponent();
        }
        group->joinGroup(groupId, groupRole, profile->groupProfile.LoadSynchronous());
    }
    if(!profile->bossPhases.IsNull()){
        UBossPhaseComponent* boss = FindComponentByClass<UBossPhaseComponent>();
        if(boss == nullptr){
            boss = NewObject<UBossPhaseComponent>(this, TEXT("BossPhases"));
            boss->SetIsReplicated(true);
            boss->RegisterComponent();
        }
        boss->initialize(profile->bossPhases.LoadSynchronous());
    }
    // 6. B08's harvest source (problem 23).
    if(UHarvestSourceComponent* harvest = UHarvestSourceComponent::findOn(this)){
        if(!harvest->archetypeTag.IsValid()){
            harvest->archetypeTag = profile->harvestArchetypeTag;
        }
    }
    // 7. Simulation and zone.
    if(UAISimulationSubsystem* simulation = UAISimulationSubsystem::get(this)){
        simulation->registerAI(this);
    }
    const FName residentZone = context.zoneId.IsNone() ? zoneId : context.zoneId;
    if(!residentZone.IsNone()){
        if(UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(this)){
            zones->linkLoadedResident(residentZone, npcId, this, context.guardPointIndex != INDEX_NONE ? context.guardPointIndex : guardPointIndex);
        }
    }
    // 8. A friendly NPC restores its record (Step 23).
    if(UAINPCLibrary::isFriendlyFaction(this, profile->factionTag)){
        if(const UNPCRecordSubsystem* records = UNPCRecordSubsystem::get(this)){
            records->restoreInto(*this);
        }
    }
    AI_LOG(Log, this, "AI %s initialized: profile %s, faction %s, duty %s", *npcId.ToString(), *profile->GetName(), *profile->factionTag.ToString(), *goal->getCurrentDuty().ToString());
    // 9. Last: the tree never starts before the profile is applied.
    if(ABaseAIController* controller = getAIController()){
        controller->startBehavior();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------
// Leaving and death
// ---------------------------------------------------------------------------------------------------------------------------

void ABaseAICharacter::EndPlay(const EEndPlayReason::Type endPlayReason){
    stopWaitingForWorldRestored();
    if(HasAuthority() && isInitialized){
        writeFriendlyRecordOnLeave(endPlayReason);
        // Streaming out is not a death (3.22, 3.23): only the loaded view goes away.
        if(UAwarenessRegistry* registry = UAwarenessRegistry::get(this)){
            registry->removeNpc(this);
        }
        if(UAISimulationSubsystem* simulation = UAISimulationSubsystem::get(this)){
            simulation->unregisterAI(this);
        }
        if(UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(this)){
            zones->unlinkLoadedResident(npcId);
        }
    }
    UAIServices::unregisterLoadedAI(this);
    if(URelevanceSubsystem* relevance = URelevanceSubsystem::get(this)){
        relevance->unregisterActor(this);
    }
    Super::EndPlay(endPlayReason);
}

void ABaseAICharacter::writeFriendlyRecordOnLeave(EEndPlayReason::Type endPlayReason){
    // Doc02 18.1: streaming out writes the record. A death or the end of the game writes nothing here (a save already captured it).
    if(isDead || endPlayReason != EEndPlayReason::RemovedFromWorld || !isFriendlyToPlayersNow()){
        return;
    }
    if(UNPCRecordSubsystem* records = UNPCRecordSubsystem::get(this)){
        records->writeFrom(*this);
    }
}

void ABaseAICharacter::handleDeath(AActor* instigator){
    if(!HasAuthority() || isDead){
        return;
    }
    isDead = true;
    onDeathConfirmed(instigator);   // first: R16 ends an open conversation with NPCDied before anything else changes (R16 guide problem 10)
    const bool wasFriendly = isFriendlyToPlayersNow();
    wounded->setDead();
    setEnemyAwareState(E_EnemyAwareState::Idle);
    if(carry != nullptr){
        carry->interruptCarry(T_AI_State_Wounded);   // a dying rescuer drops what it carries
    }
    if(ABaseAIController* controller = getAIController()){
        controller->stopBehavior(TEXT("Dead"));
        controller->StopMovement();
        // SIM-AI-003: perception and memory stop with the body, so the corpse never re-acquires a target and flips back to Aware.
        if(UPerceptionComponent* perception = controller->getAwakenPerception()){
            perception->setPerceptionEnabled(false);
        }
        if(UAIMemoryComponent* memory = controller->getMemory()){
            memory->shutDownForDeath();
        }
    }
    if(GetCharacterMovement() != nullptr){
        GetCharacterMovement()->DisableMovement();
    }
    if(UAwarenessRegistry* registry = UAwarenessRegistry::get(this)){
        registry->removeNpc(this);
    }
    if(UAISimulationSubsystem* simulation = UAISimulationSubsystem::get(this)){
        simulation->unregisterAI(this);
    }
    if(UAIGroupSubsystem* groups = UAIGroupSubsystem::get(this)){
        groups->onMemberDied(this);   // AI.Ally.Died / AI.Leader.Died with the groupId (Step 13)
    }
    if(UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(this)){
        zones->onResidentDied(npcId);   // Step 21
    }
    if(wasFriendly){
        if(UNPCRecordSubsystem* records = UNPCRecordSubsystem::get(this)){
            records->recordDeath(npcId);   // problem 55
        }
        UAIServices* services = UAIServices::get(this);
        if(UObject* population = services != nullptr ? services->getPopulationService() : nullptr){
            IBPI_AIPopulationService::Execute_recordNpcDeath(population, npcId);   // R14 owns the respawn schedule (3.21)
        }
        AI_LOG(Log, this, "friendly NPC %s died: reported to the population service", *npcId.ToString());
    }
    // B08 turns a body with a harvest source into a corpse and removes the victim itself. Anything else is removed by B12 (problem 23).
    if(UHarvestSourceComponent::findOn(this) == nullptr){
        SetLifeSpan(FMath::Max(0.1f, UAINPCSettings::get()->bodyRemovalDelaySeconds));
    }
    AI_LOG(Log, this, "AI %s died (killed by %s)", *npcId.ToString(), *GetNameSafe(instigator));
}

// ---------------------------------------------------------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------------------------------------------------------

bool ABaseAICharacter::isHostileToPlayersNow() const{
    return UAINPCLibrary::isHostileToPlayers(this);
}

bool ABaseAICharacter::isFriendlyToPlayersNow() const{
    return UAINPCLibrary::isFriendlyRelation(UAINPCLibrary::getRelationToPlayers(this));
}

UGroupComponent* ABaseAICharacter::getGroup() const{
    return UGroupComponent::findOn(this);
}

UBossPhaseComponent* ABaseAICharacter::getBossPhases() const{
    return FindComponentByClass<UBossPhaseComponent>();
}

ABaseAIController* ABaseAICharacter::getAIController() const{
    return Cast<ABaseAIController>(GetController());
}

void ABaseAICharacter::setStateTag(const FGameplayTag& tag, bool present){
    if(!HasAuthority() || abilitySystem == nullptr || !tag.IsValid()){
        return;
    }
    abilitySystem->SetLooseGameplayTagCount(tag, present ? 1 : 0, EGameplayTagReplicationState::TagOnly);
}

bool ABaseAICharacter::hasStateTag(const FGameplayTag& tag) const{
    return abilitySystem != nullptr && tag.IsValid() && abilitySystem->HasMatchingGameplayTag(tag);
}

void ABaseAICharacter::setEnemyAwareState(E_EnemyAwareState newState){
    if(!HasAuthority() || enemyAwareState == newState){
        return;
    }
    enemyAwareState = newState;
    onEnemyAwareStateChanged.Broadcast(enemyAwareState);   // the host gets no OnRep
}

void ABaseAICharacter::OnRep_enemyAwareState(){
    onEnemyAwareStateChanged.Broadcast(enemyAwareState);
}

void ABaseAICharacter::setFighting(bool fighting){
    isFighting = fighting;
    const ABaseAIController* controller = getAIController();
    const bool hasTarget = controller != nullptr && controller->getMemory() != nullptr && controller->getMemory()->getAcquiredTarget() != nullptr;
    setEnemyAwareState(isFighting ? E_EnemyAwareState::Fighting : (hasTarget ? E_EnemyAwareState::Aware : E_EnemyAwareState::Idle));
}

void ABaseAICharacter::setPhaseHidden(bool hidden){
    if(!HasAuthority() || isPhaseHidden == hidden){
        return;
    }
    isPhaseHidden = hidden;
    applyPhaseHidden();   // a listen server gets no OnRep
    if(ABaseAIController* controller = getAIController()){
        if(hidden){
            controller->addHold(T_AI_State_Frozen_Phase);
        }else{
            controller->removeHold(T_AI_State_Frozen_Phase);
        }
    }
    AI_LOG(Log, this, "AI %s %s (activity window, 3.14)", *npcId.ToString(), hidden ? TEXT("hidden") : TEXT("shown"));
}

void ABaseAICharacter::OnRep_isPhaseHidden(){
    applyPhaseHidden();
}

void ABaseAICharacter::applyPhaseHidden(){
    SetActorHiddenInGame(isPhaseHidden);
    SetActorEnableCollision(!isPhaseHidden);
}

// ---------------------------------------------------------------------------------------------------------------------------
// IBPI_AudioDangerSource (3.11a, R09 3.8)
// ---------------------------------------------------------------------------------------------------------------------------

E_AudioDangerLevel ABaseAICharacter::getDangerLevel_Implementation() const{
    if(!isHostileToPlayersNow()){
        return E_AudioDangerLevel::Idle;   // the music's danger estimate is about enemies
    }
    switch(enemyAwareState){
        case E_EnemyAwareState::Aware:
            return E_AudioDangerLevel::Aware;
        case E_EnemyAwareState::Fighting:
            return E_AudioDangerLevel::Fighting;
        default:
            return E_AudioDangerLevel::Idle;
    }
}

float ABaseAICharacter::getDangerWeight_Implementation() const{
    return profile != nullptr ? profile->dangerWeight : 1.0f;
}

// ---------------------------------------------------------------------------------------------------------------------------
// IBPI_CarryableActor: the wounded ally (problems 24, 26, 51)
// ---------------------------------------------------------------------------------------------------------------------------

int32 ABaseAICharacter::getCarrySlotCost_Implementation(){
    if(profile == nullptr || wounded == nullptr || !wounded->isCarryable()){
        return 0;   // not carryable now
    }
    const UCarrySettings* settings = UCarrySettings::get();
    const int32 allSlots = settings != nullptr ? settings->carrySlotCount : 2;
    return profile->woundedCarrySlotCost > 0 ? profile->woundedCarrySlotCost : allSlots;
}

FName ABaseAICharacter::getCarryLabel_Implementation(){
    return TEXT("WoundedAlly");
}

void ABaseAICharacter::onCarryBegan_Implementation(AActor* carrier){
    if(!HasAuthority()){
        return;
    }
    if(ABaseAIController* controller = getAIController()){
        controller->addHold(T_AI_State_Frozen_Carried);   // the one hold set pauses the tree and stops movement
    }
    if(GetCharacterMovement() != nullptr){
        GetCharacterMovement()->SetMovementMode(MOVE_None);
    }
    if(GetCapsuleComponent() != nullptr){
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    AI_LOG(Log, this, "AI %s carried by %s", *npcId.ToString(), *GetNameSafe(carrier));
}

void ABaseAICharacter::onCarryEnded_Implementation(AActor* carrier, E_EndCarryReason reason){
    if(!HasAuthority()){
        return;
    }
    // B07 already moved it to where it was put down: settle it on the ground below that spot.
    if(UWorld* world = GetWorld()){
        FHitResult hit;
        const FVector start = GetActorLocation() + FVector(0.0f, 0.0f, 100.0f);
        const FVector end = GetActorLocation() - FVector(0.0f, 0.0f, 1000.0f);
        FCollisionQueryParams params(SCENE_QUERY_STAT(AIPutDown), false, this);
        params.AddIgnoredActor(carrier);
        if(world->LineTraceSingleByChannel(hit, start, end, ECC_Visibility, params)){
            const float halfHeight = GetCapsuleComponent() != nullptr ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
            SetActorLocation(hit.ImpactPoint + FVector(0.0f, 0.0f, halfHeight), false, nullptr, ETeleportType::TeleportPhysics);
        }
    }
    if(GetCapsuleComponent() != nullptr){
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    }
    if(GetCharacterMovement() != nullptr && !isDead){
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    if(ABaseAIController* controller = getAIController()){
        controller->removeHold(T_AI_State_Frozen_Carried);
    }
    AI_LOG(Log, this, "AI %s put down (%s)", *npcId.ToString(), *UEnum::GetValueAsString(reason));
}

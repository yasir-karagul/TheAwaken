#include "CombatFramework/CombatComponent.h"
#include "AINPCFramework/WeaponSelectionComponent.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_HarvestHittable.h"
#include "BuildingFramework/03Interfaces/BPI_Buildable.h"   // Doc B01 guide BU6.5
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/CombatMath.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/UCombatSettings.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/02Tags/T_CharacterAnimationFramework.h"
#include "CameraFramework/DA_FirstPersonCameraConfig.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "CameraFramework/ScreenEffectComponent.h"
#include "CameraFramework/02Tags/T_CameraFramework.h"
#include "CarryEncumbranceFramework/02Tags/T_CarryEncumbranceFramework.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UHeldItemComponent.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "AbilitySystemComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

UCombatComponent::UCombatComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UCombatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UCombatComponent, charge);
}

// ---------------- small helpers ----------------

APawn* UCombatComponent::getPawn() const{
    return Cast<APawn>(GetOwner());
}

APlayerState* UCombatComponent::getPlayerState() const{
    const APawn* pawn = getPawn();
    return pawn != nullptr ? pawn->GetPlayerState() : nullptr;
}

bool UCombatComponent::isLocallyControlledPawn() const{
    const APawn* pawn = getPawn();
    return pawn != nullptr && pawn->IsLocallyControlled();
}

double UCombatComponent::getServerTime() const{
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return 0.0;
    }
    const AGameStateBase* gameState = world->GetGameState();
    return gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : world->GetTimeSeconds();
}

FRotator UCombatComponent::getAimRotationFallback() const{
    const APawn* pawn = getPawn();
    return pawn != nullptr ? pawn->GetBaseAimRotation() : FRotator::ZeroRotator;
}

FVector UCombatComponent::getAimTraceOrigin() const{
    const AActor* owner = GetOwner();
    const UFirstPersonCameraComponent* camera = owner != nullptr ? owner->FindComponentByClass<UFirstPersonCameraComponent>() : nullptr;
    if(camera != nullptr){
        return camera->getAimTraceOrigin();
    }
    return owner != nullptr ? owner->GetActorLocation() : FVector::ZeroVector;
}

FVector UCombatComponent::getAimTraceDirection() const{
    const AActor* owner = GetOwner();
    const UFirstPersonCameraComponent* camera = owner != nullptr ? owner->FindComponentByClass<UFirstPersonCameraComponent>() : nullptr;
    if(camera != nullptr){
        return camera->getAimTraceDirection();
    }
    return getAimRotationFallback().Vector();
}

FGameplayTag UCombatComponent::getStance() const{
    const ACharacter* character = Cast<ACharacter>(GetOwner());
    if(character == nullptr){
        return T_Camera_Stance_Standing.GetTag();
    }
    // Doc R07 guide Step 5 item 10 (PROPOSED Combat edit): the locomotion state, true on every machine, mapped to a stance through the
    // Camera's stanceByLocomotionState (its keys are the entry names of E_LocomotionState).
    if(const UAwakenMovementComponent* awakenMovement = Cast<UAwakenMovementComponent>(character->GetCharacterMovement())){
        const UFirstPersonCameraComponent* camera = character->FindComponentByClass<UFirstPersonCameraComponent>();
        const UDA_FirstPersonCameraConfig* config = camera != nullptr ? camera->getConfig() : nullptr;
        if(config != nullptr){
            const FName stateName(*StaticEnum<E_LocomotionState>()->GetNameStringByValue(static_cast<int64>(awakenMovement->getLocomotionState())));
            if(const FGameplayTag* stance = config->stanceByLocomotionState.Find(stateName)){
                return *stance;
            }
        }
    }
    const UCharacterMovementComponent* movement = character->GetCharacterMovement();
    if(movement != nullptr && movement->IsSwimming()){
        return T_Camera_Stance_Swimming.GetTag();
    }
    return character->IsCrouched() ? T_Camera_Stance_Crouched.GetTag() : T_Camera_Stance_Standing.GetTag();
}

const UDA_ItemDefinition* UCombatComponent::getResolvedWeapon() const{
    const AActor* owner = GetOwner();
    const UHeldItemComponent* held = owner != nullptr ? owner->FindComponentByClass<UHeldItemComponent>() : nullptr;
    // getHeldDefinition already answers the wielded weapon, or the Unarmed entry when the held item is carried but not wielded (a Bagless player, R01 3.8).
    if(held != nullptr){
        const UDA_ItemDefinition* heldDefinition = held->getHeldDefinition();
        if(heldDefinition != nullptr){
            return heldDefinition;
        }
    }
    // An NPC (no held component): Doc B12's selection (guide problem 18), which itself falls back to the Unarmed entry (R03 3.1).
    if(const UWeaponSelectionComponent* selection = owner != nullptr ? owner->FindComponentByClass<UWeaponSelectionComponent>() : nullptr){
        if(const UDA_ItemDefinition* selected = selection->getSelectedDefinition()){
            return selected;
        }
    }
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    return catalog != nullptr ? catalog->getUnarmedDefinition() : nullptr;
}

bool UCombatComponent::getWieldedInstance(FGuid& instanceId, FS_ItemInstanceState& state) const{
    const AActor* owner = GetOwner();
    const UHeldItemComponent* held = owner != nullptr ? owner->FindComponentByClass<UHeldItemComponent>() : nullptr;
    if(held == nullptr){
        return false;
    }
    const FS_HeldItem heldState = held->getHeldState();
    if(!heldState.isWielded || !heldState.instanceId.IsValid()){
        return false;
    }
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(getPlayerState());
    const UInventoryData* personal = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
    const FS_InventoryEntry* entry = personal != nullptr ? personal->findInstance(heldState.instanceId) : nullptr;
    if(entry == nullptr){
        return false;
    }
    instanceId = heldState.instanceId;
    state = entry->state;
    return true;
}

int32 UCombatComponent::getAmmoCount(FName ammoItemId) const{
    if(ammoItemId.IsNone()){
        return 0;
    }
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(getPlayerState());
    const UInventoryData* personal = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
    return personal != nullptr ? personal->getAvailableQuantity(ammoItemId) : 0;
}

// ---------------- gates (R03 3.6) ----------------

bool UCombatComponent::canAttack(FGameplayTag& failReason) const{
    UAbilitySystemComponent* asc = UStatsLibrary::getAbilitySystem(GetOwner());
    if(asc == nullptr){
        return true;
    }
    // The carry lockout is the one reason the spec names, so it keeps its own tag.
    if(asc->HasMatchingGameplayTag(T_Carry_State_Active)){
        failReason = T_Combat_FailReason_CarryActive.GetTag();
        return false;
    }
    const UAS_CoreVitals* vitals = asc->GetSet<UAS_CoreVitals>();
    const bool isDead = vitals != nullptr && vitals->getCurrentHP() <= 0.0f;
    if(isDead
        || asc->HasMatchingGameplayTag(T_Player_State_Incapacitated)
        || asc->HasMatchingGameplayTag(T_Dialogue_State_Active)
        || asc->HasMatchingGameplayTag(T_Action_Dodge)
        || asc->HasMatchingGameplayTag(T_Action_Block)
        || asc->HasMatchingGameplayTag(T_Locomotion_State_Climb)       // Doc R07 guide Step 5 item 9b
        || asc->HasMatchingGameplayTag(T_Locomotion_State_RopeRide)){
        failReason = T_Combat_FailReason_NotAllowed.GetTag();
        return false;
    }
    return true;
}

bool UCombatComponent::isAttackAllowed() const{
    FGameplayTag failReason;
    return canAttack(failReason);
}

bool UCombatComponent::canBeginWeaponCharge(FGameplayTag& failReason) const{
    const UDA_ItemDefinition* weapon = getResolvedWeapon();
    if(weapon == nullptr || (weapon->weaponType != E_WeaponType::Bow && weapon->weaponType != E_WeaponType::Crossbow)){
        // A firearm never uses this ability (Doc R04 A10), and neither does a melee weapon.
        failReason = T_Combat_FailReason_NotReady.GetTag();
        return false;
    }
    if(!canAttack(failReason)){
        return false;
    }
    FGuid instanceId;
    FS_ItemInstanceState state;
    const bool hasInstance = getWieldedInstance(instanceId, state);
    if(weapon->weaponType == E_WeaponType::Crossbow){
        // A crossbow is drawn only when it is loaded. The arrow was spent at the reload (R03 3.4).
        if(!hasInstance || !state.isLoaded){
            failReason = T_Combat_FailReason_NotLoaded.GetTag();
            return false;
        }
    }else if(getAmmoCount(weapon->ammoItemId) < 1){
        // A bow spends one arrow from the Personal Inventory at the release, so it needs one to start.
        failReason = T_Combat_FailReason_NotLoaded.GetTag();
        return false;
    }
    return true;
}

// ---------------- charge (R03 3.4, 8) ----------------

bool UCombatComponent::isCharging() const{
    return charge.isCharging;
}

float UCombatComponent::getChargeFraction() const{
    if(!charge.isCharging){
        return 0.0f;
    }
    const UDA_ItemDefinition* weapon = getResolvedWeapon();
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const float attackSpeed = weapon != nullptr ? weapon->attackSpeed : 1.0f;
    const float fullDrawSeconds = CombatMath::getAttackIntervalSeconds(tuning->baseFullDrawSeconds, attackSpeed);
    return CombatMath::getChargeFraction(getServerTime() - charge.startServerTime, fullDrawSeconds);
}

void UCombatComponent::clearCharge(){
    charge = FS_ChargeState();
}

void UCombatComponent::beginWeaponCharge(){
    const AActor* owner = GetOwner();
    // The ability runs on the owning client (predicted) and on the host. Only the host owns the charge.
    if(owner == nullptr || !owner->HasAuthority()){
        return;
    }
    FGameplayTag failReason;
    if(!canBeginWeaponCharge(failReason)){
        UE_LOG(LogAwakenCombat, Verbose, TEXT("[%s][%s] draw refused: %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner), *failReason.ToString());
        return;
    }
    charge.isCharging = true;
    charge.startServerTime = getServerTime();
}

void UCombatComponent::cancelWeaponCharge(){
    const AActor* owner = GetOwner();
    if(owner != nullptr && owner->HasAuthority()){
        clearCharge();
    }
}

void UCombatComponent::releaseWeaponCharge(){
    // The release carries the aim, and only the owning player has it. The ability also runs this on the host for a remote player: nothing to do there,
    // the server RPC below is what fires (R03 3.3).
    if(!isLocallyControlledPawn()){
        return;
    }
    const FS_HitReport report = buildLocalReport();
    if(GetOwner()->HasAuthority()){
        requestReleaseCharge(report);
    }else{
        serverReleaseCharge(report);
    }
}

// ---------------- the attack press (R03 3.3) ----------------

void UCombatComponent::bindInput(UInputComponent* playerInputComponent){
    UEnhancedInputComponent* input = Cast<UEnhancedInputComponent>(playerInputComponent);
    const UCombatSettings* settings = UCombatSettings::get();
    const UInputAction* attackAction = settings != nullptr ? settings->attackAction.LoadSynchronous() : nullptr;
    if(input == nullptr || attackAction == nullptr){
        UE_LOG(LogAwakenCombat, Warning, TEXT("Attack input not bound: set Attack Action in Project Settings -> Game -> Awaken Combat"));
        return;
    }
    input->BindAction(attackAction, ETriggerEvent::Started, this, &UCombatComponent::onAttackPressed);
}

void UCombatComponent::onAttackPressed(){
    if(!isLocallyControlledPawn()){
        return;
    }
    const UDA_ItemDefinition* weapon = getResolvedWeapon();
    if(weapon == nullptr){
        return;
    }
    switch(weapon->weaponType){
        case E_WeaponType::Melee:
        case E_WeaponType::Firearm:
            startLocalAttack(*weapon);
            break;
        case E_WeaponType::Thrown:
            // The throw pipeline (aim, release, a bomb's fuse and radius) belongs to Doc B07, which is not built.
            UE_LOG(LogAwakenCombat, Verbose, TEXT("Thrown weapon: left to Doc B07"));
            break;
        default:
            // Bow and Crossbow are drawn by the WeaponCharge input of Doc R04. None: nothing to do.
            break;
    }
}

FS_HitReport UCombatComponent::buildLocalReport() const{
    FS_HitReport report;
    report.aimOrigin = getAimTraceOrigin();
    report.aimDirection = getAimTraceDirection();
    const UWorld* world = GetWorld();
    report.clientTime = world != nullptr ? world->GetTimeSeconds() : 0.0;
    return report;
}

void UCombatComponent::startLocalAttack(const UDA_ItemDefinition& weapon){
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    // The owning client checks first so a refused press costs no round trip. The host checks again (R03 3.3).
    FGameplayTag failReason;
    if(!canAttack(failReason)){
        return;
    }
    const double now = world->GetTimeSeconds();
    if(now < nextAttackLocalTime){
        return;
    }
    const bool isShot = weapon.weaponType == E_WeaponType::Firearm;
    if(isShot){
        FGuid instanceId;
        FS_ItemInstanceState state;
        if(!getWieldedInstance(instanceId, state) || state.loadedRounds < 1){
            UE_LOG(LogAwakenCombat, Verbose, TEXT("Firearm is empty: reload first"));
            return;
        }
    }
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    nextAttackLocalTime = now + CombatMath::getAttackIntervalSeconds(tuning->baseSwingSeconds, weapon.attackSpeed);

    // The swing plays at once on the owning client. The hit itself waits for the host (R03 3.3).
    onAttackStarted.Broadcast(weapon.weaponType);

    const FS_HitReport report = buildLocalReport();
    if(GetOwner()->HasAuthority()){
        if(isShot){
            requestFireShot(report);
        }else{
            requestAttack(report);
        }
    }else if(isShot){
        serverRequestFireShot(report);
    }else{
        serverRequestAttack(report);
    }
}

// ---------------- the host side of a request (R03 3.3) ----------------

FGameplayTag UCombatComponent::validateAim(const FS_HitReport& report) const{
    if(report.aimDirection.IsNearlyZero() || report.aimDirection.ContainsNaN() || report.aimOrigin.ContainsNaN()){
        return T_Combat_FailReason_InvalidRequest.GetTag();
    }
    const ACharacter* character = Cast<ACharacter>(GetOwner());
    // An NPC, or the player who hosts the game: the host's own machine is trusted (Doc00 5.1).
    if(character == nullptr || character->IsLocallyControlled()){
        return FGameplayTag();
    }
    // A remote player: the claimed origin must sit near the eye the host knows (Camera framework, R03 3.3).
    const AController* controller = character->GetController();
    const UScreenEffectComponent* effects = controller != nullptr ? controller->FindComponentByClass<UScreenEffectComponent>() : nullptr;
    const UDA_FirstPersonCameraConfig* config = effects != nullptr ? effects->getCameraConfig() : nullptr;
    return UFirstPersonCameraComponent::validateAimOrigin(character, getStance(), report.aimOrigin, config);
}

bool UCombatComponent::isAttackWindowOpen(const UDA_ItemDefinition& weapon) const{
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return false;
    }
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const float interval = CombatMath::getAttackIntervalSeconds(tuning->baseSwingSeconds, weapon.attackSpeed);
    // A request that arrives a little early is honest network jitter. A faster rate than that is refused.
    return world->GetTimeSeconds() >= nextAttackServerTime - interval * tuning->swingEarlyToleranceFraction;
}

void UCombatComponent::commitAttackWindow(const UDA_ItemDefinition& weapon){
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const float interval = CombatMath::getAttackIntervalSeconds(tuning->baseSwingSeconds, weapon.attackSpeed);
    nextAttackServerTime = FMath::Max(world->GetTimeSeconds(), nextAttackServerTime) + interval;
}

bool UCombatComponent::consumeAttackWindow(const UDA_ItemDefinition& weapon){
    if(!isAttackWindowOpen(weapon)){
        return false;
    }
    commitAttackWindow(weapon);
    return true;
}

void UCombatComponent::serverRequestAttack_Implementation(const FS_HitReport& report){
    const FGameplayTag failReason = requestAttack(report);
    if(failReason.IsValid()){
        UE_LOG(LogAwakenCombat, Log, TEXT("[%s][%s] attack refused: %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(GetOwner()), *failReason.ToString());
    }
}

void UCombatComponent::serverRequestFireShot_Implementation(const FS_HitReport& report){
    const FGameplayTag failReason = requestFireShot(report);
    if(failReason.IsValid()){
        UE_LOG(LogAwakenCombat, Log, TEXT("[%s][%s] shot refused: %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(GetOwner()), *failReason.ToString());
    }
}

void UCombatComponent::serverReleaseCharge_Implementation(const FS_HitReport& report){
    const FGameplayTag failReason = requestReleaseCharge(report);
    if(failReason.IsValid()){
        UE_LOG(LogAwakenCombat, Log, TEXT("[%s][%s] release refused: %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(GetOwner()), *failReason.ToString());
    }
}

bool UCombatComponent::isDeathConfirmed() const{
    return deathConfirmed;
}

void UCombatComponent::resetLifeState(){
    // A respawned or revived character must not come back mid-draw.
    clearCharge();
    deathConfirmed = false;
    hasPendingDepletion = false;
    lethalInstigator.Reset();
    lethalDamageType = FGameplayTag();
    lastEnemyInstigator.Reset();
}

bool UCombatComponent::routeHitToObject(AActor* hitActor, const FS_DamageEvent& damageEvent){
    // Doc B08 (HD17): a harvestable (a standing tree) takes the hit. It decides itself whether the weapon can fell it.
    if(hitActor != nullptr && hitActor->Implements<UBPI_HarvestHittable>()){
        return IBPI_HarvestHittable::Execute_receiveHarvestHit(hitActor, damageEvent);
    }
    // Doc B01 6.1: a building piece turns the hit into durability loss.
    if(hitActor != nullptr && hitActor->Implements<UBPI_Buildable>()){
        IBPI_Buildable::Execute_applyDamage(hitActor, damageEvent.amount, damageEvent.damageTypeTag);
        return true;
    }
    return false;
}

// Private/SpawnFramework/SpawnPoint.cpp
#include "SpawnFramework/SpawnPoint.h"
#include "SpawnFramework/SpawnLog.h"
#include "SpawnFramework/SpawnSubsystem.h"
#include "SpawnFramework/02Tags/T_SpawnFramework.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

ASpawnPoint::ASpawnPoint(){
    PrimaryActorTick.bCanEverTick = false;   // no Tick (§7)
    bReplicates = false;                      // spawn points do not replicate (§8)
    root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent = root;
#if WITH_EDITORONLY_DATA
    billboard = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Billboard"));
    if(billboard != nullptr){
        billboard->SetupAttachment(root);
    }
    arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
    if(arrow != nullptr){
        arrow->SetupAttachment(root);
    }
#endif
}

#if WITH_EDITOR
void ASpawnPoint::PostDuplicate(bool bDuplicateForPIE){
    Super::PostDuplicate(bDuplicateForPIE);
    if(!bDuplicateForPIE){
        spawnPointId = FGuid::NewGuid();
    }
}

void ASpawnPoint::PostEditImport(){
    Super::PostEditImport();
    spawnPointId = FGuid::NewGuid();
}

void ASpawnPoint::OnConstruction(const FTransform& transform){
    Super::OnConstruction(transform);
    const UWorld* world = GetWorld();
    if(!spawnPointId.IsValid() && world != nullptr && !world->IsGameWorld() && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject)){
        spawnPointId = FGuid::NewGuid();
    }
}
#endif

void ASpawnPoint::BeginPlay(){
    Super::BeginPlay();
    // Problem 57: the keep-out on every machine, so a client's placement preview is red too.
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->registerKeepOut(this);
        isKeepOutRegistered = true;
    }
    if(HasAuthority()){
        if(USpawnSubsystem* spawn = USpawnSubsystem::get(this)){
            spawn->registerSpawnPoint(this);
        }
    }
}

void ASpawnPoint::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(isKeepOutRegistered){
        if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
            building->unregisterKeepOut(this);
        }
        isKeepOutRegistered = false;
    }
    if(HasAuthority()){
        if(USpawnSubsystem* spawn = USpawnSubsystem::get(this)){
            spawn->unregisterSpawnPoint(this, endPlayReason);   // RemovedFromWorld = the area streamed out (Step 10)
        }
    }
    GetWorldTimerManager().ClearTimer(cooldownTimer);
    Super::EndPlay(endPlayReason);
}

float ASpawnPoint::getKeepOutRadius() const{
    if(keepOutRadiusCm > 0.0f){
        return keepOutRadiusCm;
    }
    return kind == E_SpawnPointKind::Guard ? 400.0f : 200.0f;   // grey-box
}

bool ASpawnPoint::isBoxKeptOut_Implementation(FVector boxCenter, FVector boxExtent, float boxYawDegrees) const{
    // The point in the box's local frame, clamped to the box: the closest box point. Kept out when it is within the radius (2D cylinder).
    const FVector local = FRotator(0.0f, -boxYawDegrees, 0.0f).RotateVector(GetActorLocation() - boxCenter);
    const FVector closest(FMath::Clamp(local.X, -boxExtent.X, boxExtent.X), FMath::Clamp(local.Y, -boxExtent.Y, boxExtent.Y), 0.0f);
    return FVector2D(local.X - closest.X, local.Y - closest.Y).SizeSquared() <= FMath::Square(getKeepOutRadius());
}

bool ASpawnPoint::allowsSource(const FGameplayTag& sourceTag) const{
    return allowedSourceTags.IsEmpty() || allowedSourceTags.HasTagExact(sourceTag);
}

// ---------- the state machine (§7) ----------

void ASpawnPoint::setState(E_SpawnPointState newState){
    if(state == newState){
        return;
    }
    const E_SpawnPointState previous = state;
    state = newState;
    if(newState == E_SpawnPointState::OnCooldown){
        GetWorldTimerManager().SetTimer(cooldownTimer, this, &ASpawnPoint::onCooldownElapsed, FMath::Max(0.01f, cooldownSeconds), false);
    }
    onStateChanged.Broadcast(this, newState);   // the subsystem tops up ambient groups when a point becomes Idle (Step 9)
    SPAWN_LOG(Log, this, "spawn point %s: %s -> %s", *spawnPointId.ToString(), *UEnum::GetValueAsString(previous), *UEnum::GetValueAsString(newState));
}

bool ASpawnPoint::reserve(){
    if(state != E_SpawnPointState::Idle){
        return false;
    }
    setState(E_SpawnPointState::Reserved);
    return true;
}

void ASpawnPoint::releaseReservation(){
    if(state == E_SpawnPointState::Reserved){
        setState(E_SpawnPointState::Idle);
    }
}

void ASpawnPoint::tieActor(AActor* actor){
    tiedActor = actor;
    setState(E_SpawnPointState::Occupied);
}

void ASpawnPoint::onTiedActorGone(AActor* actor){
    if(tiedActor.Get() != actor){
        return;   // a late EndPlay of an old body must not touch a point that a new actor already holds (problem 56)
    }
    tiedActor.Reset();
    setState(cooldownSeconds > 0.0f ? E_SpawnPointState::OnCooldown : E_SpawnPointState::Idle);
}

void ASpawnPoint::onCooldownElapsed(){
    if(state == E_SpawnPointState::OnCooldown){
        setState(E_SpawnPointState::Idle);
    }
}

void ASpawnPoint::disable(){
    GetWorldTimerManager().ClearTimer(cooldownTimer);
    setState(E_SpawnPointState::Disabled);
}

void ASpawnPoint::resetSpawner(){
    GetWorldTimerManager().ClearTimer(cooldownTimer);
    tiedActor.Reset();
    setState(E_SpawnPointState::Idle);
}

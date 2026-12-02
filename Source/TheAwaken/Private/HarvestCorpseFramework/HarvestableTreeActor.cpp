#include "HarvestCorpseFramework/HarvestableTreeActor.h"
#include "HarvestCorpseFramework/DA_TreeType.h"
#include "HarvestCorpseFramework/FallingTreeActor.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/HarvestMath.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "HarvestCorpseFramework/UHarvestSettings.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "InteractionCoreFramework/InteractionLockComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/UHeldItemComponent.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

AHarvestableTreeActor::AHarvestableTreeActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = false;   // HD22: the cut-tree carrier says what every machine shows

    treeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TreeMesh"));
    SetRootComponent(treeMesh);
    // Movable: SetStaticMesh is refused at runtime on a Static component, and the stump and stage meshes are runtime swaps.
    treeMesh->SetMobility(EComponentMobility::Movable);
    treeMesh->SetCollisionProfileName(TEXT("BlockAll"));   // object type WorldStatic: R03's melee sweep finds it (it queries WorldStatic)
    // A standing trunk BLOCKS B18's channel (it is a solid for the line checks); applyTreeState switches a stump to Overlap.
    treeMesh->SetCollisionResponseToChannel(UHarvestSettings::get()->interactionChannel, ECR_Block);

    interactionLock = CreateDefaultSubobject<UInteractionLockComponent>(TEXT("InteractionLock"));
}

void AHarvestableTreeActor::OnConstruction(const FTransform& Transform){
    Super::OnConstruction(Transform);
    computeTreeId();
    // The editor shows the standing tree (a cut tree only exists at runtime).
    if(treeType != nullptr && treeMesh->GetStaticMesh() == nullptr){
        treeMesh->SetStaticMesh(treeType->standingMesh.LoadSynchronous());
    }
}

void AHarvestableTreeActor::computeTreeId(){
    treeId = treeType != nullptr ? FHarvestMath::makeTreeId(treeType->treeTypeId, GetActorLocation(), UHarvestSettings::get()->treeIdGridCm) : FGuid();
}

void AHarvestableTreeActor::BeginPlay(){
    Super::BeginPlay();
    computeTreeId();   // the same input gives the same id on every machine (A102 ST-12)
    if(!treeId.IsValid()){
        HARVEST_LOG(Error, this, "tree %s has no tree type: it can never be cut", *GetName());
        return;
    }
    if(UHarvestSubsystem* harvest = UHarvestSubsystem::get(this)){
        harvest->registerTreeActor(this);   // applies the current state at once (an area that streams in, 3.6)
    }
}

void AHarvestableTreeActor::EndPlay(const EEndPlayReason::Type EndPlayReason){
    if(UHarvestSubsystem* harvest = UHarvestSubsystem::get(this)){
        harvest->unregisterTreeActor(this);   // the record stays (3.6: the area streams out, the records stay)
    }
    Super::EndPlay(EndPlayReason);
}

FBox AHarvestableTreeActor::makeRegrowthBox(const UDA_TreeType& type, const FVector& location, float yaw){
    // The box stands on the base point. It is axis-aligned after the yaw (a small over-estimate is the safe side for both checks).
    const FVector half = type.regrowthBoxHalfExtent;
    const FTransform transform(FRotator(0.0f, yaw, 0.0f), location + FVector(0.0f, 0.0f, half.Z));
    return FBox(-half, half).TransformBy(transform);
}

// ---------- Showing a state (any machine) ----------

void AHarvestableTreeActor::applyTreeState(E_TreeState state, int32 stage){
    shownState = state;
    shownStage = stage;
    UStaticMesh* mesh = nullptr;
    if(treeType != nullptr){
        if(state == E_TreeState::Standing){
            mesh = treeType->standingMesh.LoadSynchronous();
        }else if(state == E_TreeState::Stump){
            mesh = (stage >= 1 && treeType->growthStageMeshes.IsValidIndex(stage - 1)) ? treeType->growthStageMeshes[stage - 1].LoadSynchronous() : treeType->stumpMesh.LoadSynchronous();
        }
    }
    treeMesh->SetStaticMesh(mesh);   // the component is Movable (constructor)
    const bool exists = state != E_TreeState::RootRemoved && mesh != nullptr;
    treeMesh->SetVisibility(exists);
    treeMesh->SetCollisionEnabled(exists ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    // B18: interactables overlap its channel, solids block it. A standing tree is a solid; a stump or a young tree is the hold target.
    treeMesh->SetCollisionResponseToChannel(UHarvestSettings::get()->interactionChannel, state == E_TreeState::Standing ? ECR_Block : ECR_Overlap);
    if(state != E_TreeState::Standing){
        chopDamageTaken = 0.0f;
    }
}

// ---------- Felling (host) ----------

bool AHarvestableTreeActor::receiveHarvestHit_Implementation(const FS_DamageEvent& damageEvent){
    if(!HasAuthority()){
        return false;
    }
    if(shownState != E_TreeState::Standing || treeType == nullptr){
        return true;   // a stump or a young tree only stops the swing
    }
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* weapon = catalog != nullptr ? catalog->getDefinition(damageEvent.weaponItemId) : nullptr;
    if(!UHarvestServices::canFell(weapon)){
        HARVEST_LOG(Verbose, this, "%s hit %s with %s: not a felling tool (HD17)", *GetNameSafe(damageEvent.instigator), *GetName(), *damageEvent.weaponItemId.ToString());
        return true;
    }
    chopDamageTaken += FMath::Max(damageEvent.amountBefore, 1.0f);
    HARVEST_LOG(Verbose, this, "%s chops %s: %.0f / %.0f", *GetNameSafe(damageEvent.instigator), *GetName(), chopDamageTaken, treeType->chopHealth);
    if(chopDamageTaken >= treeType->chopHealth){
        fell(damageEvent.instigator, damageEvent.hitDirection);
    }
    return true;
}

void AHarvestableTreeActor::fell(AActor* chopper, const FVector& pushDirection){
    UWorld* world = GetWorld();
    UHarvestSubsystem* harvest = UHarvestSubsystem::get(this);
    if(!HasAuthority() || world == nullptr || harvest == nullptr || treeType == nullptr || shownState != E_TreeState::Standing){
        return;
    }
    // 1. The record first (3.5: the cut time is saved). The registry shows the stump on every machine (HD22).
    //    No clock yet (the first frames of a world) = no cut: the tree stays standing and keeps its chop damage.
    if(!harvest->recordTreeCut(*this)){
        return;
    }

    // 2. The trunk falls with physics (HD18). It starts on top of the stump, not inside it.
    UStaticMesh* stump = treeType->stumpMesh.LoadSynchronous();
    const float stumpTop = stump != nullptr ? (stump->GetBounds().Origin.Z + stump->GetBounds().BoxExtent.Z) * GetActorScale3D().Z : 0.0f;
    const FTransform start(GetActorRotation(), GetActorLocation() + FVector(0.0f, 0.0f, stumpTop + 2.0f), GetActorScale3D());
    FVector push = FVector(pushDirection.X, pushDirection.Y, 0.0f).GetSafeNormal();
    if(push.IsNearlyZero()){
        push = chopper != nullptr ? (GetActorLocation() - chopper->GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
    }
    const APawn* pawn = Cast<APawn>(chopper);
    AFallingTreeActor* trunk = world->SpawnActorDeferred<AFallingTreeActor>(AFallingTreeActor::StaticClass(), start, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(trunk != nullptr){
        trunk->initializeFall(treeType, treeType->standingMesh.LoadSynchronous(), push, pawn != nullptr ? pawn->GetPlayerState() : nullptr);
        UGameplayStatics::FinishSpawningActor(trunk, start);
    }
    HARVEST_LOG(Log, this, "tree %s (%s) felled by %s", *GetName(), *treeId.ToString(), *GetNameSafe(chopper));
}

// ---------- The root-removal hold (HD19) ----------

FGameplayTag AHarvestableTreeActor::getInteractionTag_Implementation() const{
    return T_Interaction_RemoveRoot;
}

E_InteractionKind AHarvestableTreeActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Hold;
}

bool AHarvestableTreeActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    if(shownState != E_TreeState::Stump){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    return true;
}

FS_InteractionPrompt AHarvestableTreeActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Harvest.Prompt.RemoveRoot");   // PLACEHOLDER key
    prompt.objectName = treeType != nullptr ? treeType->treeTypeId : NAME_None;
    prompt.isHold = true;
    FGameplayTag reason;
    if(!canInteract_Implementation(instigator, reason)){
        prompt.blockedReason = reason;
    }else if(!holdsRemovalTool(instigator)){
        prompt.blockedReason = T_Harvest_FailReason_NeedsTool;
    }
    return prompt;
}

void AHarvestableTreeActor::interact_Implementation(AActor* instigator){
    // Not used: a Hold object completes through onActivationComplete.
}

E_InteractionLockPolicy AHarvestableTreeActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::Exclusive;
}

bool AHarvestableTreeActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 AHarvestableTreeActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool AHarvestableTreeActor::isInteractableBy_Implementation(AActor* instigator) const{
    // A standing tree and a removed root are not interactables at all: the focus skips them.
    return shownState == E_TreeState::Stump;
}

float AHarvestableTreeActor::getHoldDuration_Implementation(AActor* instigator) const{
    return treeType != nullptr ? treeType->rootRemovalSeconds : 1.0f;
}

bool AHarvestableTreeActor::canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    if(!canInteract_Implementation(instigator, failReason)){
        return false;
    }
    if(!holdsRemovalTool(instigator)){
        failReason = T_Harvest_FailReason_NeedsTool;   // HD19
        return false;
    }
    return true;
}

void AHarvestableTreeActor::onActivationComplete_Implementation(AActor* instigator){
    if(UHarvestSubsystem* harvest = UHarvestSubsystem::get(this)){
        harvest->removeRoot(*this, instigator);
    }
}

bool AHarvestableTreeActor::holdsRemovalTool(const AActor* instigator) const{
    const APawn* pawn = Cast<APawn>(instigator);
    const UHeldItemComponent* held = pawn != nullptr ? UHeldItemComponent::findFor(pawn->GetPlayerState()) : nullptr;
    return held != nullptr && UHarvestServices::canRemoveRoot(held->getShownDefinition());   // the item in the hand (HV7.1 note)
}

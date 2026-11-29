#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/HarvestMath.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/HarvestRequestComponent.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UHeldItemComponent.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

// ---------- IBPI_Interactable ----------

FGameplayTag AHarvestableCorpseActor::getInteractionTag_Implementation() const{
    return T_Interaction_Harvest;
}

E_InteractionKind AHarvestableCorpseActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Hold;   // B18 3.2: Harvest is a Hold
}

bool AHarvestableCorpseActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    // Read-only and cheap: the client calls it for the prompt, the host again for the press (B18 3.2).
    if(corpseState == E_CorpseState::Carried){
        failReason = T_Harvest_FailReason_Carried;   // A93: it cannot be harvested while it is carried
        return false;
    }
    // Host only: harvester does not replicate, so on the harvesting client this branch would hide the player's own prompt and ring.
    // B18's Exclusive lock refuses a second player on the host before this is asked. A stale harvester (gone) is not "in use".
    if(HasAuthority() && corpseState == E_CorpseState::Harvesting && harvester.IsValid() && harvester.Get() != instigator){
        failReason = T_Interaction_FailReason_InUse;   // HD11, A106 S3-F18: first request wins
        return false;
    }
    if(getProfile() == nullptr){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    return true;
}

FS_InteractionPrompt AHarvestableCorpseActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Harvest.Prompt.Harvest");   // String Table key (Doc R10 3.3), PLACEHOLDER
    const UDA_HarvestProfile* found = getProfile();
    prompt.objectName = found != nullptr ? found->displayNameKey : NAME_None;
    prompt.isHold = true;
    FGameplayTag reason;
    if(!canInteract_Implementation(instigator, reason)){
        prompt.blockedReason = reason;
    }
    return prompt;
}

void AHarvestableCorpseActor::interact_Implementation(AActor* instigator){
    // Not used: a Hold object completes through onActivationComplete (B18 interface rules).
}

E_InteractionLockPolicy AHarvestableCorpseActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::Exclusive;   // HD11
}

bool AHarvestableCorpseActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    const UDA_HarvestProfile* found = getProfile();
    noise.loudness = found != nullptr ? found->harvestNoiseLoudness : 0.0f;
    return noise.loudness > 0.0f;
}

int32 AHarvestableCorpseActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool AHarvestableCorpseActor::isInteractableBy_Implementation(AActor* instigator) const{
    // A carried corpse is in somebody's hands: nobody focuses it (it would always be refused).
    return corpseState != E_CorpseState::Carried;
}

// ---------- IBPI_InteractableHoldToActivate ----------

float AHarvestableCorpseActor::getHoldDuration_Implementation(AActor* instigator) const{
    // B11 3.4: "the instigator is the player holding the key: a harvest reads the equipped tool from it. Read once, when the hold starts."
    const UDA_HarvestProfile* found = getProfile();
    if(found == nullptr){
        return 1.0f;
    }
    FS_HeldItem ignored;
    return found->getDuration(readToolKind(instigator, ignored));
}

bool AHarvestableCorpseActor::canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    // Runs when the hold starts and again at completion (B18 3.6).
    if(!canInteract_Implementation(instigator, failReason)){
        return false;
    }
    // At completion: the item in the hand must be the one read at the start (A106 S3-F19). The live cancel is onHarvesterHeldItemChanged.
    if(harvester.Get() == instigator && !isHeldItemUnchanged(instigator)){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    return true;
}

void AHarvestableCorpseActor::onActivationComplete_Implementation(AActor* instigator){
    completeHarvest(instigator);
}

// ---------- The tool (HD8) ----------

E_HarvestToolKind AHarvestableCorpseActor::readToolKind(const AActor* instigator, FS_HeldItem& outHeldState) const{
    outHeldState = FS_HeldItem();
    if(hasToolKindOverride){
        return toolKindOverride;
    }
    const UHeldItemComponent* held = UHeldItemComponent::findFor(getPlayerStateOf(instigator));
    if(held == nullptr){
        return E_HarvestToolKind::BareHanded;
    }
    outHeldState = held->getHeldState();
    // getShownDefinition, not getHeldDefinition: the latter answers the WIELDED weapon (a weapon held by a player with a bag) and the
    // Unarmed entry otherwise, so a non-weapon tool or a Bagless player's knife would read as bare hands. B08 3.2 asks only for the
    // tag Item.Tool.Harvest on the item in the hand. An empty hand is null, which is bare-handed.
    return UHarvestServices::resolveToolKind(held->getShownDefinition());
}

bool AHarvestableCorpseActor::isHeldItemUnchanged(const AActor* instigator) const{
    if(hasToolKindOverride){
        return true;
    }
    FS_HeldItem now;
    readToolKind(instigator, now);
    return now.itemId == toolSnapshot.itemId && now.instanceId == toolSnapshot.instanceId;
}

// ---------- BeginHarvestInteraction / the end of a hold (host) ----------

void AHarvestableCorpseActor::beginHarvestInteraction(AActor* instigator){
    if(!HasAuthority() || instigator == nullptr){
        return;
    }
    if(harvester.IsValid() && harvester.Get() != instigator){
        // B18's lock already refused the second player; a stale message must not steal the corpse (A106 S3-F18).
        return;
    }
    harvester = instigator;
    snapshotToolKind = readToolKind(instigator, toolSnapshot);
    setCorpseState(E_CorpseState::Harvesting);
    pauseDespawn();   // 3.4: a slow interaction is not interrupted by its own subject disappearing

    // A106 S3-F19: switching the held item during the hold cancels it.
    if(UHeldItemComponent* held = UHeldItemComponent::findFor(getPlayerStateOf(instigator))){
        watchedHeldItem = held;
        held->onHeldItemChanged.AddUniqueDynamic(this, &AHarvestableCorpseActor::onHarvesterHeldItemChanged);
    }
    HARVEST_LOG(Log, this, "harvest hold started on %s by %s (%s)", *GetName(), *GetNameSafe(instigator), snapshotToolKind == E_HarvestToolKind::Tool ? TEXT("tool") : TEXT("bare hands"));
}

void AHarvestableCorpseActor::endHarvestInteraction(AActor* instigator){
    if(!HasAuthority() || harvester.Get() != instigator){
        return;
    }
    clearHarvestHold();
    HARVEST_LOG(Log, this, "harvest hold on %s ended without a yield", *GetName());
}

void AHarvestableCorpseActor::clearHarvestHold(){
    if(UHeldItemComponent* held = watchedHeldItem.Get()){
        held->onHeldItemChanged.RemoveDynamic(this, &AHarvestableCorpseActor::onHarvesterHeldItemChanged);
    }
    watchedHeldItem.Reset();
    const bool wasHarvesting = harvester.IsValid() || corpseState == E_CorpseState::Harvesting;
    harvester.Reset();
    toolSnapshot = FS_HeldItem();
    if(wasHarvesting && corpseState == E_CorpseState::Harvesting){
        setCorpseState(E_CorpseState::Lying);
        resumeDespawn();   // A106 S3-F18: the despawn timer resumes
    }
}

void AHarvestableCorpseActor::onHarvesterHeldItemChanged(){
    AActor* player = harvester.Get();
    if(player == nullptr || isHeldItemUnchanged(player)){
        return;
    }
    HARVEST_LOG(Log, this, "harvest hold on %s cancelled: %s switched the held item", *GetName(), *player->GetName());
    if(UInteractionComponent* interaction = player->FindComponentByClass<UInteractionComponent>()){
        interaction->cancelHold(E_InteractionHoldCancelReason::Refused);   // raises Interaction.HoldCancelled -> endHarvestInteraction
    }
    clearHarvestHold();   // idempotent: also correct when the player has no interaction component
}

// ---------- CompleteHarvest (host) ----------

FS_HarvestCompletedMessage AHarvestableCorpseActor::completeHarvest(AActor* instigator){
    FS_HarvestCompletedMessage message;
    if(!HasAuthority() || IsActorBeingDestroyed()){
        return message;
    }
    const UDA_HarvestProfile* found = getProfile();
    if(found == nullptr){
        HARVEST_LOG(Error, this, "completeHarvest on %s: no profile for %s", *GetName(), *archetypeTag.ToString());
        return message;
    }
    // The tool read when the hold started (A106 S3-F19). A direct call (dev command, test) with no hold reads it now.
    FS_HeldItem ignored;
    const E_HarvestToolKind toolKind = harvester.Get() == instigator ? snapshotToolKind : readToolKind(instigator, ignored);

    TArray<FS_ItemStack> stacks;
    FHarvestMath::buildYield(found->yieldEntries, found->getYieldMultiplier(toolKind), found->includesCarriedWeapon, carriedWeaponItemId, stacks);

    APlayerState* player = getPlayerStateOf(instigator);
    message.player = player;
    message.archetypeTag = archetypeTag;
    message.toolKind = toolKind;
    for(const FS_ItemStack& stack : stacks){
        if(player != nullptr){
            // A89 / Doc02 19.5: a full bag or a Bagless player drops the surplus; a heavy yield goes to the hands (A103 S4-F01).
            const FS_GrantResult result = UBFL_Inventory::grantOrDrop(player, stack);
            message.quantityStored += result.quantityStored;
            message.quantityDropped += result.quantityDropped;
            message.quantityCarried += result.quantityCarried;
        }else{
            // No player (an NPC "harvest" from a dev tool): every item lands loose at the corpse. Nothing is ever destroyed.
            const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
            const UDA_ItemDefinition* definition = catalog != nullptr ? catalog->getDefinition(stack.itemId) : nullptr;
            const UInventoryServices* services = UInventoryServices::get(this);
            if(definition != nullptr && services != nullptr){
                for(int32 unit = 0; unit < (definition->isInstanced() ? stack.quantity : 1); unit++){
                    services->spawnLooseItem(nullptr, UHarvestServices::makeLooseEntry(this, *definition, definition->isInstanced() ? 1 : stack.quantity), GetActorLocation());
                }
            }
            message.quantityDropped += stack.quantity;
        }
        message.itemsGranted.Add(stack);
    }
    HARVEST_LOG(Log, this, "harvest of %s by %s complete (%s): %d stacks, %d stored, %d dropped, %d carried", *GetName(), *GetNameSafe(instigator),
                toolKind == E_HarvestToolKind::Tool ? TEXT("tool") : TEXT("bare hands"), stacks.Num(), message.quantityStored, message.quantityDropped, message.quantityCarried);

    announceCompleted(instigator, message);

    // A89: the cosmetic event, after the gameplay result has been applied (B21 rule).
    if(UCosmeticEventSubsystem* cosmetics = UCosmeticEventSubsystem::get(this)){
        FS_CosmeticEvent event;
        event.eventTag = T_Cosmetic_Event_Interaction_Harvested;
        event.location = GetActorLocation();
        event.instigator = UCosmeticEventSubsystem::makeInstigatorId(instigator);
        event.magnitude = static_cast<float>(message.itemsGranted.Num());
        cosmetics->raiseCosmeticEvent(event);
    }

    clearHarvestHold();
    Destroy();   // 3.2: "grants all yield items … and destroys the corpse actor"
    return message;
}

void AHarvestableCorpseActor::announceCompleted(AActor* instigator, const FS_HarvestCompletedMessage& message) const{
    // B08 §8: "Server, then local to the owning player". The Client RPC raises it on the owning machine; on the host's own player
    // that RPC runs here, so the host raises its server copy only for a remote player (the B18 pattern, raiseHoldMessageOnServer).
    const APawn* pawn = Cast<APawn>(instigator);
    const bool isLocalPlayer = pawn != nullptr && pawn->IsLocallyControlled();
    UWorld* world = GetWorld();
    if(!isLocalPlayer && world != nullptr && UGameplayMessageSubsystem::HasInstance(world)){
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Harvest_Completed, message);
    }
    if(UHarvestRequestComponent* requests = UHarvestRequestComponent::findOn(instigator)){
        requests->clientHarvestCompleted(message);
    }else if(isLocalPlayer && world != nullptr && UGameplayMessageSubsystem::HasInstance(world)){
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Harvest_Completed, message);
    }
}

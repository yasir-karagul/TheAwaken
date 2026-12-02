// Private/AINPCFramework/FactionRelationshipSubsystem.cpp
#include "AINPCFramework/FactionRelationshipSubsystem.h"
#include "AINPCFramework/DA_FactionDefinition.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/AINPCLog.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

bool UFactionRelationshipSubsystem::DoesSupportWorldType(const EWorldType::Type worldType) const{
    return worldType == EWorldType::Game || worldType == EWorldType::PIE;
}

UFactionRelationshipSubsystem* UFactionRelationshipSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<UFactionRelationshipSubsystem>() : nullptr;
}

void UFactionRelationshipSubsystem::ensureLoaded() const{
    if(isLoaded){
        return;
    }
    isLoaded = true;
    UAssetManager* manager = UAssetManager::GetIfInitialized();
    if(manager == nullptr){
        return;
    }
    TArray<FPrimaryAssetId> ids;
    manager->GetPrimaryAssetIdList(FPrimaryAssetType(TEXT("FactionDefinition")), ids);
    for(const FPrimaryAssetId& id : ids){
        const FSoftObjectPath path = manager->GetPrimaryAssetPath(id);
        const UDA_FactionDefinition* definition = Cast<UDA_FactionDefinition>(path.TryLoad());
        if(definition == nullptr || !definition->factionTag.IsValid()){
            continue;
        }
        definitions.Add(definition);
        if(!byTag.Contains(definition->factionTag)){
            byTag.Add(definition->factionTag, definition);
        }
    }
    AI_LOG(Log, this, "faction table: %d faction(s)", definitions.Num());
}

uint64 UFactionRelationshipSubsystem::makePairKey(const FGameplayTag& factionA, const FGameplayTag& factionB){
    // Order-independent: a relation reads the same from both sides.
    const uint32 hashA = GetTypeHash(factionA);
    const uint32 hashB = GetTypeHash(factionB);
    const uint32 low = FMath::Min(hashA, hashB);
    const uint32 high = FMath::Max(hashA, hashB);
    return (static_cast<uint64>(high) << 32) | static_cast<uint64>(low);
}

E_FactionRelationship UFactionRelationshipSubsystem::getRelation(const FGameplayTag& factionA, const FGameplayTag& factionB) const{
    if(!factionA.IsValid() || !factionB.IsValid()){
        return E_FactionRelationship::Neutral;
    }
    if(factionA == factionB){
        return E_FactionRelationship::Friendly;
    }
    if(const E_FactionRelationship* runtime = runtimeRelations.Find(makePairKey(factionA, factionB))){
        return *runtime;
    }
    ensureLoaded();
    E_FactionRelationship relation = E_FactionRelationship::Neutral;
    if(const TWeakObjectPtr<const UDA_FactionDefinition>* first = byTag.Find(factionA)){
        if(first->IsValid() && (*first)->findRelation(factionB, relation)){
            return relation;
        }
    }
    if(const TWeakObjectPtr<const UDA_FactionDefinition>* second = byTag.Find(factionB)){
        if(second->IsValid() && (*second)->findRelation(factionA, relation)){
            return relation;
        }
    }
    return E_FactionRelationship::Neutral;
}

bool UFactionRelationshipSubsystem::isHostileToPlayers(const FGameplayTag& factionTag) const{
    const E_FactionRelationship relation = getRelation(factionTag, UAINPCSettings::get()->getPlayerFaction());
    return relation == E_FactionRelationship::Hostile || relation == E_FactionRelationship::AtWar;
}

bool UFactionRelationshipSubsystem::isFriendlyToPlayers(const FGameplayTag& factionTag) const{
    const E_FactionRelationship relation = getRelation(factionTag, UAINPCSettings::get()->getPlayerFaction());
    return relation == E_FactionRelationship::Friendly || relation == E_FactionRelationship::Allied;
}

void UFactionRelationshipSubsystem::setRuntimeRelation(const FGameplayTag& factionA, const FGameplayTag& factionB, E_FactionRelationship relation){
    if(!UBFL_Inventory::isServerWorld(this) || !factionA.IsValid() || !factionB.IsValid() || factionA == factionB){
        return;
    }
    runtimeRelations.Add(makePairKey(factionA, factionB), relation);
    AI_LOG(Log, this, "runtime relation %s <-> %s = %s (not saved in version one)", *factionA.ToString(), *factionB.ToString(), *UEnum::GetValueAsString(relation));
}

void UFactionRelationshipSubsystem::collectProblems(TArray<FString>& errors) const{
    ensureLoaded();
    TMap<FGameplayTag, FString> owners;
    bool hasPlayer = false;
    const FGameplayTag playerFaction = UAINPCSettings::get()->getPlayerFaction();
    for(const TObjectPtr<const UDA_FactionDefinition>& definition : definitions){
        if(definition == nullptr){
            continue;
        }
        if(const FString* other = owners.Find(definition->factionTag)){
            errors.Add(FString::Printf(TEXT("%s and %s both use faction %s"), **other, *definition->GetName(), *definition->factionTag.ToString()));
        }else{
            owners.Add(definition->factionTag, definition->GetName());
        }
        hasPlayer |= definition->factionTag == playerFaction;
        for(const FS_FactionRelation& relation : definition->relations){
            const TWeakObjectPtr<const UDA_FactionDefinition>* otherSide = byTag.Find(relation.otherFactionTag);
            E_FactionRelationship otherRelation;
            if(otherSide != nullptr && otherSide->IsValid() && (*otherSide)->findRelation(definition->factionTag, otherRelation) && otherRelation != relation.relation){
                errors.Add(FString::Printf(TEXT("%s says %s toward %s, but %s says %s back"), *definition->GetName(), *UEnum::GetValueAsString(relation.relation),
                    *relation.otherFactionTag.ToString(), *(*otherSide)->GetName(), *UEnum::GetValueAsString(otherRelation)));
            }
        }
    }
    if(!hasPlayer){
        errors.Add(FString::Printf(TEXT("no faction asset has factionTag %s (3.5: exactly one Player faction)"), *playerFaction.ToString()));
    }
}

int32 UFactionRelationshipSubsystem::getFactionCount() const{
    ensureLoaded();
    return definitions.Num();
}

void UFactionRelationshipSubsystem::resetForTest(){
    definitions.Reset();
    byTag.Reset();
    runtimeRelations.Reset();
    isLoaded = true;
}

void UFactionRelationshipSubsystem::registerFaction(const UDA_FactionDefinition* definition){
    if(definition == nullptr || !definition->factionTag.IsValid()){
        return;
    }
    definitions.Add(definition);
    byTag.Add(definition->factionTag, definition);
}

#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

void UBuildingCatalogSubsystem::Initialize(FSubsystemCollectionBase& Collection){
    Super::Initialize(Collection);
    loadAll();
    BUILD_LOG(Log, this, "Building catalog loaded: %d pieces, %d blueprints", pieces.Num(), blueprints.Num());
}

UBuildingCatalogSubsystem* UBuildingCatalogSubsystem::get(const UObject* worldContext){
    UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(worldContext);
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UBuildingCatalogSubsystem>() : nullptr;
}

void UBuildingCatalogSubsystem::loadAll(){
    UAssetManager* manager = UAssetManager::GetIfInitialized();
    if(manager == nullptr){
        return;
    }
    TArray<FPrimaryAssetId> ids;
    manager->GetPrimaryAssetIdList(UDA_BuildingPieceDefinition::getPrimaryAssetType(), ids);
    for(const FPrimaryAssetId& id : ids){
        registerPiece(Cast<UDA_BuildingPieceDefinition>(manager->GetPrimaryAssetPath(id).TryLoad()));
    }
    ids.Reset();
    manager->GetPrimaryAssetIdList(UDA_BlueprintDefinition::getPrimaryAssetType(), ids);
    for(const FPrimaryAssetId& id : ids){
        registerBlueprint(Cast<UDA_BlueprintDefinition>(manager->GetPrimaryAssetPath(id).TryLoad()));
    }
}

void UBuildingCatalogSubsystem::registerPiece(UDA_BuildingPieceDefinition* definition){
    if(definition == nullptr || definition->pieceId.IsNone()){
        BUILD_LOG(Error, this, "Piece %s has no pieceId and was not registered", *GetNameSafe(definition));
        return;
    }
    if(pieces.Contains(definition->pieceId)){
        duplicateIds.AddUnique(definition->pieceId);
        BUILD_LOG(Error, this, "Duplicate pieceId %s: %s was not registered", *definition->pieceId.ToString(), *definition->GetName());
        return;
    }
    pieces.Add(definition->pieceId, definition);
    FS_BuildTierRef tier;
    tier.definitionId = definition->pieceId;
    tier.isBlueprint = false;
    tier.tierNumber = definition->tierNumber;
    tier.requiredBlueprintTag = definition->requiredBlueprintTag;
    addTier(definition->getFamilyId(), tier);
}

void UBuildingCatalogSubsystem::registerBlueprint(UDA_BlueprintDefinition* definition){
    if(definition == nullptr || definition->blueprintId.IsNone()){
        BUILD_LOG(Error, this, "Blueprint %s has no blueprintId and was not registered", *GetNameSafe(definition));
        return;
    }
    if(blueprints.Contains(definition->blueprintId)){
        duplicateIds.AddUnique(definition->blueprintId);
        BUILD_LOG(Error, this, "Duplicate blueprintId %s: %s was not registered", *definition->blueprintId.ToString(), *definition->GetName());
        return;
    }
    blueprints.Add(definition->blueprintId, definition);
    FS_BuildTierRef tier;
    tier.definitionId = definition->blueprintId;
    tier.isBlueprint = true;
    tier.tierNumber = definition->tierNumber;
    tier.requiredBlueprintTag = definition->requiredBlueprintTag;
    addTier(definition->getFamilyId(), tier);
}

void UBuildingCatalogSubsystem::addTier(FName familyId, const FS_BuildTierRef& tier){
    TArray<FS_BuildTierRef>& tiers = families.FindOrAdd(familyId);
    for(const FS_BuildTierRef& existing : tiers){
        if(existing.isBlueprint != tier.isBlueprint){
            tierProblems.Add(FString::Printf(TEXT("family %s mixes pieces and blueprints (%s)"), *familyId.ToString(), *tier.definitionId.ToString()));
            return;
        }
        if(existing.tierNumber == tier.tierNumber){
            tierProblems.Add(FString::Printf(TEXT("family %s has two definitions at tier %d (%s and %s)"), *familyId.ToString(), tier.tierNumber, *existing.definitionId.ToString(), *tier.definitionId.ToString()));
            return;
        }
    }
    tiers.Add(tier);
    tiers.Sort([](const FS_BuildTierRef& a, const FS_BuildTierRef& b){
        return a.tierNumber < b.tierNumber;
    });
}

TArray<FS_BuildTierRef> UBuildingCatalogSubsystem::getFamilyTiers(FName familyId) const{
    const TArray<FS_BuildTierRef>* tiers = families.Find(familyId);
    return tiers != nullptr ? *tiers : TArray<FS_BuildTierRef>();
}

TArray<FName> UBuildingCatalogSubsystem::getAllFamilyIds() const{
    TArray<FName> ids;
    families.GetKeys(ids);
    return ids;
}

const TArray<FString>& UBuildingCatalogSubsystem::getTierProblems() const{
    return tierProblems;
}

void UBuildingCatalogSubsystem::resetForTest(){
    pieces.Reset();
    blueprints.Reset();
    duplicateIds.Reset();
    families.Reset();
    tierProblems.Reset();
}

const UDA_BuildingPieceDefinition* UBuildingCatalogSubsystem::getPiece(FName pieceId) const{
    const TObjectPtr<UDA_BuildingPieceDefinition>* found = pieces.Find(pieceId);
    return found != nullptr ? found->Get() : nullptr;
}

const UDA_BlueprintDefinition* UBuildingCatalogSubsystem::getBlueprint(FName blueprintId) const{
    const TObjectPtr<UDA_BlueprintDefinition>* found = blueprints.Find(blueprintId);
    return found != nullptr ? found->Get() : nullptr;
}

const TMap<FName, TObjectPtr<UDA_BuildingPieceDefinition>>& UBuildingCatalogSubsystem::getAllPieces() const{
    return pieces;
}

const TMap<FName, TObjectPtr<UDA_BlueprintDefinition>>& UBuildingCatalogSubsystem::getAllBlueprints() const{
    return blueprints;
}

const TArray<FName>& UBuildingCatalogSubsystem::getDuplicateIds() const{
    return duplicateIds;
}

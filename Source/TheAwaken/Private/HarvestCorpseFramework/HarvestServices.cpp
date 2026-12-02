#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/DA_TreeType.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthSpotQuery.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthLineSink.h"
#include "HarvestCorpseFramework/Stubs/HarvestStubs.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/InventoryTime.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

void UHarvestServices::Initialize(FSubsystemCollectionBase& Collection){
    Collection.InitializeDependency<UInventoryServices>();
    Collection.InitializeDependency<UItemCatalogSubsystem>();
    Super::Initialize(Collection);
    loadAll();
    registerStubSeams();
    HARVEST_LOG(Log, this, "Harvest framework started (%d profiles, %d tree types)", profiles.Num(), treeTypes.Num());
}

UHarvestServices* UHarvestServices::get(const UObject* worldContext){
    UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(worldContext);
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UHarvestServices>() : nullptr;
}

// ---------- Catalog ----------

void UHarvestServices::loadAll(){
    UAssetManager* manager = UAssetManager::GetIfInitialized();
    if(manager == nullptr){
        return;
    }
    TArray<FPrimaryAssetId> ids;
    manager->GetPrimaryAssetIdList(UDA_HarvestProfile::getPrimaryAssetType(), ids);
    for(const FPrimaryAssetId& id : ids){
        registerProfile(Cast<UDA_HarvestProfile>(manager->GetPrimaryAssetPath(id).TryLoad()));
    }
    ids.Reset();
    manager->GetPrimaryAssetIdList(UDA_TreeType::getPrimaryAssetType(), ids);
    for(const FPrimaryAssetId& id : ids){
        registerTreeType(Cast<UDA_TreeType>(manager->GetPrimaryAssetPath(id).TryLoad()));
    }
}

void UHarvestServices::registerProfile(UDA_HarvestProfile* profile){
    if(profile == nullptr || !profile->archetypeTag.IsValid()){
        HARVEST_LOG(Error, this, "Harvest profile %s has no archetypeTag and was not registered", *GetNameSafe(profile));
        return;
    }
    if(profiles.Contains(profile->archetypeTag)){
        duplicates.Add(FString::Printf(TEXT("two harvest profiles for %s (%s)"), *profile->archetypeTag.ToString(), *profile->GetName()));
        HARVEST_LOG(Error, this, "Duplicate harvest profile for %s: %s was not registered", *profile->archetypeTag.ToString(), *profile->GetName());
        return;
    }
    profiles.Add(profile->archetypeTag, profile);
}

void UHarvestServices::registerTreeType(UDA_TreeType* treeType){
    if(treeType == nullptr || treeType->treeTypeId.IsNone()){
        HARVEST_LOG(Error, this, "Tree type %s has no treeTypeId and was not registered", *GetNameSafe(treeType));
        return;
    }
    if(treeTypes.Contains(treeType->treeTypeId)){
        duplicates.Add(FString::Printf(TEXT("two tree types with the id %s (%s)"), *treeType->treeTypeId.ToString(), *treeType->GetName()));
        HARVEST_LOG(Error, this, "Duplicate treeTypeId %s: %s was not registered", *treeType->treeTypeId.ToString(), *treeType->GetName());
        return;
    }
    treeTypes.Add(treeType->treeTypeId, treeType);
}

void UHarvestServices::resetForTest(){
    profiles.Reset();
    treeTypes.Reset();
    duplicates.Reset();
}

const UDA_HarvestProfile* UHarvestServices::findProfile(const FGameplayTag& archetypeTag) const{
    FGameplayTag current = archetypeTag;
    while(current.IsValid()){
        if(const TObjectPtr<UDA_HarvestProfile>* found = profiles.Find(current)){
            return found->Get();
        }
        current = current.RequestDirectParent();
    }
    return nullptr;
}

const UDA_TreeType* UHarvestServices::findTreeType(FName treeTypeId) const{
    const TObjectPtr<UDA_TreeType>* found = treeTypes.Find(treeTypeId);
    return found != nullptr ? found->Get() : nullptr;
}

void UHarvestServices::validateContent(TArray<FString>& outErrors) const{
    outErrors.Append(duplicates);
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const auto checkItem = [catalog, &outErrors](FName itemId, const FString& where){
        if(catalog == nullptr || catalog->getDefinition(itemId) == nullptr){
            outErrors.Add(FString::Printf(TEXT("%s names the item %s, which is not in the R01 catalog (Doc02 19.8)"), *where, *itemId.ToString()));
        }
    };
    for(const TPair<FGameplayTag, TObjectPtr<UDA_HarvestProfile>>& pair : profiles){
        for(const FS_HarvestYieldEntry& entry : pair.Value->yieldEntries){
            checkItem(entry.itemId, pair.Value->GetName());
        }
    }
    for(const TPair<FName, TObjectPtr<UDA_TreeType>>& pair : treeTypes){
        checkItem(pair.Value->pieceItemId, pair.Value->GetName());
    }
}

// ---------- Tool rules ----------

E_HarvestToolKind UHarvestServices::resolveToolKind(const UDA_ItemDefinition* heldDefinition){
    return heldDefinition != nullptr && heldDefinition->itemTags.HasTag(T_Item_Tool_Harvest) ? E_HarvestToolKind::Tool : E_HarvestToolKind::BareHanded;
}

bool UHarvestServices::canFell(const UDA_ItemDefinition* weaponDefinition){
    return weaponDefinition != nullptr && weaponDefinition->itemTags.HasTag(T_Item_Tool_Fell);
}

bool UHarvestServices::canRemoveRoot(const UDA_ItemDefinition* heldDefinition){
    return heldDefinition != nullptr && (heldDefinition->itemTags.HasTag(T_Item_Tool_Harvest) || heldDefinition->itemTags.HasTag(T_Item_Tool_Fell));
}

FS_InventoryEntry UHarvestServices::makeLooseEntry(const UObject* worldContext, const UDA_ItemDefinition& definition, int32 quantity){
    if(definition.isInstanced()){
        return UBFL_Inventory::makeFreshInstance(worldContext, definition);
    }
    const UInventoryServices* services = UInventoryServices::get(worldContext);
    const int64 now = services != nullptr ? services->getGameTime() : 0;
    FS_InventoryEntry entry;
    entry.itemId = definition.itemId;
    entry.totalQuantity = FMath::Max(quantity, 1);
    entry.spoilAtTime = definition.canSpoil ? now + InventoryTime::hoursToGameSeconds(definition.spoilTimeHours) : 0;
    return entry;
}

// ---------- Seams ----------

void UHarvestServices::registerStubSeams(){
    UInventoryServices* services = UInventoryServices::get(this);
    if(services == nullptr){
        return;
    }
    // A real owner (B01, B09) that registered first wins; otherwise the stub (R01 guide seam rule).
    if(services->getSeam(UBPI_TreeRegrowthSpotQuery::StaticClass()) == nullptr){
        services->registerSeam(UBPI_TreeRegrowthSpotQuery::StaticClass(), NewObject<UStubTreeRegrowthSpotQuery>(this));
    }
    if(services->getSeam(UBPI_TreeRegrowthLineSink::StaticClass()) == nullptr){
        services->registerSeam(UBPI_TreeRegrowthLineSink::StaticClass(), NewObject<UStubTreeRegrowthLineSink>(this));
    }
}

UObject* UHarvestServices::getRegrowthSpotQuery() const{
    const UInventoryServices* services = UInventoryServices::get(this);
    return services != nullptr ? services->getSeam(UBPI_TreeRegrowthSpotQuery::StaticClass()) : nullptr;
}

UObject* UHarvestServices::getRegrowthLineSink() const{
    const UInventoryServices* services = UInventoryServices::get(this);
    return services != nullptr ? services->getSeam(UBPI_TreeRegrowthLineSink::StaticClass()) : nullptr;
}

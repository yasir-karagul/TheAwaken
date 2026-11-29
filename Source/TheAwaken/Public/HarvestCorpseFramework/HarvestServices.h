#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HarvestCorpseFramework/00Enums/E_HarvestCorpseFramework.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "HarvestServices.generated.h"

class UDA_HarvestProfile;
class UDA_TreeType;
class UDA_ItemDefinition;

// HD6. The catalog of harvest profiles and tree types (static content, loaded once, like R02's recipe catalog), the tool rules,
// and the registration of this framework's two outgoing seams in R01's seam registry. Exists on every machine.
UCLASS()
class THEAWAKEN_API UHarvestServices : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    static UHarvestServices* get(const UObject* worldContext);

    // ---- Catalog ----
    // HD6: exact tag first, then each parent. Null when no profile matches (no corpse, HD3).
    const UDA_HarvestProfile* findProfile(const FGameplayTag& archetypeTag) const;
    const UDA_TreeType* findTreeType(FName treeTypeId) const;
    const TMap<FGameplayTag, TObjectPtr<UDA_HarvestProfile>>& getAllProfiles() const{
        return profiles;
    }
    const TMap<FName, TObjectPtr<UDA_TreeType>>& getAllTreeTypes() const{
        return treeTypes;
    }
    // Ids found more than once when loading. The data check reports them (Doc02 19.8).
    const TArray<FString>& getDuplicates() const{
        return duplicates;
    }
    // Every content problem the editor check cannot see: an item id missing from R01's catalog, a duplicate (HV13.1).
    void validateContent(TArray<FString>& outErrors) const;

    void registerProfile(UDA_HarvestProfile* profile);
    void registerTreeType(UDA_TreeType* treeType);
    void resetForTest();

    // ---- Tool rules (HD8, HD17, HD19) ----
    // 3.2: a held item tagged Item.Tool.Harvest is a tool; anything else, the Unarmed entry and empty hands are bare-handed.
    static E_HarvestToolKind resolveToolKind(const UDA_ItemDefinition* heldDefinition);
    // HD17: only an item tagged Item.Tool.Fell brings a tree down.
    static bool canFell(const UDA_ItemDefinition* weaponDefinition);
    // HD19: any harvest or felling tool removes a root.
    static bool canRemoveRoot(const UDA_ItemDefinition* heldDefinition);

    // One loose-item entry for a drop with no player (a felled trunk's pieces, HV9.4). R01's makeEntry is private, so this mirrors
    // grantOrDrop: an instanced item is a fresh instance; a stackable spoils from now, and 0 means "does not spoil".
    static FS_InventoryEntry makeLooseEntry(const UObject* worldContext, const UDA_ItemDefinition& definition, int32 quantity);

    // ---- Seams (HD21). Never null after Initialize: the stub when the owner has not registered yet. ----
    UObject* getRegrowthSpotQuery() const;
    UObject* getRegrowthLineSink() const;

private:
    void loadAll();
    void registerStubSeams();

    UPROPERTY() TMap<FGameplayTag, TObjectPtr<UDA_HarvestProfile>> profiles;
    UPROPERTY() TMap<FName, TObjectPtr<UDA_TreeType>> treeTypes;
    TArray<FString> duplicates;
};

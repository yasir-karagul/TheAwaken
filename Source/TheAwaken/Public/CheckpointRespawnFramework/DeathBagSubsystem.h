#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"
#include "DeathBagSubsystem.generated.h"

class ADeathBagActor;

// B02 3.6: the persistent registry of bags lying in the world, on the host. A record is the truth; ADeathBagActor is its
// loaded view. UCheckpointServices' bridges make this the real IBPI_BagActorService (R01) and IBPI_SaveBagProvider (R13).
UCLASS()
class THEAWAKEN_API UDeathBagSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UDeathBagSubsystem* get(const UObject* worldContext);

    virtual bool DoesSupportWorldType(const EWorldType::Type worldType) const override;
    virtual void Deinitialize() override;

    // ---- IBPI_BagActorService (Doc R01) ----
    bool createBag(const FGuid& bagId, const FGuid& ownerCharacterId, const FVector& location);
    void setBagContents(const FGuid& bagId, const FS_BagContents& contents);
    FS_BagInfo findBag(const FGuid& bagId) const;
    FS_BagInfo findBagOwnedBy(const FGuid& ownerCharacterId) const;
    // Removes the record and the view. The inventory is NOT touched: R01 owns it.
    void deleteBag(const FGuid& bagId);
    // A fresh character (R01 3.8, EX7): every bag of that character goes for good. Returns their inventory ids for R01.
    TArray<FGuid> removeBagsOwnedBy(const FGuid& ownerCharacterId);

    // ---- IBPI_SaveBagProvider (Doc R13) ----
    void getBagRecordsForSave(TArray<FS_BagRecord>& outBags) const;
    // World restore step 11 (Doc B06): replaces the registry with the file's bags and spawns their views.
    void restoreBagRecords(const TArray<FS_BagRecord>& bags);

    // ---- views (TEMPORARY like Doc B01 BD25: every area counts as loaded until the Doc02 18.1 streaming exists) ----
    ADeathBagActor* findView(const FGuid& bagId) const;
    const TMap<FGuid, FS_BagInfo>& getBags() const;

    // ---- 3.6 settling (S2-F17). Doc B01 (a piece removed) and Doc B14 (ice thawed) call this. Host. ----
    // A bag whose support went away settles straight down once; over water or lava it moves by the ladder of R13 3.11.
    void resettleBagsNear(const FVector& location, float radius);
    void resettleBag(const FGuid& bagId);

    // B06's usable-spot functions answer the CAPSULE centre of a player (ground + half height + clearance). A bag lies ON the
    // ground (S2-F17 "never floats"): this traces down from such a spot to the ground under it.
    static FVector snapToGround(const UWorld* world, const FVector& location);

protected:
    ADeathBagActor* spawnView(const FS_BagInfo& info);
    void removeView(const FGuid& bagId);

    UPROPERTY() TMap<FGuid, FS_BagInfo> bags;
    TMap<FGuid, TWeakObjectPtr<ADeathBagActor>> views;
};

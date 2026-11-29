#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ItemInventoryFramework/03Interfaces/BPI_BagActorService.h"
#include "ItemInventoryFramework/03Interfaces/BPI_PlayerStateQuery.h"
#include "SaveFramework/03Interfaces/BPI_SaveBagProvider.h"
#include "SaveFramework/03Interfaces/BPI_SaveGateSource.h"
#include "CheckpointServices.generated.h"

class UDeathBagSubsystem;

// CD18: the real IBPI_BagActorService of Doc R01. Forwards to the current world's UDeathBagSubsystem (Section 8).
UCLASS()
class THEAWAKEN_API UDeathBagServiceBridge : public UObject, public IBPI_BagActorService{
    GENERATED_BODY()

public:
    virtual bool createBag_Implementation(FGuid bagId, FGuid ownerCharacterId, FVector location) override;
    virtual void setBagContents_Implementation(FGuid bagId, const FS_BagContents& contents) override;
    virtual FS_BagInfo findBag_Implementation(FGuid bagId) override;
    virtual FS_BagInfo findBagOwnedBy_Implementation(FGuid ownerCharacterId) override;
    virtual void deleteBag_Implementation(FGuid bagId) override;
    virtual TArray<FGuid> removeBagsOwnedBy_Implementation(FGuid ownerCharacterId) override;

private:
    UDeathBagSubsystem* getBags() const;
};

// CD18: the real IBPI_SaveBagProvider of Doc R13 (bags lying in the world, World restore step 11).
UCLASS()
class THEAWAKEN_API UDeathBagSaveBridge : public UObject, public IBPI_SaveBagProvider{
    GENERATED_BODY()

public:
    virtual void getBagRecordsForSave_Implementation(TArray<FS_BagRecord>& bags) const override;
    virtual void restoreBagRecords_Implementation(const TArray<FS_BagRecord>& bags) override;
    virtual void removeBagRecord_Implementation(FGuid bagID) override;
    virtual int32 removeBagsOwnedBy_Implementation(FGuid ownerCharacterID) override;

private:
    UDeathBagSubsystem* getBags() const;
};

// B02's game-instance services: the real R01 player-state query, the bag bridges, and a Doc R13 save gate (CD19).
UCLASS()
class THEAWAKEN_API UCheckpointServices : public UGameInstanceSubsystem, public IBPI_PlayerStateQuery, public IBPI_SaveGateSource{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    static UCheckpointServices* get(const UObject* worldContext);

    // ---- IBPI_PlayerStateQuery (Doc R01): Downed, Restrained, Arriving, dead, or locked in a scene (Doc02 19.6) ----
    virtual bool isIncapacitated_Implementation(APlayerState* player) override;

    // ---- IBPI_SaveGateSource (Doc R13) ----
    virtual FGameplayTag getSaveRefusalReason_Implementation(APlayerState* requester) const override;
    virtual bool shouldKeepPreviousCharacterFile_Implementation(APlayerState* player) const override;

    // Re-registers the real seams (tests call this after R01's fixture put the stubs back).
    void registerSeams();

private:
    UPROPERTY() TObjectPtr<UDeathBagServiceBridge> bagService;
    UPROPERTY() TObjectPtr<UDeathBagSaveBridge> bagSaveProvider;
};

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "BuildingCatalogSubsystem.generated.h"

class UDA_BuildingPieceDefinition;
class UDA_BlueprintDefinition;

// PROPOSED T-1: one tier of a family, as the tablet needs it. A family holds pieces or blueprints, never both (BU3.5).
USTRUCT(BlueprintType)
struct FS_BuildTierRef{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName definitionId;
    UPROPERTY(BlueprintReadOnly) bool isBlueprint = false;
    UPROPERTY(BlueprintReadOnly) int32 tierNumber = 1;
    // Copied from the definition so a caller can ask the unlock question without loading it.
    UPROPERTY(BlueprintReadOnly) FGameplayTag requiredBlueprintTag;
};

// Finds piece and blueprint definitions by id (BD2). Static content: identical on every machine (Doc00 §5).
UCLASS()
class THEAWAKEN_API UBuildingCatalogSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    static UBuildingCatalogSubsystem* get(const UObject* worldContext);

    const UDA_BuildingPieceDefinition* getPiece(FName pieceId) const;
    const UDA_BlueprintDefinition* getBlueprint(FName blueprintId) const;
    const TMap<FName, TObjectPtr<UDA_BuildingPieceDefinition>>& getAllPieces() const;
    const TMap<FName, TObjectPtr<UDA_BlueprintDefinition>>& getAllBlueprints() const;
    const TArray<FName>& getDuplicateIds() const;

    // PROPOSED T-1 (tablet): every tier of a family, lowest tierNumber first, locked or not. Unlocking is not the catalog's business:
    // UBPC_BuildComponent::getUnlockedTiers filters, and a locked tier must never reach the UI.
    TArray<FS_BuildTierRef> getFamilyTiers(FName familyId) const;
    TArray<FName> getAllFamilyIds() const;
    // Problems found while building the families (a repeated tierNumber, a family that mixes pieces and blueprints). Read by BU3.5.
    const TArray<FString>& getTierProblems() const;

    // Tests only: an empty catalog, then the definitions a test adds.
    void resetForTest();
    void registerPiece(UDA_BuildingPieceDefinition* definition);
    void registerBlueprint(UDA_BlueprintDefinition* definition);

private:
    void loadAll();

    UPROPERTY() TMap<FName, TObjectPtr<UDA_BuildingPieceDefinition>> pieces;
    UPROPERTY() TMap<FName, TObjectPtr<UDA_BlueprintDefinition>> blueprints;
    TArray<FName> duplicateIds;

    void addTier(FName familyId, const FS_BuildTierRef& tier);
    TMap<FName, TArray<FS_BuildTierRef>> families;
    TArray<FString> tierProblems;
};

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BuildingCatalogSubsystem.generated.h"

class UDA_BuildingPieceDefinition;
class UDA_BlueprintDefinition;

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

    // Tests only: an empty catalog, then the definitions a test adds.
    void resetForTest();
    void registerPiece(UDA_BuildingPieceDefinition* definition);
    void registerBlueprint(UDA_BlueprintDefinition* definition);

private:
    void loadAll();

    UPROPERTY() TMap<FName, TObjectPtr<UDA_BuildingPieceDefinition>> pieces;
    UPROPERTY() TMap<FName, TObjectPtr<UDA_BlueprintDefinition>> blueprints;
    TArray<FName> duplicateIds;
};

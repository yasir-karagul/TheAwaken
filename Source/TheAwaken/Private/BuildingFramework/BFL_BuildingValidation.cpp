#include "BuildingFramework/BFL_BuildingValidation.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingGeometry.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingSupportGraph.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "CraftingFramework/UCraftingRecipeSubsystem.h"
#include "CraftingFramework/UDA_CraftingRecipe.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"

namespace{
    bool isObtainable(const UObject* worldContext, FName itemId){
        if(UBuildingSettings::get()->naturalMaterialItemIds.Contains(itemId)){
            return true;
        }
        const UCraftingRecipeSubsystem* recipes = UCraftingRecipeSubsystem::get(worldContext);
        if(recipes != nullptr){
            for(const TPair<FName, TObjectPtr<UDA_CraftingRecipe>>& recipe : recipes->getAllRecipes()){
                if(recipe.Value != nullptr && recipe.Value->outputItemId == itemId){
                    return true;
                }
            }
        }
        return false;
    }
}

bool UBFL_BuildingValidation::checkStepSupport(const UObject* worldContext, const UDA_BlueprintDefinition& blueprint, FString& outProblem){
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(worldContext);
    const UBuildingSettings* settings = UBuildingSettings::get();
    if(catalog == nullptr){
        outProblem = TEXT("no piece catalog");
        return false;
    }
    // The same trial graph as UBuildingSubsystem::checkBlueprintSite (falloff and thresholds apply), on flat ground at
    // z = 0 with nothing else around. Step k may lean only on steps 0..k (3.9; step 0 stands on its own, S4-F02).
    struct FSlotEntry{
        FGuid id;
        FS_BuildingBox box;
        const UDA_BuildingPieceDefinition* piece = nullptr;
    };
    FBuildingSupportGraph trial;
    TArray<FSlotEntry> placed;
    const FTransform identity = FTransform::Identity;
    for(int32 stepIndex = 0; stepIndex < blueprint.steps.Num(); stepIndex++){
        const int32 firstOfStep = placed.Num();
        for(const FS_BlueprintSlot& slot : blueprint.steps[stepIndex].slots){
            const UDA_BuildingPieceDefinition* piece = catalog->getPiece(slot.pieceDefinitionId);
            if(piece == nullptr){
                outProblem = FString::Printf(TEXT("step %d names an unknown piece %s"), stepIndex, *slot.pieceDefinitionId.ToString());
                return false;
            }
            FSlotEntry entry;
            entry.id = FGuid::NewGuid();
            entry.box = FBuildingGeometry::makeBox(blueprint.getSlotWorldTransform(slot, identity, identity), piece->supportBounds);
            entry.piece = piece;
            FS_BuildingSupportNode node;
            node.id = entry.id;
            node.isAnchor = entry.box.getMinZ() <= settings->contactTolerance;   // rests on the local ground (BD35)
            node.providesSupport = piece->providesSupport;
            node.falloff = piece->integrityFalloffPerHop;
            node.collapseThreshold = piece->collapseThreshold;
            trial.addNode(node);
            for(const FSlotEntry& other : placed){
                if(!FBuildingGeometry::intersects(other.box, entry.box, settings->contactTolerance)){
                    continue;
                }
                if(FBuildingGeometry::canSupport(other.box, other.piece->providesSupport, entry.box, piece->canHangBelow, settings->supportVerticalTolerance)){
                    trial.addEdge(other.id, entry.id);
                }
                if(FBuildingGeometry::canSupport(entry.box, piece->providesSupport, other.box, other.piece->canHangBelow, settings->supportVerticalTolerance)){
                    trial.addEdge(entry.id, other.id);
                }
            }
            placed.Add(entry);
        }
        // Every edge of the step exists before any score is computed, so the slot order inside a step does not matter.
        TArray<FGuid> changed;
        for(int32 index = firstOfStep; index < placed.Num(); index++){
            trial.computeOnAttach(placed[index].id, changed);
        }
        for(int32 index = firstOfStep; index < placed.Num(); index++){
            const FS_BuildingSupportNode* node = trial.find(placed[index].id);
            if(node != nullptr && !node->isAnchor && node->score <= node->collapseThreshold){
                outProblem = FString::Printf(TEXT("step %d slot %d would fall: it rests on nothing strong enough built before it (3.9)"), stepIndex, index - firstOfStep);
                return false;
            }
        }
    }
    return true;
}

int32 UBFL_BuildingValidation::validateCatalog(const UObject* worldContext, TArray<FString>& outErrors){
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(worldContext);
    const UItemCatalogSubsystem* items = UItemCatalogSubsystem::get(worldContext);
    if(catalog == nullptr || items == nullptr){
        outErrors.Add(TEXT("catalog missing"));
        return outErrors.Num();
    }
    for(const FName& duplicate : catalog->getDuplicateIds()){
        outErrors.Add(FString::Printf(TEXT("duplicate id %s"), *duplicate.ToString()));
    }
    // PROPOSED T-1: the tablet's family rules.
    for(const FString& problem : catalog->getTierProblems()){
        outErrors.Add(problem);
    }
    for(const TPair<FName, TObjectPtr<UDA_BuildingPieceDefinition>>& entry : catalog->getAllPieces()){
        const UDA_BuildingPieceDefinition* piece = entry.Value;
        for(const FS_BuildMaterialCost& line : piece->materialCost){
            const UDA_ItemDefinition* item = items->getDefinition(line.itemId);
            if(item == nullptr){
                outErrors.Add(FString::Printf(TEXT("piece %s: cost names unknown item %s"), *entry.Key.ToString(), *line.itemId.ToString()));
            }else if(item->isHeavy()){
                outErrors.Add(FString::Printf(TEXT("piece %s: manual cost names heavy item %s (S4-F01: carry-only items go into blueprint sites)"), *entry.Key.ToString(), *line.itemId.ToString()));
            }else if(item->isInstanced()){
                outErrors.Add(FString::Printf(TEXT("piece %s: cost names instanced item %s (costs are stack items)"), *entry.Key.ToString(), *line.itemId.ToString()));
            }
        }
        if(piece->emitsLight && piece->requiresFuel && items->getDefinition(piece->fuelItemId) == nullptr){
            outErrors.Add(FString::Printf(TEXT("piece %s: unknown fuel item %s"), *entry.Key.ToString(), *piece->fuelItemId.ToString()));
        }
        // The asset's IsDataValid exists in the editor only; these must also hold in a cooked game.
        if(piece->emitsLight){
            const UClass* actorClass = Cast<UClass>(piece->pieceActorClass.ToSoftObjectPath().TryLoad());
            if(actorClass == nullptr || !actorClass->ImplementsInterface(UBPI_InteractableToggle::StaticClass())){
                outErrors.Add(FString::Printf(TEXT("piece %s: a light needs pieceActorClass = BuildingLightPieceActor (BD18)"), *entry.Key.ToString()));
            }
        }
        if(piece->isClimbable() && (piece->providesSupport || piece->isAnchorCapable)){
            outErrors.Add(FString::Printf(TEXT("piece %s: a climbing piece gives no support and is never an Anchor (3.15)"), *entry.Key.ToString()));
        }
        if(!piece->supportBounds.IsValid){
            outErrors.Add(FString::Printf(TEXT("piece %s: supportBounds is empty (BD3)"), *entry.Key.ToString()));
        }
    }
    for(const TPair<FName, TObjectPtr<UDA_BlueprintDefinition>>& entry : catalog->getAllBlueprints()){
        const UDA_BlueprintDefinition* blueprint = entry.Value;
        for(const FS_BlueprintStep& step : blueprint->steps){
            for(const FS_BlueprintSlot& slot : step.slots){
                if(items->getDefinition(slot.acceptedItemId) == nullptr){
                    outErrors.Add(FString::Printf(TEXT("blueprint %s: unknown item %s"), *entry.Key.ToString(), *slot.acceptedItemId.ToString()));
                }else if(!isObtainable(worldContext, slot.acceptedItemId)){
                    outErrors.Add(FString::Printf(TEXT("blueprint %s: %s has no obtainable source (B22 3.7, BD30)"), *entry.Key.ToString(), *slot.acceptedItemId.ToString()));
                }
                if(catalog->getPiece(slot.pieceDefinitionId) == nullptr){
                    outErrors.Add(FString::Printf(TEXT("blueprint %s: unknown piece %s"), *entry.Key.ToString(), *slot.pieceDefinitionId.ToString()));
                }
            }
        }
        if(blueprint->isLine){
            const UDA_BuildingPieceDefinition* line = catalog->getPiece(blueprint->lineDefinitionId);
            if(line == nullptr || !line->isTwoPoint()){
                outErrors.Add(FString::Printf(TEXT("blueprint %s: lineDefinitionId must name a TwoPoint piece"), *entry.Key.ToString()));
            }
        }
        FString problem;
        if(!checkStepSupport(worldContext, *blueprint, problem)){
            outErrors.Add(FString::Printf(TEXT("blueprint %s: %s"), *entry.Key.ToString(), *problem));
        }
        if(!blueprint->tabletCategoryTag.IsValid()){
            outErrors.Add(FString::Printf(TEXT("blueprint %s: tabletCategoryTag is empty (T-2)"), *entry.Key.ToString()));
        }
    }
    for(const FString& error : outErrors){
        BUILD_LOG(Error, worldContext, "Data check: %s", *error);
    }
    return outErrors.Num();
}

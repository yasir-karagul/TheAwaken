#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "Engine/StaticMesh.h"
#include "Misc/DataValidation.h"
#include "UObject/ObjectSaveContext.h"

float UDA_BuildingPieceDefinition::getDebrisDamage() const{
    return debrisDamage > 0.0f ? debrisDamage : UBuildingSettings::get()->debrisDamage;
}

FGameplayTag UDA_BuildingPieceDefinition::getCategoryTag() const{
    switch(pieceCategory){
        case E_BuildPieceCategory::Foundation:
            return T_Building_Category_Foundation;
        case E_BuildPieceCategory::Wall:
            return T_Building_Category_Wall;
        case E_BuildPieceCategory::Floor:
            return T_Building_Category_Floor;
        case E_BuildPieceCategory::Roof:
            return T_Building_Category_Roof;
        case E_BuildPieceCategory::Door:
            return T_Building_Category_Door;
        case E_BuildPieceCategory::Window:
            return T_Building_Category_Window;
        case E_BuildPieceCategory::Furniture:
            return T_Building_Category_Furniture;
        case E_BuildPieceCategory::Decoration:
            return T_Building_Category_Decoration;
        case E_BuildPieceCategory::Traversal:
            return T_Building_Category_Traversal;
    }
    return FGameplayTag();
}

#if WITH_EDITOR
void UDA_BuildingPieceDefinition::PreSave(FObjectPreSaveContext ObjectSaveContext){
    Super::PreSave(ObjectSaveContext);
    // BD3: the support box comes from the mesh, so records can be checked while the mesh is not loaded.
    if(autoSupportBounds && !mesh.IsNull()){
        if(const UStaticMesh* loadedMesh = mesh.LoadSynchronous()){
            supportBounds = loadedMesh->GetBoundingBox();
        }
    }
}
#endif

#if WITH_EDITOR
EDataValidationResult UDA_BuildingPieceDefinition::IsDataValid(FDataValidationContext& Context) const{
    EDataValidationResult result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
    auto fail = [this, &Context, &result](const FString& text){
        Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *text)));
        result = EDataValidationResult::Invalid;
    };
    if(pieceId.IsNone()){
        fail(TEXT("pieceId is empty (Doc02 19.8)."));
    }
    if(tierNumber < 1){
        fail(TEXT("tierNumber must be 1 or higher (tablet tiers, T-1)."));
    }
    if(mesh.IsNull()){
        fail(TEXT("mesh is empty."));
    }
    if(!supportBounds.IsValid || supportBounds.GetVolume() <= KINDA_SMALL_NUMBER){
        fail(TEXT("supportBounds is empty: save the asset with autoSupportBounds on, or type the box (BD3)."));
    }
    if(collapseThreshold >= strainedThreshold){
        fail(TEXT("strainedThreshold must be above collapseThreshold (A103 S4-F40)."));
    }
    for(const FS_BuildMaterialCost& line : materialCost){
        if(line.itemId.IsNone() || line.quantity < 1){
            fail(TEXT("a materialCost line has no item or a quantity below 1."));
        }
    }
    if(emitsLight){
        // Loaded by path, so this file does not need the actor headers (they are written in BU4 and BU10).
        const UClass* actorClass = Cast<UClass>(pieceActorClass.ToSoftObjectPath().TryLoad());
        if(actorClass == nullptr || !actorClass->ImplementsInterface(UBPI_InteractableToggle::StaticClass())){
            fail(TEXT("a light piece needs pieceActorClass = BuildingLightPieceActor or a subclass (BD18)."));
        }
        if(requiresFuel && (fuelItemId.IsNone() || fuelBurnDuration <= 0.0f || fuelSecondsPerItem <= 0.0f)){
            fail(TEXT("a fueled light needs fuelItemId, fuelBurnDuration and fuelSecondsPerItem (3.7)."));
        }
    }
    if(isClimbable()){
        if(providesSupport || isAnchorCapable){
            fail(TEXT("a ladder or climbing rope gives no support and is never an Anchor (3.15, A117)."));
        }
        if(pieceCategory != E_BuildPieceCategory::Traversal){
            fail(TEXT("a climbing piece belongs to the category Traversal (3.15)."));
        }
        if(bottomAnchor.Equals(topAnchor) || climbSpace.GetMin() <= 0.0f){
            fail(TEXT("a climbing piece needs two different anchors and a climbSpace (3.15)."));
        }
    }
    if(isTwoPoint() && maxLineDistance <= 0.0f){
        fail(TEXT("a two-point line needs maxLineDistance (Doc B09 MaxDistance)."));
    }
    // Item references (unknown item, heavy manual cost) need the item catalog: UBFL_BuildingValidation checks them at run time.
    return result;
}
#endif

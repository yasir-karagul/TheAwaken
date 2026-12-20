#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/BuildingGeometry.h"
#include "Misc/DataValidation.h"

int32 UDA_BlueprintDefinition::getSlotCount() const{
    int32 count = 0;
    for(const FS_BlueprintStep& step : steps){
        count += step.slots.Num();
    }
    return count;
}

const FS_BlueprintSlot* UDA_BlueprintDefinition::findSlot(int32 stepIndex, int32 slotIndex) const{
    if(!steps.IsValidIndex(stepIndex) || !steps[stepIndex].slots.IsValidIndex(slotIndex)){
        return nullptr;
    }
    return &steps[stepIndex].slots[slotIndex];
}

TArray<FS_BuildMaterialCost> UDA_BlueprintDefinition::getTotalMaterials() const{
    TMap<FName, int32> totals;
    for(const FS_BlueprintStep& step : steps){
        for(const FS_BlueprintSlot& slot : step.slots){
            totals.FindOrAdd(slot.acceptedItemId) += slot.quantity;
        }
    }
    TArray<FS_BuildMaterialCost> result;
    for(const TPair<FName, int32>& total : totals){
        FS_BuildMaterialCost line;
        line.itemId = total.Key;
        line.quantity = total.Value;
        result.Add(line);
    }
    return result;
}

FTransform UDA_BlueprintDefinition::getSlotWorldTransform(const FS_BlueprintSlot& slot, const FTransform& siteTransform, const FTransform& secondTransform) const{
    const FTransform& origin = slot.atSecondEnd ? secondTransform : siteTransform;
    return slot.localTransform * origin;
}

FS_BlueprintRequirement UDA_BlueprintDefinition::getRequirement(int32 stepIndex, const TArray<int32>& filledSlotKeys) const{
    FS_BlueprintRequirement requirement;
    requirement.stepIndex = stepIndex;
    requirement.stepCount = steps.Num();
    requirement.isComplete = stepIndex >= steps.Num();
    if(requirement.isComplete){
        return requirement;
    }
    TMap<FName, int32> needs;
    const TArray<FS_BlueprintSlot>& slots = steps[stepIndex].slots;
    for(int32 slotIndex = 0; slotIndex < slots.Num(); slotIndex++){
        if(!filledSlotKeys.Contains(makeSlotKey(stepIndex, slotIndex))){
            needs.FindOrAdd(slots[slotIndex].acceptedItemId) += slots[slotIndex].quantity;
        }
    }
    for(const TPair<FName, int32>& need : needs){
        FS_BuildMaterialCost line;
        line.itemId = need.Key;
        line.quantity = need.Value;
        requirement.openStepNeeds.Add(line);
    }
    return requirement;
}

int32 UDA_BlueprintDefinition::findOpenSlotFor(int32 stepIndex, const TArray<int32>& filledSlotKeys, FName itemId) const{
    if(!steps.IsValidIndex(stepIndex)){
        return INDEX_NONE;
    }
    const TArray<FS_BlueprintSlot>& slots = steps[stepIndex].slots;
    for(int32 slotIndex = 0; slotIndex < slots.Num(); slotIndex++){
        if(slots[slotIndex].acceptedItemId == itemId && !filledSlotKeys.Contains(makeSlotKey(stepIndex, slotIndex))){
            return slotIndex;
        }
    }
    return INDEX_NONE;
}

bool UDA_BlueprintDefinition::isStepComplete(int32 stepIndex, const TArray<int32>& filledSlotKeys) const{
    if(!steps.IsValidIndex(stepIndex)){
        return true;
    }
    for(int32 slotIndex = 0; slotIndex < steps[stepIndex].slots.Num(); slotIndex++){
        if(!filledSlotKeys.Contains(makeSlotKey(stepIndex, slotIndex))){
            return false;
        }
    }
    return true;
}

#if WITH_EDITOR
EDataValidationResult UDA_BlueprintDefinition::IsDataValid(FDataValidationContext& Context) const{
    EDataValidationResult result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
    auto fail = [this, &Context, &result](const FString& text){
        Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *text)));
        result = EDataValidationResult::Invalid;
    };
    if(blueprintId.IsNone()){
        fail(TEXT("blueprintId is empty (Doc02 19.8)."));
    }
    if(tierNumber < 1){
        fail(TEXT("tierNumber must be 1 or higher (tablet tiers, T-1)."));
    }
    if(!tabletCategoryTag.IsValid()){
        fail(TEXT("a blueprint needs tabletCategoryTag: the tablet has no other way to place it in a category (T-2)."));
    }
    if(steps.Num() == 0 || getSlotCount() == 0){
        fail(TEXT("a blueprint needs at least one step with one slot (3.9)."));
    }
    for(int32 stepIndex = 0; stepIndex < steps.Num(); stepIndex++){
        for(const FS_BlueprintSlot& slot : steps[stepIndex].slots){
            if(slot.acceptedItemId.IsNone() || slot.pieceDefinitionId.IsNone()){
                fail(FString::Printf(TEXT("step %d has a slot without an item or a piece (BD10)."), stepIndex));
            }
            if(!FBuildingGeometry::isYawOnly(slot.localTransform.Rotator())){
                fail(FString::Printf(TEXT("step %d has a tilted slot: slots turn about Z only (BD4)."), stepIndex));
            }
        }
    }
    if(isLine && (lineDefinitionId.IsNone() || findSlot(lineEndSlotA.X, lineEndSlotA.Y) == nullptr || findSlot(lineEndSlotB.X, lineEndSlotB.Y) == nullptr)){
        fail(TEXT("a prebuilt line needs lineDefinitionId and two valid end slots (BD23)."));
    }
    // The step-order support test needs the piece catalog (support boxes): UBFL_BuildingValidation runs it.
    return result;
}
#endif

#include "ProcessingFramework/DA_ProcessingRecipe.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_ProcessingRecipe::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(recipeId.IsNone() || inputItemId.IsNone() || outputItemId.IsNone()){
        fail(TEXT("recipeId, inputItemId and outputItemId are required (B10 §6)."));
    }
    if(!requiredStationTag.IsValid()){
        fail(TEXT("requiredStationTag is required: a recipe runs only at a station that carries it (3.1)."));
    }
    if(!isGrowthType && durationSeconds <= 0){
        fail(TEXT("durationSeconds must be above zero for a timed recipe (PD7)."));
    }
    if(convertsContainerContents && (repeatWhileInputAvailable || isGrowthType)){
        fail(TEXT("a container recipe (boil) is a single timed job: no repeat mode, no growth (PD10)."));
    }
    if(isGrowthType && repeatWhileInputAvailable){
        fail(TEXT("a growth recipe is one seed, one crop (3.2): no repeat mode."));
    }
    // Cross-checks against the item catalog and between recipes: Awaken.Processing.Validate (PR15).
    return result;
}
#endif

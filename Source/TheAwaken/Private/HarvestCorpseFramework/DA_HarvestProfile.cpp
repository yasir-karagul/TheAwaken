#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_HarvestProfile::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    const auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(!archetypeTag.IsValid() || !archetypeTag.MatchesTag(T_Harvest_Archetype) || archetypeTag == T_Harvest_Archetype.GetTag()){
        fail(TEXT("archetypeTag must be under Harvest.Archetype (a leaf such as Animal.Deer, or a family such as Animal; HD6), not the root (B08 5)"));
    }
    if(yieldEntries.IsEmpty() && !includesCarriedWeapon){
        fail(TEXT("a profile with no yield entries and no carried weapon gives nothing (B08 3.1)"));
    }
    for(int32 index = 0; index < yieldEntries.Num(); index++){
        if(yieldEntries[index].itemId.IsNone() || yieldEntries[index].quantity < 1){
            fail(FString::Printf(TEXT("yieldEntries[%d] needs an item id and a quantity of at least 1 (B08 6)"), index));
        }
    }
    if(toolYieldMultiplier < bareHandedYieldMultiplier || toolDuration > bareHandedDuration){
        fail(TEXT("a tool must be at least as fast and give at least as much as bare hands (B08 3.2)"));
    }
    // Item ids are checked against the R01 catalog by Awaken.Harvest.Validate (HV13.1): the catalog does not exist in the editor check.
    return result;
}
#endif

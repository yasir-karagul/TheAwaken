#include "HarvestCorpseFramework/DA_TreeType.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_TreeType::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    const auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(treeTypeId.IsNone()){
        fail(TEXT("treeTypeId is empty (Doc02 19.3: it is part of the tree id)"));
    }
    if(standingMesh.IsNull() || stumpMesh.IsNull()){
        fail(TEXT("standingMesh and stumpMesh are required (B08 3.6: standing, a stump, or nothing)"));
    }
    if(regrowMinDays > regrowMaxDays){
        fail(TEXT("regrowMinDays is above regrowMaxDays (B08 3.5)"));
    }
    if(pieceItemId.IsNone()){
        fail(TEXT("pieceItemId is empty: a felled tree must give wood (B08 3.5)"));
    }
    return result;
}
#endif

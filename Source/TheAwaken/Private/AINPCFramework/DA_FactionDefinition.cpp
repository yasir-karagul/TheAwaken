// Private/AINPCFramework/DA_FactionDefinition.cpp
#include "AINPCFramework/DA_FactionDefinition.h"

FPrimaryAssetId UDA_FactionDefinition::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType(TEXT("FactionDefinition")), GetFName());
}

bool UDA_FactionDefinition::findRelation(const FGameplayTag& otherFactionTag, E_FactionRelationship& outRelation) const{
    for(const FS_FactionRelation& relation : relations){
        if(relation.otherFactionTag == otherFactionTag){
            outRelation = relation.relation;
            return true;
        }
    }
    return false;
}

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_FactionDefinition::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    if(!factionTag.IsValid()){
        context.AddError(FText::FromString(FString::Printf(TEXT("%s: factionTag is empty"), *GetName())));
        result = EDataValidationResult::Invalid;
    }
    TSet<FGameplayTag> seen;
    for(const FS_FactionRelation& relation : relations){
        if(!relation.otherFactionTag.IsValid() || relation.otherFactionTag == factionTag){
            context.AddError(FText::FromString(FString::Printf(TEXT("%s: a relation names no faction or the faction itself"), *GetName())));
            result = EDataValidationResult::Invalid;
        }
        if(seen.Contains(relation.otherFactionTag)){
            context.AddError(FText::FromString(FString::Printf(TEXT("%s: two relations toward %s"), *GetName(), *relation.otherFactionTag.ToString())));
            result = EDataValidationResult::Invalid;
        }
        seen.Add(relation.otherFactionTag);
    }
    return result;
}
#endif

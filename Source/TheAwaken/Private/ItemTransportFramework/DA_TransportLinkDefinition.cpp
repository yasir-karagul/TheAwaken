#include "ItemTransportFramework/DA_TransportLinkDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_TransportLinkDefinition::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(lineDefinitionId.IsNone()){
        fail(TEXT("lineDefinitionId is empty: it must be the B01 piece id of the line (TD2)."));
    }
    if(travelSpeed <= 0.0f){
        fail(TEXT("travelSpeed must be above zero (A104)."));
    }
    if(capacity < 1 || maxPacketsInTransit < 1){
        fail(TEXT("capacity and maxPacketsInTransit must be at least 1 (3.10)."));
    }
    if(maxDistance <= 0.0f){
        fail(TEXT("maxDistance must be above zero (Q1-Q21 amendment)."));
    }
    // The cross-check against the B01 piece (maxLineDistance, lineActorClass) needs the catalogs: Awaken.Transport.Validate (TR13).
    return result;
}
#endif

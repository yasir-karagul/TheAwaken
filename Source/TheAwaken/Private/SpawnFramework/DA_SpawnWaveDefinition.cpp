// Private/SpawnFramework/DA_SpawnWaveDefinition.cpp
#include "SpawnFramework/DA_SpawnWaveDefinition.h"

FPrimaryAssetId UDA_SpawnWaveDefinition::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType(TEXT("SpawnWaveDefinition")), GetFName());
}

void UDA_SpawnWaveDefinition::collectProblems(TArray<FString>& errors) const{
    const FString name = GetName();
    if(!populationGroupTag.IsValid()){
        errors.Add(FString::Printf(TEXT("%s: populationGroupTag is empty"), *name));
    }
    if(maxAlive < 1){
        errors.Add(FString::Printf(TEXT("%s: maxAlive is below 1"), *name));
    }
    if(entries.Num() == 0){
        errors.Add(FString::Printf(TEXT("%s: entries is empty"), *name));
    }
    for(int32 index = 0; index < entries.Num(); index++){
        if(!entries[index].unit.isValid()){
            errors.Add(FString::Printf(TEXT("%s: entries[%d] has no actor class or no profile"), *name, index));
        }
    }
}

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_SpawnWaveDefinition::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    TArray<FString> errors;
    collectProblems(errors);
    for(const FString& line : errors){
        context.AddError(FText::FromString(line));
    }
    return errors.Num() > 0 ? EDataValidationResult::Invalid : result;
}
#endif

// Private/SpawnFramework/DA_ZoneGarrison.cpp
#include "SpawnFramework/DA_ZoneGarrison.h"

FPrimaryAssetId UDA_ZoneGarrison::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType(TEXT("ZoneGarrison")), GetFName());
}

const FS_GarrisonStage* UDA_ZoneGarrison::activeStage(int64 daysPassed, int32 dayShift) const{
    const FS_GarrisonStage* active = nullptr;
    for(const FS_GarrisonStage& stage : stages){   // ordered by minDaysPassed (data check)
        const int64 firstDay = FMath::Max<int64>(0, static_cast<int64>(stage.minDaysPassed) - dayShift);
        if(firstDay <= daysPassed){
            active = &stage;   // the last qualifying stage wins; beyond the last stage it keeps applying (A93)
        }
    }
    return active;   // null: nothing may garrison yet (S5-F30)
}

void UDA_ZoneGarrison::collectProblems(TArray<FString>& errors, TArray<FString>& warnings) const{
    const FString name = GetName();
    if(zoneId.IsNone()){
        errors.Add(FString::Printf(TEXT("%s: zoneId is empty"), *name));
    }
    if(stages.Num() == 0){
        errors.Add(FString::Printf(TEXT("%s: stages is empty"), *name));
    }
    for(int32 index = 0; index < stages.Num(); index++){
        if(stages[index].entries.Num() == 0){
            errors.Add(FString::Printf(TEXT("%s: stage %d has no entry"), *name, index));
        }
        if(index > 0 && stages[index].minDaysPassed < stages[index - 1].minDaysPassed){
            errors.Add(FString::Printf(TEXT("%s: stage %d is not ordered by minDaysPassed"), *name, index));
        }
        for(int32 entry = 0; entry < stages[index].entries.Num(); entry++){
            if(!stages[index].entries[entry].unit.isValid()){
                errors.Add(FString::Printf(TEXT("%s: stage %d entry %d has no actor class or no profile"), *name, index, entry));
            }
        }
    }
    if(!dungeonId.IsNone() && !canRegarrison){
        warnings.Add(FString::Printf(TEXT("%s: canRegarrison is false on a dungeon garrison: the dungeon row's respawnsEnemies decides, not this field"), *name));
    }
}

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_ZoneGarrison::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    TArray<FString> errors;
    TArray<FString> warnings;
    collectProblems(errors, warnings);
    for(const FString& line : errors){
        context.AddError(FText::FromString(line));
    }
    for(const FString& line : warnings){
        context.AddWarning(FText::FromString(line));
    }
    return errors.Num() > 0 ? EDataValidationResult::Invalid : result;
}
#endif

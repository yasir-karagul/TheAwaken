#include "CheckpointRespawnFramework/DA_CheckpointList.h"
#include "CheckpointRespawnFramework/BFL_CheckpointValidation.h"
#include "CheckpointRespawnFramework/UCheckpointSettings.h"
#include "Engine/DataTable.h"
#include "Misc/DataValidation.h"

#if WITH_EDITOR
EDataValidationResult UDA_CheckpointList::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = CombineDataValidationResults(Super::IsDataValid(context), EDataValidationResult::Valid);
    TSet<FName> dungeonIds;
    if(const UDataTable* table = UCheckpointSettings::get()->dungeonTable.LoadSynchronous()){
        TArray<FS_DungeonDefinitionRow*> rows;
        table->GetAllRows<FS_DungeonDefinitionRow>(TEXT("Checkpoint list check"), rows);
        for(const FS_DungeonDefinitionRow* row : rows){
            if(row != nullptr){
                dungeonIds.Add(row->dungeonId);
            }
        }
    }
    TArray<FString> errors;
    TArray<FString> warnings;
    UBFL_CheckpointValidation::validateRecords(records, dungeonIds, errors, warnings);
    for(const FString& error : errors){
        context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *error)));
        result = EDataValidationResult::Invalid;
    }
    for(const FString& warning : warnings){
        context.AddWarning(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *warning)));
    }
    return result;
}
#endif

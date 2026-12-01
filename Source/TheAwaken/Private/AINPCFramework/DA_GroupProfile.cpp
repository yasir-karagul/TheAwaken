// Private/AINPCFramework/DA_GroupProfile.cpp
#include "AINPCFramework/DA_GroupProfile.h"

FPrimaryAssetId UDA_GroupProfile::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType(TEXT("GroupProfile")), GetFName());
}

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_GroupProfile::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    float totalWeight = 0.0f;
    for(const FS_LeaderDeathOutcomeRow& row : leaderDeathOutcomes){
        totalWeight += FMath::Max(0.0f, row.weight);
    }
    if(leaderDeathOutcomes.Num() > 0 && totalWeight <= 0.0f){
        context.AddError(FText::FromString(FString::Printf(TEXT("%s: leaderDeathOutcomes has no positive weight"), *GetName())));
        result = EDataValidationResult::Invalid;
    }
    return result;
}
#endif

#include "UIHUDSettingsFramework/DA_SettingsConfig.h"

FPrimaryAssetId UDA_SettingsConfig::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType("SettingsConfig"), GetFName());
}

const FS_SettingsValueRange* UDA_SettingsConfig::findRange(E_SettingsValue value) const{
    for(int32 index = 0; index < valueRanges.Num(); index++){
        if(valueRanges[index].value == value){
            return &valueRanges[index];
        }
    }
    return nullptr;
}

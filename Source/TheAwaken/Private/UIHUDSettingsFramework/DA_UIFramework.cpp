#include "UIHUDSettingsFramework/DA_UIScreenRegistry.h"
#include "UIHUDSettingsFramework/DA_HUDElement.h"
#include "UIHUDSettingsFramework/DA_UIConfig.h"

// The three small data asset classes share this file (one tiny function each).

const FS_UIScreenEntry* UDA_UIScreenRegistry::findScreen(const FGameplayTag& screenTag) const{
    for(int32 index = 0; index < screens.Num(); index++){
        if(screens[index].screenTag == screenTag){
            return &screens[index];
        }
    }
    return nullptr;
}

FPrimaryAssetId UDA_UIScreenRegistry::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType("UIScreenRegistry"), GetFName());
}

bool UDA_HUDElement::warnsAtFraction(float current, float maximum) const{
    return warningFraction > 0.0f && maximum > 0.0f && (current / maximum) <= warningFraction;
}

bool UDA_HUDElement::warnsAtTier(int32 tier) const{
    return warningTier >= 0 && tier >= warningTier;
}

FPrimaryAssetId UDA_HUDElement::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType("UIHUDElement"), GetFName());
}

UDA_UIConfig::UDA_UIConfig(){
    noticeOrderByKind.Add(E_UINoticeKind::SaveFailed, 0);
    noticeOrderByKind.Add(E_UINoticeKind::Refusal, 1);
    noticeOrderByKind.Add(E_UINoticeKind::WorldOlderThanCharacter, 2);
    noticeOrderByKind.Add(E_UINoticeKind::ItemDidNotFit, 3);
    noticeOrderByKind.Add(E_UINoticeKind::Unlocked, 4);
    noticeOrderByKind.Add(E_UINoticeKind::SaveSucceeded, 5);

    bagWaterProbeForwardCentimeters.Add(0.0f);
    bagWaterProbeForwardCentimeters.Add(60.0f);
    bagWaterProbeForwardCentimeters.Add(120.0f);
}

FPrimaryAssetId UDA_UIConfig::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType("UIConfig"), GetFName());
}

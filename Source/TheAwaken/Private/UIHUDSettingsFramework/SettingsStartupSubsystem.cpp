#include "UIHUDSettingsFramework/SettingsStartupSubsystem.h"
#include "UIHUDSettingsFramework/AwakenGameUserSettings.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"

void USettingsStartupSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);

    UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings != nullptr){
        settings->applyNonNativeSettings();
    }else{
        // The project's Game User Settings Class is not UAwakenGameUserSettings (Step 13.4).
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] Settings: the Game User Settings Class is not AwakenGameUserSettings"), *getUIRoleName(GetWorld()));
    }
}

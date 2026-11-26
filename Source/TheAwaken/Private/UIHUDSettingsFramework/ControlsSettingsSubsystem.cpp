#include "UIHUDSettingsFramework/ControlsSettingsSubsystem.h"
#include "UIHUDSettingsFramework/AwakenGameUserSettings.h"
#include "UIHUDSettingsFramework/DA_SettingsConfig.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/AwakenUISettings.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
// The guide's file used UDA_UIConfig without including it.
#include "UIHUDSettingsFramework/DA_UIConfig.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedInputLibrary.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "InputMappingContext.h"

// Every Enhanced Input user-settings call in this file is from the 5.x API and is listed in the guide's
// Appendix F.1 for confirmation against the 5.8 headers.

UEnhancedInputUserSettings* UControlsSettingsSubsystem::getUserSettings() const{
    const ULocalPlayer* localPlayer = GetLocalPlayer();
    const UEnhancedInputLocalPlayerSubsystem* input = (localPlayer != nullptr) ? localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    return (input != nullptr) ? input->GetUserSettings() : nullptr;
}

TArray<const UInputMappingContext*> UControlsSettingsSubsystem::collectContexts(bool fixedOnly) const{
    TArray<const UInputMappingContext*> result;
    // The guide's file read config->uiConfig from the UI settings object; the member is called config.
    const UDA_UIConfig* config = GetDefault<UAwakenUISettings>()->config.LoadSynchronous();
    if(config == nullptr){
        return result;
    }
    const UInputMappingContext* globalContext = config->globalContext.LoadSynchronous();

    // The contexts of every input mode (DA_UIConfig, Step 5.1). IMC_UIGlobal holds the fixed actions.
    for(const TPair<E_UIInputMode, FS_UIModeContexts>& pair : config->contextsByMode){
        for(const TSoftObjectPtr<UInputMappingContext>& soft : pair.Value.contexts){
            const UInputMappingContext* context = soft.LoadSynchronous();
            if(context != nullptr && (context == globalContext) == fixedOnly){
                result.AddUnique(context);
            }
        }
    }

    // The global context may sit outside contextsByMode (alwaysOnContexts or its own slot): the fixed
    // actions must be found either way.
    if(fixedOnly && globalContext != nullptr){
        result.AddUnique(globalContext);
    }
    return result;
}

void UControlsSettingsSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    if(userSettings == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Controls: no Enhanced Input user settings (is 'Enable User Settings' on?)"), *getUIRoleName(nullptr));
        return;
    }
    // Register every rebindable context so that inactive ones are listed too.
    for(const UInputMappingContext* context : collectContexts(false)){
        userSettings->RegisterInputMappingContext(context);
    }
}

TArray<FS_ControlsRow> UControlsSettingsSubsystem::getRows() const{
    TArray<FS_ControlsRow> rows;
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    const UDA_SettingsConfig* config = GetDefault<UAwakenUISettings>()->settingsConfig.LoadSynchronous();
    if(userSettings == nullptr || userSettings->GetActiveKeyProfile() == nullptr){
        return rows;
    }
    // One row per mapping name; the first key that is not a gamepad key is the keyboard key,
    // the first gamepad key is the gamepad key.
    for(const TPair<FName, FKeyMappingRow>& pair : userSettings->GetActiveKeyProfile()->GetPlayerMappingRows()){
        FS_ControlsRow row;
        row.mappingName = pair.Key;
        for(const FPlayerKeyMapping& mapping : pair.Value.Mappings){
            row.category = FName(*mapping.GetDisplayCategory().ToString());
            const FKey key = mapping.GetCurrentKey();
            if(key.IsGamepadKey()){
                if(!row.gamepadKey.IsValid()){
                    row.gamepadKey = key;
                }
            }else{
                if(!row.keyboardKey.IsValid()){
                    row.keyboardKey = key;
                }
            }
        }
        const FName* labelKey = (config != nullptr) ? config->actionTextKeys.Find(pair.Key) : nullptr;
        row.labelKey = (labelKey != nullptr) ? *labelKey : pair.Key;   // no entry: the panel shows [name] (R10)
        rows.Add(row);
    }
    return rows;
}

bool UControlsSettingsSubsystem::isKeyReserved(const FKey& key) const{
    for(const UInputMappingContext* context : collectContexts(true)){
        for(const FEnhancedActionKeyMapping& mapping : context->GetMappings()){
            if(mapping.Key == key){
                return true;
            }
        }
    }
    return false;
}

FName UControlsSettingsSubsystem::findConflict(FName mappingName, const FKey& newKey) const{
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    if(userSettings == nullptr || userSettings->GetActiveKeyProfile() == nullptr){
        return NAME_None;
    }
    // Same key, another mapping name. Contexts that are never active together may share a key:
    // keep that rule in one place by comparing only inside the same active set (Step 5.1).
    // First version: any other mapping with this key is a conflict. (Left as the guide has it: see
    // the review notes; the "active together" refinement needs the context sets to exist.)
    for(const TPair<FName, FKeyMappingRow>& pair : userSettings->GetActiveKeyProfile()->GetPlayerMappingRows()){
        if(pair.Key == mappingName){
            continue;
        }
        for(const FPlayerKeyMapping& mapping : pair.Value.Mappings){
            if(mapping.GetCurrentKey() == newKey){
                return pair.Key;
            }
        }
    }
    return NAME_None;
}

FGameplayTag UControlsSettingsSubsystem::tryRebind(FName mappingName, bool gamepad, FKey newKey){
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    if(userSettings == nullptr){
        return FGameplayTag();
    }
    if(isKeyReserved(newKey)){
        return T_Reason_Settings_KeyReserved;
    }
    FMapPlayerKeyArgs args;
    args.MappingName = mappingName;
    args.NewKey = newKey;
    // Slot: the keyboard key is the first slot and the gamepad key is the second (confirm, F.1).
    args.Slot = gamepad ? EPlayerMappableKeySlot::Second : EPlayerMappableKeySlot::First;
    FGameplayTagContainer failure;
    userSettings->MapPlayerKey(args, failure);
    if(!failure.IsEmpty()){
        return failure.First();
    }
    userSettings->ApplySettings();
    userSettings->SaveSettings();
    if(UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get()){
        settings->broadcastChanged();
    }
    onRowsChanged.Broadcast();
    return FGameplayTag();
}

void UControlsSettingsSubsystem::resetAll(){
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    if(userSettings == nullptr){
        return;
    }
    // The engine object owns its file, so only the reset and the save are needed.
    FGameplayTagContainer failureReason;
    // The FGameplayTag overload is deprecated in 5.8; the FString one takes the profile id of the active key profile.
    userSettings->ResetKeyProfileIdToDefault(userSettings->GetActiveKeyProfileId(), failureReason);
    if(!failureReason.IsEmpty()){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Controls: resetting the key profile was refused: %s"), *getUIRoleName(GetWorld()), *failureReason.ToString());
    }
    userSettings->ApplySettings();
    userSettings->SaveSettings();
    if(UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get()){
        settings->broadcastChanged();
    }
    onRowsChanged.Broadcast();
}

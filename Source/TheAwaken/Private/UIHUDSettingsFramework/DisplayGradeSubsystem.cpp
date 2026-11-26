#include "UIHUDSettingsFramework/DisplayGradeSubsystem.h"
#include "UIHUDSettingsFramework/AwakenGameUserSettings.h"
#include "UIHUDSettingsFramework/DA_SettingsConfig.h"
#include "UIHUDSettingsFramework/AwakenUISettings.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/GameInstance.h"

bool UDisplayGradeSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    // No grade on a dedicated server (no screen) or in an editor preview world.
    return world != nullptr && world->IsGameWorld() && world->GetNetMode() != NM_DedicatedServer;
}

void UDisplayGradeSubsystem::OnWorldBeginPlay(UWorld& world){
    Super::OnWorldBeginPlay(world);
    const UDA_SettingsConfig* config = GetDefault<UAwakenUISettings>()->settingsConfig.LoadSynchronous();
    UMaterialInterface* base = (config != nullptr) ? config->displayGradeMaterial.LoadSynchronous() : nullptr;
    if(base == nullptr){
        return; // the grade material is an art task; until it exists there is no grade
    }
    FActorSpawnParameters parameters;
    volume = world.SpawnActor<APostProcessVolume>(parameters);
    if(volume == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Display grade: the post-process volume could not be spawned"), *getUIRoleName(&world));
        return;
    }
    volume->bUnbound = true;
    volume->Priority = 1000.0f;
    material = UMaterialInstanceDynamic::Create(base, this);
    volume->Settings.AddBlendable(material, 1.0f);
    if(UGameInstance* gameInstance = world.GetGameInstance()){
        if(UGameplayMessageSubsystem* router = gameInstance->GetSubsystem<UGameplayMessageSubsystem>()){
            listenerHandle = router->RegisterListener(T_Settings_Changed, this, &UDisplayGradeSubsystem::onSettingsChanged);
        }
    }
    refresh();
}

void UDisplayGradeSubsystem::Deinitialize(){
    listenerHandle.Unregister();
    Super::Deinitialize();
}

void UDisplayGradeSubsystem::onSettingsChanged(FGameplayTag channel, const FS_SettingsChangedMessage& message){
    refresh();
}

void UDisplayGradeSubsystem::refresh(){
    UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings == nullptr || material == nullptr){
        return;
    }
    // SDR only: with HDR on the three values must not grade the image.
    const bool grade = !settings->IsHDREnabled();
    material->SetScalarParameterValue(TEXT("Brightness"), grade ? settings->getValue(E_SettingsValue::Brightness) : 1.0f);
    material->SetScalarParameterValue(TEXT("Saturation"), grade ? settings->getValue(E_SettingsValue::Saturation) : 1.0f);
    material->SetScalarParameterValue(TEXT("Contrast"), grade ? settings->getValue(E_SettingsValue::Contrast) : 1.0f);
}

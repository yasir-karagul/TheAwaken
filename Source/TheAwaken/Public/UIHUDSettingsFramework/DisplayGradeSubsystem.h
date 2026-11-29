#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"
#include "DisplayGradeSubsystem.generated.h"

class APostProcessVolume;
class UMaterialInstanceDynamic;

// Brightness, Saturation, Contrast (Step 13.6, PROPOSED). One unbound post-process volume holding a
// dynamic material instance of DA_SettingsConfig.displayGradeMaterial. SDR only. It does not poll:
// it updates the material from Settings.Changed only.
UCLASS()
class THEAWAKEN_API UDisplayGradeSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void OnWorldBeginPlay(UWorld& world) override;
    virtual void Deinitialize() override;

    // Reads the three values and the HDR state and writes the material. Called on start and on Settings.Changed.
    void refresh();

private:
    void onSettingsChanged(FGameplayTag channel, const FS_SettingsChangedMessage& message);

    UPROPERTY()
    TObjectPtr<APostProcessVolume> volume;

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> material;

    FGameplayMessageListenerHandle listenerHandle;
};

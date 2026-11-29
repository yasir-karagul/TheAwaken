#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "VFXCosmeticBridge.generated.h"

struct FS_CosmeticEvent;

UCLASS()
class THEAWAKEN_API UVFXCosmeticBridge : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

private:
    void onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& cosmeticEvent);

    FGameplayMessageListenerHandle listenerHandle;
};

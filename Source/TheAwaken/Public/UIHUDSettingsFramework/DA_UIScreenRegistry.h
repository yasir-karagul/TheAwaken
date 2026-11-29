#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"
#include "DA_UIScreenRegistry.generated.h"

// One row per screen tag (B17 3.14, 3.5). The widget class is loaded when the screen first opens.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_UIScreenRegistry : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FS_UIScreenEntry> screens;

    const FS_UIScreenEntry* findScreen(const FGameplayTag& screenTag) const;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "GameplayTagContainer.h"
#include "InputCoreTypes.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/04Delegates/D_UIHUDSettingsFramework.h"
#include "ControlsSettingsSubsystem.generated.h"

class UEnhancedInputUserSettings;
class UInputMappingContext;

// The Controls tab's data (Step 13.9): rows, rebinding, reset, the reserved-key rule. Enhanced Input user
// settings belong to each local player, so this is a local-player subsystem, separate from the settings class.
UCLASS()
class THEAWAKEN_API UControlsSettingsSubsystem : public ULocalPlayerSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;

    // Rows for the Controls tab, already filtered to rebindable actions (the fixed ones are never in it).
    UFUNCTION(BlueprintCallable, Category="Controls")
    TArray<FS_ControlsRow> getRows() const;

    // Returns an empty tag when the key was mapped; else the refusal reason.
    UFUNCTION(BlueprintCallable, Category="Controls")
    FGameplayTag tryRebind(FName mappingName, bool gamepad, FKey newKey);

    UFUNCTION(BlueprintCallable, Category="Controls")
    void resetAll();          // profile back to default; the engine's own file is rewritten

    bool isKeyReserved(const FKey& key) const;
    FName findConflict(FName mappingName, const FKey& newKey) const;

    // Raised after a rebind or a reset so the Controls tab can rebuild (AWAKEN addition; the type is in D_SettingsFramework.h).
    UPROPERTY(BlueprintAssignable)
    FD_ControlsRowsChanged onRowsChanged;

private:
    UEnhancedInputUserSettings* getUserSettings() const;

    // The contexts of the fixed actions (IMC_UIGlobal) and the rebindable ones, from DA_UIConfig.
    TArray<const UInputMappingContext*> collectContexts(bool fixedOnly) const;
};

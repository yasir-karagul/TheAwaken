#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SettingsStartupSubsystem.generated.h"

// Step 13.5: the engine does not restore the settings' console variables by itself, so they are applied once
// when the game instance starts, before any widget exists. A game instance subsystem is used because this
// project has no UAwakenGameInstance class (every game-instance task of the project is a subsystem), so no
// "Game Instance Class" project setting has to change.
UCLASS()
class THEAWAKEN_API USettingsStartupSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
};

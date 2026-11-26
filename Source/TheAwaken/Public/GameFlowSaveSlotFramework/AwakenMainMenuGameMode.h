#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "AwakenMainMenuGameMode.generated.h"

/** Doc B06. The GameMode of the Main Menu level. No pawn, no restore. It tells the Game Flow subsystem that the menu is up. */
UCLASS()
class THEAWAKEN_API AAwakenMainMenuGameMode : public AGameModeBase{
    GENERATED_BODY()

public:
    AAwakenMainMenuGameMode();
    virtual void BeginPlay() override;
};

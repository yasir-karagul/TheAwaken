// Public/GameFrameworkClassTable/AwakenNetSettings.h
// D5 and D3 (FIX-16, FIX-4): network numbers of the B19 class-table actors that have no settings class of their own. Project Settings ->
// Game -> Awaken Net, saved in DefaultGame.ini. Every value is a starting value, to be tested.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AwakenNetSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Net"))
class THEAWAKEN_API UAwakenNetSettings : public UDeveloperSettings{
    GENERATED_BODY()
public:
    UAwakenNetSettings(){
        CategoryName = TEXT("Game");
    }

    /** D5 (OPT-CLS-001): how often each PlayerState is considered for every guest. Was 100 Hz (above the frame rate). Start at 30, lower toward
     *  10 after testing. Discrete changes (a hit, equip, life state) call ForceNetUpdate and stay immediate. */
    UPROPERTY(Config, EditAnywhere, Category = "PlayerState", meta = (ClampMin = "2", Units = "Hz")) float playerStateNetRate = 30.0f;
    /** D5: never lower than this, so nothing goes stale. */
    UPROPERTY(Config, EditAnywhere, Category = "PlayerState", meta = (ClampMin = "1", Units = "Hz")) float playerStateMinNetRate = 2.0f;

    /** D3: the net cull distance of a player character. Starting value 300 m (the D3 test value; the engine default was 150 m).
     *  0 = the engine default. Players never sleep, so a longer distance costs the host movement updates for every player to every
     *  guest: test it with 8 players before release. */
    UPROPERTY(Config, EditAnywhere, Category = "Player Character", meta = (ClampMin = "0", Units = "cm")) float playerCharacterCullDistanceCm = 30000.0f;

    static const UAwakenNetSettings* get(){
        return GetDefault<UAwakenNetSettings>();
    }
};

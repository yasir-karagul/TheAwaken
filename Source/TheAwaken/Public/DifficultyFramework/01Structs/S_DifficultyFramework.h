// Difficulty Framework (Doc B13): structs.
// One file per category (Doc02 20.3). Public because other frameworks include them.
#pragma once

#include "CoreMinimal.h"
#include "DifficultyFramework/00Enums/E_DifficultyFramework.h"
#include "S_DifficultyFramework.generated.h"

// The four Peaceful switches (Doc B13 3.4). Shown as S_PeacefulOptions in the editor.
// True means that meter is ACTIVE (it ticks). False means switched off.
// PROPOSED polarity, matching Doc B13 3.4: a switched-off meter does not tick.
// They are chosen before the server is created and never change afterwards.
USTRUCT(BlueprintType)
struct FS_PeacefulOptions{
    GENERATED_BODY()

    // The guide gives no defaults (the menu sets all four explicitly at new game, step 11).
    // True is the neutral value: a meter that behaves like the normal game.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool hunger = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool thirst = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool tiredness = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool illness = true;

    bool operator==(const FS_PeacefulOptions& other) const{
        return hunger == other.hunger
            && thirst == other.thirst
            && tiredness == other.tiredness
            && illness == other.illness;
    }

    bool operator!=(const FS_PeacefulOptions& other) const{
        return !(*this == other);
    }
};

// The snapshot Save stores for this framework (Doc02 9, Doc R13 3.7). Name PROPOSED.
// Profile values are data and are never part of it.
USTRUCT(BlueprintType)
struct FS_DifficultySaveRecord{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_Difficulty difficulty = E_Difficulty::Normal;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FS_PeacefulOptions peacefulOptions;
};

// The payload of the Difficulty.Changed message. Name PROPOSED.
USTRUCT(BlueprintType)
struct FS_DifficultyChanged{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_Difficulty oldDifficulty = E_Difficulty::Normal;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_Difficulty newDifficulty = E_Difficulty::Normal;
};

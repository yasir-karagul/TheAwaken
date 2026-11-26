#pragma once

#include "CoreMinimal.h"
#include "E_AudioFramework.generated.h"

// Doc R09 3.8. Small and closed: the music state machine switches on it.
UENUM(BlueprintType)
enum class E_MusicState : uint8{
    Menu,
    Calm,
    Tension,
    Combat,
    Scene,
    None    // entered only by a hard silence request, left on the next music-state request (Doc R09 3.8)
};

// Doc R09 3.7. Written lowest first so a higher class compares greater: Dialogue cuts Combat cuts Ambient.
UENUM(BlueprintType)
enum class E_VoicePriority : uint8{
    Ambient,
    Combat,
    Dialogue
};

// How a message row plays its sound (Doc R09 3.3, the "space" column of DT_AudioMapping).
UENUM(BlueprintType)
enum class E_AudioSpace : uint8{
    AtLocation,
    AttachedToInstigator,
    TwoD
};

// What a sound definition does with the Magnitude of a cosmetic event (Doc R09 3.3).
UENUM(BlueprintType)
enum class E_AudioMagnitudeUse : uint8{
    None,
    Volume,
    Pitch
};

// The result carried by Audio.Voice.Ended (Doc R09 3.7, item 116).
UENUM(BlueprintType)
enum class E_VoiceEndResult : uint8{
    Finished,
    Interrupted
};

// The inputs a looping ambience bed can bind to a MetaSound parameter (Doc R09 3.9, Step 12).
UENUM(BlueprintType)
enum class E_AmbienceInput : uint8{
    Phase,
    Season,
    WeatherType,
    WeatherStrength,
    Wind,
    Shelter,
    WaterCloseness
};

// What one enemy reports to the danger estimate (Doc B12 3.11a replicates it per enemy, Step 11).
UENUM(BlueprintType)
enum class E_AudioDangerLevel : uint8{
    Idle,
    Aware,
    Fighting
};

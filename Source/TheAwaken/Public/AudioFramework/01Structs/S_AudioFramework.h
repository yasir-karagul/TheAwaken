#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "AudioFramework/00Enums/E_AudioFramework.h"
#include "TimeFramework/00Enums/E_TimeFramework.h"
#include "WeatherFramework/00Enums/E_WeatherFramework.h"
#include "S_AudioFramework.generated.h"

class AActor;
class UAudioComponent;
class UPhysicalMaterial;
class USoundBase;

// An id and a weak pointer to the playing sound (Doc R09 4). id 0 is invalid.
USTRUCT(BlueprintType)
struct FS_SoundHandle{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    int32 id = 0;

    UPROPERTY(BlueprintReadOnly)
    TWeakObjectPtr<UAudioComponent> component;

    bool isValid() const{
        return id != 0;
    }
};

// What every request returns: the handle, or the reason it failed (Doc02 6). On a machine with no audio output
// or on a dedicated server the handle is invalid and failReason stays empty, because nothing went wrong.
USTRUCT(BlueprintType)
struct FS_AudioResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FS_SoundHandle handle;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag failReason;
};

// One row of DT_AudioMapping: a message becomes a sound (Doc R09 3.4). The row name is free.
USTRUCT(BlueprintType)
struct FS_AudioMappingRow : public FTableRowBase{
    GENERATED_BODY()

    // The message channel, for example Cosmetic.Received or Weather.Changed. Server-only channels are refused by the data check.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag sourceMessageTag;

    // For Cosmetic.Received this is the event tag (Cosmetic.Event.Combat.Hit). Otherwise it is the payload tag the adapter reports, or empty.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag payloadTag;

    // The payload value filter: the adapter reports one number (a tier, a magnitude). The row matches inside this range.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float minValue = -1000000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float maxValue = 1000000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(Categories="Audio.Sound"))
    FGameplayTag soundTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(Categories="Audio.Source"))
    FGameplayTag sourceTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_AudioSpace space = E_AudioSpace::AtLocation;

    // A limit of plays per second for this row. 0 means no limit.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0"))
    int32 maxPerSecond = 0;
};

// The messages Audio itself raises, one struct per channel as the project does (Doc B06 decision D10).
USTRUCT(BlueprintType)
struct FS_AudioVoiceStartedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    TWeakObjectPtr<AActor> speaker;

    UPROPERTY(BlueprintReadOnly)
    FName textKey;

    UPROPERTY(BlueprintReadOnly)
    float durationSeconds = 0.0f;
};

USTRUCT(BlueprintType)
struct FS_AudioVoiceEndedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    TWeakObjectPtr<AActor> speaker;

    UPROPERTY(BlueprintReadOnly)
    FName textKey;

    UPROPERTY(BlueprintReadOnly)
    E_VoiceEndResult result = E_VoiceEndResult::Finished;
};

USTRUCT(BlueprintType)
struct FS_AudioMusicStateMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_MusicState oldState = E_MusicState::Menu;

    UPROPERTY(BlueprintReadOnly)
    E_MusicState newState = E_MusicState::Menu;
};

// Not reflected. What a message adapter (Step 8) hands to the one mapping function.
struct FS_AudioMessageContext{
    FGameplayTag channel;
    FGameplayTag payloadTag;
    float value = 0.0f;
    bool hasLocation = false;
    FVector location = FVector::ZeroVector;
    TWeakObjectPtr<AActor> instigator;
    float magnitude = 0.0f;
};

// Not reflected. One enemy as the danger estimate sees it (Step 11).
struct FS_DangerSample{
    E_AudioDangerLevel level = E_AudioDangerLevel::Idle;
    float weight = 0.0f;
    float distance = 0.0f;
};

// Not reflected. One voice for the drop rule (Step 9). The new voice is the last entry of the list.
struct FS_VoiceCandidate{
    E_VoicePriority priority = E_VoicePriority::Ambient;
    float distance = 0.0f;       // from the listener
    double startTime = 0.0;      // the new voice carries the newest time
};

// Not reflected. What the music decision reads (Step 13).
struct FS_MusicInput{
    bool isSceneActive = false;
    bool isInMenu = false;
    bool isInWorld = false;
    bool isSilenceHeld = false;
    float danger = 0.0f;
    bool isTensionLocation = false;
    E_MusicState current = E_MusicState::None;
    double secondsInCurrent = 0.0;
};

// Not reflected. The world values a music rule can be conditioned on (Step 13). hasWorldValues is false in the menu,
// where no clock and no weather exist: a rule with a phase, season or weather condition then never matches.
struct FS_MusicContext{
    bool hasWorldValues = false;
    E_DayNightPhase phase = E_DayNightPhase::Day;
    E_Season season = E_Season::Spring;
    E_WeatherType weather = E_WeatherType::Clear;
    FGameplayTag locationTag;   // the active audio zone's location tag
    FGameplayTag sceneTag;      // the musicStateTag of the playing cinematic scene
};

// One line of a voice pool (Step 4, Doc R09 3.3).
USTRUCT(BlueprintType)
struct FS_VoiceLine{
    GENERATED_BODY()

    // The default voice. Empty means a text-only line.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundBase> sound;

    // The key of the subtitle text in Doc R10.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName textKey;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName speakerLabel;

    // A voice per culture, used instead of sound when ULocalizationService::hasVoice(culture) is true (Step 9).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TMap<FName, TSoftObjectPtr<USoundBase>> soundByCulture;
};

// One entry of DA_SurfaceMap (Step 10): a physical material turned into an Audio.Surface.* tag.
USTRUCT(BlueprintType)
struct FS_SurfaceEntry{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TSoftObjectPtr<UPhysicalMaterial> material;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(Categories="Audio.Surface"))
    FGameplayTag surfaceTag;

    // True for ground that snow covers (grass, dirt, stone). A wood floor of a building piece is false, so it keeps its sound (Doc R09 3.6).
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool isCoveredBySnow = false;
};

// One row of DT_Footsteps (Step 10).
USTRUCT(BlueprintType)
struct FS_FootstepRow : public FTableRowBase{
    GENERATED_BODY()

    // The locomotion state this row is for: walk, sprint, crouch, land, swim. The tag is set on the notify itself.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag stateTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(Categories="Audio.Surface"))
    FGameplayTag surfaceTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(Categories="Audio.Sound"))
    FGameplayTag soundTag;

    // 0 to 1. Becomes the Magnitude of the request, so a sprint is loud and a crouch quiet (Doc R09 3.6).
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.0", ClampMax="1.0"))
    float magnitude = 1.0f;
};

// One binding of a looping ambience bed: an input of the game to a MetaSound parameter (Step 4, Step 12).
USTRUCT(BlueprintType)
struct FS_AmbienceBinding{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_AmbienceInput input = E_AmbienceInput::Phase;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName parameterName;
};

// One rule of DA_MusicRules (Step 13). The conditions are optional: an empty list or tag means "any".
// A rule with no condition is the default rule of its state. The most specific matching rule wins.
USTRUCT(BlueprintType)
struct FS_MusicRule{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_MusicState state = E_MusicState::Calm;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<E_DayNightPhase> phases;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<E_Season> seasons;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<E_WeatherType> weatherTypes;

    // Matches when the active audio zone's location tag matches one of these (forest, rock face, base, cave).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTagContainer locationTags;

    // Only for the Scene state: matches the musicStateTag of the cinematic scene.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag sceneTag;

    // Empty on a Scene rule means silence for that scene (Step 13).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundBase> track;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", Units="s"))
    float crossfadeSeconds = 3.0f;
};

// One stinger: a short one-shot over the current track (Step 13).
USTRUCT(BlueprintType)
struct FS_MusicStinger{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Categories="Audio.Music.Stinger"))
    FGameplayTag stingerTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundBase> sound;

    // How long the current layer is ducked. 0 or less uses UDA_AudioTuning::stingerDuckSeconds.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Units="s"))
    float duckSeconds = 0.0f;
};

// Not reflected. One line of the mix stack for the debug view and ListMixes (Step 15).
struct FS_MixInfo{
    int32 id = 0;
    FGameplayTag mixTag;
    int32 priority = 0;
    double secondsSinceStart = 0.0;
    FName pushedBy;
    bool isWinner = false;
};

// Not reflected. One playing voice for the debug view and ListVoices (Step 15).
struct FS_VoiceInfo{
    FName speakerName;
    FGameplayTag voiceTag;
    E_VoicePriority priority = E_VoicePriority::Ambient;
    double secondsPlaying = 0.0;
    float durationSeconds = 0.0f;
    bool wouldBeDropped = false;
};

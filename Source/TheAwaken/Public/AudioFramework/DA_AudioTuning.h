#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "WeatherFramework/00Enums/E_WeatherFramework.h"
#include "DA_AudioTuning.generated.h"

class UDA_AmbienceBed;
class UDA_MusicRules;
class UDA_SurfaceMap;
class UDataTable;
class USoundClass;
class USoundMix;

// Every number of the Audio framework in one asset (Doc02 19.7, Doc R09 3.12). The code holds no number of its own.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_AudioTuning : public UDataAsset{
    GENERATED_BODY()

public:
    // ---- Data the framework reads (Step 5)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
    TSoftObjectPtr<UDataTable> mappingTable;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
    TSoftObjectPtr<UDataTable> footstepTable;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
    TSoftObjectPtr<UDA_SurfaceMap> surfaceMap;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
    TSoftObjectPtr<UDA_MusicRules> musicRules;

    // ---- The six sound classes and the mix the user sliders write into (Step 7)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Classes")
    TSoftObjectPtr<USoundClass> masterClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Classes")
    TSoftObjectPtr<USoundClass> musicClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Classes")
    TSoftObjectPtr<USoundClass> effectsClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Classes")
    TSoftObjectPtr<USoundClass> voiceClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Classes")
    TSoftObjectPtr<USoundClass> ambientClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Classes")
    TSoftObjectPtr<USoundClass> uiClass;

    // Empty at rest. The code writes the player's volume sliders into it as class overrides.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Classes")
    TSoftObjectPtr<USoundMix> userVolumesMix;

    // ---- Voices and cover (Steps 7, 9)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Voice", meta=(ClampMin="1"))
    int32 maxVoices = 4;

    // A voice farther from the listener than this does not count toward maxVoices. The one distance of Audio:
    // B21 reads the same value for the hearing distance of a cosmetic event (Step 6).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Voice", meta=(ClampMin="0.0", Units="cm"))
    float hearingDistance = 3000.0f;

    // S5-F37, PROPOSED by the Doc R16 guide (problem 16): R16's ambient barks stop when maxBarksInArea barks are still playing
    // within barkAreaRadiusCm. The numbers stay with R09. PLACEHOLDER (grey-box).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Voice", meta=(ClampMin="0.0", Units="cm"))
    float barkAreaRadiusCm = 2000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Voice", meta=(ClampMin="1"))
    int32 maxBarksInArea = 2;

    // How long a line without a sound stays "playing" before Audio.Voice.Ended (Step 9).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Voice", meta=(ClampMin="0.0", Units="s"))
    float textOnlyLineSeconds = 3.0f;

    // The Voice Duck stays this long after the last Combat or Dialogue voice, so it does not flutter between two lines.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Voice", meta=(ClampMin="0.0", Units="s"))
    float mixReleaseDelaySeconds = 0.5f;

    // Sources that may play while the loading cover is up (Step 7). Everything else is skipped.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover")
    TArray<FGameplayTag> coverExemptSources;

    // The gate opens by itself after this, with a warning, if Loading.Finished never comes.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover", meta=(ClampMin="1.0", Units="s"))
    float coverGateTimeoutSeconds = 30.0f;

    // Occlusion is only evaluated inside this radius of the player (Doc R09 3.5). Keep it in step with the falloff end of the attenuation presets.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Voice", meta=(ClampMin="0.0", Units="cm"))
    float occlusionRadius = 2000.0f;

    // ---- Danger estimate (Step 11)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Danger", meta=(ClampMin="0.0", Units="cm"))
    float dangerRadius = 3000.0f;

    // The weighted sum that counts as full danger (1.0). A lone Fighting wolf of weight 1 reaches it at 1.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Danger", meta=(ClampMin="0.01"))
    float fullScore = 3.0f;

    // An Aware enemy counts this fraction of a Fighting one.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Danger", meta=(ClampMin="0.0", ClampMax="1.0"))
    float awareFactor = 0.3f;

    // The estimate opens above dangerEnter and closes below dangerExit. dangerExit must not exceed dangerEnter.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Danger", meta=(ClampMin="0.0", ClampMax="1.0"))
    float dangerEnter = 0.15f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Danger", meta=(ClampMin="0.0", ClampMax="1.0"))
    float dangerExit = 0.05f;

    // The estimate may fall only this long after the last sample above dangerExit.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Danger", meta=(ClampMin="0.0", Units="s"))
    float dangerHoldSeconds = 4.0f;

    // How often the listener samples danger, shelter, water and zones.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Danger", meta=(ClampMin="0.05", Units="s"))
    float listenerSampleSeconds = 0.5f;

    // ---- Shelter (Step 11): the Sheltered mix turns on above shelteredEnter and off below shelteredExit.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shelter", meta=(ClampMin="0.0", ClampMax="1.0"))
    float shelteredEnter = 0.6f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shelter", meta=(ClampMin="0.0", ClampMax="1.0"))
    float shelteredExit = 0.4f;

    // ---- Music (Step 13)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music", meta=(ClampMin="0.1", Units="s"))
    float musicSampleSeconds = 1.0f;

    // How long the current layer is ducked under a stinger when the stinger names no time of its own.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music", meta=(ClampMin="0.0", Units="s"))
    float stingerDuckSeconds = 3.0f;

    // The volume the layer is ducked to, 0 to 1, and how fast it goes down and comes back.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music", meta=(ClampMin="0.0", ClampMax="1.0"))
    float stingerDuckLevel = 0.4f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music", meta=(ClampMin="0.0", Units="s"))
    float stingerDuckFadeSeconds = 0.25f;

    // ---- Ambience and weather (Step 12)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta=(ClampMin="0.0", Units="s"))
    float zoneBlendSeconds = 3.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta=(ClampMin="0.0", Units="s"))
    float weatherBlendSeconds = 5.0f;

    // Rain and Storm may name the same bed: a bed that is already playing is kept, only its strength moves.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience")
    TMap<E_WeatherType, TSoftObjectPtr<UDA_AmbienceBed>> weatherBeds;

    // The speed of sound for thunder, and the sound that plays. Doc B14 gives the direction and the distance of a flash.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta=(ClampMin="1.0", Units="cm/s"))
    float thunderSpeed = 34300.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta=(Categories="Audio.Sound"))
    FGameplayTag thunderSoundTag;

    // ---- Footsteps (Step 10)
    // The trace runs from the foot down this far.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Footsteps", meta=(ClampMin="1.0", Units="cm"))
    float footstepTraceLength = 60.0f;

    // FIX-21: a footstep farther than this from the local listener is not traced or played at all. Set it to the footstep sound's
    // attenuation radius (editor check). 0 = no distance gate.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Footsteps", meta=(ClampMin="0.0", Units="cm"))
    float footstepMaxDistanceCm = 3000.0f;

    // Snow covers the ground when the snow level of Doc B14 is above this.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Footsteps", meta=(ClampMin="0.0", ClampMax="1.0"))
    float snowLevelThreshold = 0.3f;

    // The one tuning asset named in project settings, or null with a warning in the log.
    static const UDA_AudioTuning* get();

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};

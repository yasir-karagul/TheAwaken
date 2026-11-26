#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AudioFramework/AudioListenerComponent.h"
#include "AudioFramework/AudioSubsystem.h"
#include "AudioFramework/MusicDirector.h"
#include "AudioFramework/DA_AudioTuning.h"

#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

// Awaken.Debug.Audio (Step 15). The view only reads; it never changes a value. It is off in a shipping build.
namespace{
    TAutoConsoleVariable<int32> cvarDebugAudio(TEXT("Awaken.Debug.Audio"), 0,
        TEXT("1 = draw the mix stack, the music state and danger, the zone, shelter and water, the voices and the sound count."), ECVF_Default);
    FTSTicker::FDelegateHandle audioTickerHandle;

    bool drawAudioDebug(float deltaTime){
        if(GEngine == nullptr){
            return true;
        }
        int32 messageKey = 9600;
        for(const FWorldContext& context : GEngine->GetWorldContexts()){
            const UWorld* world = context.World();
            const UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
            const UAudioSubsystem* audio = gameInstance != nullptr ? gameInstance->GetSubsystem<UAudioSubsystem>() : nullptr;
            if(audio == nullptr){
                continue;
            }

            // The mix stack, the winner in a different colour.
            TArray<FS_MixInfo> mixes;
            audio->getMixInfo(mixes);
            GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, FColor::Green, FString::Printf(TEXT("[Audio] %d mixes%s"), mixes.Num(),
                audio->isCoverBlocking(FGameplayTag()) ? TEXT("   COVER GATE: world sounds are held") : TEXT("")));
            for(const FS_MixInfo& mix : mixes){
                GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, mix.isWinner ? FColor::Yellow : FColor::White,
                    FString::Printf(TEXT("   %s  priority %d  by %s  %.1f s"), *mix.mixTag.ToString(), mix.priority, *mix.pushedBy.ToString(), mix.secondsSinceStart));
            }

            // Music and danger, and whether a command forces them.
            const UMusicDirector* director = audio->getMusicDirector();
            const UAudioListenerComponent* listener = audio->getListener();
            const bool isDangerForced = listener != nullptr && listener->isDangerForced();
            const bool isStateForced = director != nullptr && director->isStateForced();
            GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, (isDangerForced || isStateForced) ? FColor::Red : FColor::White,
                FString::Printf(TEXT("   music %s  %.1f s in state%s   danger %.2f%s"),
                    director != nullptr ? *UEnum::GetValueAsString(director->getState()) : TEXT("none"),
                    director != nullptr ? director->getSecondsInState() : 0.0,
                    isStateForced ? TEXT(" FORCED") : (director != nullptr && director->getIsSilenceHeld() ? TEXT(" (silence held)") : TEXT("")),
                    audio->getDanger(), isDangerForced ? TEXT(" FORCED") : TEXT("")));

            // Zone, shelter and water.
            GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, FColor::White,
                FString::Printf(TEXT("   zone %s  location %s   shelter %.2f  water %.0f"), *audio->getActiveZoneName(), *audio->getActiveLocationTag().ToString(),
                    listener != nullptr ? listener->getShelter() : 0.0f, audio->getAmbienceInput(E_AmbienceInput::WaterCloseness)));

            // Voices.
            TArray<FS_VoiceInfo> voices;
            audio->getVoiceInfo(voices);
            for(const FS_VoiceInfo& voice : voices){
                GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, voice.wouldBeDropped ? FColor::Orange : FColor::White,
                    FString::Printf(TEXT("   voice %s  %s  %s  %.1f s left"), *voice.voiceTag.ToString(), *voice.speakerName.ToString(),
                        *UEnum::GetValueAsString(voice.priority), FMath::Max(0.0, static_cast<double>(voice.durationSeconds) - voice.secondsPlaying)));
            }

            // Active sounds against the limits.
            const UDA_AudioTuning* tuning = audio->getTuning();
            GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, FColor::White,
                FString::Printf(TEXT("   %d tracked sounds, %d voices of %d allowed"), audio->getActiveSoundCount(), voices.Num(), tuning != nullptr ? tuning->maxVoices : 0));
        }
        return true;
    }

    void onAudioDebugChanged(IConsoleVariable* variable){
        if(variable->GetInt() != 0 && !audioTickerHandle.IsValid()){
            audioTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&drawAudioDebug), 0.25f);   // only while the view is on (Doc02 5)
        }else if(variable->GetInt() == 0 && audioTickerHandle.IsValid()){
            FTSTicker::GetCoreTicker().RemoveTicker(audioTickerHandle);
            audioTickerHandle.Reset();
        }
    }

    struct FAudioDebugRegistrar{
        FAudioDebugRegistrar(){
            cvarDebugAudio->SetOnChangedCallback(FConsoleVariableDelegate::CreateStatic(&onAudioDebugChanged));
        }
    };
    FAudioDebugRegistrar audioDebugRegistrar;
}

#endif

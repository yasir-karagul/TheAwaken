// Non-shipping dev commands (Doc B22: Awaken.Audio.*).
// They register straight with the console, like CinematicCheatCommands.cpp. Every command goes through the same public
// functions the game uses; none touches a private member. A command never writes a save. Delete this file to remove them.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AudioFramework/AudioListenerComponent.h"
#include "AudioFramework/AudioSubsystem.h"
#include "AudioFramework/MusicDirector.h"
#include "AudioFramework/02Tags/T_AudioFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"

namespace{
    UAudioSubsystem* audioOf(UWorld* world){
        UAudioSubsystem* audio = UAudioSubsystem::get(world);
        if(audio == nullptr){
            UE_LOG(LogAwakenAudio, Warning, TEXT("There is no audio subsystem here (a dedicated server, or no world)"));
        }
        return audio;
    }

    FGameplayTag tagFromArg(const TArray<FString>& args, int32 index){
        if(!args.IsValidIndex(index)){
            return FGameplayTag();
        }
        return FGameplayTag::RequestGameplayTag(FName(*args[index]), false);
    }

    void logResult(const TCHAR* what, const FS_AudioResult& result){
        if(result.failReason.IsValid()){
            UE_LOG(LogAwakenAudio, Warning, TEXT("%s refused: %s"), what, *result.failReason.ToString());
        }else if(result.handle.isValid()){
            UE_LOG(LogAwakenAudio, Log, TEXT("%s started, handle %d"), what, result.handle.id);
        }else{
            UE_LOG(LogAwakenAudio, Log, TEXT("%s skipped quietly (no output device, cover gate, or cooldown)"), what);
        }
    }

    FAutoConsoleCommandWithWorldAndArgs cmdPlay(TEXT("Awaken.Audio.Play"),
        TEXT("Awaken.Audio.Play <SoundTag>: plays the definition 2D and logs the fail reason if it was refused."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UAudioSubsystem* audio = audioOf(world);
            const FGameplayTag tag = tagFromArg(args, 0);
            if(audio == nullptr){
                return;
            }
            if(!tag.IsValid()){
                UE_LOG(LogAwakenAudio, Warning, TEXT("Awaken.Audio.Play: '%s' is not a registered gameplay tag"), args.Num() > 0 ? *args[0] : TEXT(""));
                // An unknown tag is still sent, so the refusal that a content mistake gets is the one shown here.
            }
            logResult(TEXT("play2D"), audio->play2D(tag, T_Audio_Source_UI));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdPlayAt(TEXT("Awaken.Audio.PlayAt"),
        TEXT("Awaken.Audio.PlayAt <SoundTag> <x> <y> <z>: plays at a place, with the World source tag."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UAudioSubsystem* audio = audioOf(world);
            if(audio == nullptr){
                return;
            }
            if(args.Num() < 4){
                UE_LOG(LogAwakenAudio, Warning, TEXT("Usage: Awaken.Audio.PlayAt <SoundTag> <x> <y> <z>"));
                return;
            }
            const FVector location(FCString::Atod(*args[1]), FCString::Atod(*args[2]), FCString::Atod(*args[3]));
            logResult(TEXT("playSoundAtLocation"), audio->playSoundAtLocation(tagFromArg(args, 0), location, T_Audio_Source_World));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdPushMix(TEXT("Awaken.Audio.PushMix"),
        TEXT("Awaken.Audio.PushMix <MixTag>: pushes a mix and prints the handle number."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UAudioSubsystem* audio = audioOf(world);
            if(audio == nullptr){
                return;
            }
            const FS_SoundHandle handle = audio->pushMix(tagFromArg(args, 0), TEXT("Command"));
            UE_LOG(LogAwakenAudio, Log, TEXT("pushMix handle %d%s"), handle.id, handle.isValid() ? TEXT("") : TEXT(" (refused, see the warning above)"));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdPopMix(TEXT("Awaken.Audio.PopMix"),
        TEXT("Awaken.Audio.PopMix <HandleNumber>: pops that handle."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UAudioSubsystem* audio = audioOf(world);
            if(audio == nullptr || args.Num() < 1){
                return;
            }
            FS_SoundHandle handle;
            handle.id = FCString::Atoi(*args[0]);
            audio->popMix(handle);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdListMixes(TEXT("Awaken.Audio.ListMixes"),
        TEXT("Awaken.Audio.ListMixes: prints the mix stack, top first, with the winner marked."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UAudioSubsystem* audio = audioOf(world);
            if(audio == nullptr){
                return;
            }
            TArray<FS_MixInfo> mixes;
            audio->getMixInfo(mixes);
            UE_LOG(LogAwakenAudio, Log, TEXT("%d active mixes"), mixes.Num());
            for(const FS_MixInfo& mix : mixes){
                UE_LOG(LogAwakenAudio, Log, TEXT("  %s handle %d  priority %d  pushed by %s  %.1f s ago%s"), *mix.mixTag.ToString(), mix.id,
                    mix.priority, *mix.pushedBy.ToString(), mix.secondsSinceStart, mix.isWinner ? TEXT("   <- winner") : TEXT(""));
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdListVoices(TEXT("Awaken.Audio.ListVoices"),
        TEXT("Awaken.Audio.ListVoices: prints the active voice lines, their priorities and the one that would be dropped."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UAudioSubsystem* audio = audioOf(world);
            if(audio == nullptr){
                return;
            }
            TArray<FS_VoiceInfo> voices;
            audio->getVoiceInfo(voices);
            UE_LOG(LogAwakenAudio, Log, TEXT("%d active voices"), voices.Num());
            for(const FS_VoiceInfo& voice : voices){
                UE_LOG(LogAwakenAudio, Log, TEXT("  %s  speaker %s  %s  %.1f of %.1f s%s"), *voice.voiceTag.ToString(), *voice.speakerName.ToString(),
                    *UEnum::GetValueAsString(voice.priority), voice.secondsPlaying, voice.durationSeconds, voice.wouldBeDropped ? TEXT("   <- would be dropped first") : TEXT(""));
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdSetDanger(TEXT("Awaken.Audio.SetDanger"),
        TEXT("Awaken.Audio.SetDanger <0..1>: forces the danger value until 'SetDanger -1' clears it. The debug view shows FORCED."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UAudioSubsystem* audio = audioOf(world);
            UAudioListenerComponent* listener = audio != nullptr ? audio->getListener() : nullptr;
            if(listener == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenAudio, Warning, TEXT("SetDanger needs a local player with a listener, and a value from 0 to 1 (or -1 to clear)"));
                return;
            }
            const float value = FCString::Atof(*args[0]);
            listener->setForcedDanger(value < 0.0f ? TOptional<float>() : TOptional<float>(FMath::Clamp(value, 0.0f, 1.0f)));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdSetMusicState(TEXT("Awaken.Audio.SetMusicState"),
        TEXT("Awaken.Audio.SetMusicState <Menu|Calm|Tension|Combat|Scene|None|Auto>: forces a music state until 'Auto'."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UAudioSubsystem* audio = audioOf(world);
            UMusicDirector* director = audio != nullptr ? audio->getMusicDirector() : nullptr;
            if(director == nullptr || args.Num() < 1){
                return;
            }
            if(args[0].Equals(TEXT("Auto"), ESearchCase::IgnoreCase)){
                director->setForcedState(TOptional<E_MusicState>());
                return;
            }
            const int64 value = StaticEnum<E_MusicState>()->GetValueByNameString(args[0]);
            if(value == INDEX_NONE){
                UE_LOG(LogAwakenAudio, Warning, TEXT("'%s' is not a music state"), *args[0]);
                return;
            }
            director->setForcedState(TOptional<E_MusicState>(static_cast<E_MusicState>(value)));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdStinger(TEXT("Awaken.Audio.Stinger"),
        TEXT("Awaken.Audio.Stinger <StingerTag>: plays a stinger."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UAudioSubsystem* audio = audioOf(world);
            UMusicDirector* director = audio != nullptr ? audio->getMusicDirector() : nullptr;
            if(director != nullptr){
                director->playStinger(tagFromArg(args, 0));
            }
        }));

    FS_SoundHandle pauseMixHandle;

    FAutoConsoleCommandWithWorldAndArgs cmdPause(TEXT("Awaken.Audio.Pause"),
        TEXT("Awaken.Audio.Pause <0|1>: pushes or pops the Pause mix (B17 raises no pause message yet)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UAudioSubsystem* audio = audioOf(world);
            if(audio == nullptr || args.Num() < 1){
                return;
            }
            if(FCString::Atoi(*args[0]) != 0){
                if(!pauseMixHandle.isValid()){
                    pauseMixHandle = audio->pushMix(T_Audio_Mix_Pause, TEXT("Command"));
                }
            }else{
                audio->popMix(pauseMixHandle);
                pauseMixHandle = FS_SoundHandle();
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdThunder(TEXT("Awaken.Audio.Thunder"),
        TEXT("Awaken.Audio.Thunder <distance>: raises a lightning flash message at that distance (centimetres), straight ahead."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UAudioSubsystem* audio = audioOf(world);
            UGameplayMessageSubsystem* messages = audio != nullptr ? audio->getMessages() : nullptr;
            if(messages == nullptr){
                return;
            }
            FS_LightningFlashMessage message;
            message.direction = FVector::ForwardVector;
            message.distance = args.Num() > 0 ? FCString::Atof(*args[0]) : 10000.0f;
            messages->BroadcastMessage(T_Environment_LightningFlash.GetTag(), message);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdDumpSounds(TEXT("Awaken.Audio.DumpSounds"),
        TEXT("Awaken.Audio.DumpSounds: lists every playing sound with its class, volume and distance (toggles the engine's au.Debug.Sounds)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UAudioSubsystem* audio = audioOf(world);
            if(audio != nullptr){
                UE_LOG(LogAwakenAudio, Log, TEXT("%d sounds are tracked by the audio subsystem"), audio->getActiveSoundCount());
            }
            if(IConsoleVariable* variable = IConsoleManager::Get().FindConsoleVariable(TEXT("au.Debug.Sounds"))){
                variable->Set(variable->GetInt() == 0 ? 1 : 0);
            }else{
                UE_LOG(LogAwakenAudio, Warning, TEXT("au.Debug.Sounds was not found in this engine build"));
            }
        }));
}

#endif

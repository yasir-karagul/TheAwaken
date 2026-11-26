#include "AudioFramework/02Tags/T_AudioFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_Combat, "Audio.Source.Combat");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_Building, "Audio.Source.Building");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_Items, "Audio.Source.Items");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_AI, "Audio.Source.AI");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_Checkpoint, "Audio.Source.Checkpoint");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_Weather, "Audio.Source.Weather");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_World, "Audio.Source.World");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_Voice, "Audio.Source.Voice");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_UI, "Audio.Source.UI");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_Music, "Audio.Source.Music");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Source_Ambience, "Audio.Source.Ambience");

UE_DEFINE_GAMEPLAY_TAG(T_Audio_Mix_VoiceDuck, "Audio.Mix.VoiceDuck");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Mix_Downed, "Audio.Mix.Downed");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Mix_Underwater, "Audio.Mix.Underwater");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Mix_Sheltered, "Audio.Mix.Sheltered");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Mix_Scene, "Audio.Mix.Scene");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Mix_Pause, "Audio.Mix.Pause");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Mix_Sleep, "Audio.Mix.Sleep");

UE_DEFINE_GAMEPLAY_TAG(T_Audio_Voice_Started, "Audio.Voice.Started");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Voice_Ended, "Audio.Voice.Ended");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Music_StateChanged, "Audio.Music.StateChanged");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Music_Stinger_Unlock, "Audio.Music.Stinger.Unlock");

UE_DEFINE_GAMEPLAY_TAG(T_Audio_Surface_Ice, "Audio.Surface.Ice");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Surface_ShallowWater, "Audio.Surface.ShallowWater");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_Surface_Snow, "Audio.Surface.Snow");

UE_DEFINE_GAMEPLAY_TAG(T_Audio_FailReason_UnregisteredSoundTag, "Audio.FailReason.UnregisteredSoundTag");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_FailReason_SoundAssetUnresolved, "Audio.FailReason.SoundAssetUnresolved");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_FailReason_VoiceLimitReached, "Audio.FailReason.VoiceLimitReached");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_FailReason_ConcurrencyLimitReached, "Audio.FailReason.ConcurrencyLimitReached");
UE_DEFINE_GAMEPLAY_TAG(T_Audio_FailReason_SpeakerBusy, "Audio.FailReason.SpeakerBusy");

const TArray<FGameplayTag>& AudioTags::getSourceTags(){
    static const TArray<FGameplayTag> tags = {
        T_Audio_Source_Combat.GetTag(), T_Audio_Source_Building.GetTag(), T_Audio_Source_Items.GetTag(),
        T_Audio_Source_AI.GetTag(), T_Audio_Source_Checkpoint.GetTag(), T_Audio_Source_Weather.GetTag(),
        T_Audio_Source_World.GetTag(), T_Audio_Source_Voice.GetTag(), T_Audio_Source_UI.GetTag(),
        T_Audio_Source_Music.GetTag(), T_Audio_Source_Ambience.GetTag()
    };
    return tags;
}

const TArray<FGameplayTag>& AudioTags::getMixTags(){
    static const TArray<FGameplayTag> tags = {
        T_Audio_Mix_VoiceDuck.GetTag(), T_Audio_Mix_Downed.GetTag(), T_Audio_Mix_Underwater.GetTag(),
        T_Audio_Mix_Sheltered.GetTag(), T_Audio_Mix_Scene.GetTag(), T_Audio_Mix_Pause.GetTag(),
        T_Audio_Mix_Sleep.GetTag()
    };
    return tags;
}

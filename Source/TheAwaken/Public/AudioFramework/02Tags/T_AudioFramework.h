#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Tags the C++ names directly are native (Doc02 19.1). Tags that content extends (one per sound, per voice pool,
// per ambience bed, per surface) live in Config/Tags/AudioTags.ini so a designer adds one without a rebuild.

// Sources: who asked for the sound. The cover gate exempts some of them (Step 7).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Combat);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Building);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Items);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_AI);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Checkpoint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Weather);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_World);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Voice);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_UI);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Music);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Source_Ambience);

// Mixes: temporary states that change how loud the classes are (Doc R09 3.5).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_VoiceDuck);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_Downed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_Underwater);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_Sheltered);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_Scene);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_Pause);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Mix_Sleep);

// Messages Audio raises (Doc R09 3.7, 3.8).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Voice_Started);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Voice_Ended);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Music_StateChanged);

// The stinger of an unlock (Step 8).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Music_Stinger_Unlock);

// Surfaces the code names directly (Step 10). The other surfaces are in the ini file.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Surface_Ice);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Surface_ShallowWater);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_Surface_Snow);

// Fail reasons (Doc02 6). A refused request returns one of these in FS_AudioResult::failReason.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_FailReason_UnregisteredSoundTag);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_FailReason_SoundAssetUnresolved);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_FailReason_VoiceLimitReached);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_FailReason_ConcurrencyLimitReached);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Audio_FailReason_SpeakerBusy);

namespace AudioTags{
    // Every source tag, in one place for the data check (a mapping row's sourceTag must be one of these).
    THEAWAKEN_API const TArray<FGameplayTag>& getSourceTags();

    // Every mix tag. A DA_AudioMix must use one of these.
    THEAWAKEN_API const TArray<FGameplayTag>& getMixTags();
}

#include "AudioFramework/AwakenAudioSettings.h"

UAwakenAudioSettings::UAwakenAudioSettings(){
    CategoryName = TEXT("Game");
}

const UAwakenAudioSettings* UAwakenAudioSettings::get(){
    return GetDefault<UAwakenAudioSettings>();
}

#include "AudioFramework/AudioZone.h"
#include "AudioFramework/AudioSubsystem.h"

// BeginPlay and EndPlay register and unregister the zone with the subsystem, so a zone that streams in with World
// Partition is known the moment it loads and forgotten when it streams out (Doc02 18.1).
void AAudioZone::BeginPlay(){
    Super::BeginPlay();
    if(UAudioSubsystem* audio = UAudioSubsystem::get(this)){
        audio->registerZone(this);
    }
}

void AAudioZone::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(UAudioSubsystem* audio = UAudioSubsystem::get(this)){
        audio->unregisterZone(this);
    }
    Super::EndPlay(endPlayReason);
}

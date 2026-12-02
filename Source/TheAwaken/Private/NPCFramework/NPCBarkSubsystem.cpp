// Private/NPCFramework/NPCBarkSubsystem.cpp
#include "NPCFramework/NPCBarkSubsystem.h"
#include "NPCFramework/UNPCSettings.h"
#include "NPCFramework/02Tags/T_NPCFramework.h"
#include "AudioFramework/AudioSubsystem.h"
#include "AudioFramework/DA_AudioTuning.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

UNPCBarkSubsystem* UNPCBarkSubsystem::get(const UObject* worldContext){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    return world != nullptr ? world->GetSubsystem<UNPCBarkSubsystem>() : nullptr;
}

bool UNPCBarkSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

double UNPCBarkSubsystem::getNow() const{
    if(nowOverride >= 0.0){
        return nowOverride;
    }
    const UWorld* world = GetWorld();
    return world != nullptr ? world->GetTimeSeconds() : 0.0;
}

float UNPCBarkSubsystem::getAreaRadius() const{
    const UAudioSubsystem* audio = UAudioSubsystem::get(this);
    const UDA_AudioTuning* tuning = audio != nullptr ? audio->getTuning() : nullptr;
    return tuning != nullptr ? tuning->barkAreaRadiusCm : GetDefault<UDA_AudioTuning>()->barkAreaRadiusCm;
}

int32 UNPCBarkSubsystem::getMaxBarksInArea() const{
    const UAudioSubsystem* audio = UAudioSubsystem::get(this);
    const UDA_AudioTuning* tuning = audio != nullptr ? audio->getTuning() : nullptr;
    return tuning != nullptr ? tuning->maxBarksInArea : GetDefault<UDA_AudioTuning>()->maxBarksInArea;
}

bool UNPCBarkSubsystem::isPlaying(int32 index) const{
    if(playingForTest.IsValidIndex(index) && playingForTest[index]){
        return true;
    }
    const FS_BarkRecord& record = recentBarks[index];
    const UAudioSubsystem* audio = UAudioSubsystem::get(this);
    return audio != nullptr && record.handle.isValid() && audio->isSoundActive(record.handle);
}

void UNPCBarkSubsystem::prune(double now){
    const float window = UNPCSettings::get()->gateSeconds;
    for(int32 index = recentBarks.Num() - 1; index >= 0; index--){
        if(now - recentBarks[index].startTime >= window && !isPlaying(index)){
            recentBarks.RemoveAt(index);
            if(playingForTest.IsValidIndex(index)){
                playingForTest.RemoveAt(index);
            }
        }
    }
}

bool UNPCBarkSubsystem::canBark(const FVector& location, FGameplayTag& failReason){
    const double now = getNow();
    prune(now);
    const UNPCSettings* settings = UNPCSettings::get();
    const double gateRadiusSquared = FMath::Square(static_cast<double>(settings->gateRadiusCm));
    // 1. The shared gate (3.5). The window is open at its end: exactly gateSeconds after the last bark is allowed.
    for(const FS_BarkRecord& record : recentBarks){
        if(FVector::DistSquared(record.location, location) <= gateRadiusSquared && now - record.startTime < settings->gateSeconds){
            failReason = T_NPC_FailReason_AmbientVoiceGated;
            return false;
        }
    }
    // 2. The per-area limit (S5-F37): barks still playing within R09's radius.
    const double areaRadiusSquared = FMath::Square(static_cast<double>(getAreaRadius()));
    int32 playing = 0;
    for(int32 index = 0; index < recentBarks.Num(); index++){
        if(FVector::DistSquared(recentBarks[index].location, location) <= areaRadiusSquared && isPlaying(index)){
            playing++;
        }
    }
    if(playing >= FMath::Max(1, getMaxBarksInArea())){
        failReason = T_NPC_FailReason_AreaLimitReached;
        return false;
    }
    return true;
}

void UNPCBarkSubsystem::recordBark(const FVector& location, AActor* speaker, const FS_SoundHandle& handle){
    FS_BarkRecord record;
    record.location = location;
    record.startTime = getNow();
    record.handle = handle;
    record.speaker = speaker;
    recentBarks.Add(record);
    playingForTest.SetNum(recentBarks.Num());
}

APawn* UNPCBarkSubsystem::getListenerPawn() const{
    if(listenerOverride.IsValid()){
        return listenerOverride.Get();
    }
    const UWorld* world = GetWorld();
    const APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
    return controller != nullptr && controller->IsLocalController() ? controller->GetPawn() : nullptr;
}

void UNPCBarkSubsystem::resetForTest(){
    recentBarks.Reset();
    playingForTest.Reset();
    nowOverride = -1.0;
    listenerOverride.Reset();
}

void UNPCBarkSubsystem::addRecordForTest(const FVector& location, double startTime, bool playing){
    FS_BarkRecord record;
    record.location = location;
    record.startTime = startTime;
    recentBarks.Add(record);
    playingForTest.SetNum(recentBarks.Num());
    playingForTest.Last() = playing;
}

// Private/NPCFramework/NPCAmbientVoiceComponent.cpp
#include "NPCFramework/NPCAmbientVoiceComponent.h"
#include "NPCFramework/NPC_Base.h"
#include "NPCFramework/NPCBarkSubsystem.h"
#include "NPCFramework/NPCLog.h"
#include "NPCFramework/UNPCSettings.h"
#include "NPCFramework/02Tags/T_NPCFramework.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "AudioFramework/AudioSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

UNPCAmbientVoiceComponent::UNPCAmbientVoiceComponent(){
    PrimaryComponentTick.bCanEverTick = false;   // one timer, never a tick (Doc02 §5)
    SetIsReplicatedByDefault(false);             // local only (§5)
}

void UNPCAmbientVoiceComponent::BeginPlay(){
    Super::BeginPlay();
    const ANPC_Base* npc = Cast<ANPC_Base>(GetOwner());
    const UDA_NPCProfile* profile = npc != nullptr ? npc->getProfile() : nullptr;
    // The jitter: the first attempt after a random delay in the personal cooldown, so two NPCs placed together do not fire together.
    scheduleNext(profile != nullptr ? FMath::FRandRange(profile->barkCooldownMin, profile->barkCooldownMax) : UNPCSettings::get()->barkRetrySeconds);
}

void UNPCAmbientVoiceComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    stopBarks();
    Super::EndPlay(endPlayReason);
}

void UNPCAmbientVoiceComponent::stopBarks(){
    isStopped = true;
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(timer);
    }
}

void UNPCAmbientVoiceComponent::scheduleNext(float seconds){
    UWorld* world = GetWorld();
    if(isStopped || world == nullptr){
        return;
    }
    world->GetTimerManager().SetTimer(timer, this, &UNPCAmbientVoiceComponent::onTimer, FMath::Max(0.1f, seconds), false);
}

float UNPCAmbientVoiceComponent::getSecondsUntilNextAttempt() const{
    const UWorld* world = GetWorld();
    return world != nullptr && world->GetTimerManager().IsTimerActive(timer) ? world->GetTimerManager().GetTimerRemaining(timer) : -1.0f;
}

void UNPCAmbientVoiceComponent::onTimer(){
    attemptBark();
}

bool UNPCAmbientVoiceComponent::isEligible(const ANPC_Base& npc, const UDA_NPCProfile& profile, FGameplayTag& failReason) const{
    failReason = T_NPC_FailReason_NotEligibleToSpeak;
    if(!profile.ambientVoiceTag.IsValid() || !npc.isAliveNow() || npc.isPhaseHiddenNow()){
        return false;
    }
    if(npc.getTalkingPawn() != nullptr || npc.hasStateTag(T_AI_State_Suspended)){
        return false;   // a dialogue session is open (problem 15), or a scene holds it (B12's replicated tag)
    }
    for(const FGameplayTag& threat : {T_AI_State_Fleeing.GetTag(), T_AI_State_Warning.GetTag(), T_AI_State_Defending.GetTag(),
            T_AI_State_Retreating.GetTag(), T_AI_State_Hiding.GetTag()}){
        if(npc.hasStateTag(threat)){
            return false;   // reacting to a threat (3.5)
        }
    }
    const UNPCBarkSubsystem* gate = UNPCBarkSubsystem::get(&npc);
    const APawn* listener = gate != nullptr ? gate->getListenerPawn() : nullptr;
    if(listener == nullptr || FVector::DistSquared(listener->GetActorLocation(), npc.GetActorLocation()) > FMath::Square(static_cast<double>(profile.barkEligibilityRadius))){
        return false;   // inclusive radius (Doc02 19.9)
    }
    failReason = FGameplayTag();
    return true;
}

FGameplayTag UNPCAmbientVoiceComponent::attemptBark(){
    const ANPC_Base* npc = Cast<ANPC_Base>(GetOwner());
    if(npc == nullptr || npc->isDeadForBarks()){
        stopBarks();   // the NPC died: no timer outlives it (Step 8 item 6)
        lastResult = T_NPC_FailReason_NotEligibleToSpeak;
        return lastResult;
    }
    const UDA_NPCProfile* profile = npc->getProfile();
    FGameplayTag failReason = T_NPC_FailReason_NotEligibleToSpeak;
    if(profile == nullptr || !isEligible(*npc, *profile, failReason)){
        NPC_LOG(Verbose, this, "bark of %s: %s", *GetNameSafe(npc), *failReason.ToString());
        lastResult = failReason;
        scheduleNext(UNPCSettings::get()->barkRetrySeconds);   // expected, not an error (§4)
        return lastResult;
    }
    UNPCBarkSubsystem* gate = UNPCBarkSubsystem::get(this);
    if(gate == nullptr || !gate->canBark(npc->GetActorLocation(), failReason)){
        NPC_LOG(Verbose, this, "bark of %s gated: %s", *GetNameSafe(npc), *failReason.ToString());
        lastResult = failReason;
        scheduleNext(UNPCSettings::get()->barkRetrySeconds);
        return lastResult;
    }
    lastResult = requestAmbientVoice(profile->ambientVoiceTag);
    scheduleNext(FMath::FRandRange(profile->barkCooldownMin, profile->barkCooldownMax));   // the personal jittered cooldown
    return lastResult;
}

FGameplayTag UNPCAmbientVoiceComponent::requestAmbientVoice(const FGameplayTag& voiceLineTag){
    UAudioSubsystem* audio = UAudioSubsystem::get(this);
    AActor* owner = GetOwner();
    if(audio == nullptr || owner == nullptr){
        return FGameplayTag();
    }
    const FS_AudioResult result = audio->playVoice(voiceLineTag, owner, E_VoicePriority::Ambient);
    if(result.failReason.IsValid()){
        NPC_LOG(Verbose, this, "bark of %s: NoValidVoiceLine (%s)", *GetNameSafe(owner), *result.failReason.ToString());
        return T_NPC_FailReason_NoValidVoiceLine;
    }
    if(!result.handle.isValid()){
        return FGameplayTag();   // a machine with no audio output: nothing went wrong and nothing is recorded
    }
    barkCount++;
    if(UNPCBarkSubsystem* gate = UNPCBarkSubsystem::get(this)){
        gate->recordBark(owner->GetActorLocation(), owner, result.handle);
    }
    NPC_LOG(Verbose, this, "bark of %s: %s", *GetNameSafe(owner), *voiceLineTag.ToString());
    return FGameplayTag();
}

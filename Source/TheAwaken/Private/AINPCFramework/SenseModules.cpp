// Private/AINPCFramework/SenseModules.cpp
#include "AINPCFramework/SenseModules.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"

FS_PerceptionRecord USenseModule::toRecord(const FAIStimulus& stimulus, AActor* source) const{
    FS_PerceptionRecord record;
    record.senseTag = getSenseTag();
    record.subject = source;
    record.location = stimulus.StimulusLocation;
    record.confidence = 1.0f;
    record.timestamp = source != nullptr && source->GetWorld() != nullptr ? source->GetWorld()->GetTimeSeconds() : 0.0;
    return record;
}

// ---- Vision ----

void UVisionSense::configure(UAIPerceptionComponent& perception) const{
    UAISenseConfig_Sight* config = NewObject<UAISenseConfig_Sight>(&perception);
    config->SightRadius = sightRadiusCm;
    config->LoseSightRadius = FMath::Max(loseSightRadiusCm, sightRadiusCm);
    config->PeripheralVisionAngleDegrees = peripheralVisionHalfAngleDegrees;
    // B12 filters by faction itself (Step 6 item 3), so the engine's affiliation filter lets everything through.
    config->DetectionByAffiliation.bDetectEnemies = true;
    config->DetectionByAffiliation.bDetectNeutrals = true;
    config->DetectionByAffiliation.bDetectFriendlies = true;
    config->SetMaxAge(maxAgeSeconds);
    perception.ConfigureSense(*config);
}

TSubclassOf<UAISense> UVisionSense::getSenseClass() const{
    return UAISense_Sight::StaticClass();
}

FS_PerceptionRecord UVisionSense::toRecord(const FAIStimulus& stimulus, AActor* source) const{
    FS_PerceptionRecord record = Super::toRecord(stimulus, source);
    record.confidence = stimulus.WasSuccessfullySensed() ? 1.0f : 0.5f;
    return record;
}

FGameplayTag UVisionSense::getSenseTag() const{
    return T_Perception_Sense_Vision;
}

// ---- Hearing ----

void UHearingSense::configure(UAIPerceptionComponent& perception) const{
    UAISenseConfig_Hearing* config = NewObject<UAISenseConfig_Hearing>(&perception);
    config->HearingRange = hearingRangeCm;
    config->DetectionByAffiliation.bDetectEnemies = true;
    config->DetectionByAffiliation.bDetectNeutrals = true;
    config->DetectionByAffiliation.bDetectFriendlies = true;
    config->SetMaxAge(maxAgeSeconds);
    perception.ConfigureSense(*config);
}

TSubclassOf<UAISense> UHearingSense::getSenseClass() const{
    return UAISense_Hearing::StaticClass();
}

FS_PerceptionRecord UHearingSense::toRecord(const FAIStimulus& stimulus, AActor* source) const{
    FS_PerceptionRecord record = Super::toRecord(stimulus, source);
    // 3.3: "unknown noise, direction, confidence". Confidence falls with distance over the hearing range. The listener's location is
    // not in the stimulus, so the perception component scales it once more by the real distance (Step 6 item 6).
    record.confidence = 1.0f;
    record.recordTypeTag = T_AI_Memory_Noise;
    return record;
}

FGameplayTag UHearingSense::getSenseTag() const{
    return T_Perception_Sense_Hearing;
}

// ---- Smell ----

FGameplayTag USmellSense::getSenseTag() const{
    return T_Perception_Sense_Smell;
}

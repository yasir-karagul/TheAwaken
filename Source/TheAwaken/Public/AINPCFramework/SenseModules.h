// Public/AINPCFramework/SenseModules.h
// Doc B12 3.2, guide Step 6. Each sense is an independent, data-configured module. A profile lists the modules it has, so an NPC that
// cannot hear simply has no UHearingSense. A new sense is a new subclass and touches nothing else.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Perception/AIPerceptionTypes.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "SenseModules.generated.h"

class UAIPerceptionComponent;
class UAISense;

UCLASS(Abstract, EditInlineNew, DefaultToInstanced, BlueprintType)
class THEAWAKEN_API USenseModule : public UObject{
    GENERATED_BODY()

public:
    // Adds this sense's engine config to the controller's perception component. Server only.
    virtual void configure(UAIPerceptionComponent& perception) const{
    }
    // The engine sense whose stimuli this module turns into records. Null = produces no stimuli (smell in version one).
    virtual TSubclassOf<UAISense> getSenseClass() const{
        return nullptr;
    }
    // Turns one engine stimulus into a memory record. The perception component fills relation-dependent fields.
    virtual FS_PerceptionRecord toRecord(const FAIStimulus& stimulus, AActor* source) const;
    // The Perception.Sense.* tag of this module.
    virtual FGameplayTag getSenseTag() const{
        return FGameplayTag();
    }
    // The farthest this sense reaches (debug view, hearing confidence).
    virtual float getRangeCm() const{
        return 0.0f;
    }
};

UCLASS(meta = (DisplayName = "Vision"))
class THEAWAKEN_API UVisionSense : public USenseModule{
    GENERATED_BODY()

public:
    virtual void configure(UAIPerceptionComponent& perception) const override;
    virtual TSubclassOf<UAISense> getSenseClass() const override;
    virtual FS_PerceptionRecord toRecord(const FAIStimulus& stimulus, AActor* source) const override;
    virtual FGameplayTag getSenseTag() const override;
    virtual float getRangeCm() const override{
        return sightRadiusCm;
    }

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision", meta = (ClampMin = "0")) float sightRadiusCm = 2000.0f;        // grey-box
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision", meta = (ClampMin = "0")) float loseSightRadiusCm = 2500.0f;    // grey-box
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision", meta = (ClampMin = "0", ClampMax = "180")) float peripheralVisionHalfAngleDegrees = 70.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision", meta = (ClampMin = "0")) float maxAgeSeconds = 5.0f;
    // PROPOSED (guide): a multiplier on the record confidence at Dusk and Night ("lighting" in 3.2 has no other source).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision", meta = (ClampMin = "0", ClampMax = "1")) float lightingFactor = 0.6f;
};

UCLASS(meta = (DisplayName = "Hearing"))
class THEAWAKEN_API UHearingSense : public USenseModule{
    GENERATED_BODY()

public:
    virtual void configure(UAIPerceptionComponent& perception) const override;
    virtual TSubclassOf<UAISense> getSenseClass() const override;
    virtual FS_PerceptionRecord toRecord(const FAIStimulus& stimulus, AActor* source) const override;
    virtual FGameplayTag getSenseTag() const override;
    virtual float getRangeCm() const override{
        return hearingRangeCm;
    }

    // The farthest this NPC can hear at all; each noise also has its own heard range (radius x loudness).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearing", meta = (ClampMin = "0")) float hearingRangeCm = 3000.0f;   // grey-box
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearing", meta = (ClampMin = "0")) float maxAgeSeconds = 3.0f;
};

// Version one: an extension point only (§16: "smell system specifics" are unresolved). Configures nothing and never produces a record.
UCLASS(meta = (DisplayName = "Smell"))
class THEAWAKEN_API USmellSense : public USenseModule{
    GENERATED_BODY()

public:
    virtual FGameplayTag getSenseTag() const override;
    virtual float getRangeCm() const override{
        return smellRadiusCm;
    }

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Smell", meta = (ClampMin = "0")) float smellRadiusCm = 1500.0f;
};

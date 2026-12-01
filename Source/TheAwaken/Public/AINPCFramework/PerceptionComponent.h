// Public/AINPCFramework/PerceptionComponent.h
// Doc B12 3.2, 3.11 (stages 1-2); guide Step 6. On the controller, server only. Turns engine stimuli into memory records through the
// profile's sense modules. Not the engine's UAIPerceptionComponent: that one is the controller's enginePerception.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Perception/AIPerceptionTypes.h"
#include "PerceptionComponent.generated.h"

class APawn;
class UAIMemoryComponent;
class UAIPerceptionComponent;
class UDA_NPCProfile;
class USenseModule;

UCLASS(ClassGroup = (Awaken))
class THEAWAKEN_API UPerceptionComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UPerceptionComponent();

    // Server: runs each module's configure, binds the engine's OnTargetPerceptionUpdated.
    void configureFromProfile(const UDA_NPCProfile& profile, UAIPerceptionComponent& enginePerception);
    // Server: turns one perceived stimulus into a record (public for tests and the noise path).
    void handleStimulus(AActor* source, const FAIStimulus& stimulus);
    // Simulation tier (Step 18): perception on or off for every configured sense.
    void setPerceptionEnabled(bool enabled);
    bool isPerceptionEnabled() const{
        return perceptionEnabled;
    }
    // The module for an engine sense id, or null.
    const USenseModule* findModuleFor(const FAISenseID& senseId) const;
    // Is the subject currently seen (an active sight stimulus)?
    bool isCurrentlySeen(const AActor* subject) const;

private:
    UFUNCTION() void onTargetPerceptionUpdated(AActor* source, FAIStimulus stimulus);
    APawn* getControlledPawn() const;
    UAIMemoryComponent* getMemory() const;

    UPROPERTY() TArray<TObjectPtr<const USenseModule>> modules;
    UPROPERTY() TObjectPtr<UAIPerceptionComponent> engine;
    UPROPERTY() TObjectPtr<const UDA_NPCProfile> profileRef;
    bool perceptionEnabled = true;
};

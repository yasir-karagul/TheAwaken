// Public/AINPCFramework/FactionComponent.h
// Doc B12 3.5, guide Step 5 item 2. Server state only.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "FactionComponent.generated.h"

UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UFactionComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UFactionComponent();

    void initialize(const FGameplayTag& newFactionTag);
    const FGameplayTag& getFactionTag() const{
        return factionTag;
    }
    // The other actor's faction through UAINPCLibrary::getFactionOf; Neutral for an actor with none.
    E_FactionRelationship getRelationTo(const AActor* other) const;

private:
    UPROPERTY(VisibleInstanceOnly, Category = "Awaken|AI") FGameplayTag factionTag;
};

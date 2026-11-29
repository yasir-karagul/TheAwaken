#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "HarvestSourceComponent.generated.h"

// HD3. Add it to an enemy or animal Blueprint. When the owner dies (Combat.Death), Doc B08 turns it into a corpse with the profile
// its tag resolves to. Doc B12 / R16 fill these values from their NPC profile once they exist; until then a designer sets them.
// Not replicated: only the host reads it, at the moment of death.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UHarvestSourceComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UHarvestSourceComponent();

    static UHarvestSourceComponent* findOn(const AActor* actor);

    // B08 §5: which DA_HarvestProfile the corpse uses.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Awaken|Harvest", meta = (Categories = "Harvest.Archetype")) FGameplayTag archetypeTag;
    // HD9: the weapon a Bandit carries. B12/R16 set it when they arm the NPC. None = no weapon.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Awaken|Harvest") FName carriedWeaponItemId;
    // HD4: Harvest destroys the dead actor the tick after its corpse is spawned. False when another framework removes it itself.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Awaken|Harvest") bool removeVictimOnCorpse = true;
};

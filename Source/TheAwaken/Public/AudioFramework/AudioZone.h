#pragma once

#include "CoreMinimal.h"
#include "Sound/AudioVolume.h"
#include "GameplayTagContainer.h"
#include "AudioZone.generated.h"

class UDA_AmbienceBed;

// A placed volume holding the place-specific bed, the reverb and a location tag for the music (Doc R09 3.9, Step 12).
// Derived from the engine's AAudioVolume, which already carries the reverb settings and the interior settings of a sound.
// Zones are local presentation and do nothing on a dedicated server.
UCLASS()
class THEAWAKEN_API AAudioZone : public AAudioVolume{
    GENERATED_BODY()

public:
    // The bed that plays while the listener is inside. Empty means the zone only sets reverb and the music location.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
    TSoftObjectPtr<UDA_AmbienceBed> bed;

    // Read by the music rules (Doc R09 3.8): forest, rock face, base, cave. A tag, so content can add places.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
    FGameplayTag locationTag;

    // The higher number wins where zones overlap. The blend between two zones is tuning->zoneBlendSeconds.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
    int32 zonePriority = 0;

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
};

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "GameFrameworkClassTable/AwakenNetRestComponent.h"   // E_NetRestMode (FIX-4)
#include "UHarvestSettings.generated.h"

class AHarvestableCorpseActor;

// Project Settings -> Game -> Awaken Harvest. Every value is tuning data (Doc00 2.7).
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Harvest"))
class THEAWAKEN_API UHarvestSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UHarvestSettings();

    static const UHarvestSettings* get(){
        return GetDefault<UHarvestSettings>();
    }

    // HD13, Doc02 19.6: host eye to the corpse for a carry request. Inclusive.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "50")) float carryRequestRange = 300.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "0")) float rangeSlack = 50.0f;

    // HD4: the class spawned for a corpse. A Blueprint child of AHarvestableCorpseActor may add effects; empty = the C++ class.
    UPROPERTY(Config, EditAnywhere, Category = "Corpse") TSoftClassPtr<AHarvestableCorpseActor> corpseActorClass;
    // MUST equal interactionChannel of Doc B18's DA_InteractionSettings (ECC_GameTraceChannel1 today): the corpse, the stump and
    // a regrowing tree overlap it so the focus sweep finds them (B18: "interactables must OVERLAP it").
    UPROPERTY(Config, EditAnywhere, Category = "Interaction") TEnumAsByte<ECollisionChannel> interactionChannel = ECC_GameTraceChannel1;

    // HD12: Harvest.CorpseSpawned is raised on a machine only if the corpse is younger than this (server seconds), so a late joiner or a
    // corpse that becomes relevant again does not replay the spawn effects.
    UPROPERTY(Config, EditAnywhere, Category = "Corpse", meta = (ClampMin = "0.1")) float spawnedMessageWindowSeconds = 2.0f;
    // HD5: how often a corpse sends its position while its ragdoll moves. Low on purpose (Doc02 19.7).
    UPROPERTY(Config, EditAnywhere, Category = "Corpse", meta = (ClampMin = "1")) float corpseNetUpdateFrequency = 10.0f;
    // D2 (FIX-4, OPT-HRV-001): Sleep = dormant once the ragdoll has settled; LowRate = never dormant, corpseLowRateHz once settled.
    UPROPERTY(Config, EditAnywhere, Category = "Corpse") E_NetRestMode corpseRestMode = E_NetRestMode::Sleep;
    UPROPERTY(Config, EditAnywhere, Category = "Corpse", meta = (ClampMin = "1", Units = "Hz")) float corpseLowRateHz = 2.0f;
    // D3: net cull distance of a corpse (starting value, to be tested).
    UPROPERTY(Config, EditAnywhere, Category = "Corpse", meta = (ClampMin = "0", Units = "cm")) float corpseCullDistanceCm = 6500.0f;
    // HD5: seconds between the host's "has the ragdoll come to rest" checks.
    UPROPERTY(Config, EditAnywhere, Category = "Corpse", meta = (ClampMin = "0.1")) float settleCheckSeconds = 0.5f;
    // HD14: a lifetime that ends while the corpse is still held re-arms for this long.
    UPROPERTY(Config, EditAnywhere, Category = "Corpse", meta = (ClampMin = "1")) float despawnRetrySeconds = 5.0f;

    // HD16 (A102 ST-12): the grid of the deterministic tree id. FROZEN before the first save format ships: changing it
    // gives every tree a new id, and every saved cut tree would stand again.
    UPROPERTY(Config, EditAnywhere, Category = "Trees", meta = (ClampMin = "1")) float treeIdGridCm = 50.0f;
    // HD18: a falling trunk that is still moving after this long breaks into pieces where it is.
    UPROPERTY(Config, EditAnywhere, Category = "Trees", meta = (ClampMin = "1")) float maxFallSeconds = 8.0f;
    // HD18: the push at the top of the trunk, away from the chopper (impulse, cm/s x mass is handled by the engine).
    UPROPERTY(Config, EditAnywhere, Category = "Trees", meta = (ClampMin = "0")) float fallPushSpeed = 150.0f;
    // HD5/HD18: how often a falling trunk sends its position.
    UPROPERTY(Config, EditAnywhere, Category = "Trees", meta = (ClampMin = "1")) float fallingTreeNetUpdateFrequency = 20.0f;
};

// Public/StatsFramework/VitalsSaveParticipant.h
#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "StatsFramework/01Structs/S_StatsFramework.h"
#include "AbilityActionFramework/01Structs/S_AbilityActionFramework.h"
#include "VitalsSaveParticipant.generated.h"

// K9 / restore row P5b. The Character-scope record of R04 and R08: the timed effects (with their time left) and current health and stamina.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_VitalsSaveRecord{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FS_StatsSaveRecord stats;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TArray<FS_TimedEffectSaveRecord> timedEffects;
};

// Sits on the PlayerState next to the ability system and holds no state: it reads and writes R08's attributes and R04's saved timed effects
// through their libraries. Restore applies the timed effects FIRST, then health and stamina, so a restored current value is clamped to the
// right maximum (R04-R08-IG15).
UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UVitalsSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()
public:
    UVitalsSaveParticipant(){
        saveKey = TEXT("Vitals.Character");   // never rename or reuse after release (Doc02 19.3)
        scope = E_SaveScope::Character;
        snapshotVersion = 1;
    }

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
};

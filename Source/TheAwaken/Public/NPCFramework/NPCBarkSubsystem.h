// Public/NPCFramework/NPCBarkSubsystem.h
// Doc R16 3.5 and S5-F37, the R16 guide Step 8 item 1 (PROPOSED, problem 16). One per world on every machine, local only: each machine
// decides its own barks (§5). The shared gate (gateSeconds within gateRadiusCm, R16's numbers in UNPCSettings) and the per-area limit
// (maxBarksInArea still playing within barkAreaRadiusCm, R09's numbers in UDA_AudioTuning).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "NPCFramework/01Structs/S_NPCFramework.h"
#include "NPCBarkSubsystem.generated.h"

class APawn;

UCLASS()
class THEAWAKEN_API UNPCBarkSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UNPCBarkSubsystem* get(const UObject* worldContext);

    virtual bool ShouldCreateSubsystem(UObject* outer) const override;

    // The gate, then the area limit. "Deliberately not a queue" (3.5): a refused bark is simply not played.
    bool canBark(const FVector& location, FGameplayTag& failReason);
    void recordBark(const FVector& location, AActor* speaker, const FS_SoundHandle& handle);

    // The pawn whose distance makes an NPC eligible: this machine's first local player pawn (null on a dedicated server).
    APawn* getListenerPawn() const;

    const TArray<FS_BarkRecord>& getRecentBarks() const{
        return recentBarks;
    }
    double getNow() const;
    float getAreaRadius() const;
    int32 getMaxBarksInArea() const;

    // ---- tests and dev tools (non-shipping) ----
    void resetForTest();
    void addRecordForTest(const FVector& location, double startTime, bool playing);
    void setNowOverrideForTest(double now){
        nowOverride = now;
    }
    void setListenerPawnOverrideForTest(APawn* pawn){
        listenerOverride = pawn;
    }

private:
    bool isPlaying(int32 index) const;
    void prune(double now);

    TArray<FS_BarkRecord> recentBarks;
    TArray<bool> playingForTest;   // parallel to recentBarks: forced "still playing" by the tests (no audio in the test world)
    double nowOverride = -1.0;
    TWeakObjectPtr<APawn> listenerOverride;
};

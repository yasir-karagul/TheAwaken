// Public/TimeFramework/TimeGameClockSeam.h
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ItemInventoryFramework/03Interfaces/BPI_GameClock.h"
#include "TimeGameClockSeam.generated.h"

class UTimeSubsystem;

// SIM-INV-001 (decided 2026-12-10: one clock). R12's implementation of R01's IBPI_GameClock seam. UTimeSubsystem registers one per world in
// OnWorldBeginPlay and unregisters it in Deinitialize, so Inventory's spoilage reads the same game time as Processing. It replaces R01's stub.
UCLASS()
class THEAWAKEN_API UTimeGameClockSeam : public UObject, public IBPI_GameClock{
    GENERATED_BODY()
public:
    void setTime(UTimeSubsystem* inTime){
        time = inTime;
    }
    virtual int64 getGameTime_Implementation() override;

private:
    TWeakObjectPtr<UTimeSubsystem> time;
};

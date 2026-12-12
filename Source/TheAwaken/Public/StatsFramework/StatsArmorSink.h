#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "EquipmentFramework/03Interfaces/BPI_ArmorStatsSink.h"
#include "StatsArmorSink.generated.h"

// K16 (PROBLEMS_AND_ACTIONS row 38): Doc R08's real IBPI_ArmorStatsSink. R05 sends the total armor of the worn gear; this writes it to the
// player's AggregatedArmor attribute (UStatsLibrary::applyArmorAggregate, host only). Display only: Combat reads the worn gear itself.
// Registered by UEquipmentServices in place of its stub. The tests' fixture puts the recording stub back.
UCLASS()
class THEAWAKEN_API UStatsArmorSink : public UObject, public IBPI_ArmorStatsSink{
    GENERATED_BODY()

public:
    virtual void applyArmorAggregate_Implementation(APlayerState* player, float totalArmorValue) override;
};

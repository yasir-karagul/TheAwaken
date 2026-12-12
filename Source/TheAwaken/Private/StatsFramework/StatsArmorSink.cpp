#include "StatsFramework/StatsArmorSink.h"
#include "StatsFramework/StatsLibrary.h"
#include "GameFramework/PlayerState.h"

void UStatsArmorSink::applyArmorAggregate_Implementation(APlayerState* player, float totalArmorValue){
    // The ability system lives on the PlayerState; a player without one (a test PlayerState) is skipped without a log.
    UStatsLibrary::applyArmorAggregate(player, totalArmorValue);
}

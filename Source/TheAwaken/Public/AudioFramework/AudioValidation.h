#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class UDataTable;

// The data check of the two tables (Step 8, Step 10). Plain functions, like CosmeticEnvironmentValidation, so the
// tuning asset's data check and the automation tests call the same code. Errors fail the asset; warnings do not.
namespace AudioValidation{
    // The channels Audio must never listen to, because they are raised on the server only (Doc02 19.2).
    // Combat.DamageApplied, Combat.Death, AI.Zone.Cleared, AI.Phase.Changed, Water.Entered, Water.Exited,
    // Interaction.GrabBegun, Interaction.GrabEnded. A tag the project does not define is left out.
    THEAWAKEN_API const TArray<FGameplayTag>& getServerOnlyChannels();

    // The channels that have an adapter in the subsystem. Progression.UnlockGranted is not among them: it has no
    // mapping row, its stinger is fixed in code (Step 8).
    THEAWAKEN_API const TArray<FGameplayTag>& getAdapterChannels();

    THEAWAKEN_API bool validateMappingTable(const UDataTable* table, TArray<FString>& errors, TArray<FString>& warnings);
    THEAWAKEN_API bool validateFootstepTable(const UDataTable* table, TArray<FString>& errors, TArray<FString>& warnings);
}

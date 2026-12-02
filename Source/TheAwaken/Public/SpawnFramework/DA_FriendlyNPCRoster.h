// Public/SpawnFramework/DA_FriendlyNPCRoster.h
// PROPOSED (guide, problem 19). Every placed friendly NPC of one map, loaded or not, baked by Awaken.Spawn.BuildNPCRoster.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SpawnFramework/01Structs/S_SpawnFramework.h"
#include "DA_FriendlyNPCRoster.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_FriendlyNPCRoster : public UDataAsset{
    GENERATED_BODY()

public:
    // The long package name of the map it was baked from.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roster") FName mapName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roster") TArray<FS_FriendlyNPCRosterRow> rows;

    const FS_FriendlyNPCRosterRow* findRow(const FGuid& npcId) const;
    const FS_FriendlyNPCRosterRow* findByDiscoveryTag(const FGameplayTag& discoveryTag) const;
};

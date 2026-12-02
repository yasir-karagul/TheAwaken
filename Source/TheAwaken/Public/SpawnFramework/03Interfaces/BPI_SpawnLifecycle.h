// Public/SpawnFramework/03Interfaces/BPI_SpawnLifecycle.h
// Doc R14 §4, guide problem 32. Implemented by Doc B12's ABaseAICharacter. The context is B12's FS_NPCSpawnContext: no second context struct.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "SpawnFramework/00Enums/E_SpawnFramework.h"
#include "BPI_SpawnLifecycle.generated.h"

class UDA_NPCProfile;

UINTERFACE(BlueprintType)
class UBPI_SpawnLifecycle : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_SpawnLifecycle{
    GENERATED_BODY()

public:
    // Server. Between SpawnActorDeferred and FinishSpawning: set profile, npcId, zoneId and guardPointIndex from the context and set
    // isSpawnPending (the B12 guide's Step 4: the id must be there before BeginPlay registers it).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Spawn")
    void onPreSpawn(const FS_NPCSpawnContext& context, UDA_NPCProfile* profile);

    // Server. After FinishSpawning. ABaseAICharacter forwards it to initializeFromSpawn(context).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Spawn")
    void onPostSpawn(const FS_NPCSpawnContext& context);

    // Server. Just before R14 destroys the actor. Streamed is not a death: the actor must not raise anything that says it died.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Spawn")
    void onPreDespawn(E_SpawnDespawnReason reason);
};

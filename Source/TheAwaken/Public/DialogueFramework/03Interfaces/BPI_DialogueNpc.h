// Public/DialogueFramework/03Interfaces/BPI_DialogueNpc.h
// Implemented by ANPC_Base (Doc R16, TODO_R16) and by the test NPC of Step 13.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Misc/Guid.h"
#include "DialogueFramework/DA_DialogueTree.h"
#include "BPI_DialogueNpc.generated.h"

class APlayerState;

UINTERFACE(BlueprintType)
class UBPI_DialogueNpc : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_DialogueNpc{
    GENERATED_BODY()

public:
    // The stable NPCId (Doc02 19.3, a GUID, R16 3.1). The key of the seen-nodes set.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
    FGuid getNpcId() const;

    // Empty means: no Talk option, ambient barks only (R16 3.3). The component loads it with LoadSynchronous (G12).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
    TSoftObjectPtr<UDA_DialogueTree> getDialogueTree() const;

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
    bool isNpcAlive() const;

    // ---- The lock (R11 3.2). HOST ONLY, never saved, never replicated. A client gets nullptr. ----

    // The player now talking, or nullptr.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
    APlayerState* getTalkingPlayer() const;

    // Takes the lock when it is free (or already this player's). Returns false when another player holds it.
    // While locked the NPC must not despawn or stream out (R11 3.6, Doc02 18.1): R16 and R14 read the lock for that.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
    bool tryTakeTalkLock(APlayerState* player);

    // Releases it only if this player holds it.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
    void releaseTalkLock(APlayerState* player);
};

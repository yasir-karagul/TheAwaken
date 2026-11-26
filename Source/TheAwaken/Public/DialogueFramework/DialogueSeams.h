// Public/DialogueFramework/DialogueSeams.h
// TEMPORARY STAND-INS for frameworks that are not built. Each function names its owner. Replace the body when the owner lands.
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class AActor;
class AController;
class APlayerState;
class UObject;

struct THEAWAKEN_API FDialogueSeams{
    // STAND-IN, owner Doc B12 3.22 (IsPlayerHunted): true when ANY NPC has this player as an acquired target, at any distance
    // (Index A107, S5-F02). Host only. Returns false until the AI framework exists.
    static bool isPlayerHunted(const APlayerState* player);

    // STAND-IN, owners Doc R09 and Doc B21 (R11 3.9): the 3D NPC voice that nearby players hear. Logs only. See question Q6.
    static void raiseNpcVoiceEvent(const UObject* worldContext, const AActor* npc, const FGameplayTag& voiceLineTag, AController* talker);

#if !UE_BUILD_SHIPPING
    // Tests and the dev command Awaken.Dialogue.Hunted switch this on to see EnemyAware.
    static bool testForceHunted;
#endif
};

// Public/InteractionFrameworkExtension/InteractionExtension.h
// PROPOSED helper (Doc B11 guide Step 6). Static functions only: no state, no tick. Like FInteractionRules in the Core, this is a
// plain static-function struct and not a data struct, so it keeps the F name without the FS_ prefix of Doc02 20.2 (a logged exception).
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "InteractionFrameworkExtension/00Enums/E_InteractionFrameworkExtension.h"

class AActor;

struct THEAWAKEN_API FInteractionExtension{
    // Local message Interaction.ToggleStateChanged. Call it from the OnRep of the replicated state, and on the host right after it sets the state.
    static void raiseToggleChanged(const AActor* object, const FGuid& objectId, bool newState);

    // Server only. The cosmetic event for the other players' view (B11 amendment A89). Raise it AFTER the state is applied.
    // eventTag: T_Cosmetic_Event_Interaction_Door for a door, T_Cosmetic_Event_Interaction_ToggleChanged for every other toggle.
    // magnitude is 1 for the active state and 0 for the other (PROPOSED convention: Audio and VFX read it).
    static void raiseToggleCosmetic(const AActor* object, AActor* instigator, const FGameplayTag& eventTag, bool newState);

    // Server only. Interaction.GrabBegun or Interaction.GrabEnded. Delivery is server only (B11 4).
    static void raiseGrabMessage(const UObject* worldContext, const FGameplayTag& channel, AActor* object, AActor* instigator, E_InteractionGrabEndReason endReason);

    // Server only. Cosmetic.Event.Interaction.Grab. magnitude 1 = began, 0 = ended (PROPOSED).
    static void raiseGrabCosmetic(const AActor* object, AActor* instigator, bool isBegin);
};

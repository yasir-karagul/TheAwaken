#pragma once
#include "CoreMinimal.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"

class UWorld;

/** Doc R13 3.11, owner PROPOSED as B06. All queries: they change nothing. */
struct THEAWAKEN_API FGameFlowSafeSpot{
    /** Pure. Index of the candidate nearest in a straight line. A tie goes to the lowest placementOrder (S1-F25). INDEX_NONE when empty. */
    static int32 pickNearest(const TArray<FS_GameFlowSpotCandidate>& candidates, const FVector& from);

    /** True when the spot has ground and nothing solid overlaps the pawn capsule there. Every pawn is ignored (decision D9). groundedLocation is the ground-snapped spot. */
    static bool isUsable(const UWorld* world, const FVector& location, FVector& groundedLocation);

    /** The nearest usable spot in rings around center, up to safeRestoreFallbackRadius. center itself is not tested (a Save Point occupies it). foundLocation is the spot. */
    static bool findUsableAround(const UWorld* world, const FVector& center, FVector& foundLocation);

    /** The whole ladder. hasWanted false = a new character: only the game-start rungs run. */
    static FS_GameFlowSpotResult resolve(const UWorld* world, bool hasWanted, const FVector& wantedLocation, const FVector& gameStartLocation);
};

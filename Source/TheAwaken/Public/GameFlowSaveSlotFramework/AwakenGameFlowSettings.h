#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "AwakenGameFlowSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Game Flow"))
class THEAWAKEN_API UAwakenGameFlowSettings : public UDeveloperSettings{
    GENERATED_BODY()
public:
    UAwakenGameFlowSettings(){
        CategoryName = TEXT("Awaken");
        SectionName = TEXT("GameFlow");
    }

    /** The Main Menu level. Its GameMode must NOT be AAwakenGameMode (Step 13). */
    UPROPERTY(Config, EditAnywhere, Category = "Levels") TSoftObjectPtr<UWorld> mainMenuLevel;

    /** The single persistent game level (Doc B06 0.3, confirmed). Opened with a plain OpenLevel while the cover is up (3.3). */
    UPROPERTY(Config, EditAnywhere, Category = "Levels") TSoftObjectPtr<UWorld> gameLevel;

    /** A reload or a return to the menu waits this long for a running save write to finish, then gives up (Save: cancelPendingRequests, then wait). */
    UPROPERTY(Config, EditAnywhere, Category = "Load", meta = (ClampMin = "1", Units = "s")) float saveIdleWaitSeconds = 10.0f;

    /** Continue and Reload put the cover up, wait this long so it can be drawn, and only then do the blocking read of the slot (decision D1). */
    UPROPERTY(Config, EditAnywhere, Category = "Load", meta = (ClampMin = "0", Units = "s")) float coverLeadSeconds = 0.1f;

    // ---- Safe position (Doc R13 3.11). PROPOSED values; they are data. ----
    /** Channel of the downward ground trace. */
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position") TEnumAsByte<ECollisionChannel> groundTraceChannel = ECC_Visibility;
    /** Channel of the capsule overlap test: a spot is unusable when something that blocks this channel overlaps the pawn there. Every pawn is ignored (decision D9). */
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position") TEnumAsByte<ECollisionChannel> overlapChannel = ECC_Pawn;
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position", meta = (ClampMin = "1", Units = "cm")) float spotCapsuleRadius = 34.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position", meta = (ClampMin = "1", Units = "cm")) float spotCapsuleHalfHeight = 88.0f;
    /** The pawn is placed this far above the ground, so the capsule does not overlap the floor it stands on. */
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position", meta = (ClampMin = "0", Units = "cm")) float spotClearance = 4.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position", meta = (ClampMin = "0", Units = "cm")) float groundTraceUp = 100.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position", meta = (ClampMin = "1", Units = "cm")) float groundTraceDown = 2000.0f;
    /** R13 3.11: "SafeRestoreFallbackRadius" (PROPOSED name). How far from a Save Point or the game start a free spot is searched for. */
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position", meta = (ClampMin = "1", Units = "cm")) float safeRestoreFallbackRadius = 500.0f;

    static const UAwakenGameFlowSettings* get(){
        return GetDefault<UAwakenGameFlowSettings>();
    }
};

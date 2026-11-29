#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "GameplayTagContainer.h"
#include "LoadingScreenFramework/00Enums/E_LoadingScreenFramework.h"
#include "S_LoadingScreenFramework.generated.h"

/** B16 3.4. One row of DT_LoadingScreen is one screen: a background image and the reasons that use it. The row name is the ScreenID. */
USTRUCT(BlueprintType)
struct FS_LoadingScreenRow : public FTableRowBase{
    GENERATED_BODY()

    /** The reasons that use this screen. A row with an empty list is the fallback for any reason that has no row of its own. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTagContainer reasonTags;

    /** The one background image of this screen. A soft reference (Doc02 19.8). Empty means the plain black cover with the game name. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UTexture2D> backgroundImage;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", Units = "s"))
    float minimumShowSeconds = 2.0f;
};

/** B16 3.1 and 3.3 as data: whether a reason gets a cover, which gates it waits for and how long it may wait. */
USTRUCT(BlueprintType)
struct FS_LoadingReasonRule{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag reasonTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool showsCover = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTagContainer requiredGates;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", Units = "s"))
    float timeoutSeconds = 60.0f;

    /** True only for StartAgain: the world is already loaded when the cover is asked for, so no map load will follow and MapLoaded opens at once. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool mapAlreadyLoaded = false;
};

/** What the cover widget is told to show. Built when the cover goes up. */
USTRUCT(BlueprintType)
struct FS_LoadingPresentation{
    GENERATED_BODY()

    /** Loaded before the map switch so the engine-level bridge widget can draw it without touching the asset system. */
    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<UTexture2D> background = nullptr;

    UPROPERTY(BlueprintReadOnly)
    FText title;
};

/** The payload of the four loading messages (Doc02 11). failCode is set only on Loading.Failed. */
USTRUCT(BlueprintType)
struct FS_LoadingMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag reason;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag failCode;
};

/** B16 section 4. Runtime only, never saved. */
USTRUCT(BlueprintType)
struct FS_LoadingState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_LoadingPhase phase = E_LoadingPhase::Hidden;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag reason;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTagContainer requiredGates;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTagContainer openGates;

    UPROPERTY(BlueprintReadOnly)
    FName screenId;

    /** Real seconds (FPlatformTime::Seconds). Real time, not game time: no world exists during a map switch (Doc02 19.4). */
    UPROPERTY(BlueprintReadOnly)
    double startTime = 0.0;

    UPROPERTY(BlueprintReadOnly)
    float timeoutSeconds = 60.0f;

    UPROPERTY(BlueprintReadOnly)
    float minimumShowSeconds = 0.0f;
};

#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AwakenSessionSettings.generated.h"

class USessionTransport;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Session and Lobby"))
class THEAWAKEN_API UAwakenSessionSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UAwakenSessionSettings();

    /** Empty: the Null transport in non-Shipping builds, the fail-closed EOS skeleton in Shipping. Set the real transport class here once Step 22 is written. */
    UPROPERTY(Config, EditAnywhere, Category = "Transport") TSoftClassPtr<USessionTransport> transportClass;

    UPROPERTY(Config, EditAnywhere, Category = "Door", meta = (ClampMin = "2")) int32 maxPlayers = 8;
    /** B20 3.5: a guest counts against the limit from the password step. For how long is B05's admissionLifetimeSeconds (G14): this class holds no second value. */
    UPROPERTY(Config, EditAnywhere, Category = "Door", meta = (ClampMin = "1")) int32 maxWrongPasswords = 5;   // G15: wrong guesses from one source before it is ignored
    UPROPERTY(Config, EditAnywhere, Category = "Door", meta = (ClampMin = "1", Units = "s")) float passwordLockoutSeconds = 60.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Door", meta = (ClampMin = "1")) int32 maxAttemptsPerSource = 2;
    /** Guest side: how long to wait for the host's verdict. */
    UPROPERTY(Config, EditAnywhere, Category = "Door", meta = (ClampMin = "5", Units = "s")) float verdictTimeoutSeconds = 20.0f;

    /** B20 3.6: a flicker must not remove a pawn. The pawn stays, frozen, this long. */
    UPROPERTY(Config, EditAnywhere, Category = "Leaving", meta = (ClampMin = "0", Units = "s")) float dropGraceSeconds = 10.0f;

    UPROPERTY(Config, EditAnywhere, Category = "Reconnect", meta = (ClampMin = "1")) int32 reconnectTries = 3;
    UPROPERTY(Config, EditAnywhere, Category = "Reconnect", meta = (ClampMin = "1", Units = "s")) float reconnectWaitSeconds = 4.0f;

    UPROPERTY(Config, EditAnywhere, Category = "Handover", meta = (ClampMin = "5", Units = "s")) float handoverConfirmSeconds = 60.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Handover", meta = (ClampMin = "10", Units = "s")) float handoverCopySeconds = 300.0f;
    /** Must stay below the engine's bunch limit: never above 60 KB (Step 18.2). */
    UPROPERTY(Config, EditAnywhere, Category = "Handover", meta = (ClampMin = "4096", ClampMax = "61440", Units = "B")) int32 handoverChunkBytes = 32768;

    UPROPERTY(Config, EditAnywhere, Category = "Chat", meta = (ClampMin = "1")) int32 chatMaxLength = 200;
    UPROPERTY(Config, EditAnywhere, Category = "Chat", meta = (ClampMin = "0.1", Units = "s")) float chatMinIntervalSeconds = 0.5f;
    UPROPERTY(Config, EditAnywhere, Category = "Chat", meta = (ClampMin = "1")) int32 chatBurst = 4;

    UPROPERTY(Config, EditAnywhere, Category = "Room", meta = (ClampMin = "2", Units = "s")) float roomListRefreshSeconds = 5.0f;

    /** Data check (Doc02 19.8). Returns false and says why. Run it in the automation test of Step 5 and at startup in non-shipping builds. */
    bool isValid(FString& problem) const;

    static const UAwakenSessionSettings* get();
};

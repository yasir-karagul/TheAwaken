#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UTransportSettings.generated.h"

// Project Settings -> Game -> Awaken Transport. Every value is tuning data (Doc00 2.7). Per line type values
// (speed, capacity, distance, both-ways) are on UDA_TransportLinkDefinition instead.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Transport"))
class THEAWAKEN_API UTransportSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UTransportSettings();

    static const UTransportSettings* get(){
        return GetDefault<UTransportSettings>();
    }

    // ---- direction (3.6) ----
    // Ends whose heights differ by at most this run both ways. Inclusive (A103 S4-F35). PROPOSED 10 m; 5 m is confirmed to work.
    UPROPERTY(Config, EditAnywhere, Category = "Direction", meta = (ClampMin = "0")) float bothWaysHeightMargin = 1000.0f;
    // TD13 (PROPOSED, Appendix C q6): within this distance of an end, a ride or a sent item goes to the OTHER end of a
    // two-way line. 0 = the literal A109 rule (always the closer end).
    UPROPERTY(Config, EditAnywhere, Category = "Direction", meta = (ClampMin = "0")) float endZoneLength = 300.0f;
    // TD13: less line than this left in the travel direction = nothing to ride or send (NotAllowedInState).
    UPROPERTY(Config, EditAnywhere, Category = "Direction", meta = (ClampMin = "1")) float minTravelDistance = 100.0f;

    // ---- packets (3.10, review X-15) ----
    // TD6: packets in transit in the whole world. The per-line cap is on the definition.
    UPROPERTY(Config, EditAnywhere, Category = "Packets", meta = (ClampMin = "1")) int32 maxPacketsInTransitTotal = 64;
    // TD9: how far below an end's landing point the ground is searched.
    UPROPERTY(Config, EditAnywhere, Category = "Packets", meta = (ClampMin = "0")) float landingTraceDepth = 500.0f;
    // Visual only: packets hang this far below the straight line (A104: sag is visual).
    UPROPERTY(Config, EditAnywhere, Category = "Packets", meta = (ClampMin = "0")) float packetHangDepth = 40.0f;

    // ---- requests (Doc02 19.6). Inclusive (S4-F35) ----
    // TD21: host eye to the start end point, for a send from storage.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "50")) float sendRange = 350.0f;
    // TD12: host eye to the boarding point. Keep it at or above Doc B18's interactionRange + rangeSlack,
    // or a press that B18 accepted is refused here as OutOfRange.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "50")) float boardRange = 350.0f;

    // ---- the ride (3.11; TD14 default mover until Doc R07 exists) ----
    // Doc R07 3.14 RopeRideLookLimit (name approved, A99): degrees each way the camera may turn from the travel direction.
    // Moves to R07's data when R07 is built.
    UPROPERTY(Config, EditAnywhere, Category = "Ride", meta = (ClampMin = "10", ClampMax = "180")) float ropeRideLookLimit = 90.0f;
    // How far below the line the rider's capsule centre hangs.
    UPROPERTY(Config, EditAnywhere, Category = "Ride", meta = (ClampMin = "0")) float riderHangDepth = 150.0f;
    // The MOVE_Custom sub-mode of RopeRide used by the default mover. Doc R07 chooses the final number.
    UPROPERTY(Config, EditAnywhere, Category = "Ride", meta = (ClampMin = "0", ClampMax = "255")) int32 ropeRideCustomMode = 1;
};

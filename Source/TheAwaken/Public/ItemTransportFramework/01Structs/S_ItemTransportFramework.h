#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ItemTransportFramework/00Enums/E_ItemTransportFramework.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "S_ItemTransportFramework.generated.h"

class APawn;
class ATransportLinkActor;

// B09 §5 S_TransportPacket: what every machine needs to draw one packet (3.3). The cargo stays on the host (TD4).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TransportPacket{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid packetId;
    UPROPERTY(BlueprintReadOnly) FGuid lineId;
    // The first item of the cargo, with the TOTAL units of the packet (for the mesh, the UI and the messages).
    UPROPERTY(BlueprintReadOnly) FS_ItemStack itemStack;
    // Server world seconds (TD3).
    UPROPERTY(BlueprintReadOnly) double startTime = 0.0;
    UPROPERTY(BlueprintReadOnly) float duration = 0.0f;
    // Where on the line it starts and stops: 0 = end A, 1 = end B. A partway send starts between (A98 143b).
    UPROPERTY(BlueprintReadOnly) float fromFraction = 0.0f;
    UPROPERTY(BlueprintReadOnly) float toFraction = 1.0f;

    double getArrivalTime() const{
        return startTime + duration;
    }

    E_LineDirection getDirection() const{
        return toFraction >= fromFraction ? E_LineDirection::AToB : E_LineDirection::BToA;
    }

    E_LineEnd getDestination() const{
        return toFraction >= 0.5f ? E_LineEnd::B : E_LineEnd::A;
    }
};

// 3.11 / 3.3: the one rider of a line (one at a time, 127d), replicated as a start time and a duration like a packet.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TransportRide{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> rider = nullptr;
    // New for every ride, so a client tells two rides of the same rider apart. Invalid = nobody rides.
    UPROPERTY(BlueprintReadOnly) FGuid rideId;
    UPROPERTY(BlueprintReadOnly) double startTime = 0.0;
    UPROPERTY(BlueprintReadOnly) float duration = 0.0f;
    UPROPERTY(BlueprintReadOnly) float fromFraction = 0.0f;
    UPROPERTY(BlueprintReadOnly) float toFraction = 1.0f;
    // The last ride that ended on this line and why. Kept when the next ride starts, so a client that receives
    // "ride X ended" and "ride Y started" in one update still raises Transport.RideEnded with X's real reason.
    UPROPERTY(BlueprintReadOnly) FGuid lastEndedRideId;
    UPROPERTY(BlueprintReadOnly) E_RideEndReason lastEndReason = E_RideEndReason::Arrived;

    bool isActive() const{
        return rideId.IsValid();
    }

    double getArrivalTime() const{
        return startTime + duration;
    }

    E_LineDirection getDirection() const{
        return toFraction >= fromFraction ? E_LineDirection::AToB : E_LineDirection::BToA;
    }

    E_LineEnd getDestination() const{
        return toFraction >= 0.5f ? E_LineEnd::B : E_LineEnd::A;
    }
};

// B09 §4 GetLinkState: everything a caller (UI, debug view, a test) may want to know about one line.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TransportLinkState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid lineId;
    UPROPERTY(BlueprintReadOnly) FName definitionId;
    // Transport.State.Idle or Transport.State.InTransit (TD24).
    UPROPERTY(BlueprintReadOnly) FGameplayTag stateTag;
    UPROPERTY(BlueprintReadOnly) E_LineDirection direction = E_LineDirection::Free;
    UPROPERTY(BlueprintReadOnly) bool runsBothWays = false;
    // One-way lines only: where everything goes.
    UPROPERTY(BlueprintReadOnly) E_LineEnd lowerEnd = E_LineEnd::B;
    UPROPERTY(BlueprintReadOnly) float length = 0.0f;
    // TraversalDuration (3.1, A104): length / travelSpeed, seconds.
    UPROPERTY(BlueprintReadOnly) float traversalDuration = 0.0f;
    UPROPERTY(BlueprintReadOnly) bool hasStorageA = false;
    UPROPERTY(BlueprintReadOnly) bool hasStorageB = false;
    UPROPERTY(BlueprintReadOnly) TArray<FS_TransportPacket> packets;
    UPROPERTY(BlueprintReadOnly) FS_TransportRide ride;
};

// The result of every command (Doc02 §6: a refusal is a tag, nothing is applied partially).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TransportResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag failReason;
    // The packet or the ride the command started.
    UPROPERTY(BlueprintReadOnly) FGuid id;
    // Units sent (0 for a ride).
    UPROPERTY(BlueprintReadOnly) int32 quantity = 0;

    bool succeeded() const{
        return !failReason.IsValid();
    }

    static FS_TransportResult refusal(const FGameplayTag& reason){
        FS_TransportResult result;
        result.failReason = reason;
        return result;
    }
};

// ---- Message payloads (B09 §7). Gameplay Messages are local to the machine that sends them (Doc02 19.2, TD20). ----

// Transport.PacketSent and Transport.PacketArrived.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TransportPacketMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid lineId;
    UPROPERTY(BlueprintReadOnly) FS_TransportPacket packet;
    // PacketArrived only. A client raising it from replicated state always says Arrived (the host knows more).
    UPROPERTY(BlueprintReadOnly) E_PacketEndReason endReason = E_PacketEndReason::Arrived;
    // Where it was sent from, or where it arrived / fell.
    UPROPERTY(BlueprintReadOnly) FVector location = FVector::ZeroVector;
};

// Transport.RideStarted and Transport.RideEnded (approved names, A101).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TransportRideMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid lineId;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> rider = nullptr;
    UPROPERTY(BlueprintReadOnly) double startTime = 0.0;
    UPROPERTY(BlueprintReadOnly) float duration = 0.0f;
    // RideEnded only.
    UPROPERTY(BlueprintReadOnly) E_RideEndReason reason = E_RideEndReason::Arrived;
};

// Raised on every machine when what is on a line changed (Blueprint presentation: a creak, a UI marker).
// Lives here, not in D_ItemTransportFramework.h: the project's UHT delegate-only-header fix (R01, R05, B07, R02).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_TransportLineChanged, ATransportLinkActor*, line);

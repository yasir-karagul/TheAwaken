#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"

// Plain C++ delegates, so they can live here (UHT reads only headers with UCLASS or USTRUCT).
DECLARE_MULTICAST_DELEGATE_TwoParams(FD_SessionClaimReceived, const FString& /*sourceKey*/, const FS_JoinClaim&);
DECLARE_MULTICAST_DELEGATE_OneParam(FD_SessionVerdictReceived, const FS_JoinVerdictPacket&);
DECLARE_MULTICAST_DELEGATE_OneParam(FD_SessionStartSignal, const FString& /*connectAddress*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FD_SessionRoomMember, const FString& /*peerId*/, const FString& /*displayName*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FD_SessionRoomEnded, const FGameplayTag& /*reason*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FD_SessionLinkOpened, const FString& /*roomId*/, const FString& /*secret*/);

// Doc B22 3.4: the Transport dev commands. Non-shipping only. Host unless noted.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/TransportMath.h"
#include "ItemTransportFramework/TransportRiderComponent.h"
#include "ItemTransportFramework/TransportSubsystem.h"

// The file-named outer namespace keeps these helpers apart from other DevTools files in a unity build.
namespace TransportDevCommands{
namespace{
    // "p1" picks the second player; nothing = the first. The other arguments are returned in outPlain.
    APlayerState* resolvePlayer(UWorld* world, const TArray<FString>& arguments, TArray<FString>& outPlain){
        int32 index = 0;
        outPlain.Reset();
        for(const FString& argument : arguments){
            if(argument.Len() > 1 && argument.StartsWith(TEXT("p")) && argument.Mid(1).IsNumeric()){
                index = FCString::Atoi(*argument.Mid(1));
            }else{
                outPlain.Add(argument);
            }
        }
        const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
        return (gameState != nullptr && gameState->PlayerArray.IsValidIndex(index)) ? gameState->PlayerArray[index].Get() : nullptr;
    }

    // The loaded line closest to the pawn's eye, within 10 m.
    ATransportLinkActor* nearestLine(UWorld* world, const APawn* pawn){
        ATransportLinkActor* best = nullptr;
        float bestDistance = 1000.0f;
        const FVector eye = pawn->GetPawnViewLocation();
        for(TActorIterator<ATransportLinkActor> iterator(world); iterator; ++iterator){
            const float fraction = FTransportMath::projectFraction(iterator->getPointA(), iterator->getPointB(), eye);
            const float distance = FVector::Dist(eye, FTransportMath::pointAt(iterator->getPointA(), iterator->getPointB(), fraction));
            if(distance < bestDistance){
                best = *iterator;
                bestDistance = distance;
            }
        }
        return best;
    }

    // Shared start of the commands that act on the nearest line.
    bool prepare(UWorld* world, const TArray<FString>& arguments, const TCHAR* usage, APawn*& outPawn, ATransportLinkActor*& outLine, UTransportSubsystem*& outTransport, TArray<FString>& outPlain){
        const APlayerState* player = resolvePlayer(world, arguments, outPlain);
        outPawn = player != nullptr ? player->GetPawn() : nullptr;
        outTransport = UTransportSubsystem::get(world);
        outLine = outPawn != nullptr ? nearestLine(world, outPawn) : nullptr;
        if(!UBFL_Inventory::isServerWorld(world) || outTransport == nullptr || outLine == nullptr){
            TRANSPORT_LOG(Warning, world, "Usage: %s (host; stand within 10 m of a line)", usage);
            return false;
        }
        return true;
    }

    void report(UWorld* world, const TCHAR* what, const FS_TransportResult& result){
        const FString outcome = result.succeeded() ? FString::Printf(TEXT("done (%d unit(s))"), result.quantity) : FString::Printf(TEXT("refused %s"), *result.failReason.ToString());
        TRANSPORT_LOG(Log, world, "%s: %s", what, *outcome);
    }

    void cmdList(const TArray<FString>& arguments, UWorld* world){
        const UTransportSubsystem* transport = UTransportSubsystem::get(world);
        if(transport == nullptr || !UBFL_Inventory::isServerWorld(world)){
            TRANSPORT_LOG(Warning, world, "Awaken.Transport.List runs on the host");
            return;
        }
        int32 count = 0;
        for(TActorIterator<ATransportLinkActor> iterator(world); iterator; ++iterator){
            const FS_TransportLinkState state = transport->getLinkState(iterator->getLineId());
            const FString way = state.runsBothWays ? FString(TEXT("both ways")) : FString::Printf(TEXT("one way to %s"), *UEnum::GetValueAsString(state.lowerEnd));
            const FString rider = state.ride.isActive() ? GetNameSafe(state.ride.rider) : FString(TEXT("none"));
            TRANSPORT_LOG(Log, world, "   %s %s: %.1f m, %.1f s, %s, %s, storage A %d B %d, %d packet(s), rider %s", *state.lineId.ToString(), *state.definitionId.ToString(),
                state.length / 100.0f, state.traversalDuration, *way, *UEnum::GetValueAsString(state.direction), state.hasStorageA ? 1 : 0, state.hasStorageB ? 1 : 0, state.packets.Num(), *rider);
            count++;
        }
        TRANSPORT_LOG(Log, world, "%d line(s), %d packet(s) in transit", count, transport->getPacketsInTransitTotal());
    }

    void cmdConnect(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        APlayerState* player = resolvePlayer(world, arguments, plain);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        FGuid pieceA;
        FGuid pieceB;
        if(player == nullptr || building == nullptr || plain.Num() < 3 || !FGuid::Parse(plain[1], pieceA) || !FGuid::Parse(plain[2], pieceB)){
            TRANSPORT_LOG(Warning, world, "Usage: Awaken.Transport.Connect lineType pieceIdA pieceIdB [pN] (host)");
            return;
        }
        const FS_PieceSaveRecord* recordA = building->findPieceRecord(pieceA);
        const FS_PieceSaveRecord* recordB = building->findPieceRecord(pieceB);
        const UDA_BuildingPieceDefinition* definitionA = recordA != nullptr ? building->getPieceDefinition(recordA->definitionId) : nullptr;
        const UDA_BuildingPieceDefinition* definitionB = recordB != nullptr ? building->getPieceDefinition(recordB->definitionId) : nullptr;
        if(definitionA == nullptr || definitionB == nullptr){
            TRANSPORT_LOG(Warning, world, "Connect: both ids must be placed pieces (Awaken.Build.List)");
            return;
        }
        // The tops of the two pieces, as B01 does for a prebuilt line (BU9.3).
        FS_BuildPlacementRequest request;
        request.definitionId = FName(*plain[0]);
        request.proposedTransform = FTransform(recordA->transform.TransformPosition(FVector(0.0f, 0.0f, definitionA->supportBounds.Max.Z)));
        request.hasSecondTransform = true;
        request.secondTransform = FTransform(recordB->transform.TransformPosition(FVector(0.0f, 0.0f, definitionB->supportBounds.Max.Z)));
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        options.skipCost = true;
        options.skipUnlock = true;
        FGuid lineId;
        const FS_BuildValidationResult result = building->requestPlacePiece(player, request, lineId, options);
        TRANSPORT_LOG(Log, world, "Connect %s: %s", *plain[0], result.isValid ? *lineId.ToString() : *result.failReasonTag.ToString());
    }

    void cmdFill(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        resolvePlayer(world, arguments, plain);
        UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(world);
        FGuid pieceId;
        if(registry == nullptr || plain.Num() < 3 || !FGuid::Parse(plain[0], pieceId) || !UBFL_Inventory::isServerWorld(world)){
            TRANSPORT_LOG(Warning, world, "Usage: Awaken.Transport.Fill pieceId itemId quantity (host)");
            return;
        }
        FS_ContainerRules rules;
        rules.defaultPerTypeLimit = 50;
        // Dev only: a real storage end is a container piece (B01 BD13); this gives a plain piece a data-only storage (TD8).
        UInventoryData* storage = registry->findOrCreateInventory(E_InventoryType::Container, pieceId, rules);
        const FS_InventoryResult added = storage != nullptr ? storage->addStack(FName(*plain[1]), FCString::Atoi(*plain[2])) : FS_InventoryResult();
        TRANSPORT_LOG(Log, world, "Fill %s: %d x %s %s", *pieceId.ToString(), added.quantity, *plain[1], added.succeeded() ? TEXT("added") : *added.failReason.ToString());
    }

    void cmdSend(const TArray<FString>& arguments, UWorld* world){
        APawn* pawn = nullptr;
        ATransportLinkActor* line = nullptr;
        UTransportSubsystem* transport = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Transport.Send A|B [pN]"), pawn, line, transport, plain) || plain.Num() == 0){
            return;
        }
        // Through the real request: the gate and every check (TD21).
        if(UTransportRiderComponent* rider = UTransportRiderComponent::findOn(pawn)){
            rider->requestSendFromStorage(line, plain[0].Equals(TEXT("B"), ESearchCase::IgnoreCase) ? E_LineEnd::B : E_LineEnd::A);
            TRANSPORT_LOG(Log, world, "Send requested (see the line above or the refusal line)");
        }
    }

    void cmdRide(const TArray<FString>& arguments, UWorld* world){
        APawn* pawn = nullptr;
        ATransportLinkActor* line = nullptr;
        UTransportSubsystem* transport = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Transport.Ride [pN]"), pawn, line, transport, plain)){
            return;
        }
        FS_TransportCheckOptions options;
        options.skipPlayerChecks = true;
        const FVector point = FTransportMath::pointAt(line->getPointA(), line->getPointB(), line->computeBoardingFraction(pawn));
        report(world, TEXT("Ride"), transport->requestRide(line->getLineId(), pawn, point, options));
    }

    void cmdSendCarried(const TArray<FString>& arguments, UWorld* world){
        APawn* pawn = nullptr;
        ATransportLinkActor* line = nullptr;
        UTransportSubsystem* transport = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Transport.SendCarried [pN]"), pawn, line, transport, plain)){
            return;
        }
        FS_TransportCheckOptions options;
        options.skipPlayerChecks = true;
        const FVector point = FTransportMath::pointAt(line->getPointA(), line->getPointB(), line->computeBoardingFraction(pawn));
        report(world, TEXT("SendCarried"), transport->requestSendCarried(line->getLineId(), pawn, point, options));
    }

    void cmdJump(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        const APlayerState* player = resolvePlayer(world, arguments, plain);
        UTransportSubsystem* transport = UTransportSubsystem::get(world);
        if(player == nullptr || transport == nullptr){
            TRANSPORT_LOG(Warning, world, "Usage: Awaken.Transport.Jump [pN] (host)");
            return;
        }
        report(world, TEXT("Jump"), transport->releaseRide(player->GetPawn()));
    }

    void cmdFinish(const TArray<FString>& arguments, UWorld* world){
        if(UTransportSubsystem* transport = UTransportSubsystem::get(world)){
            transport->devFinishAll();
            TRANSPORT_LOG(Log, world, "Everything in transit arrived");
        }
    }

    void cmdRegrow(const TArray<FString>& arguments, UWorld* world){
        APawn* pawn = nullptr;
        ATransportLinkActor* line = nullptr;
        UTransportSubsystem* transport = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Transport.Regrow [halfSizeCm] [pN]"), pawn, line, transport, plain)){
            return;
        }
        const float halfSize = plain.Num() > 0 ? FCString::Atof(*plain[0]) : 100.0f;
        const float fraction = FTransportMath::projectFraction(line->getPointA(), line->getPointB(), pawn->GetPawnViewLocation());
        const FVector centre = FTransportMath::pointAt(line->getPointA(), line->getPointB(), fraction);
        const int32 destroyed = transport->destroyLinesTouchingBox(FBox::BuildAABB(centre, FVector(halfSize)));
        TRANSPORT_LOG(Log, world, "Regrow at %s: %d line(s) destroyed, their ends kept", *centre.ToCompactString(), destroyed);
    }

    void cmdValidate(const TArray<FString>& arguments, UWorld* world){
        const UTransportSubsystem* transport = UTransportSubsystem::get(world);
        if(transport == nullptr){
            return;
        }
        TArray<FString> errors;
        transport->validateDefinitions(errors);
        for(const FString& error : errors){
            TRANSPORT_LOG(Error, world, "%s", *error);
        }
        TRANSPORT_LOG(Log, world, "Awaken.Transport.Validate: %d error(s)", errors.Num());
    }

    FAutoConsoleCommandWithWorldAndArgs listCommand(TEXT("Awaken.Transport.List"), TEXT("Every loaded line, its direction, packets and rider. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdList));
    FAutoConsoleCommandWithWorldAndArgs connectCommand(TEXT("Awaken.Transport.Connect"), TEXT("Awaken.Transport.Connect lineType pieceIdA pieceIdB: a free line between the tops of two pieces. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdConnect));
    FAutoConsoleCommandWithWorldAndArgs fillCommand(TEXT("Awaken.Transport.Fill"), TEXT("Awaken.Transport.Fill pieceId itemId quantity: dev-only storage at a line end. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdFill));
    FAutoConsoleCommandWithWorldAndArgs sendCommand(TEXT("Awaken.Transport.Send"), TEXT("Awaken.Transport.Send A|B [pN]: send from that end's storage on the nearest line. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdSend));
    FAutoConsoleCommandWithWorldAndArgs rideCommand(TEXT("Awaken.Transport.Ride"), TEXT("Awaken.Transport.Ride [pN]: ride the nearest line from where the player looks. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdRide));
    FAutoConsoleCommandWithWorldAndArgs sendCarriedCommand(TEXT("Awaken.Transport.SendCarried"), TEXT("Awaken.Transport.SendCarried [pN]: send the carried item on the nearest line. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdSendCarried));
    FAutoConsoleCommandWithWorldAndArgs jumpCommand(TEXT("Awaken.Transport.Jump"), TEXT("Awaken.Transport.Jump [pN]: let go of the line (127b). Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdJump));
    FAutoConsoleCommandWithWorldAndArgs finishCommand(TEXT("Awaken.Transport.Finish"), TEXT("Everything in transit arrives now. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdFinish));
    FAutoConsoleCommandWithWorldAndArgs regrowCommand(TEXT("Awaken.Transport.Regrow"), TEXT("Awaken.Transport.Regrow [halfSizeCm]: a regrown-tree box on the nearest line (B09 3.5). Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdRegrow));
    FAutoConsoleCommandWithWorldAndArgs validateCommand(TEXT("Awaken.Transport.Validate"), TEXT("Checks every line type against its B01 piece."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdValidate));
}
}

#endif

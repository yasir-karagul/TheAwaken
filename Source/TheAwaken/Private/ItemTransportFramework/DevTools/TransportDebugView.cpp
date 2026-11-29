#include "ItemTransportFramework/DevTools/TransportDebugView.h"

#if !UE_BUILD_SHIPPING

#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportMath.h"
#include "ItemTransportFramework/TransportSubsystem.h"

namespace TransportDebugView{
    void appendCarryView(const UWorld* world, int32& messageKey){
        if(GEngine == nullptr || world == nullptr){
            return;
        }
        const UTransportSubsystem* transport = UTransportSubsystem::get(world);
        const double time = transport != nullptr ? transport->now() : world->GetTimeSeconds();
        for(TActorIterator<ATransportLinkActor> iterator(world); iterator; ++iterator){
            const ATransportLinkActor* line = *iterator;
            FS_TransportLineShape shape;
            const bool isKnown = line->getShape(shape);
            const E_LineDirection direction = line->getVisibleDirection();
            const FString way = !isKnown ? FString(TEXT("unknown type")) : (shape.bothWays ? FString(TEXT("both ways")) : FString::Printf(TEXT("one way to %s"), shape.lowerEnd == E_LineEnd::A ? TEXT("A") : TEXT("B")));
            const FString rider = line->getRide().isActive() ? GetNameSafe(line->getRide().rider) : FString(TEXT("none"));
            GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, direction == E_LineDirection::Free ? FColor::Green : FColor::Orange,
                FString::Printf(TEXT("[Line] %s %s, %s, now %s, %d packet(s), rider %s"), *line->getDefinitionId().ToString(), *line->getLineId().ToString(EGuidFormats::Short),
                    *way, *UEnum::GetValueAsString(direction), line->getPackets().Num(), *rider));
            // 3D: the straight line (A104 B09-03), an arrow for the direction in use, a sphere per packet.
            const FColor colour = direction == E_LineDirection::Free ? FColor::Green : FColor::Orange;
            DrawDebugLine(world, line->getPointA(), line->getPointB(), colour, false, 0.3f, 0, 2.0f);
            if(direction != E_LineDirection::Free){
                const FVector travel = (direction == E_LineDirection::AToB ? line->getPointB() - line->getPointA() : line->getPointA() - line->getPointB()).GetSafeNormal();
                const FVector middle = (line->getPointA() + line->getPointB()) * 0.5f;
                DrawDebugDirectionalArrow(world, middle - travel * 100.0f, middle + travel * 100.0f, 60.0f, colour, false, 0.3f, 0, 3.0f);
            }
            for(const FS_TransportPacket& packet : line->getPackets()){
                const float fraction = FTransportMath::fractionAt(time, packet.startTime, packet.duration, packet.fromFraction, packet.toFraction);
                DrawDebugSphere(world, FTransportMath::pointAt(line->getPointA(), line->getPointB(), fraction), 20.0f, 8, FColor::Yellow, false, 0.3f);
            }
        }
    }
}

#endif

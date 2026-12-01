// Private/AINPCFramework/AIDebugDraw.cpp
// Doc B12 guide section 8.2 (Doc B22 3.5). Local only, never replicated, non-shipping, drawn on the host (where the data is) from a short
// repeating timer per view that is on. The file-named namespace keeps the helpers apart in a unity build.
#if !UE_BUILD_SHIPPING
#include "AINPCFramework/AIMemoryComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AISimulationSubsystem.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/EnemyZoneActor.h"
#include "AINPCFramework/EnemyZoneSubsystem.h"
#include "AINPCFramework/SenseModules.h"
#include "Components/BoxComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationData.h"
#include "Containers/Ticker.h"

namespace AIDebugDraw{
namespace{
    TAutoConsoleVariable<int32> cvarPerception(TEXT("Awaken.Debug.Perception"), 0, TEXT("Draw each AI's sight and hearing range, its target line and aware state (host)."), ECVF_Default);
    TAutoConsoleVariable<int32> cvarNavigation(TEXT("Awaken.Debug.Navigation"), 0, TEXT("Draw the path each AI follows (host)."), ECVF_Default);
    TAutoConsoleVariable<int32> cvarZones(TEXT("Awaken.Debug.Zones"), 0, TEXT("Draw each enemy zone with its id, state and counts (host)."), ECVF_Default);
    TAutoConsoleVariable<int32> cvarStreaming(TEXT("Awaken.Debug.Streaming"), 0, TEXT("Draw the simulation tier of each AI as a colour above its head (host)."), ECVF_Default);

    constexpr float drawSeconds = 0.55f;   // a little longer than the ticker interval, so the lines do not flicker

    FColor tierColour(E_SimulationTier tier){
        switch(tier){
            case E_SimulationTier::Near:
                return FColor::Green;
            case E_SimulationTier::Medium:
                return FColor::Yellow;
            case E_SimulationTier::Far:
                return FColor::Orange;
            default:
                return FColor::Silver;
        }
    }

    void drawWorld(UWorld* world){
        const bool perception = cvarPerception.GetValueOnGameThread() != 0;
        const bool navigation = cvarNavigation.GetValueOnGameThread() != 0;
        const bool zones = cvarZones.GetValueOnGameThread() != 0;
        const bool streaming = cvarStreaming.GetValueOnGameThread() != 0;
        if(!perception && !navigation && !zones && !streaming){
            return;
        }
        const UAISimulationSubsystem* simulation = UAISimulationSubsystem::get(world);
        for(TActorIterator<ABaseAICharacter> iterator(world); iterator; ++iterator){
            const ABaseAICharacter* character = *iterator;
            const ABaseAIController* controller = character->getAIController();
            const FVector head = character->GetActorLocation() + FVector(0.0f, 0.0f, 110.0f);
            if(perception && character->getProfile() != nullptr){
                if(const UVisionSense* vision = character->getProfile()->findSense<UVisionSense>()){
                    DrawDebugCone(world, head, character->GetActorForwardVector(), vision->sightRadiusCm, FMath::DegreesToRadians(vision->peripheralVisionHalfAngleDegrees),
                        FMath::DegreesToRadians(10.0f), 12, FColor::Cyan, false, drawSeconds);
                }
                if(const UHearingSense* hearing = character->getProfile()->findSense<UHearingSense>()){
                    DrawDebugCircle(world, character->GetActorLocation(), hearing->hearingRangeCm, 32, FColor::Blue, false, drawSeconds, 0, 0.0f, FVector::RightVector, FVector::ForwardVector, false);
                }
                const AActor* target = controller != nullptr && controller->getMemory() != nullptr ? controller->getMemory()->getAcquiredTarget() : nullptr;
                if(target != nullptr){
                    DrawDebugLine(world, head, target->GetActorLocation(), FColor::Red, false, drawSeconds, 0, 2.0f);
                }
                DrawDebugString(world, head + FVector(0.0f, 0.0f, 30.0f), UEnum::GetValueAsString(character->getEnemyAwareState()), nullptr, FColor::White, drawSeconds);
            }
            if(navigation && controller != nullptr){
                const UPathFollowingComponent* pathFollowing = controller->GetPathFollowingComponent();
                const FNavPathSharedPtr path = pathFollowing != nullptr ? pathFollowing->GetPath() : nullptr;
                if(path.IsValid()){
                    const TArray<FNavPathPoint>& points = path->GetPathPoints();
                    const FColor colour = path->IsPartial() ? FColor::Orange : FColor::Green;   // partial paths in a second colour
                    for(int32 index = 1; index < points.Num(); index++){
                        DrawDebugLine(world, points[index - 1].Location, points[index].Location, colour, false, drawSeconds, 0, 3.0f);
                    }
                }
            }
            if(streaming && simulation != nullptr){
                DrawDebugSphere(world, head + FVector(0.0f, 0.0f, 50.0f), 18.0f, 8, tierColour(simulation->getTier(character)), false, drawSeconds);
            }
        }
        if(zones){
            const UEnemyZoneSubsystem* zoneSubsystem = UEnemyZoneSubsystem::get(world);
            for(TActorIterator<AEnemyZoneActor> iterator(world); iterator; ++iterator){
                const UBoxComponent* box = iterator->getBox();
                const FS_ZoneRecord* record = zoneSubsystem != nullptr ? zoneSubsystem->findRecord(iterator->zoneId) : nullptr;
                const FColor colour = record == nullptr ? FColor::Silver : (record->state == E_ZoneState::Cleared ? FColor::Green : FColor::Red);
                DrawDebugBox(world, box->GetComponentLocation(), box->GetScaledBoxExtent(), box->GetComponentQuat(), colour, false, drawSeconds, 0, 4.0f);
                const FString label = record == nullptr ? iterator->zoneId.ToString()
                    : FString::Printf(TEXT("%s %s r%d p%d"), *iterator->zoneId.ToString(), *UEnum::GetValueAsString(record->state), record->residentIds.Num(), record->pendingResidents.Num());
                DrawDebugString(world, box->GetComponentLocation() + FVector(0.0f, 0.0f, box->GetScaledBoxExtent().Z), label, nullptr, colour, drawSeconds);
                if(record != nullptr && zoneSubsystem != nullptr){
                    for(const FGuid& id : record->residentIds){
                        if(const ABaseAICharacter* resident = zoneSubsystem->findLoadedResident(id)){
                            DrawDebugLine(world, box->GetComponentLocation(), resident->GetActorLocation(), colour, false, drawSeconds);
                        }
                    }
                }
            }
        }
    }

    bool tick(float deltaTime){
        if(GEngine == nullptr){
            return true;
        }
        for(const FWorldContext& context : GEngine->GetWorldContexts()){
            UWorld* world = context.World();
            if(world != nullptr && world->IsGameWorld() && world->GetNetMode() != NM_Client){
                drawWorld(world);
            }
        }
        return true;
    }

    // One ticker for the module; it does nothing while every view is off.
    struct FDebugTicker{
        FDebugTicker(){
            handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&tick), 0.5f);
        }
        ~FDebugTicker(){
            FTSTicker::RemoveTicker(handle);
        }
        FTSTicker::FDelegateHandle handle;
    };
    FDebugTicker debugTicker;
}
}
#endif

// Private/CoopTests/PieceStorageMeasure.cpp
// FIX-22 / DECISIONS D11: measure placed building pieces before deciding how they are stored. Scene P1 on the co-op harness: a real host and one
// real guest (listen server + 1 client in one editor process, each with its own net driver over loopback).
//
//   Awaken.Coop.Measure.PieceStorage   N placed pieces (default 2,000; -Fix22Pieces=N on the command line)
//
// What it measures (written to the log as "FIX22:" lines and to Saved/FIX22/pieces_<N>.json):
//   - host world tick time per frame (UWorld::Tick of the host, which includes its net driver's TickFlush and the physics scene):
//       baseline     no pieces
//       placing      N pieces placed through requestPlacePiece (the real host path: record, graph, view), 100 per frame
//       awake        the 2 s after placement, before the pieces go dormant
//       far          N pieces, all outside the guest's cull distance (D3, 200 m): the case "a base far from every player"
//       burst        the guest comes into range of all N pieces: the host sends one actor channel per piece (the join burst)
//       near         N pieces in range of the guest, dormant after their first replication: the case "a player at the base"
//   - the burst for one guest: bytes the guest receives and the host sends while the N pieces reach the guest, minus the idle rate.
//     A piece that becomes relevant sends the same initial bunch as at a join (spawn header, class, transform, every replicated field),
//     so this is the per-piece part of a late joiner's burst, measured without the rest of the join.
//   - the guest world's tick time during the burst (the guest spawns N actors), and process memory before and after.
#include "CoopTests/CoopTestHarness.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMemory.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

using namespace AwakenCoop;

namespace{
    const FName measureDefinition(TEXT("Fix22Foundation"));
    constexpr float pieceSpacing = 310.0f;     // 300 cm foundations with a 10 cm gap
    constexpr int32 placePerFrame = 100;
    constexpr double measureWindowSeconds = 4.0;

    // Host and guest world tick times per phase, from FWorldDelegates (start and end of UWorld::Tick).
    struct FTickProbe{
        TWeakObjectPtr<UWorld> host;
        TWeakObjectPtr<UWorld> guest;
        FName phase;
        double hostStart = -1.0;
        double guestStart = -1.0;
        double lastHostStart = -1.0;
        TMap<FName, TArray<double>> hostMs;
        TMap<FName, TArray<double>> guestMs;
        TMap<FName, TArray<double>> frameMs;
        FDelegateHandle startHandle;
        FDelegateHandle endHandle;

        void begin(){
            startHandle = FWorldDelegates::OnWorldTickStart.AddLambda([this](UWorld* world, ELevelTick, float){
                const double now = FPlatformTime::Seconds();
                if(world == host.Get()){
                    hostStart = now;
                    if(lastHostStart > 0.0 && !phase.IsNone()){
                        frameMs.FindOrAdd(phase).Add((now - lastHostStart) * 1000.0);
                    }
                    lastHostStart = now;
                }else if(world == guest.Get()){
                    guestStart = now;
                }
            });
            endHandle = FWorldDelegates::OnWorldTickEnd.AddLambda([this](UWorld* world, ELevelTick, float){
                const double now = FPlatformTime::Seconds();
                if(phase.IsNone()){
                    return;
                }
                if(world == host.Get() && hostStart > 0.0){
                    hostMs.FindOrAdd(phase).Add((now - hostStart) * 1000.0);
                }else if(world == guest.Get() && guestStart > 0.0){
                    guestMs.FindOrAdd(phase).Add((now - guestStart) * 1000.0);
                }
            });
        }
        void end(){
            FWorldDelegates::OnWorldTickStart.Remove(startHandle);
            FWorldDelegates::OnWorldTickEnd.Remove(endHandle);
            phase = NAME_None;
        }
    };

    struct FStats{
        int32 count = 0;
        double mean = 0.0, p50 = 0.0, p95 = 0.0, max = 0.0, total = 0.0;
    };

    FStats statsOf(const TArray<double>* samples){
        FStats stats;
        if(samples == nullptr || samples->Num() == 0){
            return stats;
        }
        TArray<double> sorted = *samples;
        sorted.Sort();
        stats.count = sorted.Num();
        for(const double value : sorted){
            stats.total += value;
        }
        stats.mean = stats.total / stats.count;
        stats.p50 = sorted[stats.count / 2];
        stats.p95 = sorted[FMath::Min(stats.count - 1, FMath::FloorToInt(stats.count * 0.95))];
        stats.max = sorted.Last();
        return stats;
    }

    // Everything the steps share.
    struct FMeasure{
        int32 pieceCount = 2000;
        int32 guestCount = 1;           // -Fix22Guests=N: more guests, all far; only guest 0 comes to the site
        float pieceRate = 0.0f;         // -Fix22PieceRate=Hz: if above 0, the host pieces' NetUpdateFrequency after placement (lever test)
        int32 placed = 0;
        int32 placeFailures = 0;
        double placeSeconds = 0.0;   // host time inside requestPlacePiece, summed
        FVector site = FVector::ZeroVector;
        int32 columns = 50;
        FTickProbe probe;

        // Bytes: guest received (client's server connection), host sent (host's connection to the guest).
        int64 farStartIn = 0, farStartOut = 0, farEndIn = 0, farEndOut = 0;
        double farStartTime = 0.0, farEndTime = 0.0;
        int64 burstStartIn = 0, burstStartOut = 0, burstEndIn = 0, burstEndOut = 0;
        double burstStartTime = 0.0, burstFirstTime = -1.0, burstEndTime = 0.0;
        int32 burstPacketsIn = 0;
        int32 farActorChannels = 0, burstPeakActorChannels = 0, nearActorChannels = 0;
        int32 guestPiecesFar = 0;

        uint64 memBeforePlace = 0, memAfterPlace = 0, memBeforeBurst = 0, memAfterBurst = 0;
        bool usesIris = false;
        int32 clientNetSpeed = 0;
        float pieceNetUpdateFrequency = 0.0f;
    };
    using FMeasureRef = TSharedRef<FMeasure>;

    UNetConnection* hostConnectionToGuest(const FSession& session){
        // Guest 0's connection, found through its controller on the host (with several guests the connection order is not the PIE order).
        const AAwakenPlayerState* guestState = localPlayerState(session.guestWorld(0));
        const APlayerController* controller = guestState != nullptr ? hostControllerFor(session.hostWorld(), guestState->GetPlayerId()) : nullptr;
        return controller != nullptr ? controller->GetNetConnection() : nullptr;
    }

    UNetConnection* guestConnection(const FSession& session){
        const UNetDriver* driver = session.guestWorld(0) != nullptr ? session.guestWorld(0)->GetNetDriver() : nullptr;
        return driver != nullptr ? driver->ServerConnection.Get() : nullptr;
    }

    int32 countPieces(UWorld* world){
        int32 count = 0;
        for(TActorIterator<ABuildingPieceActor> it(world); it; ++it){
            if(IsValid(*it) && it->getDefinitionId() == measureDefinition){
                count++;
            }
        }
        return count;
    }

    uint64 usedPhysical(){
        return FPlatformMemory::GetStats().UsedPhysical;
    }

    // A plain structural piece: ground-attached foundation, the engine cube as its mesh (so every copy has a primitive and a body).
    void registerMeasureDefinition(FSession& session){
        TArray<UWorld*> worlds{session.hostWorld()};
        for(int32 index = 0; index < session.guestCount; index++){
            worlds.Add(session.guestWorld(index));
        }
        for(UWorld* world : worlds){
            UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(world);
            if(catalog == nullptr){
                continue;
            }
            UDA_BuildingPieceDefinition* piece = NewObject<UDA_BuildingPieceDefinition>(catalog);
            piece->pieceId = measureDefinition;
            piece->attachmentMethod = E_AttachmentMethod::Ground;
            piece->supportBounds = FBox(FVector(-150.0f, -150.0f, 0.0f), FVector(150.0f, 150.0f, 40.0f));
            piece->autoSupportBounds = false;
            piece->integrityFalloffPerHop = 10.0f;
            piece->collapseThreshold = 0.0f;
            piece->strainedThreshold = 20.0f;
            piece->manuallyBuildable = true;
            piece->mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
            catalog->registerPiece(piece);
        }
    }

    // The guest's pawn is held still on both machines, so a teleport is not fought by movement corrections during the byte windows.
    void freezePawn(APawn* pawn){
        if(ACharacter* character = Cast<ACharacter>(pawn)){
            character->GetCharacterMovement()->DisableMovement();
        }
    }

    void teleport(APawn* pawn, const FVector& location){
        if(pawn != nullptr){
            pawn->SetActorLocation(location, false, nullptr, ETeleportType::TeleportPhysics);
        }
    }

    FString statsJson(const FStats& stats){
        return FString::Printf(TEXT("{\"frames\":%d,\"meanMs\":%.4f,\"p50Ms\":%.4f,\"p95Ms\":%.4f,\"maxMs\":%.4f,\"totalMs\":%.3f}"),
            stats.count, stats.mean, stats.p50, stats.p95, stats.max, stats.total);
    }
}

AWAKEN_COOP_TEST(FAwakenCoopPieceStorageMeasure, "Awaken.Coop.Measure.PieceStorage")

bool FAwakenCoopPieceStorageMeasure::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    const FMeasureRef measure = MakeShared<FMeasure>();
    FParse::Value(FCommandLine::Get(), TEXT("Fix22Pieces="), measure->pieceCount);
    FParse::Value(FCommandLine::Get(), TEXT("Fix22Guests="), measure->guestCount);
    FParse::Value(FCommandLine::Get(), TEXT("Fix22PieceRate="), measure->pieceRate);
    measure->guestCount = FMath::Clamp(measure->guestCount, 1, 3);
    session->guestCount = measure->guestCount;
    measure->pieceCount = FMath::Max(1, measure->pieceCount);
    measure->columns = FMath::Max(1, FMath::CeilToInt(FMath::Sqrt(static_cast<float>(measure->pieceCount) * 1.25f)));
    session->cleanups.Add([measure](){
        measure->probe.end();
    });

    start(this, session);

    once(this, session, TEXT("setup: definition, frozen guest pawn, far site, probe"), [this, measure](FSession& current){
        registerMeasureDefinition(current);
        APawn* hostCopy = hostPawnOf(current, 0);
        APlayerController* guestController = localController(current.guestWorld(0));
        APawn* guestCopy = guestController != nullptr ? guestController->GetPawn() : nullptr;
        for(int32 index = 0; index < current.guestCount; index++){
            freezePawn(hostPawnOf(current, index));
            APlayerController* controller = localController(current.guestWorld(index));
            freezePawn(controller != nullptr ? controller->GetPawn() : nullptr);
        }
        const FVector guestAt = hostCopy != nullptr ? hostCopy->GetActorLocation() : FVector::ZeroVector;
        // 1 km away along +X, far past the 200 m piece cull distance (D3), so no piece is relevant to the guest until it moves there.
        measure->site = guestAt + FVector(100000.0f, 0.0f, 0.0f);
        const int32 rows = FMath::CeilToInt(static_cast<float>(measure->pieceCount) / measure->columns);
        const FVector extent(measure->columns * pieceSpacing, rows * pieceSpacing, 50.0f);
        // One host-only tagged slab (BD36 ground) under the whole grid, top at site.Z.
        UWorld* world = current.hostWorld();
        FActorSpawnParameters spawnParameters;
        spawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FVector center = measure->site + FVector(extent.X * 0.5f, extent.Y * 0.5f, -25.0f);
        AStaticMeshActor* slab = world->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),
            FTransform(FRotator::ZeroRotator, center, FVector(extent.X / 100.0f + 2.0f, extent.Y / 100.0f + 2.0f, 0.5f)), spawnParameters);
        slab->SetReplicates(false);
        UStaticMeshComponent* slabMesh = slab->GetStaticMeshComponent();
        slabMesh->SetMobility(EComponentMobility::Movable);
        slabMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        slabMesh->SetCollisionProfileName(TEXT("BlockAll"));
        slab->Tags.Add(UBuildingSettings::get()->groundTag);
        current.spawned.Add(slab);

        const UNetDriver* hostDriver = world->GetNetDriver();
        measure->usesIris = hostDriver != nullptr && hostDriver->IsUsingIrisReplication();
        const UNetConnection* connection = hostConnectionToGuest(current);
        measure->clientNetSpeed = connection != nullptr ? connection->CurrentNetSpeed : 0;
        measure->probe.host = current.hostWorld();
        measure->probe.guest = current.guestWorld(0);
        measure->probe.begin();
        measure->probe.phase = TEXT("baseline");
        AddInfo(FString::Printf(TEXT("FIX22: %d pieces, %d columns, site %s, guest at %s, iris %d, client net speed %d B/s"), measure->pieceCount,
            measure->columns, *measure->site.ToString(), *guestAt.ToString(), measure->usesIris ? 1 : 0, measure->clientNetSpeed));
    });
    wait(this, session, measureWindowSeconds);

    once(this, session, TEXT("placing: start"), [measure](FSession& current){
        measure->probe.phase = TEXT("placing");
        measure->memBeforePlace = usedPhysical();
    });
    step(this, session, TEXT("place the pieces on the host (100 per frame)"), [this, measure](FSession& current){
        UBuildingSubsystem* building = UBuildingSubsystem::get(current.hostWorld());
        AAwakenPlayerState* hostPlayer = localPlayerState(current.hostWorld());
        if(building == nullptr || hostPlayer == nullptr){
            return false;
        }
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        options.skipCost = true;
        options.skipUnlock = true;
        const int32 last = FMath::Min(measure->pieceCount, measure->placed + placePerFrame);
        const double startTime = FPlatformTime::Seconds();
        for(; measure->placed < last; measure->placed++){
            const int32 column = measure->placed % measure->columns;
            const int32 row = measure->placed / measure->columns;
            FS_BuildPlacementRequest request;
            request.definitionId = measureDefinition;
            request.proposedTransform = FTransform(FRotator::ZeroRotator,
                measure->site + FVector((column + 0.5f) * pieceSpacing, (row + 0.5f) * pieceSpacing, 0.0f));
            FGuid newId;
            const FS_BuildValidationResult result = building->requestPlacePiece(hostPlayer, request, newId, options);
            if(!newId.IsValid()){
                if(measure->placeFailures++ < 5){
                    AddError(FString::Printf(TEXT("FIX22: placing piece %d failed: %s"), measure->placed, *result.failReasonTag.ToString()));
                }
            }
        }
        measure->placeSeconds += FPlatformTime::Seconds() - startTime;
        if(measure->placed < measure->pieceCount){
            return false;
        }
        measure->memAfterPlace = usedPhysical();
        if(measure->placeFailures > 0){
            current.fail(this, FString::Printf(TEXT("FIX22: %d placements failed"), measure->placeFailures));
        }
        TArray<ABuildingPieceActor*> pieces = actorsOf<ABuildingPieceActor>(current.hostWorld());
        if(measure->pieceRate > 0.0f){
            for(ABuildingPieceActor* piece : pieces){
                piece->SetNetUpdateFrequency(measure->pieceRate);
                piece->SetMinNetUpdateFrequency(FMath::Min(piece->GetMinNetUpdateFrequency(), measure->pieceRate));
            }
        }
        measure->pieceNetUpdateFrequency = pieces.Num() > 0 ? pieces[0]->GetNetUpdateFrequency() : 0.0f;
        measure->probe.phase = TEXT("awake");
        return true;
    }, 300.0);
    step(this, session, TEXT("the host has every piece view"), [measure](FSession& current){
        return countPieces(current.hostWorld()) == measure->pieceCount;
    }, 30.0);
    // The pieces go dormant 2 s after BeginPlay (goDormant). The guest, 1 km away, must not receive any of them.
    hold(this, session, TEXT("awake: the far guest receives no piece"), [](FSession& current){
        return countPieces(current.guestWorld(0)) == 0;
    }, 3.0);

    once(this, session, TEXT("far: window start"), [measure](FSession& current){
        measure->probe.phase = TEXT("far");
        const UNetConnection* in = guestConnection(current);
        const UNetConnection* out = hostConnectionToGuest(current);
        measure->farStartIn = in != nullptr ? in->InTotalBytes : 0;
        measure->farStartOut = out != nullptr ? out->OutTotalBytes : 0;
        measure->farStartTime = FPlatformTime::Seconds();
        measure->farActorChannels = out != nullptr ? out->ActorChannelsNum() : -1;
    });
    wait(this, session, measureWindowSeconds);
    once(this, session, TEXT("far: window end, guest moves to the site"), [measure](FSession& current){
        const UNetConnection* in = guestConnection(current);
        const UNetConnection* out = hostConnectionToGuest(current);
        measure->farEndIn = in != nullptr ? in->InTotalBytes : 0;
        measure->farEndOut = out != nullptr ? out->OutTotalBytes : 0;
        measure->farEndTime = FPlatformTime::Seconds();
        measure->guestPiecesFar = countPieces(current.guestWorld(0));

        measure->memBeforeBurst = usedPhysical();
        measure->probe.phase = TEXT("burst");
        measure->burstStartIn = measure->farEndIn;
        measure->burstStartOut = measure->farEndOut;
        measure->burstStartTime = measure->farEndTime;
        measure->burstPacketsIn = in != nullptr ? in->InTotalPackets : 0;
        // The middle of the grid, 2 m up: every piece is within about 110 m, inside the 200 m cull distance.
        const int32 rows = FMath::CeilToInt(static_cast<float>(measure->pieceCount) / measure->columns);
        const FVector middle = measure->site + FVector(measure->columns * pieceSpacing * 0.5f, rows * pieceSpacing * 0.5f, 200.0f);
        teleport(hostPawnOf(current, 0), middle);
        APlayerController* guestController = localController(current.guestWorld(0));
        teleport(guestController != nullptr ? guestController->GetPawn() : nullptr, middle);
    });
    step(this, session, TEXT("burst: the guest receives every piece"), [measure](FSession& current){
        const UNetConnection* out = hostConnectionToGuest(current);
        if(out != nullptr){
            measure->burstPeakActorChannels = FMath::Max(measure->burstPeakActorChannels, out->ActorChannelsNum());
        }
        const int32 arrived = countPieces(current.guestWorld(0));
        if(arrived > 0 && measure->burstFirstTime < 0.0){
            measure->burstFirstTime = FPlatformTime::Seconds();
        }
        if(arrived < measure->pieceCount){
            return false;
        }
        const UNetConnection* in = guestConnection(current);
        measure->burstEndIn = in != nullptr ? in->InTotalBytes : 0;
        measure->burstEndOut = out != nullptr ? out->OutTotalBytes : 0;
        measure->burstEndTime = FPlatformTime::Seconds();
        measure->burstPacketsIn = (in != nullptr ? in->InTotalPackets : 0) - measure->burstPacketsIn;
        measure->memAfterBurst = usedPhysical();
        measure->probe.phase = TEXT("settle");
        return true;
    }, 180.0);
    wait(this, session, 3.0);   // the opened channels close again once the pieces are dormant for this guest

    once(this, session, TEXT("near: window start"), [measure](FSession& current){
        measure->probe.phase = TEXT("near");
    });
    wait(this, session, measureWindowSeconds);

    once(this, session, TEXT("report"), [this, measure](FSession& current){
        const UNetConnection* out = hostConnectionToGuest(current);
        measure->nearActorChannels = out != nullptr ? out->ActorChannelsNum() : -1;
        measure->probe.phase = NAME_None;
        FTickProbe& probe = measure->probe;
        const int32 count = measure->pieceCount;

        const double farSeconds = FMath::Max(0.001, measure->farEndTime - measure->farStartTime);
        const double idleInRate = (measure->farEndIn - measure->farStartIn) / farSeconds;
        const double idleOutRate = (measure->farEndOut - measure->farStartOut) / farSeconds;
        const double burstSeconds = measure->burstEndTime - measure->burstStartTime;
        const double burstIn = static_cast<double>(measure->burstEndIn - measure->burstStartIn);
        const double burstOut = static_cast<double>(measure->burstEndOut - measure->burstStartOut);
        const double netIn = burstIn - idleInRate * burstSeconds;
        const double netOut = burstOut - idleOutRate * burstSeconds;

        FString json = TEXT("{\n");
        json += FString::Printf(TEXT("  \"guests\": %d,\n"), measure->guestCount);
        json += FString::Printf(TEXT("  \"pieces\": %d,\n  \"iris\": %s,\n  \"clientNetSpeedBytesPerSecond\": %d,\n  \"pieceNetUpdateFrequency\": %.1f,\n"),
            count, measure->usesIris ? TEXT("true") : TEXT("false"), measure->clientNetSpeed, measure->pieceNetUpdateFrequency);
        json += FString::Printf(TEXT("  \"placement\": {\"hostSecondsInRequestPlacePiece\": %.4f, \"msPerPiece\": %.4f, \"failures\": %d},\n"),
            measure->placeSeconds, measure->placeSeconds * 1000.0 / count, measure->placeFailures);
        json += TEXT("  \"hostWorldTick\": {");
        json += TEXT("\n    \"baseline\": ") + statsJson(statsOf(probe.hostMs.Find(TEXT("baseline"))));
        for(const TCHAR* phase : {TEXT("placing"), TEXT("awake"), TEXT("far"), TEXT("burst"), TEXT("settle"), TEXT("near")}){
            json += FString::Printf(TEXT(",\n    \"%s\": "), phase) + statsJson(statsOf(probe.hostMs.Find(phase)));
        }
        json += TEXT("\n  },\n  \"guestWorldTick\": {");
        json += TEXT("\n    \"baseline\": ") + statsJson(statsOf(probe.guestMs.Find(TEXT("baseline"))));
        for(const TCHAR* phase : {TEXT("far"), TEXT("burst"), TEXT("near")}){
            json += FString::Printf(TEXT(",\n    \"%s\": "), phase) + statsJson(statsOf(probe.guestMs.Find(phase)));
        }
        json += TEXT("\n  },\n  \"processFrame\": {");
        json += TEXT("\n    \"baseline\": ") + statsJson(statsOf(probe.frameMs.Find(TEXT("baseline"))));
        for(const TCHAR* phase : {TEXT("far"), TEXT("burst"), TEXT("near")}){
            json += FString::Printf(TEXT(",\n    \"%s\": "), phase) + statsJson(statsOf(probe.frameMs.Find(phase)));
        }
        json += TEXT("\n  },\n");
        json += FString::Printf(TEXT("  \"far\": {\"guestPieces\": %d, \"hostActorChannelsToGuest\": %d, \"idleBytesPerSecondIn\": %.1f, \"idleBytesPerSecondOut\": %.1f},\n"),
            measure->guestPiecesFar, measure->farActorChannels, idleInRate, idleOutRate);
        json += FString::Printf(TEXT("  \"burst\": {\"seconds\": %.3f, \"secondsToFirstPiece\": %.3f, \"guestBytesIn\": %.0f, \"hostBytesOut\": %.0f, \"guestBytesInMinusIdle\": %.0f, \"hostBytesOutMinusIdle\": %.0f, \"bytesPerPieceIn\": %.1f, \"bytesPerPieceOut\": %.1f, \"packetsIn\": %d, \"peakActorChannels\": %d},\n"),
            burstSeconds, measure->burstFirstTime > 0.0 ? measure->burstFirstTime - measure->burstStartTime : -1.0, burstIn, burstOut, netIn, netOut,
            netIn / count, netOut / count, measure->burstPacketsIn, measure->burstPeakActorChannels);
        json += FString::Printf(TEXT("  \"near\": {\"hostActorChannelsToGuest\": %d},\n"), measure->nearActorChannels);
        json += FString::Printf(TEXT("  \"memory\": {\"processBytesPlace\": %lld, \"processBytesBurst\": %lld, \"perPiecePlace\": %.0f, \"perPieceBurst\": %.0f}\n}\n"),
            static_cast<int64>(measure->memAfterPlace) - static_cast<int64>(measure->memBeforePlace),
            static_cast<int64>(measure->memAfterBurst) - static_cast<int64>(measure->memBeforeBurst),
            (static_cast<double>(measure->memAfterPlace) - measure->memBeforePlace) / count,
            (static_cast<double>(measure->memAfterBurst) - measure->memBeforeBurst) / count);

        const FString path = FPaths::ProjectSavedDir() / TEXT("FIX22") / FString::Printf(TEXT("pieces_%d_g%d_r%d.json"), count, measure->guestCount, FMath::RoundToInt(measure->pieceRate));
        FFileHelper::SaveStringToFile(json, *path);
        TArray<FString> lines;
        json.ParseIntoArrayLines(lines);
        for(const FString& line : lines){
            UE_LOG(LogTemp, Display, TEXT("FIX22: %s"), *line);
        }
        AddInfo(FString::Printf(TEXT("FIX22: result written to %s"), *path));
        TestEqual(TEXT("far guest received no piece"), measure->guestPiecesFar, 0);
    });
    finish(this, session);
    return true;
}

#endif

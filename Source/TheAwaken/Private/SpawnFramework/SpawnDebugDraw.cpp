// Private/SpawnFramework/SpawnDebugDraw.cpp
// Doc R14 guide section 8.2 (Doc B22 3.5): Awaken.Debug.Spawn, and R14's half of Awaken.Debug.Zones (B12 draws the zone itself).
// Local only, never replicated, non-shipping, drawn on the host from one low-rate ticker.
#if !UE_BUILD_SHIPPING
#include "SpawnFramework/SpawnSubsystem.h"
#include "SpawnFramework/SpawnPoint.h"
#include "SpawnFramework/DA_SpawnWaveDefinition.h"
#include "DifficultyFramework/DifficultyProfile.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"

namespace SpawnDebugDraw{
namespace{
    TAutoConsoleVariable<int32> cvarSpawn(TEXT("Awaken.Debug.Spawn"), 0, TEXT("Draw each spawn point with its kind, state and group or zone, and the spawn budgets (host)."), ECVF_Default);
    IConsoleVariable* findZonesView(){
        return IConsoleManager::Get().FindConsoleVariable(TEXT("Awaken.Debug.Zones"));   // owned by B12
    }

    constexpr float drawSeconds = 0.55f;

    FColor stateColour(E_SpawnPointState state){
        switch(state){
            case E_SpawnPointState::Idle:
                return FColor::Green;
            case E_SpawnPointState::Reserved:
                return FColor::Yellow;
            case E_SpawnPointState::Occupied:
                return FColor::Blue;
            case E_SpawnPointState::OnCooldown:
                return FColor::Orange;
            default:
                return FColor::Silver;
        }
    }

    void drawWorld(UWorld* world){
        USpawnSubsystem* spawn = USpawnSubsystem::get(world);
        if(spawn == nullptr){
            return;
        }
        const bool spawnView = cvarSpawn.GetValueOnGameThread() != 0;
        const IConsoleVariable* zonesVariable = findZonesView();
        const bool zonesView = zonesVariable != nullptr && zonesVariable->GetInt() != 0;
        if(spawnView){
            for(const ASpawnPoint* point : spawn->getRegisteredPoints()){
                const FVector location = point->GetActorLocation();
                const FColor colour = stateColour(point->getState());
                DrawDebugCylinder(world, location, location + FVector(0.0f, 0.0f, 20.0f), point->getKeepOutRadius(), 16, colour, false, drawSeconds);
                const FString label = FString::Printf(TEXT("%s %s %s"), *UEnum::GetValueAsString(point->kind), *UEnum::GetValueAsString(point->getState()),
                    point->zoneId.IsNone() ? *point->populationGroupTag.ToString() : *point->zoneId.ToString());
                DrawDebugString(world, location + FVector(0.0f, 0.0f, 120.0f), label, nullptr, colour, drawSeconds);
            }
            if(GEngine != nullptr){
                const UDifficultyProfile* difficulty = spawn->getDifficultyProfile();
                FString text = FString::Printf(TEXT("Spawn: guards %d, players x%.2f, ambient %d / cap %d"), difficulty != nullptr ? difficulty->guardCount : 0,
                    spawn->getPlayerCountMultiplier(), spawn->getAmbientTotal(), spawn->getScaledCap());
                for(const UDA_SpawnWaveDefinition* wave : spawn->getWaves()){
                    text += FString::Printf(TEXT("\n  %s: %d / %d"), *wave->populationGroupTag.ToString(), spawn->getActivePopulationCount(wave->populationGroupTag), spawn->getScaledBudget(*wave));
                }
                GEngine->AddOnScreenDebugMessage(static_cast<uint64>(0x5A5A0014), drawSeconds, FColor::White, text);
            }
        }
        if(zonesView){
            for(const TPair<FGuid, FS_SpawnedResident>& pair : spawn->getManifest()){
                const ABaseAICharacter* actor = pair.Value.actor.Get();
                const ASpawnPoint* post = spawn->findSpawnPoint(pair.Value.spawnPointId);
                if(actor != nullptr && post != nullptr){
                    DrawDebugLine(world, post->GetActorLocation(), actor->GetActorLocation(), FColor::Purple, false, drawSeconds);
                }
            }
            for(const FS_RegarrisonTimer& timer : spawn->getTimers()){
                for(const ASpawnPoint* point : spawn->getRegisteredPoints()){
                    if(point->zoneId == timer.zoneId){
                        DrawDebugString(world, point->GetActorLocation() + FVector(0.0f, 0.0f, 200.0f), FString::Printf(TEXT("re-garrison day %lld%s%s"), timer.regarrisonDay,
                            timer.waitingForPlayers ? TEXT(" waiting") : TEXT(""), timer.failedPlacement ? TEXT(" failed") : TEXT("")), nullptr, FColor::Magenta, drawSeconds);
                        break;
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

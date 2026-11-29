// Doc B02 guide CP10.2: debug view Awaken.Debug.Checkpoints (Doc B22 3.5). Draws locally, never replicates, non-shipping only.
// "The nearest Enemy and Friendly checkpoint to the player and the straight-line distance used by respawn." On a client the
// records come from the loaded checkpoint actors; the host draws from the full list.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/DeathBagSubsystem.h"
#include "CheckpointRespawnFramework/DownedComponent.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"

namespace CheckpointDebugView{
namespace{
    TAutoConsoleVariable<int32> cvarDebugCheckpoints(TEXT("Awaken.Debug.Checkpoints"), 0, TEXT("1 = draw the nearest Enemy and Friendly checkpoint of each local player with the respawn distance, the life state, the bleed-out and the player's bags."), ECVF_Default);
    FTSTicker::FDelegateHandle checkpointTickerHandle;

    void drawForPawn(UWorld* world, const UCheckpointSubsystem* checkpoints, const UDeathBagSubsystem* bags, const APlayerState* player, const APawn* pawn){
        const FVector at = pawn->GetActorLocation();
        const FName context = checkpoints->findDungeonAt(at);
        for(const E_CheckpointType type : {E_CheckpointType::Enemy, E_CheckpointType::Friendly}){
            if(const FS_CheckpointRecord* nearest = checkpoints->findNearestCheckpoint(at, type, context)){
                const FVector target = nearest->transform.GetLocation();
                DrawDebugLine(world, at, target, type == E_CheckpointType::Enemy ? FColor::Red : FColor::Green, false, 0.3f, 0, 2.0f);
                DrawDebugString(world, target + FVector(0.0f, 0.0f, 120.0f), FString::Printf(TEXT("%s %.0f m%s"), *UEnum::GetValueAsString(type),
                    FVector::Dist(at, target) / 100.0f, context.IsNone() ? TEXT("") : *FString::Printf(TEXT(" (%s)"), *context.ToString())), nullptr, FColor::White, 0.3f, true);
            }
        }
        // The life state and, while Downed, the bleed-out left, above the pawn.
        FString state = UEnum::GetValueAsString(UPlayerLifeComponent::getLifeStateOf(player));
        if(const UDownedComponent* downed = UDownedComponent::findOn(pawn)){
            if(downed->isDowned()){
                state += FString::Printf(TEXT(" (bleed-out %.0f s)"), downed->getBleedOutTimeRemaining());
            }
        }
        DrawDebugString(world, at + FVector(0.0f, 0.0f, 110.0f), state, nullptr, FColor::Yellow, 0.3f, true);
        // A box at each bag the player owns (host only: the registry is host-only).
        const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
        if(bags != nullptr && inventory != nullptr){
            for(const TPair<FGuid, FS_BagInfo>& bag : bags->getBags()){
                if(bag.Value.ownerCharacterId == inventory->getCharacterId()){
                    DrawDebugBox(world, bag.Value.location, FVector(30.0f), FColor::Orange, false, 0.3f, 0, 2.0f);
                }
            }
        }
    }

    bool drawCheckpointDebug(float deltaTime){
        if(GEngine == nullptr){
            return true;
        }
        for(const FWorldContext& context : GEngine->GetWorldContexts()){
            UWorld* world = context.World();
            const UCheckpointSubsystem* checkpoints = world != nullptr ? UCheckpointSubsystem::get(world) : nullptr;
            if(checkpoints == nullptr || world->GetGameState() == nullptr){
                continue;
            }
            const UDeathBagSubsystem* bags = UDeathBagSubsystem::get(world);
            for(const APlayerState* player : world->GetGameState()->PlayerArray){
                const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
                if(pawn != nullptr && pawn->IsLocallyControlled()){
                    drawForPawn(world, checkpoints, bags, player, pawn);
                }
            }
        }
        return true;
    }

    void onCheckpointDebugChanged(IConsoleVariable* variable){
        if(variable->GetInt() != 0 && !checkpointTickerHandle.IsValid()){
            checkpointTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&drawCheckpointDebug), 0.25f);   // only while the view is on (Doc02 §5)
        }else if(variable->GetInt() == 0 && checkpointTickerHandle.IsValid()){
            FTSTicker::GetCoreTicker().RemoveTicker(checkpointTickerHandle);
            checkpointTickerHandle.Reset();
        }
    }

    struct FCheckpointDebugRegistrar{
        FCheckpointDebugRegistrar(){
            cvarDebugCheckpoints->SetOnChangedCallback(FConsoleVariableDelegate::CreateStatic(&onCheckpointDebugChanged));
        }
    };
    FCheckpointDebugRegistrar checkpointDebugRegistrar;
}
}

#endif

// Doc B01 guide BU14.2: Awaken.Debug.Support (Doc B22 3.5). Local drawing only, non-shipping.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"

namespace BuildingDebugView{
namespace{
    TAutoConsoleVariable<int32> cvarDebugSupport(TEXT("Awaken.Debug.Support"), 0, TEXT("1 = draw each building piece's support box, score, falloff and the edges that carry it."), ECVF_Default);
    FTSTicker::FDelegateHandle supportTickerHandle;

    FColor colourFor(float score, float threshold){
        if(score <= threshold){
            return FColor::Red;
        }
        return score >= 75.0f ? FColor::Green : (score >= 40.0f ? FColor::Yellow : FColor::Orange);
    }

    bool drawSupportDebug(float deltaTime){
        if(GEngine == nullptr){
            return true;
        }
        for(const FWorldContext& context : GEngine->GetWorldContexts()){
            UWorld* world = context.World();
            const UBuildingSubsystem* building = world != nullptr ? UBuildingSubsystem::get(world) : nullptr;
            if(building == nullptr){
                continue;
            }
            for(TActorIterator<ABuildingPieceActor> iterator(world); iterator; ++iterator){
                const ABuildingPieceActor* piece = *iterator;
                const UDA_BuildingPieceDefinition* definition = piece->findDefinition();
                if(definition == nullptr){
                    continue;
                }
                const FS_BuildingBox box = piece->getSupportBox();
                const float score = building->getIntegrityScore(piece->getPieceId());
                const FColor colour = colourFor(score, definition->collapseThreshold);
                DrawDebugBox(world, box.center, box.extent, box.getRotation(), colour, false, 0.3f, 0, 1.5f);
                DrawDebugString(world, box.center + FVector(0.0f, 0.0f, box.extent.Z + 10.0f),
                    FString::Printf(TEXT("%s %.0f (-%.0f/hop, falls <= %.0f)%s"), *definition->pieceId.ToString(), score, definition->integrityFalloffPerHop, definition->collapseThreshold, IBPI_StructuralNode::Execute_isAnchor(piece) ? TEXT(" ANCHOR") : TEXT("")),
                    nullptr, colour, 0.3f, true);
                // Host: the edges, and the supporter that carries the best path drawn thick (the factor of 3.12).
                const FS_BuildingSupportNode* node = building->getGraph().find(piece->getPieceId());
                if(node == nullptr){
                    continue;
                }
                float best = -1.0f;
                FGuid bestId;
                for(const FGuid& supporterId : node->supporters){
                    const FS_BuildingSupportNode* supporter = building->getGraph().find(supporterId);
                    if(supporter != nullptr && supporter->score > best){
                        best = supporter->score;
                        bestId = supporterId;
                    }
                }
                for(const FGuid& supporterId : node->supporters){
                    if(const ABuildingPieceActor* supporterActor = building->findPieceActor(supporterId)){
                        DrawDebugLine(world, supporterActor->getSupportBox().center, box.center, supporterId == bestId ? FColor::Cyan : FColor::Silver, false, 0.3f, 0, supporterId == bestId ? 3.0f : 1.0f);
                    }
                }
            }
        }
        return true;
    }

    void onSupportDebugChanged(IConsoleVariable* variable){
        if(variable->GetInt() != 0 && !supportTickerHandle.IsValid()){
            supportTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&drawSupportDebug), 0.25f);   // only while on (Doc02 §5)
        }else if(variable->GetInt() == 0 && supportTickerHandle.IsValid()){
            FTSTicker::GetCoreTicker().RemoveTicker(supportTickerHandle);
            supportTickerHandle.Reset();
        }
    }

    struct FRegisterSupportDebug{
        FRegisterSupportDebug(){
            cvarDebugSupport->SetOnChangedCallback(FConsoleVariableDelegate::CreateStatic(&onSupportDebugChanged));
        }
    };
    FRegisterSupportDebug registerSupportDebug;
}
}

#endif

// Private/NPCFramework/NPCDebugDraw.cpp
// Doc R16 guide section 8.2: Awaken.Debug.NPC, plus R16's lines in B12's shared Streaming view (the talk lock and the bark gate) and
// Navigation view (a scene-held NPC's paused path). Local, never replicated, non-shipping, one low-rate ticker.
#if !UE_BUILD_SHIPPING
#include "NPCFramework/NPC_Base.h"
#include "NPCFramework/NPCAmbientVoiceComponent.h"
#include "NPCFramework/NPCBarkSubsystem.h"
#include "NPCFramework/UNPCSettings.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"

namespace NPCDebugDraw{
namespace{
    TAutoConsoleVariable<int32> cvarNpc(TEXT("Awaken.Debug.NPC"), 0, TEXT("Draw each NPC's name key, talk lock, scenes and barks, and the bark gate (local)."), ECVF_Default);
    constexpr float drawSeconds = 0.55f;

    bool isOn(const TCHAR* name){
        const IConsoleVariable* variable = IConsoleManager::Get().FindConsoleVariable(name);   // B12's shared views
        return variable != nullptr && variable->GetInt() != 0;
    }

    void drawWorld(UWorld* world){
        const bool npcView = cvarNpc.GetValueOnGameThread() != 0;
        const bool streamingView = isOn(TEXT("Awaken.Debug.Streaming"));
        const bool navigationView = isOn(TEXT("Awaken.Debug.Navigation"));
        if(!npcView && !streamingView && !navigationView){
            return;
        }
        for(TActorIterator<ANPC_Base> iterator(world); iterator; ++iterator){
            ANPC_Base* npc = *iterator;
            const FVector head = npc->GetActorLocation() + FVector(0.0f, 0.0f, 140.0f);
            const APlayerState* holder = npc->HasAuthority() ? IBPI_DialogueNpc::Execute_getTalkingPlayer(npc) : nullptr;
            const FString talker = holder != nullptr ? holder->GetPlayerName() : GetNameSafe(npc->getTalkingPawn());
            const bool isTalking = npc->getTalkingPawn() != nullptr;
            if(npcView){
                const UNPCAmbientVoiceComponent* voice = npc->getAmbientVoice();
                const FString text = FString::Printf(TEXT("%s\ntalk %s, scenes %d\nbark in %.0f s: %s"), *npc->displayNameKey.ToString(),
                    isTalking ? *talker : TEXT("free"), npc->getSceneControlCount(), voice != nullptr ? voice->getSecondsUntilNextAttempt() : -1.0f,
                    voice != nullptr && voice->getLastResult().IsValid() ? *voice->getLastResult().ToString() : TEXT("ok"));
                DrawDebugString(world, head, text, nullptr, isTalking ? FColor::Cyan : FColor::White, drawSeconds);
            }else if(streamingView && isTalking){
                DrawDebugString(world, head, FString::Printf(TEXT("talk lock: %s (kept loaded)"), *talker), nullptr, FColor::Cyan, drawSeconds);
            }
            if(navigationView && npc->isHeldByScene()){
                DrawDebugString(world, head + FVector(0.0f, 0.0f, 30.0f), TEXT("path paused: scene"), nullptr, FColor::Orange, drawSeconds);
            }
        }
        if(npcView || streamingView){
            if(const UNPCBarkSubsystem* gate = UNPCBarkSubsystem::get(world)){
                for(const FS_BarkRecord& record : gate->getRecentBarks()){
                    DrawDebugCircle(world, record.location, UNPCSettings::get()->gateRadiusCm, 32, FColor::Yellow, false, drawSeconds, 0, 0.0f, FVector::XAxisVector, FVector::YAxisVector, false);
                    DrawDebugCircle(world, record.location, gate->getAreaRadius(), 32, FColor::Red, false, drawSeconds, 0, 0.0f, FVector::XAxisVector, FVector::YAxisVector, false);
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
            if(world != nullptr && world->IsGameWorld()){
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

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace{
    TAutoConsoleVariable<int32> cvarDebugGameFlow(TEXT("Awaken.Debug.GameFlow"), 0, TEXT("1 = draw the Game Flow state, the active slot, the last load's timings and its trace."), ECVF_Default);
    FTSTicker::FDelegateHandle gameFlowTickerHandle;

    bool drawGameFlowDebug(float deltaTime){
        if(GEngine == nullptr){
            return true;
        }
        int32 messageKey = 9500;
        for(const FWorldContext& context : GEngine->GetWorldContexts()){
            const UWorld* world = context.World();
            const UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
            const UGameFlowSubsystem* gameFlow = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr;
            if(gameFlow == nullptr){
                continue;
            }
            const FS_ActiveSlotInfo active = gameFlow->getActiveSlot();
            const FS_GameFlowTimings& timings = gameFlow->getLastTimings();
            GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, FColor::Green, FString::Printf(TEXT("[GameFlow] %s  slot '%s'%s"),
                *UEnum::GetValueAsString(gameFlow->getState()), *active.slotName, active.isNewGame ? TEXT(" (new game)") : TEXT("")));
            GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, FColor::White, FString::Printf(TEXT("   last load: read %.0f ms, level %.0f ms, world %.0f ms, players %.0f ms, total %.0f ms"),
                timings.loadSlotMs, timings.levelOpenMs, timings.worldRestoreMs, timings.playerRestoreMs, timings.totalMs));
            const TArray<FString>& trace = gameFlow->getLoadTrace();
            for(int32 index = FMath::Max(0, trace.Num() - 10); index < trace.Num(); index++){
                GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, FColor::White, FString::Printf(TEXT("   %02d  %s"), index, *trace[index]));
            }
        }
        return true;
    }

    void onGameFlowDebugChanged(IConsoleVariable* variable){
        if(variable->GetInt() != 0 && !gameFlowTickerHandle.IsValid()){
            gameFlowTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&drawGameFlowDebug), 0.25f);   // only while the view is on (Doc02 §5)
        }else if(variable->GetInt() == 0 && gameFlowTickerHandle.IsValid()){
            FTSTicker::GetCoreTicker().RemoveTicker(gameFlowTickerHandle);
            gameFlowTickerHandle.Reset();
        }
    }

    struct FGameFlowDebugRegistrar{
        FGameFlowDebugRegistrar(){
            cvarDebugGameFlow->SetOnChangedCallback(FConsoleVariableDelegate::CreateStatic(&onGameFlowDebugChanged));
        }
    };
    FGameFlowDebugRegistrar gameFlowDebugRegistrar;
}

#endif

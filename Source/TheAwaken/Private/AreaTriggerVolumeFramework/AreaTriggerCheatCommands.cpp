#include "AreaTriggerVolumeFramework/AreaTriggerVolume.h"

#if !UE_BUILD_SHIPPING

#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

namespace{
    FAutoConsoleCommandWithWorldAndArgs cmdTriggerList(TEXT("Awaken.Trigger.List"), TEXT("Awaken.Trigger.List. Host. Logs every area trigger volume with its kind, unlock tag and whether it is spent."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(world == nullptr){
                return;
            }
            if(world->GetNetMode() == NM_Client){
                UE_LOG(LogAwakenTrigger, Warning, TEXT("[Client] Awaken.Trigger.List ignored: volumes exist on the host only."));
                return;
            }
            int32 count = 0;
            for(TActorIterator<AAreaTriggerVolume> iterator(world); iterator; ++iterator){
                const AAreaTriggerVolume* volume = *iterator;
                UE_LOG(LogAwakenTrigger, Log, TEXT("%s  %s  %s  '%s'  %s"), *volume->triggerId.ToString(), *volume->GetName(), volume->kind == E_TriggerKind::Story ? TEXT("Story") : TEXT("Discovery"), *volume->unlockTag.ToString(), volume->isSpent() ? TEXT("spent") : TEXT("open"));
                count++;
            }
            UE_LOG(LogAwakenTrigger, Log, TEXT("%d area trigger volume(s)."), count);
        }));
}

#endif

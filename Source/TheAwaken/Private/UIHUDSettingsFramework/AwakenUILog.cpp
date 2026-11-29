#include "UIHUDSettingsFramework/AwakenUILog.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"

DEFINE_LOG_CATEGORY(LogAwakenUI);

FString getUIRoleName(const UWorld* world){
    if(world == nullptr || world->GetNetMode() == NM_Standalone){
        return FString(TEXT("Offline"));
    }
    if(world->GetNetMode() == NM_Client){
        return FString(TEXT("Client"));
    }
    return FString(TEXT("Host"));
}

UGameInstance* getUIGameInstance(const UObject* worldContext){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    return world != nullptr ? world->GetGameInstance() : nullptr;
}

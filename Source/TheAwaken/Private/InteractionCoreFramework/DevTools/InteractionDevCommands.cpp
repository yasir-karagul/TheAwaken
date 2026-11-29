// Private/InteractionCoreFramework/DevTools/InteractionDevCommands.cpp
// Non-shipping console commands for Doc B18 manual tests. A Shipping build never compiles this file.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InteractionCoreFramework/InteractionComponent.h"

namespace{
    // Awaken.Interaction.PressOnce <0|1>
    // TEMPORARY stand-in for the Doc B17 3.13 setting "press once instead of hold" (guide Step 4, tests 8 and 20).
    // The setting is local to one machine, so this acts on the first local player of the world the console belongs to: in a
    // Play In Editor session with several windows, run it in the window of the player you are testing.
    void pressOnceCommand(const TArray<FString>& arguments, UWorld* world){
        if(world == nullptr){
            return;
        }
        if(arguments.Num() < 1){
            UE_LOG(LogAwakenInteraction, Warning, TEXT("Awaken.Interaction.PressOnce <0|1>: 1 = press once instead of hold, 0 = hold the key"));
            return;
        }
        const APlayerController* controller = world->GetFirstPlayerController();
        const APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
        UInteractionComponent* interaction = pawn != nullptr ? pawn->FindComponentByClass<UInteractionComponent>() : nullptr;
        if(interaction == nullptr){
            UE_LOG(LogAwakenInteraction, Warning, TEXT("Awaken.Interaction.PressOnce: this window has no local pawn with an interaction component"));
            return;
        }
        const bool isPressOnce = arguments[0].ToBool();
        interaction->setPressOnceMode(isPressOnce);
        UE_LOG(LogAwakenInteraction, Log, TEXT("press-once mode %s for %s"), isPressOnce ? TEXT("ON") : TEXT("OFF"), *GetNameSafe(pawn));
    }

    FAutoConsoleCommandWithWorldAndArgs cmdPressOnce(TEXT("Awaken.Interaction.PressOnce"), TEXT("<0|1>: press once instead of hold, for the local player of this window (TEMPORARY until Doc B17)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&pressOnceCommand));
}

#endif
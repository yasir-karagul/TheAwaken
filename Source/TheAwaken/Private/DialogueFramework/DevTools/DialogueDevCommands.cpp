// Private/DialogueFramework/DevTools/DialogueDevCommands.cpp
// Non-shipping dev commands (Doc B22: Awaken.Dialogue.*). They register straight with the console, like CinematicCheatCommands.cpp.
// Delete this file to remove them.
#include "DialogueFramework/DialogueComponent.h"

#if !UE_BUILD_SHIPPING

#include "DialogueFramework/DialogueSaveParticipant.h"
#include "DialogueFramework/DialogueSeams.h"
#include "DialogueFramework/03Interfaces/BPI_DialogueNpc.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace{
    // Doc B22 3.2: a Host command typed on a client is refused with a log line.
    bool refusedOnClient(const UWorld* world, const TCHAR* command){
        if(world != nullptr && world->GetNetMode() == NM_Client){
            UE_LOG(LogAwakenDialogue, Warning, TEXT("%s is a host command: refused on a client"), command);
            return true;
        }
        return false;
    }

    UDialogueComponent* localDialogue(UWorld* world){
        APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
        return UDialogueComponent::findForPlayer(controller);
    }

    FAutoConsoleCommandWithWorldAndArgs cmdStart(TEXT("Awaken.Dialogue.Start"),
        TEXT("Awaken.Dialogue.Start. Host. The first player starts a conversation with the nearest NPC (any IBPI_DialogueNpc) and logs the result."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Dialogue.Start"))){
                return;
            }
            UDialogueComponent* dialogue = localDialogue(world);
            APlayerController* controller = world->GetFirstPlayerController();
            APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
            if(dialogue == nullptr || pawn == nullptr){
                UE_LOG(LogAwakenDialogue, Warning, TEXT("Awaken.Dialogue.Start: no player"));
                return;
            }
            AActor* nearest = nullptr;
            float nearestDistance = TNumericLimits<float>::Max();
            for(TActorIterator<AActor> iterator(world); iterator; ++iterator){
                if(!iterator->GetClass()->ImplementsInterface(UBPI_DialogueNpc::StaticClass())){
                    continue;   // R16: every ANPC_Base (the R11 stand-in is gone)
                }
                const float distance = FVector::Dist(iterator->GetActorLocation(), pawn->GetActorLocation());
                if(distance < nearestDistance){
                    nearestDistance = distance;
                    nearest = *iterator;
                }
            }
            if(nearest == nullptr){
                UE_LOG(LogAwakenDialogue, Warning, TEXT("Awaken.Dialogue.Start: no dialogue NPC in the level"));
                return;
            }
            const FS_DialogueResult result = dialogue->startDialogue(nearest);
            UE_LOG(LogAwakenDialogue, Log, TEXT("Awaken.Dialogue.Start -> %s %s"), result.success ? TEXT("started") : TEXT("refused"), *result.failReason.ToString());
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdClose(TEXT("Awaken.Dialogue.Close"),
        TEXT("Awaken.Dialogue.Close. Host. Closes the first player's conversation (ClosedByPlayer)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Dialogue.Close"))){
                return;
            }
            if(UDialogueComponent* dialogue = localDialogue(world)){
                dialogue->closeDialogue(E_DialogueEndReason::ClosedByPlayer);
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdHunted(TEXT("Awaken.Dialogue.Hunted"),
        TEXT("Awaken.Dialogue.Hunted <0|1>. Pretends an enemy is aware of every player, so Talk is refused with EnemyAware."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            FDialogueSeams::testForceHunted = args.Num() > 0 && args[0] == TEXT("1");
            UE_LOG(LogAwakenDialogue, Log, TEXT("Awaken.Dialogue.Hunted = %d"), FDialogueSeams::testForceHunted ? 1 : 0);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdSeen(TEXT("Awaken.Dialogue.Seen"),
        TEXT("Awaken.Dialogue.Seen. Host. Logs how many nodes the seen set holds."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Dialogue.Seen"))){
                return;
            }
            const UDialogueSaveParticipant* seen = UDialogueSaveParticipant::find(world);
            UE_LOG(LogAwakenDialogue, Log, TEXT("Awaken.Dialogue.Seen: %d nodes"), seen != nullptr ? seen->countSeen() : -1);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdClearSeen(TEXT("Awaken.Dialogue.ClearSeen"),
        TEXT("Awaken.Dialogue.ClearSeen. Host. Empties the seen set."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Dialogue.ClearSeen"))){
                return;
            }
            if(UDialogueSaveParticipant* seen = UDialogueSaveParticipant::find(world)){
                seen->clear();
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdDescribe(TEXT("Awaken.Dialogue.Describe"),
        TEXT("Awaken.Dialogue.Describe. Logs the first player's dialogue state on this machine."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            const UDialogueComponent* dialogue = localDialogue(world);
            if(dialogue == nullptr){
                UE_LOG(LogAwakenDialogue, Log, TEXT("Awaken.Dialogue.Describe: no component"));
                return;
            }
            const FS_DialoguePresentation presentation = dialogue->getPresentation();
            APlayerController* controller = world->GetFirstPlayerController();
            UE_LOG(LogAwakenDialogue, Log, TEXT("talking=%d tagOnPlayer=%d node=%s"), dialogue->isTalking() ? 1 : 0,
                UDialogueComponent::isPlayerTalking(controller != nullptr ? controller->PlayerState : nullptr) ? 1 : 0, *presentation.nodeId.ToString());
        }));
}

#endif

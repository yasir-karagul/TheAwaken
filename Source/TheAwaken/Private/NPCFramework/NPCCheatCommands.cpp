// Private/NPCFramework/NPCCheatCommands.cpp
// Doc R16 guide section 8.1 (Doc B22 3.2): Awaken.NPC.*. Each writes one line to LogAwakenNPC and never saves. Non-shipping.
// File-named namespace for the unity build. An NPC argument is its npcId or "nearest".
#if !UE_BUILD_SHIPPING
#include "NPCFramework/NPC_Base.h"
#include "NPCFramework/NPCAmbientVoiceComponent.h"
#include "NPCFramework/NPCBarkSubsystem.h"
#include "NPCFramework/NPCLog.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "DialogueFramework/DA_DialogueTree.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"

namespace NPCCheatCommands{
namespace{
    FVector referenceLocation(UWorld* world){
        const APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
        const APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
        return pawn != nullptr ? pawn->GetActorLocation() : FVector::ZeroVector;
    }

    // "nearest" (to the first local player, else the origin) or an npcId.
    ANPC_Base* findNpc(UWorld* world, const TArray<FString>& args){
        if(world == nullptr || args.Num() == 0){
            return nullptr;
        }
        FGuid id;
        if(FGuid::Parse(args[0], id)){
            return Cast<ANPC_Base>(UAINPCLibrary::findByNpcId(world, id));
        }
        if(!args[0].Equals(TEXT("nearest"), ESearchCase::IgnoreCase)){
            return nullptr;
        }
        const FVector from = referenceLocation(world);
        ANPC_Base* nearest = nullptr;
        double nearestDistance = TNumericLimits<double>::Max();
        for(TActorIterator<ANPC_Base> iterator(world); iterator; ++iterator){
            const double distance = FVector::DistSquared(iterator->GetActorLocation(), from);
            if(distance < nearestDistance){
                nearestDistance = distance;
                nearest = *iterator;
            }
        }
        return nearest;
    }

    bool isHost(UWorld* world, const TCHAR* command){
        if(world == nullptr || world->GetNetMode() == NM_Client){
            UE_LOG(LogAwakenNPC, Warning, TEXT("%s is a host command: refused on a client"), command);
            return false;
        }
        return true;
    }

    // player=<i>: the i-th PlayerState of the game state (0 by default).
    APlayerState* findPlayer(UWorld* world, const TArray<FString>& args){
        int32 index = 0;
        for(const FString& arg : args){
            if(arg.StartsWith(TEXT("player="))){
                index = FCString::Atoi(*arg.RightChop(7));
            }
        }
        const AGameStateBase* state = world != nullptr ? world->GetGameState() : nullptr;
        return state != nullptr && state->PlayerArray.IsValidIndex(index) ? state->PlayerArray[index].Get() : nullptr;
    }

    FGameplayTag sceneTagArg(const TArray<FString>& args){
        return args.Num() >= 2 ? UGameplayTagsManager::Get().RequestGameplayTag(FName(*args[1]), false) : FGameplayTag();
    }

    // ---- Awaken.NPC.State npc ----
    void state(const TArray<FString>& args, UWorld* world){
        const ANPC_Base* npc = findNpc(world, args);
        if(npc == nullptr){
            UE_LOG(LogAwakenNPC, Display, TEXT("Awaken.NPC.State <npcId|nearest>: no NPC found"));
            return;
        }
        const UNPCAmbientVoiceComponent* voice = npc->getAmbientVoice();
        const FString talker = npc->HasAuthority() ? GetNameSafe(IBPI_DialogueNpc::Execute_getTalkingPlayer(const_cast<ANPC_Base*>(npc)))
            : GetNameSafe(npc->getTalkingPawn());
        NPC_LOG(Log, world, "Awaken.NPC.State %s (%s): tree %s, alive %d, talking %s, scenes %d, next bark %.1f s, last bark %s, barks %d",
            *npc->npcId.ToString(), *npc->GetName(), *npc->dialogueTree.ToString(), npc->isAliveNow() ? 1 : 0, *talker, npc->getSceneControlCount(),
            voice != nullptr ? voice->getSecondsUntilNextAttempt() : -1.0f, voice != nullptr ? *voice->getLastResult().ToString() : TEXT("-"),
            voice != nullptr ? voice->getBarkCount() : 0);
    }

    // ---- Awaken.NPC.Bark npc ----
    void bark(const TArray<FString>& args, UWorld* world){
        ANPC_Base* npc = findNpc(world, args);
        UNPCAmbientVoiceComponent* voice = npc != nullptr ? npc->getAmbientVoice() : nullptr;
        if(voice == nullptr){
            UE_LOG(LogAwakenNPC, Display, TEXT("Awaken.NPC.Bark <npcId|nearest>: no NPC found"));
            return;
        }
        const FGameplayTag result = voice->attemptBark();
        NPC_LOG(Log, world, "Awaken.NPC.Bark %s: %s", *npc->GetName(), result.IsValid() ? *result.ToString() : TEXT("played"));
    }

    // ---- Awaken.NPC.BarkStorm radius ----
    void barkStorm(const TArray<FString>& args, UWorld* world){
        const double radius = args.Num() > 0 ? FCString::Atod(*args[0]) : 3000.0;
        const FVector from = referenceLocation(world);
        int32 played = 0;
        int32 refused = 0;
        for(TActorIterator<ANPC_Base> iterator(world); iterator; ++iterator){
            UNPCAmbientVoiceComponent* voice = iterator->getAmbientVoice();
            if(voice == nullptr || FVector::DistSquared(iterator->GetActorLocation(), from) > FMath::Square(radius)){
                continue;
            }
            const FGameplayTag result = voice->attemptBark();
            NPC_LOG(Log, world, "  %s: %s", *iterator->GetName(), result.IsValid() ? *result.ToString() : TEXT("played"));
            result.IsValid() ? refused++ : played++;
        }
        NPC_LOG(Log, world, "Awaken.NPC.BarkStorm %.0f: %d played, %d refused", radius, played, refused);
    }

    // ---- Awaken.NPC.TakeScene / ReleaseScene npc sceneTag player=<i> ----
    void takeScene(const TArray<FString>& args, UWorld* world){
        if(!isHost(world, TEXT("Awaken.NPC.TakeScene"))){
            return;
        }
        ANPC_Base* npc = findNpc(world, args);
        const FGameplayTag sceneTag = sceneTagArg(args);
        if(npc == nullptr || !sceneTag.IsValid()){
            UE_LOG(LogAwakenNPC, Display, TEXT("Awaken.NPC.TakeScene <npcId|nearest> <sceneTag> [player=<i>]: no NPC or unknown tag"));
            return;
        }
        const bool taken = npc->takeByScene(sceneTag, findPlayer(world, args));
        NPC_LOG(Log, world, "Awaken.NPC.TakeScene %s %s: %s (%d held)", *npc->GetName(), *sceneTag.ToString(), taken ? TEXT("taken") : TEXT("already held"),
            npc->getSceneControlCount());
    }

    void releaseScene(const TArray<FString>& args, UWorld* world){
        if(!isHost(world, TEXT("Awaken.NPC.ReleaseScene"))){
            return;
        }
        ANPC_Base* npc = findNpc(world, args);
        const FGameplayTag sceneTag = sceneTagArg(args);
        if(npc == nullptr || !sceneTag.IsValid()){
            UE_LOG(LogAwakenNPC, Display, TEXT("Awaken.NPC.ReleaseScene <npcId|nearest> <sceneTag> [player=<i>]: no NPC or unknown tag"));
            return;
        }
        const bool released = npc->releaseByScene(sceneTag, findPlayer(world, args));
        NPC_LOG(Log, world, "Awaken.NPC.ReleaseScene %s %s: %s (%d held)", *npc->GetName(), *sceneTag.ToString(), released ? TEXT("released") : TEXT("no such record"),
            npc->getSceneControlCount());
    }

    // ---- Awaken.NPC.Kill npc ----
    void kill(const TArray<FString>& args, UWorld* world){
        if(!isHost(world, TEXT("Awaken.NPC.Kill"))){
            return;
        }
        ANPC_Base* npc = findNpc(world, args);
        if(npc == nullptr || npc->getCombat() == nullptr){
            UE_LOG(LogAwakenNPC, Display, TEXT("Awaken.NPC.Kill <npcId|nearest>: no NPC found"));
            return;
        }
        if(npc->getProfile() != nullptr && npc->getProfile()->essential){
            NPC_LOG(Log, world, "Awaken.NPC.Kill %s refused: Essential NPCs cannot die (B12)", *npc->GetName());
            return;
        }
        npc->getCombat()->confirmDeath(npc, nullptr, T_DamageType_Melee.GetTag());   // B12's death path, then R16's conversation end
        NPC_LOG(Log, world, "Awaken.NPC.Kill %s", *npc->GetName());
    }

    // ---- Awaken.NPC.Validate ----
    void validate(const TArray<FString>& args, UWorld* world){
        int32 checked = 0;
        int32 warnings = 0;
        for(TActorIterator<ANPC_Base> iterator(world); iterator; ++iterator){
            checked++;
            if(iterator->dialogueTree.IsNull()){
                warnings++;
                NPC_LOG(Warning, world, "Awaken.NPC.Validate: %s (%s) has no dialogue tree on its class (barks only)", *iterator->GetName(),
                    *iterator->GetClass()->GetName());
            }
            if(iterator->displayNameKey.IsNone()){
                warnings++;
                NPC_LOG(Warning, world, "Awaken.NPC.Validate: %s (%s) has no displayNameKey on its class", *iterator->GetName(), *iterator->GetClass()->GetName());
            }
        }
        NPC_LOG(Log, world, "Awaken.NPC.Validate: %d NPC(s), %d warning(s)", checked, warnings);
    }

    FAutoConsoleCommandWithWorldAndArgs cmdState(TEXT("Awaken.NPC.State"), TEXT("Awaken.NPC.State <npcId|nearest>. Prints the NPC's tree, life, talker, scenes and barks."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&state));
    FAutoConsoleCommandWithWorldAndArgs cmdBark(TEXT("Awaken.NPC.Bark"), TEXT("Awaken.NPC.Bark <npcId|nearest>. Runs one bark attempt now and prints the first refusal."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&bark));
    FAutoConsoleCommandWithWorldAndArgs cmdStorm(TEXT("Awaken.NPC.BarkStorm"), TEXT("Awaken.NPC.BarkStorm <radius>. Every NPC within the radius tries to bark at once."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&barkStorm));
    FAutoConsoleCommandWithWorldAndArgs cmdTake(TEXT("Awaken.NPC.TakeScene"), TEXT("Awaken.NPC.TakeScene <npcId|nearest> <sceneTag> [player=<i>]. Host."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&takeScene));
    FAutoConsoleCommandWithWorldAndArgs cmdRelease(TEXT("Awaken.NPC.ReleaseScene"), TEXT("Awaken.NPC.ReleaseScene <npcId|nearest> <sceneTag> [player=<i>]. Host."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&releaseScene));
    FAutoConsoleCommandWithWorldAndArgs cmdKill(TEXT("Awaken.NPC.Kill"), TEXT("Awaken.NPC.Kill <npcId|nearest>. Host. Kills a non-Essential NPC through Combat."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&kill));
    FAutoConsoleCommandWithWorldAndArgs cmdValidate(TEXT("Awaken.NPC.Validate"), TEXT("Awaken.NPC.Validate. Lists NPCs whose class has no tree or no name key."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&validate));
}
}
#endif

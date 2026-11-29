// Doc B22 3.4 / R07 guide 8.1: the Character & Animation dev commands and the Awaken.Debug.Locomotion view. Non-shipping only.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/BreathComponent.h"
#include "CharacterAnimationFramework/CharacterAnimationLog.h"
#include "CharacterAnimationFramework/CharacterAnimationValidation.h"
#include "CharacterAnimationFramework/UCharacterAnimationSettings.h"
#include "CharacterAnimationFramework/03Interfaces/BPI_Climbable.h"
#include "CosmeticEventsEnvironmentPresentationFramework/WaterRegistrySubsystem.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Containers/Ticker.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "HAL/IConsoleManager.h"

// The file-named outer namespace keeps these helpers apart from other DevTools files in a unity build.
namespace CharacterCheatCommands{
namespace{
    // player=<index> picks a player (default 0). Every other argument is returned in outPlain.
    ACharacter* resolveCharacter(UWorld* world, const TArray<FString>& arguments, TArray<FString>& outPlain){
        int32 index = 0;
        outPlain.Reset();
        for(const FString& argument : arguments){
            if(argument.StartsWith(TEXT("player="))){
                index = FCString::Atoi(*argument.Mid(7));
            }else{
                outPlain.Add(argument);
            }
        }
        const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
        const APlayerState* player = (gameState != nullptr && gameState->PlayerArray.IsValidIndex(index)) ? gameState->PlayerArray[index].Get() : nullptr;
        return player != nullptr ? Cast<ACharacter>(player->GetPawn()) : nullptr;
    }

    UAwakenMovementComponent* movementOf(const ACharacter* character){
        return character != nullptr ? Cast<UAwakenMovementComponent>(character->GetCharacterMovement()) : nullptr;
    }

    bool requireHost(UWorld* world, const TCHAR* usage, ACharacter* character){
        if(world == nullptr || world->GetNetMode() == NM_Client || movementOf(character) == nullptr){
            CHARACTER_LOG(Warning, world, "Usage: %s (host, a target with the Awaken movement component)", usage);
            return false;
        }
        return true;
    }

    void cmdTeleport(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        ACharacter* character = resolveCharacter(world, arguments, plain);
        if(!requireHost(world, TEXT("Awaken.Player.Teleport x y z [player=N]"), character) || plain.Num() < 3){
            return;
        }
        const FVector target(FCString::Atof(*plain[0]), FCString::Atof(*plain[1]), FCString::Atof(*plain[2]));
        const UWaterRegistrySubsystem* water = UWaterRegistrySubsystem::get(world);
        if(water != nullptr && water->isLocationInWater(target)){
            CHARACTER_LOG(Log, world, "Teleport refused: %s is in water", *target.ToCompactString());
            return;
        }
        if(target.Z <= world->GetWorldSettings()->KillZ){   // never outside the world (below the kill height)
            CHARACTER_LOG(Log, world, "Teleport refused: %s is outside the world", *target.ToCompactString());
            return;
        }
        UAwakenMovementComponent* movement = movementOf(character);
        character->SetActorLocation(target, false, nullptr, ETeleportType::TeleportPhysics);
        movement->Velocity = FVector::ZeroVector;
        movement->SetMovementMode(MOVE_Falling);
        CHARACTER_LOG(Log, world, "Teleported %s to %s", *character->GetName(), *target.ToCompactString());
    }

    void cmdState(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        const ACharacter* character = resolveCharacter(world, arguments, plain);
        const UAwakenMovementComponent* movement = movementOf(character);
        if(movement == nullptr){
            CHARACTER_LOG(Warning, world, "Usage: Awaken.Character.State [player=N]");
            return;
        }
        const FS_LookConstraint look = movement->getLookConstraint();
        CHARACTER_LOG(Log, world, "%s: state %s, mode %s, speed x%.2f, climb %s alpha %.2f, look offset %.0f, look limit %s %.0f, flow %s, struggling %d",
            *character->GetName(), *UEnum::GetValueAsString(movement->getLocomotionState()), *movement->GetMovementName(), movement->getSpeedMultiplier(),
            *GetNameSafe(movement->getClimbTarget()), movement->getClimbAlpha(), movement->getLookYawOffset(), look.active ? TEXT("on") : TEXT("off"),
            look.limitDegrees, *movement->getLastFlow().ToCompactString(), movement->getIsStrugglingInCurrent() ? 1 : 0);
        if(const UBreathComponent* breath = character->FindComponentByClass<UBreathComponent>()){
            CHARACTER_LOG(Log, world, "   breath %.1f / %.1f (%s)", breath->currentBreath(), breath->getBreathState().capacity, *UEnum::GetValueAsString(breath->getBreathState().mode));
        }
    }

    void cmdSetMesh(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        ACharacter* character = resolveCharacter(world, arguments, plain);
        AAwakenPlayerState* state = character != nullptr ? character->GetPlayerState<AAwakenPlayerState>() : nullptr;
        if(state == nullptr || plain.Num() < 1){
            CHARACTER_LOG(Warning, world, "Usage: Awaken.Character.SetMesh index [player=N] (host)");
            return;
        }
        const bool isSet = state->setCosmeticMeshIndex(FCString::Atoi(*plain[0]), UCharacterAnimationSettings::get()->loadMeshPool());
        CHARACTER_LOG(Log, world, "SetMesh %s: %s", *plain[0], isSet ? TEXT("done") : TEXT("refused (outside the pool)"));
    }

    void cmdClimb(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        ACharacter* character = resolveCharacter(world, arguments, plain);
        if(!requireHost(world, TEXT("Awaken.Character.Climb [player=N]"), character)){
            return;
        }
        // The nearest climbable within 3 m: the same gate as pressing E on it.
        AActor* best = nullptr;
        float bestDistance = 300.0f;
        for(TActorIterator<AActor> iterator(world); iterator; ++iterator){
            if(!iterator->Implements<UBPI_Climbable>()){
                continue;
            }
            const FS_ClimbRoute route = IBPI_Climbable::Execute_getClimbRoute(*iterator);
            const FVector nearest = FMath::ClosestPointOnSegment(character->GetActorLocation(), route.bottomPoint, route.topPoint);
            const float distance = FVector::Dist(nearest, character->GetActorLocation());
            if(distance < bestDistance){
                best = *iterator;
                bestDistance = distance;
            }
        }
        if(best == nullptr){
            CHARACTER_LOG(Log, world, "Climb: no climbable within 3 m");
            return;
        }
        const FGameplayTag reason = movementOf(character)->beginClimbNow(best);
        CHARACTER_LOG(Log, world, "Climb %s: %s", *best->GetName(), reason.IsValid() ? *reason.ToString() : TEXT("started"));
    }

    void cmdEndClimb(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        ACharacter* character = resolveCharacter(world, arguments, plain);
        if(!requireHost(world, TEXT("Awaken.Character.EndClimb reason [player=N]"), character) || plain.Num() < 1){
            return;
        }
        const int64 value = StaticEnum<E_ClimbEndReason>()->GetValueByNameString(plain[0]);
        if(value == INDEX_NONE){
            CHARACTER_LOG(Warning, world, "EndClimb: unknown reason %s (ReachedTop, ReachedBottom, Jumped, Hit, PieceLost, HealthZero, Disconnected)", *plain[0]);
            return;
        }
        movementOf(character)->endClimb(static_cast<E_ClimbEndReason>(value));
    }

    void cmdSetBreath(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        ACharacter* character = resolveCharacter(world, arguments, plain);
        UBreathComponent* breath = character != nullptr ? character->FindComponentByClass<UBreathComponent>() : nullptr;
        if(breath == nullptr || plain.Num() < 1){
            CHARACTER_LOG(Warning, world, "Usage: Awaken.Character.SetBreath seconds [player=N] (host)");
            return;
        }
        breath->setBreathForTest(FCString::Atof(*plain[0]));
    }

    void cmdFall(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        ACharacter* character = resolveCharacter(world, arguments, plain);
        if(!requireHost(world, TEXT("Awaken.Character.Fall height [player=N]"), character) || plain.Num() < 1){
            return;
        }
        const float height = FCString::Atof(*plain[0]);
        UAwakenMovementComponent* movement = movementOf(character);
        character->SetActorLocation(character->GetActorLocation() + FVector(0.0f, 0.0f, height), false, nullptr, ETeleportType::TeleportPhysics);
        movement->Velocity = FVector::ZeroVector;
        movement->SetMovementMode(MOVE_Falling);
        CHARACTER_LOG(Log, world, "%s falls from %.0f cm", *character->GetName(), height);
    }

    void cmdValidate(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> errors;
        FCharacterAnimationValidation::validateAll(errors);
        for(const FString& error : errors){
            CHARACTER_LOG(Error, world, "%s", *error);
        }
        CHARACTER_LOG(Log, world, "Awaken.Character.Validate: %d error(s)", errors.Num());
    }

    // ---- Awaken.Debug.Locomotion (8.2): local only, never replicated ----
    TAutoConsoleVariable<int32> cvarDebugLocomotion(TEXT("Awaken.Debug.Locomotion"), 0, TEXT("1 = draw each character's locomotion state, speed, climb route, look limit and flow."), ECVF_Default);
    FTSTicker::FDelegateHandle debugTicker;

    bool drawLocomotion(float deltaTime){
        if(GEngine == nullptr){
            return true;
        }
        for(const FWorldContext& context : GEngine->GetWorldContexts()){
            UWorld* world = context.World();
            if(world == nullptr || !world->IsGameWorld()){
                continue;
            }
            for(TActorIterator<ACharacter> iterator(world); iterator; ++iterator){
                const UAwakenMovementComponent* movement = movementOf(*iterator);
                if(movement == nullptr){
                    continue;
                }
                const FVector head = iterator->GetActorLocation() + FVector(0.0f, 0.0f, 110.0f);
                DrawDebugString(world, head, FString::Printf(TEXT("%s x%.2f"), *UEnum::GetValueAsString(movement->getLocomotionState()), movement->getSpeedMultiplier()), nullptr, FColor::Cyan, 0.3f);
                if(const AActor* target = movement->getClimbTarget()){
                    const FS_ClimbRoute route = IBPI_Climbable::Execute_getClimbRoute(target);
                    DrawDebugLine(world, route.bottomPoint, route.topPoint, FColor::Green, false, 0.3f, 0, 3.0f);
                    DrawDebugSphere(world, FMath::Lerp(route.bottomPoint, route.topPoint, movement->getClimbAlpha()), 15.0f, 8, FColor::Yellow, false, 0.3f);
                }
                const FS_LookConstraint look = movement->getLookConstraint();
                if(look.active){
                    const FVector left = FRotator(0.0f, look.centerYaw - look.limitDegrees, 0.0f).Vector() * 150.0f;
                    const FVector right = FRotator(0.0f, look.centerYaw + look.limitDegrees, 0.0f).Vector() * 150.0f;
                    DrawDebugLine(world, head, head + left, FColor::Orange, false, 0.3f);
                    DrawDebugLine(world, head, head + right, FColor::Orange, false, 0.3f);
                }
                if(!movement->getLastFlow().IsNearlyZero()){
                    DrawDebugDirectionalArrow(world, iterator->GetActorLocation(), iterator->GetActorLocation() + movement->getLastFlow(), 40.0f, FColor::Blue, false, 0.3f);
                }
            }
        }
        return true;
    }

    void onDebugChanged(IConsoleVariable* variable){
        if(variable->GetInt() > 0 && !debugTicker.IsValid()){
            debugTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&drawLocomotion), 0.25f);
        }else if(variable->GetInt() <= 0 && debugTicker.IsValid()){
            FTSTicker::GetCoreTicker().RemoveTicker(debugTicker);
            debugTicker.Reset();
        }
    }

    struct FDebugRegistration{
        FDebugRegistration(){
            cvarDebugLocomotion->SetOnChangedCallback(FConsoleVariableDelegate::CreateStatic(&onDebugChanged));
        }
    } debugRegistration;

    FAutoConsoleCommandWithWorldAndArgs teleportCommand(TEXT("Awaken.Player.Teleport"), TEXT("x y z [player=N]: move the character there and let it fall. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdTeleport));
    FAutoConsoleCommandWithWorldAndArgs stateCommand(TEXT("Awaken.Character.State"), TEXT("[player=N]: locomotion state, mode, speed, climb, look and flow."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdState));
    FAutoConsoleCommandWithWorldAndArgs setMeshCommand(TEXT("Awaken.Character.SetMesh"), TEXT("index [player=N]: set the cosmetic mesh index. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdSetMesh));
    FAutoConsoleCommandWithWorldAndArgs climbCommand(TEXT("Awaken.Character.Climb"), TEXT("[player=N]: climb the nearest climbable through the climb gate. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdClimb));
    FAutoConsoleCommandWithWorldAndArgs endClimbCommand(TEXT("Awaken.Character.EndClimb"), TEXT("reason [player=N]: end the climb with that E_ClimbEndReason. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdEndClimb));
    FAutoConsoleCommandWithWorldAndArgs setBreathCommand(TEXT("Awaken.Character.SetBreath"), TEXT("seconds [player=N]: breath left from now. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdSetBreath));
    FAutoConsoleCommandWithWorldAndArgs fallCommand(TEXT("Awaken.Character.Fall"), TEXT("height [player=N]: lift the character by height and let it fall. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdFall));
    FAutoConsoleCommandWithWorldAndArgs validateCommand(TEXT("Awaken.Character.Validate"), TEXT("The R07 data check (Step 2)."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdValidate));
}
}

#endif

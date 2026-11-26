#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/Package.h"
#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/VFXLog.h"
#include "VFXFramework/VFXSubsystem.h"

namespace VFXDevCommands{

    UVFXSubsystem* getVFX(UWorld* world){
        if(world == nullptr){
            return nullptr;
        }

        return world->GetSubsystem<UVFXSubsystem>();
    }

    FGameplayTag parseTag(const FString& text){
        return FGameplayTag::RequestGameplayTag(FName(*text), false);
    }

    FVector getPointInFrontOfPlayer(UWorld* world){
        APlayerController* controller = UGameplayStatics::GetPlayerController(world, 0);
        if(controller == nullptr){
            return FVector::ZeroVector;
        }

        FVector viewLocation = FVector::ZeroVector;
        FRotator viewRotation = FRotator::ZeroRotator;
        controller->GetPlayerViewPoint(viewLocation, viewRotation);
        return viewLocation + viewRotation.Vector() * 300.0f;
    }

    void reportCheck(bool condition, const TCHAR* text, int32& failures){
        if(condition){
            UE_LOG(LogAwakenVFX, Log, TEXT("SelfTest PASS: %s"), text);
        }else{
            UE_LOG(LogAwakenVFX, Error, TEXT("SelfTest FAIL: %s"), text);
            failures++;
        }
    }

    void playEffect(const TArray<FString>& arguments, UWorld* world){
        UVFXSubsystem* vfx = getVFX(world);
        if(vfx == nullptr || arguments.Num() < 1){
            UE_LOG(LogAwakenVFX, Warning, TEXT("Usage: Awaken.VFX.Play <effectTag> [sourceTag]"));
            return;
        }

        const FGameplayTag effectTag = parseTag(arguments[0]);
        FGameplayTag sourceTag = T_VFX_Source_World;
        if(arguments.Num() > 1){
            sourceTag = parseTag(arguments[1]);
        }

        const FTransform transform(FRotator::ZeroRotator, getPointInFrontOfPlayer(world));
        const FS_EffectHandle handle = vfx->requestEffect(effectTag, transform, nullptr, NAME_None, sourceTag, nullptr);

        UE_LOG(LogAwakenVFX, Log, TEXT("Awaken.VFX.Play: handle id %d, failReason '%s'."), handle.id, *handle.failReason.ToString());
    }

    void clearSource(const TArray<FString>& arguments, UWorld* world){
        UVFXSubsystem* vfx = getVFX(world);
        if(vfx == nullptr || arguments.Num() < 1){
            UE_LOG(LogAwakenVFX, Warning, TEXT("Usage: Awaken.VFX.Clear <sourceTag>"));
            return;
        }

        const int32 removed = vfx->destroyAllForSourceTag(parseTag(arguments[0]), false);
        UE_LOG(LogAwakenVFX, Log, TEXT("Awaken.VFX.Clear: %d effects removed."), removed);
    }

    void printStats(const TArray<FString>& arguments, UWorld* world){
        UVFXSubsystem* vfx = getVFX(world);
        if(vfx == nullptr){
            UE_LOG(LogAwakenVFX, Warning, TEXT("Awaken.VFX.Stats: no VFX subsystem in this world."));
            return;
        }

        UE_LOG(LogAwakenVFX, Log, TEXT("Awaken.VFX.Stats: %d definitions registered, %d effects running."), vfx->getRegisteredEffectCount(), vfx->getActiveEffectCount());
    }

    // Two owners and one ownerless request share one source tag. Cleanup of one owner must leave the others alone.
    // Then an effect attached later to a target actor must be removed when that actor is destroyed.
    void runSelfTest(const TArray<FString>& arguments, UWorld* world){
        UVFXSubsystem* vfx = getVFX(world);
        if(vfx == nullptr || arguments.Num() < 1){
            UE_LOG(LogAwakenVFX, Warning, TEXT("Usage: Awaken.VFX.SelfTest <effectTag>"));
            return;
        }

        const FGameplayTag effectTag = parseTag(arguments[0]);
        const FGameplayTag sourceTag = T_VFX_Source_World;
        UObject* ownerA = NewObject<UObject>(GetTransientPackage());
        UObject* ownerB = NewObject<UObject>(GetTransientPackage());
        const FVector point = getPointInFrontOfPlayer(world);
        const FTransform transform(FRotator::ZeroRotator, point);
        int32 failures = 0;

        const FS_EffectHandle handleA = vfx->requestEffect(effectTag, transform, nullptr, NAME_None, sourceTag, ownerA);
        const FS_EffectHandle handleB = vfx->requestEffect(effectTag, transform, nullptr, NAME_None, sourceTag, ownerB);
        const FS_EffectHandle handleC = vfx->requestEffect(effectTag, transform, nullptr, NAME_None, sourceTag, nullptr);

        reportCheck(handleA.isValid() && handleB.isValid() && handleC.isValid(), TEXT("three requests return valid handles"), failures);
        reportCheck(vfx->isEffectActive(handleA) && vfx->isEffectActive(handleB) && vfx->isEffectActive(handleC), TEXT("all three effects are active"), failures);

        reportCheck(vfx->destroyAllForSource(sourceTag, ownerA) == 1, TEXT("cleanup of owner A removes exactly one effect"), failures);
        reportCheck(!vfx->isEffectActive(handleA), TEXT("owner A's effect is gone"), failures);
        reportCheck(vfx->isEffectActive(handleB) && vfx->isEffectActive(handleC), TEXT("owner B's and the ownerless effect are untouched"), failures);

        reportCheck(vfx->destroyAllForSource(sourceTag, ownerB) == 1, TEXT("cleanup of owner B removes exactly one effect"), failures);
        reportCheck(vfx->isEffectActive(handleC), TEXT("the ownerless effect is still untouched"), failures);

        reportCheck(vfx->destroyAllForSource(sourceTag, nullptr) == 1, TEXT("cleanup with no owner removes the ownerless effect"), failures);

        // An effect spawned at a world location and attached later is not owned by the target actor.
        // It must still be removed when the target ends play.
        AActor* targetActor = world->SpawnActor<AActor>(point, FRotator::ZeroRotator);
        if(targetActor != nullptr){
            USceneComponent* root = NewObject<USceneComponent>(targetActor, TEXT("Root"));
            targetActor->SetRootComponent(root);
            root->RegisterComponent();

            const FS_EffectHandle handleD = vfx->requestEffect(effectTag, transform, nullptr, NAME_None, sourceTag, nullptr);
            vfx->attachEffect(handleD, targetActor, NAME_None);
            reportCheck(vfx->isEffectActive(handleD), TEXT("an effect attached later is active"), failures);

            targetActor->Destroy();
            reportCheck(!vfx->isEffectActive(handleD), TEXT("the attached effect is removed when its target ends play"), failures);

            // Safety: nothing of this test may be left behind.
            vfx->destroyAllForSource(sourceTag, nullptr);
        }else{
            reportCheck(false, TEXT("the target actor could be spawned"), failures);
        }

        if(failures == 0){
            UE_LOG(LogAwakenVFX, Log, TEXT("Awaken.VFX.SelfTest: all checks passed."));
        }else{
            UE_LOG(LogAwakenVFX, Error, TEXT("Awaken.VFX.SelfTest: %d checks failed."), failures);
        }
    }

    FAutoConsoleCommandWithWorldAndArgs playEffectCommand(
        TEXT("Awaken.VFX.Play"),
        TEXT("Awaken.VFX.Play <effectTag> [sourceTag]. Plays an effect in front of the player."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&playEffect));

    FAutoConsoleCommandWithWorldAndArgs clearSourceCommand(
        TEXT("Awaken.VFX.Clear"),
        TEXT("Awaken.VFX.Clear <sourceTag>. Destroys every effect of that source, any owner."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&clearSource));

    FAutoConsoleCommandWithWorldAndArgs printStatsCommand(
        TEXT("Awaken.VFX.Stats"),
        TEXT("Awaken.VFX.Stats. Logs the definition and running effect counts."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&printStats));

    FAutoConsoleCommandWithWorldAndArgs runSelfTestCommand(
        TEXT("Awaken.VFX.SelfTest"),
        TEXT("Awaken.VFX.SelfTest <effectTag>. Checks owner-scoped cleanup and attached-effect removal."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runSelfTest));

}

#endif

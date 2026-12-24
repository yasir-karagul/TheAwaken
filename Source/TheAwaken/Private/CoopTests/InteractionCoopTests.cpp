// Private/CoopTests/InteractionCoopTests.cpp
// Doc B18 guide Step 12: the 25 cases on a listen server with two guests, on the real /Game/Awaken/Tests/TestMap_Interaction, with the real
// IA_Interact mapping (the E key goes through the guest's own player controller) and the real DA_InteractionSettings.
//
//   Awaken.Coop.Interaction.Focus   cases 1, 2, 3, 4, 5, 6, 16, 21, 22, 23
//   Awaken.Coop.Interaction.Holds   cases 7, 8, 9, 10, 11, 17, 18, 19, 20, 24, 25
//   Awaken.Coop.Interaction.Locks   cases 12, 13, 14, 15
//
// Not covered here: what the UI draws (the prompt widget and the seconds a reason line stays up are Doc B17's).
#include "CoopTests/CoopTestHarness.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "CoopTests/CoopTestInteractables.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "AbilitySystemComponent.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "CarryEncumbranceFramework/02Tags/T_CarryEncumbranceFramework.h"
#include "Engine/NetConnection.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "InputKeyEventArgs.h"
#include "InputMappingContext.h"
#include "TimerManager.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionCoreFramework/DA_InteractionSettings.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "InteractionCoreFramework/InteractionLockComponent.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "LocalizationFramework/LocalizationService.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"

using namespace AwakenCoop;

namespace AwakenInteractionCoop{
    constexpr double interactionTimeout = 10.0;
    const TCHAR* const mapPath = TEXT("/Game/Awaken/Tests/TestMap_Interaction");

    // Placed in the map (editor work of Step 12).
    const FVector frontLocation(200.0, 0.0, 150.0);
    const FVector behindWallLocation(650.0, 600.0, 150.0);
    const FVector farLocation(2000.0, 0.0, 150.0);
    const FVector brokenLocation(200.0, -600.0, 150.0);
    const FVector holdLocation(200.0, -250.0, 150.0);
    const FVector sharedLocation(200.0, 250.0, 150.0);

    // What one machine heard. Gameplay Messages are local to a machine, so each has its own.
    struct FHeard{
        TArray<FGameplayTag> refusals;
        TArray<E_InteractionHoldCancelReason> cancels;
        int32 started = 0;
        int32 completed = 0;
    };

    // A hit planned for the exact frame in which a hold's duration elapses (cases 10, 11, 25).
    struct FPlannedHit{
        bool isArmed = false;
        bool beforeTimers = false;
        float newHP = 0.0f;
        double endTime = 0.0;
        bool dueWhenHit = false;      // the hold's duration timer had already fired when the hit landed
        int32 completionsWhenHit = -1;
        bool wasApplied = false;
    };

    struct FContext{
        FHeard host;
        FHeard guests[2];
        FPlannedHit hit;
        bool probeFired = false;      // set by a timer started in the same call, with the same duration, as the host's hold timer
        double holdEndTime = 0.0;
        FTimerHandle probeTimer;
        TStrongObjectPtr<UCoopTestNoiseEar> ear;
        int32 count = 0;
        double time = 0.0;
    };
    using FContextRef = TSharedRef<FContext>;

    template<class T>
    T* actorAt(UWorld* world, const FVector& location, float tolerance = 5.0f){
        for(T* actor : actorsOf<T>(world)){
            if(FVector::Dist(actor->GetActorLocation(), location) <= tolerance){
                return actor;
            }
        }
        return nullptr;
    }

    APawn* guestPawn(FSession& session, int32 index){
        APlayerController* controller = localController(session.guestWorld(index));
        return controller != nullptr ? controller->GetPawn() : nullptr;
    }

    UInteractionComponent* guestSide(FSession& session, int32 index){
        return UInteractionComponent::findOn(guestPawn(session, index));
    }

    UInteractionComponent* hostSide(FSession& session, int32 index){
        return UInteractionComponent::findOn(hostPawnOf(session, index));
    }

    UAbilitySystemComponent* hostAbilities(FSession& session, int32 index){
        const AAwakenPlayerState* own = localPlayerState(session.guestWorld(index));
        const AAwakenPlayerState* player = own != nullptr ? playerStateById(session.hostWorld(), own->GetPlayerId()) : nullptr;
        return player != nullptr ? player->GetAbilitySystemComponent() : nullptr;
    }

    UInteractionLockComponent* lockOf(const AActor* actor){
        return actor != nullptr ? actor->FindComponentByClass<UInteractionLockComponent>() : nullptr;
    }

    void pressE(FSession& session, int32 index, bool isDown){
        if(APlayerController* controller = localController(session.guestWorld(index))){
            controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::E, isDown ? IE_Pressed : IE_Released, isDown ? 1.0f : 0.0f));
        }
    }

    void setGameplayContext(FSession& session, int32 index, bool isActive){
        const APlayerController* controller = localController(session.guestWorld(index));
        const ULocalPlayer* player = controller != nullptr ? controller->GetLocalPlayer() : nullptr;
        UEnhancedInputLocalPlayerSubsystem* input = player != nullptr ? player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
        const UInputMappingContext* context = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Awaken/Input/IMC_Gameplay.IMC_Gameplay"));
        if(input == nullptr || context == nullptr){
            return;
        }
        if(isActive){
            input->AddMappingContext(context, 0);
        }else{
            input->RemoveMappingContext(context);
        }
    }

    // The host moves the player; the guest follows through the normal movement correction. Keeps the height the pawn stands at.
    void place(FSession& session, int32 index, double x, double y){
        if(APawn* pawn = hostPawnOf(session, index)){
            pawn->TeleportTo(FVector(x, y, pawn->GetActorLocation().Z + 2.0), FRotator::ZeroRotator, false, true);
        }
    }

    bool isPlaced(FSession& session, int32 index, double x, double y){
        const APawn* onHost = hostPawnOf(session, index);
        const APawn* onGuest = guestPawn(session, index);
        const FVector2D wanted(x, y);
        return onHost != nullptr && onGuest != nullptr && FVector2D::Distance(FVector2D(onHost->GetActorLocation()), wanted) < 5.0
            && FVector2D::Distance(FVector2D(onGuest->GetActorLocation()), wanted) < 5.0 && onGuest->GetVelocity().Size() < 1.0;
    }

    void stand(FAutomationTestBase* test, const FSessionRef& session, int32 index, double x, double y){
        once(test, session, FString::Printf(TEXT("guest %d goes to (%.0f, %.0f)"), index, x, y), [index, x, y](FSession& current){
            place(current, index, x, y);
        });
        step(test, session, FString::Printf(TEXT("guest %d stands there on both machines"), index), [index, x, y](FSession& current){
            return isPlaced(current, index, x, y);
        }, interactionTimeout);
        wait(test, session, 0.3);
    }

    FVector aimOrigin(FSession& session, int32 index){
        const APawn* pawn = guestPawn(session, index);
        const UFirstPersonCameraComponent* camera = pawn != nullptr ? pawn->FindComponentByClass<UFirstPersonCameraComponent>() : nullptr;
        return camera != nullptr ? camera->getAimTraceOrigin() : (pawn != nullptr ? pawn->GetPawnViewLocation() : FVector::ZeroVector);
    }

    void aimAt(FSession& session, int32 index, const FVector& point){
        if(APlayerController* controller = localController(session.guestWorld(index))){
            controller->SetControlRotation((point - aimOrigin(session, index)).Rotation());
        }
    }

    // The guest turns to the point until its own focus timer picks the actor there.
    template<class T>
    void look(FAutomationTestBase* test, const FSessionRef& session, int32 index, const FVector& location, const FString& label){
        step(test, session, label, [index, location](FSession& current){
            aimAt(current, index, location);
            T* wanted = actorAt<T>(current.guestWorld(index), location);
            const UInteractionComponent* interaction = guestSide(current, index);
            return wanted != nullptr && interaction != nullptr && interaction->getFocusedTarget() == wanted;
        }, interactionTimeout);
    }

    void setHP(FSession& session, int32 index, float value){
        if(UAbilitySystemComponent* abilities = hostAbilities(session, index)){
            abilities->SetNumericAttributeBase(UAS_CoreVitals::currentHPAttribute(), value);
        }
    }

    template<class T>
    T* spawnOnHost(FSession& session, const FVector& location, float scale = 1.0f){
        FActorSpawnParameters parameters;
        parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        T* actor = session.hostWorld()->SpawnActor<T>(T::StaticClass(), FTransform(FRotator::ZeroRotator, location, FVector(scale)), parameters);
        if(actor != nullptr){
            session.spawned.Add(actor);
        }
        return actor;
    }

    void listen(FHeard* heard, const FContextRef& context, UWorld* world){
        UGameplayMessageSubsystem* router = world != nullptr && world->GetGameInstance() != nullptr ? world->GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
        if(router == nullptr){
            return;
        }
        // The context is captured so `heard` stays valid; the listeners die with the PIE game instance.
        TWeakObjectPtr<UWorld> weakWorld = world;
        router->RegisterListener<FS_UIShowRefusalMessage>(T_UI_Request_ShowRefusal.GetTag(), [heard, context](FGameplayTag, const FS_UIShowRefusalMessage& message){
            heard->refusals.Add(message.reasonTag);
        });
        router->RegisterListener<FS_InteractionHoldMessage>(T_Interaction_HoldStarted.GetTag(), [heard, context, weakWorld](FGameplayTag, const FS_InteractionHoldMessage& message){
            heard->started++;
            const ATestHold* target = Cast<ATestHold>(message.target);
            if(heard != &context->host || target == nullptr || !weakWorld.IsValid()){
                return;
            }
            context->probeFired = false;
            context->holdEndTime = weakWorld->GetTimeSeconds() + target->holdSeconds;
            weakWorld->GetTimerManager().SetTimer(context->probeTimer, FTimerDelegate::CreateLambda([context](){
                context->probeFired = true;
            }), target->holdSeconds, false);
        });
        router->RegisterListener<FS_InteractionHoldMessage>(T_Interaction_HoldCancelled.GetTag(), [heard, context](FGameplayTag, const FS_InteractionHoldMessage& message){
            heard->cancels.Add(message.cancelReason);
        });
        router->RegisterListener<FS_InteractionCompletedMessage>(T_Interaction_HoldToActivateCompleted.GetTag(), [heard, context](FGameplayTag, const FS_InteractionCompletedMessage&){
            heard->completed++;
        });
    }

    void forget(FContext& context){
        for(FHeard* heard : {&context.host, &context.guests[0], &context.guests[1]}){
            *heard = FHeard();
        }
    }

    // Both guests ready, full health, no state tag, listeners on every machine.
    void begin(FAutomationTestBase* test, const FSessionRef& session, const FContextRef& context){
        session->mapName = mapPath;
        start(test, session);
        step(test, session, TEXT("both guests can act and have full health"), [](FSession& current){
            for(int32 index = 0; index < 2; index++){
                UAbilitySystemComponent* abilities = hostAbilities(current, index);
                if(abilities == nullptr || guestSide(current, index) == nullptr || hostSide(current, index) == nullptr){
                    return false;
                }
                abilities->SetNumericAttributeBase(UAS_CoreVitals::maxHPAttribute(), 100.0f);
                abilities->SetNumericAttributeBase(UAS_CoreVitals::currentHPAttribute(), 100.0f);
                if(abilities->HasMatchingGameplayTag(T_Player_State_Incapacitated)){
                    return false;
                }
            }
            return true;
        }, 30.0);
        once(test, session, TEXT("listeners on every machine"), [context](FSession& current){
            listen(&context->host, context, current.hostWorld());
            listen(&context->guests[0], context, current.guestWorld(0));
            listen(&context->guests[1], context, current.guestWorld(1));
        });
        // Everyone spawns around the one PlayerStart. Out of the way, or a body there pushes the guest off its spot and blocks its view.
        once(test, session, TEXT("the host and guest 1 step aside"), [](FSession& current){
            place(current, -1, -1500.0, 1500.0);
            place(current, 1, -1500.0, 1000.0);
        });
        wait(test, session, 0.3);
    }

    // A forged request: the guest's client names any target it likes, past its own focus.
    template<class T>
    void forge(FAutomationTestBase* test, const FSessionRef& session, const FContextRef& context, int32 index, const FVector& location, const FString& label){
        once(test, session, label, [test, context, index, location](FSession& current){
            forget(*context);
            T* target = actorAt<T>(current.guestWorld(index), location);
            if(!test->TestNotNull(TEXT("the guest has the target"), target)){
                return;
            }
            guestSide(current, index)->serverRequestInteract(target);
        });
    }

    void expectRefusal(FAutomationTestBase* test, const FSessionRef& session, const FContextRef& context, int32 index, FGameplayTag reason, const FString& label){
        step(test, session, label, [context, index, reason](FSession&){
            return context->guests[index].refusals.Num() == 1 && context->guests[index].refusals[0] == reason;
        }, interactionTimeout);
    }

    void expectCancel(FAutomationTestBase* test, const FSessionRef& session, const FContextRef& context, int32 index, E_InteractionHoldCancelReason reason, const FString& label, double timeout = interactionTimeout){
        step(test, session, label, [context, index, reason](FSession&){
            // Once on the host, once on the owning guest, never on the other guest (Step 11).
            return context->host.cancels.Num() == 1 && context->host.cancels[0] == reason
                && context->guests[index].cancels.Num() == 1 && context->guests[index].cancels[0] == reason
                && context->guests[1 - index].cancels.IsEmpty();
        }, timeout);
    }

    // ---- the completion frame ----

    // Hits the player in the first frame whose world time reaches the hold's end: before the timers of that frame (case 25) or after them
    // (cases 10, 11). The probe timer of listen() records on which side of the timers the hit landed.
    void planHit(FAutomationTestBase* test, const FSessionRef& session, const FContextRef& context, int32 index, bool beforeTimers, float newHP){
        once(test, session, FString::Printf(TEXT("plan a hit to %.0f HP in the completion frame, %s the timers"), newHP, beforeTimers ? TEXT("before") : TEXT("after")), [context, index, beforeTimers, newHP](FSession& current){
            const ATestHold* target = actorAt<ATestHold>(current.hostWorld(), holdLocation);
            FPlannedHit& hit = context->hit;
            hit = FPlannedHit();
            hit.isArmed = true;
            hit.beforeTimers = beforeTimers;
            hit.newHP = newHP;
            hit.endTime = context->holdEndTime;

            const TWeakObjectPtr<UWorld> hostWorld = current.hostWorld();
            const TWeakObjectPtr<UAbilitySystemComponent> abilities = hostAbilities(current, index);
            const TWeakObjectPtr<const ATestHold> weakTarget = target;
            auto strike = [context, hostWorld, abilities, weakTarget](UWorld* world, bool isBefore){
                FPlannedHit& planned = context->hit;
                if(!planned.isArmed || planned.beforeTimers != isBefore || world != hostWorld.Get() || !abilities.IsValid() || world->GetTimeSeconds() < planned.endTime){
                    return;
                }
                if(!isBefore && !context->probeFired){
                    return;   // the timer fires on the next frame's tick when the end time is not yet strictly passed
                }
                planned.isArmed = false;
                planned.dueWhenHit = context->probeFired;
                planned.completionsWhenHit = weakTarget.IsValid() ? weakTarget->completions : -1;
                planned.wasApplied = true;
                abilities->SetNumericAttributeBase(UAS_CoreVitals::currentHPAttribute(), planned.newHP);
            };
            const FDelegateHandle before = FWorldDelegates::OnWorldPreActorTick.AddLambda([strike](UWorld* world, ELevelTick, float){
                strike(world, true);
            });
            const FDelegateHandle after = FWorldDelegates::OnWorldPostActorTick.AddLambda([strike](UWorld* world, ELevelTick, float){
                strike(world, false);
            });
            current.cleanups.Add([before, after](){
                FWorldDelegates::OnWorldPreActorTick.Remove(before);
                FWorldDelegates::OnWorldPostActorTick.Remove(after);
            });
        });
    }

    // Guest `index` presses E on the placed hold object and keeps the key down; the hold runs on the host.
    void startHoldWithKey(FAutomationTestBase* test, const FSessionRef& session, const FContextRef& context, int32 index, const FString& label){
        look<ATestHold>(test, session, index, holdLocation, label + TEXT(": looks at the hold object"));
        once(test, session, label + TEXT(": E goes down"), [context, index](FSession& current){
            forget(*context);
            pressE(current, index, true);
        });
        step(test, session, label + TEXT(": the hold runs on the host and the guest is told"), [context, index](FSession& current){
            const UInteractionLockComponent* lock = lockOf(actorAt<ATestHold>(current.hostWorld(), holdLocation));
            return context->host.started == 1 && context->guests[index].started == 1 && lock != nullptr && lock->isHeldBy(hostPawnOf(current, index));
        }, interactionTimeout);
    }

    void releaseKey(FAutomationTestBase* test, const FSessionRef& session, int32 index){
        once(test, session, TEXT("E goes up"), [index](FSession& current){
            pressE(current, index, false);
        });
        wait(test, session, 0.3);
    }

    bool holdIsFree(FSession& session){
        const UInteractionLockComponent* lock = lockOf(actorAt<ATestHold>(session.hostWorld(), holdLocation));
        return lock != nullptr && !lock->isInUse && !lock->isHeldBy(hostPawnOf(session, 0)) && !lock->isHeldBy(hostPawnOf(session, 1));
    }

    int32 completions(FSession& session){
        const ATestHold* target = actorAt<ATestHold>(session.hostWorld(), holdLocation);
        return target != nullptr ? target->completions : -1;
    }
}

using namespace AwakenInteractionCoop;

// ================================================================ focus, prompt and the six checks

AWAKEN_COOP_TEST(FAwakenCoopInteractionFocusTest, "Awaken.Coop.Interaction.Focus")

bool FAwakenCoopInteractionFocusTest::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    const FContextRef context = MakeShared<FContext>();
    begin(this, session, context);

    once(this, session, TEXT("every interaction reason has a text (DT_ReasonText, ST_Reasons)"), [this](FSession& current){
        const ULocalizationService* localization = current.guestWorld(0)->GetGameInstance()->GetSubsystem<ULocalizationService>();
        if(!TestNotNull(TEXT("localization service"), localization)){
            return;
        }
        for(const FGameplayTag& reason : {T_Interaction_FailReason_OutOfRange.GetTag(), T_Interaction_FailReason_NoLineOfSight.GetTag(), T_Interaction_FailReason_InUse.GetTag(),
            T_Interaction_FailReason_NotAllowedInState.GetTag(), T_Interaction_FailReason_HandsFull.GetTag(), T_Interaction_FailReason_BagFull.GetTag(), T_Interaction_FailReason_EnemyAware.GetTag(),
            T_Interaction_FailReason_Cooldown.GetTag(), T_Interaction_FailReason_HostOnly.GetTag(), T_Interaction_FailReason_Busy.GetTag(), T_Interaction_FailReason_Bagless.GetTag()}){
            const FString text = localization->getReasonText(reason).ToString();
            TestFalse(FString::Printf(TEXT("%s reads \"%s\""), *reason.ToString(), *text), text.IsEmpty() || text.StartsWith(TEXT("[")));
        }
    });

    // ---- cases 1 and 2: which object is in focus ----
    stand(this, session, 0, -1000.0, -1000.0);
    once(this, session, TEXT("case 1: two small objects ahead, one on the view centre and one beside it"), [context](FSession& current){
        const FVector eye = aimOrigin(current, 0);
        current.points.Add(TEXT("eye"), eye);
        spawnOnHost<ATestPress>(current, eye + FVector(200.0, 0.0, 0.0), 0.2f);
        spawnOnHost<ATestPress>(current, eye + FVector(200.0, 26.0, 0.0), 0.2f);
    });
    step(this, session, TEXT("case 1: the one nearest the view centre is in focus"), [](FSession& current){
        const FVector eye = current.points.FindRef(TEXT("eye"));
        aimAt(current, 0, eye + FVector(200.0, 0.0, 0.0));
        ATestPress* centre = actorAt<ATestPress>(current.guestWorld(0), eye + FVector(200.0, 0.0, 0.0));
        return centre != nullptr && actorAt<ATestPress>(current.guestWorld(0), eye + FVector(200.0, 26.0, 0.0)) != nullptr && guestSide(current, 0)->getFocusedTarget() == centre;
    }, interactionTimeout);
    step(this, session, TEXT("case 1: looking at the other one moves the focus"), [](FSession& current){
        const FVector eye = current.points.FindRef(TEXT("eye"));
        aimAt(current, 0, eye + FVector(200.0, 26.0, 0.0));
        return guestSide(current, 0)->getFocusedTarget() == actorAt<ATestPress>(current.guestWorld(0), eye + FVector(200.0, 26.0, 0.0));
    }, interactionTimeout);
    once(this, session, TEXT("case 2: the two objects now stand one behind the other on the view centre"), [](FSession& current){
        for(const TWeakObjectPtr<AActor>& actor : current.spawned){
            if(actor.IsValid()){
                actor->Destroy();
            }
        }
        current.spawned.Reset();
        const FVector eye = aimOrigin(current, 0);
        current.points.Add(TEXT("eye"), eye);
        spawnOnHost<ATestPress>(current, eye + FVector(150.0, 0.0, 0.0), 0.2f);
        spawnOnHost<ATestPress>(current, eye + FVector(250.0, 0.0, 0.0), 0.2f);
    });
    step(this, session, TEXT("case 2: equal angle and priority, the nearer one is in focus"), [](FSession& current){
        const FVector eye = current.points.FindRef(TEXT("eye"));
        aimAt(current, 0, eye + FVector(200.0, 0.0, 0.0));
        ATestPress* nearer = actorAt<ATestPress>(current.guestWorld(0), eye + FVector(150.0, 0.0, 0.0));
        return nearer != nullptr && actorAt<ATestPress>(current.guestWorld(0), eye + FVector(250.0, 0.0, 0.0)) != nullptr && guestSide(current, 0)->getFocusedTarget() == nearer;
    }, interactionTimeout);
    step(this, session, TEXT("case 2: equal angle, the higher priority wins over the nearer one"), [](FSession& current){
        const FVector eye = current.points.FindRef(TEXT("eye"));
        ATestPress* farther = actorAt<ATestPress>(current.guestWorld(0), eye + FVector(250.0, 0.0, 0.0));
        if(farther == nullptr){
            return false;
        }
        farther->testPriority = 5;   // focus is local, so the guest's own copy decides
        return guestSide(current, 0)->getFocusedTarget() == farther;
    }, interactionTimeout);

    // ---- case 22: the range is inclusive ----
    once(this, session, TEXT("case 22: a target exactly at interactionRange + rangeSlack from the host's eye"), [this](FSession& current){
        const UDA_InteractionSettings* settings = LoadObject<UDA_InteractionSettings>(nullptr, TEXT("/Game/Awaken/Interaction/DA_InteractionSettings.DA_InteractionSettings"));
        if(!TestNotNull(TEXT("DA_InteractionSettings"), settings)){
            return;
        }
        const FVector eye = hostPawnOf(current, 0)->GetPawnViewLocation();
        // Half extent 10 cm at scale 0.2, so the near face is exactly at the limit. -Y: clear of the case 2 objects.
        const FVector limit = eye - FVector(0.0, settings->interactionRange + settings->rangeSlack + 10.0, 0.0);
        current.points.Add(TEXT("limit"), limit);
        spawnOnHost<ATestPress>(current, limit, 0.2f);
    });
    step(this, session, TEXT("case 22: the guest has it"), [](FSession& current){
        return actorAt<ATestPress>(current.guestWorld(0), current.points.FindRef(TEXT("limit"))) != nullptr;
    }, interactionTimeout);
    step(this, session, TEXT("case 22: a request from exactly the limit is allowed"), [this, context](FSession& current){
        ATestPress* onHost = actorAt<ATestPress>(current.hostWorld(), current.points.FindRef(TEXT("limit")));
        if(context->count == 0){
            forget(*context);
            guestSide(current, 0)->serverRequestInteract(actorAt<ATestPress>(current.guestWorld(0), current.points.FindRef(TEXT("limit"))));
            context->count = 1;
        }
        if(!context->guests[0].refusals.IsEmpty()){
            const FVector eye = hostPawnOf(current, 0)->GetPawnViewLocation();
            FVector closest;
            const float distance = onHost->FindComponentByClass<UPrimitiveComponent>()->GetClosestPointOnCollision(eye, closest);
            current.fail(this, FString::Printf(TEXT("refused %s at a measured %.5f cm"), *context->guests[0].refusals[0].ToString(), distance));
            return true;
        }
        return onHost->isOn;
    }, interactionTimeout);
    once(this, session, TEXT("case 22: 1 cm farther"), [context](FSession& current){
        const FVector limit = current.points.FindRef(TEXT("limit"));
        AActor* onHost = actorAt<ATestPress>(current.hostWorld(), limit);
        AActor* onGuest = actorAt<ATestPress>(current.guestWorld(0), limit);
        onHost->SetActorLocation(limit - FVector(0.0, 1.0, 0.0));
        forget(*context);
        guestSide(current, 0)->serverRequestInteract(onGuest);
    });
    expectRefusal(this, session, context, 0, T_Interaction_FailReason_OutOfRange, TEXT("case 22: refused OutOfRange"));

    // ---- case 3: behind a wall ----
    stand(this, session, 0, 340.0, 600.0);
    hold(this, session, TEXT("case 3: an object behind a wall is never in focus"), [](FSession& current){
        aimAt(current, 0, behindWallLocation);
        const AActor* behind = actorAt<ATestPress>(current.guestWorld(0), behindWallLocation);
        return behind != nullptr && guestSide(current, 0)->getFocusedTarget() != behind;
    }, 1.0);
    forge<ATestPress>(this, session, context, 0, behindWallLocation, TEXT("case 3: a forged request through the wall"));
    expectRefusal(this, session, context, 0, T_Interaction_FailReason_NoLineOfSight, TEXT("case 3: refused NoLineOfSight"));

    // ---- case 4: far away ----
    stand(this, session, 0, 0.0, -80.0);
    forge<ATestPress>(this, session, context, 0, farLocation, TEXT("case 4: a forged request 17 m away"));
    expectRefusal(this, session, context, 0, T_Interaction_FailReason_OutOfRange, TEXT("case 4: refused OutOfRange"));
    once(this, session, TEXT("case 4: nothing changed"), [this](FSession& current){
        TestFalse(TEXT("the far object is still off"), actorAt<ATestPress>(current.hostWorld(), farLocation)->isOn);
        TestFalse(TEXT("the object behind the wall is still off"), actorAt<ATestPress>(current.hostWorld(), behindWallLocation)->isOn);
    });

    // ---- a plain press with the real key, then case 16: noise ----
    once(this, session, TEXT("case 16: the front object is loud, a test ear listens on the hearing seam"), [this, context](FSession& current){
        UInventoryServices* services = current.hostWorld()->GetGameInstance()->GetSubsystem<UInventoryServices>();
        if(!TestNotNull(TEXT("seam registry"), services)){
            return;
        }
        const TWeakObjectPtr<UObject> previous = services->getSeam(UBPI_CombatNoise::StaticClass());
        context->ear.Reset(NewObject<UCoopTestNoiseEar>());
        services->registerSeam(UBPI_CombatNoise::StaticClass(), context->ear.Get());
        const TWeakObjectPtr<UInventoryServices> weakServices = services;
        current.cleanups.Add([weakServices, previous, context](){
            if(weakServices.IsValid()){
                weakServices->unregisterSeam(UBPI_CombatNoise::StaticClass(), context->ear.Get());
                if(previous.IsValid()){
                    weakServices->registerSeam(UBPI_CombatNoise::StaticClass(), previous.Get());
                }
            }
        });
        for(const FVector& location : {frontLocation, brokenLocation}){
            ATestPress* loud = actorAt<ATestPress>(current.hostWorld(), location);
            loud->testLoudness = 1.0f;
            loud->noiseTag = T_Noise_Fight;
        }
    });
    look<ATestPress>(this, session, 0, frontLocation, TEXT("press: the guest looks at the front object"));
    once(this, session, TEXT("press: the prompt is filled and names the E key"), [this, context](FSession& current){
        const FS_InteractionPrompt prompt = guestSide(current, 0)->getFocusedPrompt();
        TestTrue(TEXT("key is E"), prompt.key == EKeys::E);
        TestFalse(TEXT("not a hold"), prompt.isHold);
        TestFalse(TEXT("not blocked"), prompt.blockedReason.IsValid());
        TestFalse(TEXT("has a verb"), prompt.verbText.IsNone());
        forget(*context);
        pressE(current, 0, true);
    });
    step(this, session, TEXT("press: the host toggled it and both guests see it"), [](FSession& current){
        return actorAt<ATestPress>(current.hostWorld(), frontLocation)->isOn && actorAt<ATestPress>(current.guestWorld(0), frontLocation)->isOn && actorAt<ATestPress>(current.guestWorld(1), frontLocation)->isOn;
    }, interactionTimeout);
    releaseKey(this, session, 0);
    once(this, session, TEXT("case 16: one hearing call, at the object, by the player"), [this, context](FSession& current){
        TestEqual(TEXT("one call"), context->ear->calls, 1);
        TestTrue(TEXT("at the object"), context->ear->lastLocation.Equals(frontLocation, 1.0));
        TestEqual(TEXT("its loudness"), context->ear->lastLoudness, 1.0f);
        TestTrue(TEXT("its tag"), context->ear->lastTag == T_Noise_Fight.GetTag());
        TestTrue(TEXT("the player is the instigator"), context->ear->lastInstigator.Get() == hostPawnOf(current, 0));
    });

    // ---- case 23 (and 16, silent on a refusal): press while blocked ----
    stand(this, session, 0, 0.0, -600.0);
    look<ATestPress>(this, session, 0, brokenLocation, TEXT("case 23: a blocked object still takes the focus"));
    once(this, session, TEXT("case 23: its prompt is blocked; E is pressed anyway"), [this, context](FSession& current){
        TestTrue(TEXT("blocked reason"), guestSide(current, 0)->getFocusedPrompt().blockedReason == T_Interaction_FailReason_NotAllowedInState.GetTag());
        forget(*context);
        pressE(current, 0, true);
    });
    expectRefusal(this, session, context, 0, T_Interaction_FailReason_NotAllowedInState, TEXT("case 23: the host refused and the guest's reason line was asked for"));
    releaseKey(this, session, 0);
    once(this, session, TEXT("case 16: a refused use is silent"), [this, context](FSession& current){
        TestEqual(TEXT("still one call"), context->ear->calls, 1);
        TestFalse(TEXT("the broken object did not change"), actorAt<ATestPress>(current.hostWorld(), brokenLocation)->isOn);
    });

    // ---- case 5: Downed or Restrained ----
    stand(this, session, 0, 0.0, -80.0);
    once(this, session, TEXT("case 5: the player is incapacitated"), [](FSession& current){
        hostAbilities(current, 0)->AddLooseGameplayTag(T_Player_State_Incapacitated);
    });
    forge<ATestPress>(this, session, context, 0, frontLocation, TEXT("case 5: a press while incapacitated"));
    expectRefusal(this, session, context, 0, T_Interaction_FailReason_NotAllowedInState, TEXT("case 5: refused NotAllowedInState (Escape: case 18)"));
    once(this, session, TEXT("case 5: back on their feet"), [](FSession& current){
        hostAbilities(current, 0)->RemoveLooseGameplayTag(T_Player_State_Incapacitated);
    });

    // ---- case 6: carrying ----
    once(this, session, TEXT("case 6: a carry slot is occupied"), [](FSession& current){
        hostAbilities(current, 0)->AddLooseGameplayTag(T_Carry_State_Active);
        ACoopTestHoldVariant* door = spawnOnHost<ACoopTestHoldVariant>(current, hostPawnOf(current, 0)->GetPawnViewLocation() + FVector(0.0, -200.0, 0.0), 0.2f);
        door->testTag = T_Interaction_Door;
        current.points.Add(TEXT("door"), door->GetActorLocation());
    });
    forge<ATestPress>(this, session, context, 0, frontLocation, TEXT("case 6: a press that needs hands"));
    expectRefusal(this, session, context, 0, T_Interaction_FailReason_HandsFull, TEXT("case 6: refused HandsFull"));
    step(this, session, TEXT("case 6: the guest has the door"), [](FSession& current){
        return actorAt<ACoopTestHoldVariant>(current.guestWorld(0), current.points.FindRef(TEXT("door"))) != nullptr;
    }, interactionTimeout);
    once(this, session, TEXT("case 6: a tag in allowedWhileCarrying"), [context](FSession& current){
        forget(*context);
        guestSide(current, 0)->serverRequestInteract(actorAt<ACoopTestHoldVariant>(current.guestWorld(0), current.points.FindRef(TEXT("door"))));
    });
    step(this, session, TEXT("case 6: it is allowed"), [context](FSession&){
        return context->host.started == 1 && context->guests[0].refusals.IsEmpty();
    }, interactionTimeout);
    once(this, session, TEXT("case 6: hands free again"), [](FSession& current){
        hostSide(current, 0)->cancelHold(E_InteractionHoldCancelReason::Released);
        hostAbilities(current, 0)->RemoveLooseGameplayTag(T_Carry_State_Active);
    });

    // ---- case 21: the prompt follows the object while the player keeps looking ----
    stand(this, session, 0, 0.0, -250.0);
    stand(this, session, 1, 0.0, -400.0);
    look<ATestHold>(this, session, 0, holdLocation, TEXT("case 21: guest 0 looks at the free hold object"));
    once(this, session, TEXT("case 21: not blocked; now guest 1 takes it"), [this, context](FSession& current){
        TestFalse(TEXT("free"), guestSide(current, 0)->getFocusedPrompt().blockedReason.IsValid());
        forget(*context);
        guestSide(current, 1)->serverRequestInteract(actorAt<ATestHold>(current.guestWorld(1), holdLocation));
    });
    step(this, session, TEXT("case 21: guest 0's prompt turns InUse, same focus"), [](FSession& current){
        const UInteractionComponent* interaction = guestSide(current, 0);
        return interaction->getFocusedTarget() == actorAt<ATestHold>(current.guestWorld(0), holdLocation)
            && interaction->getFocusedPrompt().blockedReason == T_Interaction_FailReason_InUse.GetTag();
    }, 1.5);
    once(this, session, TEXT("case 21: guest 1 lets go"), [](FSession& current){
        guestSide(current, 1)->serverReleaseInteract();
    });
    step(this, session, TEXT("case 21: guest 0's prompt is free again"), [](FSession& current){
        return !guestSide(current, 0)->getFocusedPrompt().blockedReason.IsValid();
    }, interactionTimeout);
    startHoldWithKey(this, session, context, 0, TEXT("case 21: guest 0's own hold"));
    step(this, session, TEXT("case 21: the holder's own prompt shows progress and is not blocked"), [](FSession& current){
        const FS_InteractionPrompt prompt = guestSide(current, 0)->getFocusedPrompt();
        return prompt.isHold && prompt.holdProgress > 0.3f && prompt.holdProgress < 1.0f && !prompt.blockedReason.IsValid()
            && lockOf(actorAt<ATestHold>(current.guestWorld(0), holdLocation))->isInUse;
    }, 3.0);
    releaseKey(this, session, 0);
    finish(this, session);
    return true;
}

// ================================================================ holds

AWAKEN_COOP_TEST(FAwakenCoopInteractionHoldsTest, "Awaken.Coop.Interaction.Holds")

bool FAwakenCoopInteractionHoldsTest::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    const FContextRef context = MakeShared<FContext>();
    begin(this, session, context);
    stand(this, session, 0, 0.0, -250.0);

    // The guide says to run 10, 11 and 25 first. 11 kills the player, so it runs last.
    startHoldWithKey(this, session, context, 0, TEXT("case 10"));
    planHit(this, session, context, 0, false, 90.0f);
    step(this, session, TEXT("case 10: a non-lethal hit after the duration timer of the completion frame does not stop the hold"), [context](FSession& current){
        return context->hit.wasApplied && context->hit.dueWhenHit && context->hit.completionsWhenHit == 0 && completions(current) == 1 && context->host.completed == 1 && context->host.cancels.IsEmpty();
    }, 6.0);
    releaseKey(this, session, 0);
    step(this, session, TEXT("the lock is free after a completed hold"), [](FSession& current){
        return holdIsFree(current);
    }, interactionTimeout);

    startHoldWithKey(this, session, context, 0, TEXT("case 25"));
    planHit(this, session, context, 0, true, 80.0f);
    step(this, session, TEXT("case 25: a non-lethal hit earlier in the completion frame, before the timer, does not stop the hold"), [context](FSession& current){
        return context->hit.wasApplied && !context->hit.dueWhenHit && context->hit.completionsWhenHit == 1 && completions(current) == 2 && context->host.cancels.IsEmpty();
    }, 6.0);
    releaseKey(this, session, 0);

    // ---- case 9 ----
    startHoldWithKey(this, session, context, 0, TEXT("case 9"));
    wait(this, session, 0.5);
    once(this, session, TEXT("case 9: a hit half a second in"), [](FSession& current){
        setHP(current, 0, 70.0f);
    });
    expectCancel(this, session, context, 0, E_InteractionHoldCancelReason::Damaged, TEXT("case 9: cancelled, Damaged"), 1.0);
    releaseKey(this, session, 0);

    // ---- case 7 ----
    startHoldWithKey(this, session, context, 0, TEXT("case 7"));
    wait(this, session, 1.5);
    once(this, session, TEXT("case 7: E goes up 0.5 s early"), [](FSession& current){
        pressE(current, 0, false);
    });
    expectCancel(this, session, context, 0, E_InteractionHoldCancelReason::Released, TEXT("case 7: cancelled, Released"), 1.0);
    once(this, session, TEXT("case 7: the lock is free, nothing completed"), [this](FSession& current){
        TestTrue(TEXT("free"), holdIsFree(current));
        TestEqual(TEXT("completions"), completions(current), 2);
    });
    startHoldWithKey(this, session, context, 0, TEXT("case 7: again"));
    hold(this, session, TEXT("case 7: the next try starts from zero (1.7 s later it is still running)"), [](FSession& current){
        return completions(current) == 2;
    }, 1.7);
    step(this, session, TEXT("case 7: and completes after the full time"), [](FSession& current){
        return completions(current) == 3;
    }, 1.5);
    releaseKey(this, session, 0);

    // ---- cases 8 and 20: press once ----
    once(this, session, TEXT("case 8: press-once mode on for guest 0"), [](FSession& current){
        guestSide(current, 0)->setPressOnceMode(true);
    });
    startHoldWithKey(this, session, context, 0, TEXT("case 8"));
    releaseKey(this, session, 0);
    step(this, session, TEXT("case 8: one press runs the hold to the end"), [context](FSession& current){
        return completions(current) == 4 && context->host.cancels.IsEmpty();
    }, 4.0);
    wait(this, session, 0.3);
    startHoldWithKey(this, session, context, 0, TEXT("case 20"));
    releaseKey(this, session, 0);
    once(this, session, TEXT("case 20: a request for a different target while the hold runs"), [](FSession& current){
        guestSide(current, 0)->serverRequestInteract(actorAt<ATestPress>(current.guestWorld(0), frontLocation));
    });
    hold(this, session, TEXT("case 20: it is ignored and the first hold continues"), [context](FSession& current){
        return !actorAt<ATestPress>(current.hostWorld(), frontLocation)->isOn && context->host.cancels.IsEmpty() && context->guests[0].refusals.IsEmpty()
            && lockOf(actorAt<ATestHold>(current.hostWorld(), holdLocation))->isHeldBy(hostPawnOf(current, 0));
    }, 0.4);
    once(this, session, TEXT("case 8, 20: a second press on the same target"), [](FSession& current){
        pressE(current, 0, true);
    });
    expectCancel(this, session, context, 0, E_InteractionHoldCancelReason::Released, TEXT("case 8, 20: cancels it"), 1.0);
    releaseKey(this, session, 0);
    once(this, session, TEXT("case 20: no lock leaked; press-once mode off"), [this](FSession& current){
        TestTrue(TEXT("free"), holdIsFree(current));
        TestEqual(TEXT("completions"), completions(current), 4);
        guestSide(current, 0)->setPressOnceMode(false);
    });

    // ---- case 24 ----
    startHoldWithKey(this, session, context, 0, TEXT("case 24"));
    once(this, session, TEXT("case 24: the mapping context with IA_Interact goes away, the key stays down"), [](FSession& current){
        setGameplayContext(current, 0, false);
    });
    expectCancel(this, session, context, 0, E_InteractionHoldCancelReason::Released, TEXT("case 24: a release was sent and the hold is cancelled"), 1.5);
    releaseKey(this, session, 0);

    // ---- case 17 ----
    once(this, session, TEXT("case 17: E while the context is away"), [context](FSession& current){
        forget(*context);
        pressE(current, 0, true);
    });
    hold(this, session, TEXT("case 17: IA_Interact is not read, nothing reaches the host"), [context](FSession& current){
        return context->host.started == 0 && context->guests[0].refusals.IsEmpty() && holdIsFree(current);
    }, 0.7);
    releaseKey(this, session, 0);
    once(this, session, TEXT("case 17: the context comes back"), [](FSession& current){
        setGameplayContext(current, 0, true);
    });
    wait(this, session, 0.3);
    startHoldWithKey(this, session, context, 0, TEXT("case 17: E works again"));
    once(this, session, TEXT("case 17: a scene starts for this player"), [](FSession& current){
        hostSide(current, 0)->setLockedIntoScene(true);
    });
    expectCancel(this, session, context, 0, E_InteractionHoldCancelReason::Scene, TEXT("case 17: the scene cancels the hold"), 1.0);
    releaseKey(this, session, 0);
    forge<ATestHold>(this, session, context, 0, holdLocation, TEXT("case 17: a request during the scene"));
    expectRefusal(this, session, context, 0, T_Interaction_FailReason_NotAllowedInState, TEXT("case 17: refused"));
    once(this, session, TEXT("case 17: the scene ends"), [](FSession& current){
        hostSide(current, 0)->setLockedIntoScene(false);
    });

    // ---- case 19: a None object ----
    once(this, session, TEXT("case 19: a hold object with no lock policy"), [](FSession& current){
        ACoopTestHoldVariant* open = spawnOnHost<ACoopTestHoldVariant>(current, hostPawnOf(current, 0)->GetPawnViewLocation() + FVector(0.0, -200.0, 0.0), 0.2f);
        open->testPolicy = E_InteractionLockPolicy::None;
        open->holdSeconds = 5.0f;
        current.points.Add(TEXT("open"), open->GetActorLocation());
    });
    step(this, session, TEXT("case 19: the guest has it"), [](FSession& current){
        return actorAt<ACoopTestHoldVariant>(current.guestWorld(0), current.points.FindRef(TEXT("open"))) != nullptr;
    }, interactionTimeout);
    once(this, session, TEXT("case 19: the hold starts"), [context](FSession& current){
        forget(*context);
        guestSide(current, 0)->serverRequestInteract(actorAt<ACoopTestHoldVariant>(current.guestWorld(0), current.points.FindRef(TEXT("open"))));
    });
    step(this, session, TEXT("case 19: it runs, and no lock is involved"), [context](FSession& current){
        const UInteractionLockComponent* lock = lockOf(actorAt<ACoopTestHoldVariant>(current.hostWorld(), current.points.FindRef(TEXT("open"))));
        return context->host.started == 1 && lock != nullptr && !lock->isInUse && !lock->isHeldBy(hostPawnOf(current, 0));
    }, interactionTimeout);
    once(this, session, TEXT("case 19: the holder is moved out of range"), [](FSession& current){
        place(current, 0, -1000.0, -1000.0);
    });
    expectCancel(this, session, context, 0, E_InteractionHoldCancelReason::OutOfRange, TEXT("case 19: cancelled, OutOfRange"), 1.0);

    // ---- case 18: Escape ----
    stand(this, session, 0, -1000.0, -1000.0);
    once(this, session, TEXT("case 18: an Escape object; the player is incapacitated (Restrained)"), [](FSession& current){
        ACoopTestHoldVariant* escape = spawnOnHost<ACoopTestHoldVariant>(current, hostPawnOf(current, 0)->GetPawnViewLocation() + FVector(200.0, 0.0, 0.0), 0.2f);
        escape->testTag = T_Interaction_Escape;
        escape->holdSeconds = 1.5f;
        current.points.Add(TEXT("escape"), escape->GetActorLocation());
        hostAbilities(current, 0)->AddLooseGameplayTag(T_Player_State_Incapacitated);
        setHP(current, 0, 100.0f);
    });
    step(this, session, TEXT("case 18: the guest has it"), [](FSession& current){
        return actorAt<ACoopTestHoldVariant>(current.guestWorld(0), current.points.FindRef(TEXT("escape"))) != nullptr;
    }, interactionTimeout);
    once(this, session, TEXT("case 18: the Escape hold starts"), [context](FSession& current){
        forget(*context);
        guestSide(current, 0)->serverRequestInteract(actorAt<ACoopTestHoldVariant>(current.guestWorld(0), current.points.FindRef(TEXT("escape"))));
    });
    step(this, session, TEXT("case 18: allowed while incapacitated"), [context](FSession&){
        return context->host.started == 1;
    }, interactionTimeout);
    once(this, session, TEXT("case 18: a hit, and the tag arrives again"), [](FSession& current){
        setHP(current, 0, 60.0f);
        hostAbilities(current, 0)->RemoveLooseGameplayTag(T_Player_State_Incapacitated);
        hostAbilities(current, 0)->AddLooseGameplayTag(T_Player_State_Incapacitated);
    });
    step(this, session, TEXT("case 18: neither cancels it, it completes"), [context](FSession&){
        return context->host.completed == 1 && context->host.cancels.IsEmpty();
    }, 3.0);
    once(this, session, TEXT("case 18: back on their feet"), [](FSession& current){
        hostAbilities(current, 0)->RemoveLooseGameplayTag(T_Player_State_Incapacitated);
        setHP(current, 0, 100.0f);
    });

    // ---- case 11, last: it Downs the player ----
    stand(this, session, 0, 0.0, -250.0);
    startHoldWithKey(this, session, context, 0, TEXT("case 11"));
    planHit(this, session, context, 0, false, 0.0f);
    step(this, session, TEXT("case 11: the lethal hit landed after the duration timer, before completion"), [context](FSession&){
        return context->hit.wasApplied && context->hit.dueWhenHit && context->hit.completionsWhenHit == 4;
    }, 6.0);
    expectCancel(this, session, context, 0, E_InteractionHoldCancelReason::Downed, TEXT("case 11: cancelled, Downed"), 1.0);
    hold(this, session, TEXT("case 11: it never completes, and the lock is free"), [](FSession& current){
        return completions(current) == 4 && holdIsFree(current);
    }, 0.5);
    finish(this, session);
    return true;
}

// ================================================================ locks

AWAKEN_COOP_TEST(FAwakenCoopInteractionLocksTest, "Awaken.Coop.Interaction.Locks")

bool FAwakenCoopInteractionLocksTest::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    const FContextRef context = MakeShared<FContext>();
    begin(this, session, context);

    // ---- case 12: Exclusive ----
    stand(this, session, 0, 0.0, -250.0);
    stand(this, session, 1, 0.0, -400.0);
    startHoldWithKey(this, session, context, 0, TEXT("case 12: guest 0"));
    step(this, session, TEXT("case 12: the in-use flag shows on the host and on both guests"), [](FSession& current){
        for(UWorld* world : {current.hostWorld(), current.guestWorld(0), current.guestWorld(1)}){
            const UInteractionLockComponent* lock = lockOf(actorAt<ATestHold>(world, holdLocation));
            if(lock == nullptr || !lock->isInUse){
                return false;
            }
        }
        return true;
    }, 1.0);
    forge<ATestHold>(this, session, context, 1, holdLocation, TEXT("case 12: guest 1 wants it too"));
    expectRefusal(this, session, context, 1, T_Interaction_FailReason_InUse, TEXT("case 12: refused InUse"));
    releaseKey(this, session, 0);
    step(this, session, TEXT("case 12: free again on every machine"), [](FSession& current){
        for(UWorld* world : {current.hostWorld(), current.guestWorld(0), current.guestWorld(1)}){
            if(lockOf(actorAt<ATestHold>(world, holdLocation))->isInUse){
                return false;
            }
        }
        return true;
    }, interactionTimeout);

    // ---- case 13: Shared ----
    stand(this, session, 0, 0.0, 250.0);
    stand(this, session, 1, 0.0, 400.0);
    once(this, session, TEXT("case 13: both guests use the shared object"), [context](FSession& current){
        forget(*context);
        for(int32 index = 0; index < 2; index++){
            guestSide(current, index)->serverRequestInteract(actorAt<ATestShared>(current.guestWorld(index), sharedLocation));
        }
    });
    step(this, session, TEXT("case 13: both hold it, nobody was refused, no in-use flag"), [context](FSession& current){
        const UInteractionLockComponent* lock = lockOf(actorAt<ATestShared>(current.hostWorld(), sharedLocation));
        return lock->isHeldBy(hostPawnOf(current, 0)) && lock->isHeldBy(hostPawnOf(current, 1)) && !lock->isInUse
            && context->guests[0].refusals.IsEmpty() && context->guests[1].refusals.IsEmpty();
    }, interactionTimeout);

    // ---- case 15: out of range ----
    once(this, session, TEXT("case 15: guest 0 is moved away"), [context](FSession& current){
        place(current, 0, -1000.0, 250.0);
        context->time = current.hostWorld()->GetTimeSeconds();
    });
    step(this, session, TEXT("case 15: their lock is freed, the other player keeps theirs"), [this, context](FSession& current){
        const UInteractionLockComponent* lock = lockOf(actorAt<ATestShared>(current.hostWorld(), sharedLocation));
        if(lock->isHeldBy(hostPawnOf(current, 0))){
            return false;
        }
        const UDA_InteractionSettings* settings = LoadObject<UDA_InteractionSettings>(nullptr, TEXT("/Game/Awaken/Interaction/DA_InteractionSettings.DA_InteractionSettings"));
        const double elapsed = current.hostWorld()->GetTimeSeconds() - context->time;
        AddInfo(FString::Printf(TEXT("case 15: freed after %.3f s (lockWatchInterval %.2f s)"), elapsed, settings->lockWatchInterval));
        TestTrue(TEXT("within lockWatchInterval, plus a frame"), elapsed <= settings->lockWatchInterval + 0.1);
        TestTrue(TEXT("guest 1 still holds it"), lock->isHeldBy(hostPawnOf(current, 1)));
        return true;
    }, 2.0);

    // ---- case 14: Downed, then a dropped connection ----
    once(this, session, TEXT("case 14: a Downed holder loses the lock at once"), [this](FSession& current){
        const UInteractionLockComponent* lock = lockOf(actorAt<ATestShared>(current.hostWorld(), sharedLocation));
        TestTrue(TEXT("held before"), lock->isHeldBy(hostPawnOf(current, 1)));
        hostAbilities(current, 1)->AddLooseGameplayTag(T_Player_State_Incapacitated);
        TestFalse(TEXT("free in the same call"), lock->isHeldBy(hostPawnOf(current, 1)));
        hostAbilities(current, 1)->RemoveLooseGameplayTag(T_Player_State_Incapacitated);
    });
    stand(this, session, 1, 0.0, -250.0);
    startHoldWithKey(this, session, context, 1, TEXT("case 14: guest 1 holds the exclusive object"));
    once(this, session, TEXT("case 14: guest 1's connection closes"), [this, context](FSession& current){
        const AAwakenPlayerState* leaving = localPlayerState(current.guestWorld(1));
        APlayerController* controller = hostControllerFor(current.hostWorld(), leaving->GetPlayerId());
        UNetConnection* connection = controller != nullptr ? controller->GetNetConnection() : nullptr;
        if(TestNotNull(TEXT("connection"), connection)){
            context->time = current.hostWorld()->GetTimeSeconds();
            connection->Close();
        }
    });
    step(this, session, TEXT("case 14: the hold is cancelled and the lock freed, long before the hold would have ended"), [this, context](FSession& current){
        const ATestHold* target = actorAt<ATestHold>(current.hostWorld(), holdLocation);
        if(lockOf(target)->isInUse || context->host.cancels.IsEmpty()){
            return false;
        }
        AddInfo(FString::Printf(TEXT("case 14: freed after %.3f s"), current.hostWorld()->GetTimeSeconds() - context->time));
        TestTrue(TEXT("reason Disconnected"), context->host.cancels[0] == E_InteractionHoldCancelReason::Disconnected);
        TestEqual(TEXT("nothing completed"), target->completions, 0);
        return true;
    }, 1.0);
    finish(this, session);
    return true;
}

#endif

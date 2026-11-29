// R07 guide 8.4 tier 2: the climbing piece (test 3, with an AClimbPointActor stand-in), fall damage, and the breath counter, in R01's
// fixture world. Network, animation and the two-player rows are PIE checks (8.5).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/BreathComponent.h"
#include "CharacterAnimationFramework/ClimbPointActor.h"
#include "CharacterAnimationFramework/DA_ClimbKind.h"
#include "CharacterAnimationFramework/DA_MovementTuning.h"
#include "CharacterAnimationFramework/UCharacterAnimationSettings.h"
#include "CharacterAnimationFramework/02Tags/T_CharacterAnimationFramework.h"
#include "CharacterAnimationFramework/Stubs/CharacterAnimationTestActors.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "Components/CapsuleComponent.h"
#include "Curves/CurveFloat.h"
#include "GameFramework/GameplayMessageSubsystem.h"

namespace CharacterAnimationSpecHelpers{
    struct FCharacterAnimationTestWorld{
        FInventoryTestFixture fixture;
        UDA_ClimbKind* ladder = nullptr;
        UDA_MovementTuning* tuning = nullptr;

        FCharacterAnimationTestWorld(){
            UCharacterAnimationSettings::resetForTest();
            ladder = NewObject<UDA_ClimbKind>();
            ladder->kindTag = T_Locomotion_ClimbKind_Ladder;
            ladder->climbSpeedUp = 100.0f;
            ladder->climbSpeedDown = 150.0f;
            ladder->climbLookLimit = 60.0f;
            ladder->mountBottomOffset = FVector(-40.0f, 0.0f, 0.0f);
            ladder->mountTopOffset = FVector(-40.0f, 0.0f, -150.0f);
            ladder->landingTopOffset = FVector(60.0f, 0.0f, 0.0f);
            ladder->landingBottomOffset = FVector(-80.0f, 0.0f, 0.0f);
            UCharacterAnimationSettings::registerClimbKindForTest(ladder);
            tuning = NewObject<UDA_MovementTuning>();
            tuning->walkSpeed = 300.0f;
            tuning->sprintSpeed = 600.0f;
            tuning->crouchSpeed = 150.0f;
            tuning->movingSpeedThreshold = 10.0f;
            tuning->safeFallDistance = 400.0f;
            tuning->safeFallSpeed = 900.0f;
            tuning->fallDamageBySeverity.GetRichCurve()->AddKey(0.0f, 0.0f);
            tuning->fallDamageBySeverity.GetRichCurve()->AddKey(1.0f, 50.0f);
            tuning->climbEndingDamageTypes.AddTag(T_DamageType_Melee);
            tuning->climbEndingDamageTypes.AddTag(T_DamageType_Projectile);
            tuning->baseBreathSeconds = 30.0f;
            tuning->extendedBreathSeconds = 120.0f;
            tuning->breathRefillSeconds = 10.0f;
            tuning->drowningDamageAmount = 5.0f;
            tuning->drowningIntervalSeconds = 1.0f;
        }

        ~FCharacterAnimationTestWorld(){
            UCharacterAnimationSettings::resetForTest();
        }

        AClimbPointActor* makeLadder(const FVector& base){
            AClimbPointActor* point = fixture.world()->SpawnActor<AClimbPointActor>(base, FRotator::ZeroRotator);
            point->climbKind = T_Locomotion_ClimbKind_Ladder;
            return point;
        }

        ACharacterAnimationTestCharacter* makeClimber(const FVector& location){
            ACharacterAnimationTestCharacter* character = fixture.world()->SpawnActor<ACharacterAnimationTestCharacter>(location, FRotator::ZeroRotator);
            if(character != nullptr){
                movementOf(character)->setTuningForTest(tuning);
                character->breath->setTuningForTest(tuning);
            }
            return character;
        }

        static UAwakenMovementComponent* movementOf(ACharacter* character){
            return character != nullptr ? Cast<UAwakenMovementComponent>(character->GetCharacterMovement()) : nullptr;
        }
    };

    void broadcastCharacterHit(UWorld* world, AActor* victim, const FGameplayTag& damageType, float amount){
        FS_DamageEvent damage;
        damage.victim = victim;
        damage.amount = amount;
        damage.amountBefore = amount;
        damage.damageTypeTag = damageType;
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Combat_DamageApplied, damage);
    }
}

using namespace CharacterAnimationSpecHelpers;

BEGIN_DEFINE_SPEC(FCharacterAnimationSpec, "Awaken.Character", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FCharacterAnimationSpec)

void FCharacterAnimationSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
    });

    Describe("Climbing piece", [this](){
        It("climbs from the bottom, one climber at a time, is written at the bottom in a save, and ends once", [this](){
            FCharacterAnimationTestWorld test;
            AClimbPointActor* ladder = test.makeLadder(FVector(0.0f, 0.0f, 0.0f));
            ACharacterAnimationTestCharacter* climber = test.makeClimber(FVector(80.0f, 0.0f, 100.0f));
            ACharacterAnimationTestCharacter* second = test.makeClimber(FVector(80.0f, 200.0f, 100.0f));
            UAwakenMovementComponent* movement = FCharacterAnimationTestWorld::movementOf(climber);
            TestTrue(TEXT("both spawned"), climber != nullptr && second != nullptr && movement != nullptr);
            if(movement == nullptr){
                return;
            }
            TestFalse(TEXT("the gate lets it start"), movement->canBeginClimb(ladder).IsValid());
            TestFalse(TEXT("the climb begins"), movement->beginClimbNow(ladder).IsValid());
            TestTrue(TEXT("Climb mode"), movement->isClimbing());
            TestTrue(TEXT("the piece is occupied"), IBPI_Climbable::Execute_isOccupied(ladder));
            TestEqual(TEXT("entered at the bottom"), movement->getClimbAlpha(), 0.0f);
            TestTrue(TEXT("a second climber is refused InUse (9.2 row 6)"), FCharacterAnimationTestWorld::movementOf(second)->canBeginClimb(ladder) == T_Interaction_FailReason_InUse);
            TestTrue(TEXT("climbing again is refused"), movement->canBeginClimb(ladder) == T_Interaction_FailReason_NotAllowedInState);
            const FVector saved = movement->getSaveLocation();
            TestTrue(TEXT("a save writes the bottom of the route (9.6)"), saved.Z < 200.0f && FVector::Dist2D(saved, FVector::ZeroVector) < 150.0f);
            const FS_LookConstraint look = movement->getLookConstraint();
            TestTrue(TEXT("the camera is limited to the kind's look limit"), look.active && FMath::IsNearlyEqual(look.limitDegrees, 60.0f));
            movement->endClimb(E_ClimbEndReason::ReachedTop);
            TestFalse(TEXT("ended"), movement->isClimbing());
            TestFalse(TEXT("the piece is free again"), IBPI_Climbable::Execute_isOccupied(ladder));
            const float halfHeight = climber->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            TestTrue(TEXT("placed on the top landing"), climber->GetActorLocation().Z > 400.0f + halfHeight - 5.0f);
            movement->endClimb(E_ClimbEndReason::Hit);
            TestTrue(TEXT("the first reason wins: a later end does nothing"), movement->MovementMode == MOVE_Walking);
        });

        It("ends on attack damage and at zero health, never on a fully blocked hit or starvation", [this](){
            FCharacterAnimationTestWorld test;
            AClimbPointActor* ladder = test.makeLadder(FVector(0.0f, 0.0f, 0.0f));
            ACharacterAnimationTestCharacter* climber = test.makeClimber(FVector(80.0f, 0.0f, 100.0f));
            UAwakenMovementComponent* movement = FCharacterAnimationTestWorld::movementOf(climber);
            UWorld* world = test.fixture.world();
            movement->beginClimbNow(ladder);
            broadcastCharacterHit(world, climber, T_DamageType_Melee.GetTag(), 0.0f);
            broadcastCharacterHit(world, climber, T_DamageType_Starvation.GetTag(), 5.0f);
            TestTrue(TEXT("a blocked hit and starvation keep the climb (A117)"), movement->isClimbing());
            broadcastCharacterHit(world, climber, T_DamageType_Melee.GetTag(), 5.0f);
            TestFalse(TEXT("melee damage ends it (Hit)"), movement->isClimbing());
            TestTrue(TEXT("and the climber falls from there"), movement->MovementMode == MOVE_Falling);
            TestFalse(TEXT("the piece is free"), IBPI_Climbable::Execute_isOccupied(ladder));

            movement->SetMovementMode(MOVE_Walking);
            climber->SetActorLocation(FVector(80.0f, 0.0f, 100.0f));
            TestFalse(TEXT("climbs again"), movement->beginClimbNow(ladder).IsValid());
            FS_HPDepletedMessage depleted;
            depleted.victim = climber;
            UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Combat_HPDepleted, depleted);
            TestFalse(TEXT("zero health ends it (HealthZero)"), movement->isClimbing());
        });

        It("places a disconnected climber at the bottom", [this](){
            FCharacterAnimationTestWorld test;
            AClimbPointActor* ladder = test.makeLadder(FVector(0.0f, 0.0f, 0.0f));
            ACharacterAnimationTestCharacter* climber = test.makeClimber(FVector(80.0f, 0.0f, 100.0f));
            UAwakenMovementComponent* movement = FCharacterAnimationTestWorld::movementOf(climber);
            movement->beginClimbNow(ladder);
            climber->SetActorLocation(climber->GetActorLocation() + FVector(0.0f, 0.0f, 250.0f));
            movement->handleOwnerLeft();
            TestFalse(TEXT("ended"), movement->isClimbing());
            TestTrue(TEXT("at the bottom of the route"), climber->GetActorLocation().Z < 200.0f);
        });
    });

    Describe("Fall and breath", [this](){
        It("deals fall damage only past the safe limit, and drains and refills breath", [this](){
            FCharacterAnimationTestWorld test;
            ACharacterAnimationTestCharacter* character = test.makeClimber(FVector(0.0f, 0.0f, 100.0f));
            UAwakenMovementComponent* movement = FCharacterAnimationTestWorld::movementOf(character);
            FS_FallInfo info;
            info.fallDistance = 400.0f;
            info.fallSpeed = 500.0f;
            TestEqual(TEXT("at the safe distance: nothing"), movement->computeFallDamage(info), 0.0f);
            info.fallDistance = 800.0f;
            TestTrue(TEXT("twice the safe distance: the curve's top"), FMath::IsNearlyEqual(movement->computeFallDamage(info), 50.0f, 0.01f));

            UBreathComponent* breath = character->breath;
            breath->startDive();
            TestTrue(TEXT("diving drains from the base value (A85)"), breath->getBreathState().mode == E_BreathMode::Draining && FMath::IsNearlyEqual(breath->getBreathState().capacity, 30.0f));
            TestFalse(TEXT("no diving tool is detected yet (problem 17)"), breath->hasBreathExtension());
            breath->endDive();
            TestTrue(TEXT("surfacing refills"), breath->getBreathState().mode == E_BreathMode::Refilling || breath->getBreathState().mode == E_BreathMode::Full);
        });
    });
}

#endif

// Non-shipping dev commands of the Combat guide (Doc B22 3.2): a command runs on the host, goes through the public functions of the framework,
// logs one line with its result, and never saves. Registered straight with the console, in the pattern of ProgressionCheatCommands.cpp.
// When Doc B22's cheat manager exists, move the registration there. Delete this file to remove the commands.
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/CombatSelfTest.h"
#include "CombatFramework/CombatLibrary.h"

#if !UE_BUILD_SHIPPING

#include "CombatFramework/CombatMath.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "StatsFramework/02Tags/T_StatsFramework.h"
#include "GameFramework/GameplayMessageSubsystem.h"

#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/CombatTestDummy.h"
#include "CombatFramework/Stubs/CombatStubs.h"
#include "CombatFramework/03Interfaces/BPI_CombatFaction.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "Misc/ScopeExit.h"
#include "CombatFramework/DA_HitZoneMultipliers.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

// Named so that a unity build never merges these helpers with another file's anonymous namespace (integration fix, see INTEGRATION_CHANGES_Mohamed.md).
namespace CombatCheatCommands{
namespace{
    const TCHAR* roleOf(const UWorld* world){
        const ENetMode netMode = world->GetNetMode();
        if(netMode == NM_Standalone){
            return TEXT("Offline");
        }
        return netMode == NM_Client ? TEXT("Client") : TEXT("Host");
    }

    // The pawn of player number index (0 = the first, the host's own player).
    APawn* playerPawnOf(UWorld* world, int32 index){
        if(world == nullptr){
            return nullptr;
        }
        int32 counter = 0;
        for(FConstPlayerControllerIterator iterator = world->GetPlayerControllerIterator(); iterator; ++iterator){
            if(counter == index){
                return iterator->Get() != nullptr ? iterator->Get()->GetPawn() : nullptr;
            }
            counter++;
        }
        return nullptr;
    }

    bool isHost(UWorld* world, const TCHAR* command){
        if(world == nullptr || world->GetNetMode() == NM_Client){
            UE_LOG(LogAwakenCombat, Warning, TEXT("[Client] %s ignored: run it on the host."), command);
            return false;
        }
        return true;
    }

    FString describe(const FS_DamageResult& result){
        if(result.isRefused){
            return FString::Printf(TEXT("REFUSED (%s)"), *result.failReason.ToString());
        }
        return FString::Printf(TEXT("dodged=%d blocked=%d depleted=%d applied=%.2f health %.2f -> %.2f"), result.isDodged, result.isBlocked, result.isDepleted, result.amountApplied, result.healthBefore, result.healthAfter);
    }

    // ---------------- Awaken.Combat.SelfTest ----------------

    // One line per check: PASS or FAIL with the numbers, and a running count.
    struct FS_CombatSelfTest{
        int32 passed = 0;
        int32 failed = 0;
        TArray<FString> failures;   // SIM-COMBAT-002: the automation spec reports each one
        TArray<FString> skipped;

        void expect(const TCHAR* name, bool isOk, const FString& detail){
            if(isOk){
                passed++;
            }else{
                failed++;
                failures.Add(FString::Printf(TEXT("%s (%s)"), name, *detail));
            }
            UE_LOG(LogAwakenCombat, Log, TEXT("SelfTest %s: %s (%s)"), isOk ? TEXT("PASS") : TEXT("FAIL"), name, *detail);
        }

        void checkNumber(const TCHAR* name, float actual, float expected){
            expect(name, FMath::IsNearlyEqual(actual, expected, 0.01f), FString::Printf(TEXT("got %.2f, expected %.2f"), actual, expected));
        }
    };

    ACombatTestDummy* spawnSelfTestDummy(UWorld* world, const FVector& location, float maxHP, float armor, bool isFriendly){
        const FTransform transform(FRotator::ZeroRotator, location);
        ACombatTestDummy* dummy = world->SpawnActorDeferred<ACombatTestDummy>(ACombatTestDummy::StaticClass(), transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
        if(dummy == nullptr){
            return nullptr;
        }
        dummy->maxHP = maxHP;
        dummy->armor = armor;
        if(isFriendly){
            dummy->Tags.Add(FName(TEXT("Awaken.FriendlyNpc")));
        }
        dummy->FinishSpawning(transform);
        return dummy;
    }

    FS_DamageEvent makeSelfTestEvent(AActor* victim, AActor* instigator, const FGameplayTag& type, float amount, FName bone, const FVector& hitDirection){
        FS_DamageEvent damageEvent;
        damageEvent.victim = victim;
        damageEvent.instigator = instigator;
        damageEvent.damageTypeTag = type;
        damageEvent.amountBefore = amount;
        damageEvent.hitBone = bone;
        damageEvent.hitLocation = victim->GetActorLocation();
        damageEvent.hitDirection = hitDirection;
        return damageEvent;
    }

    // What the order should answer for an attack on an NPC: zone, then block, then armor and the minimum. The arithmetic itself is proved by
    // Awaken.Combat.Math, so this proves the ORDER and the wiring around it.
    float expectedAttack(float amount, float zoneMultiplier, float armor, float blockMitigation, const UDA_CombatTuning& tuning){
        float damage = CombatMath::applyZone(amount, zoneMultiplier);
        damage = CombatMath::applyBlock(damage, blockMitigation);
        if(damage > 0.0f){
            const float afterArmor = CombatMath::applyWeaponArithmetic(damage, armor, 0.0f);
            damage = CombatMath::applyMinimumAttackDamage(damage, afterArmor, tuning.minimumAttackDamage);
        }
        return damage;
    }

    float healthOf(AActor* actor){
        const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(actor);
        return vitals != nullptr ? vitals->getCurrentHP() : -1.0f;
    }

    FS_CombatSelfTest runSelfTest(UWorld* world){
        FS_CombatSelfTest run;
        const UDA_CombatTuning& tuning = *UCombatLibrary::getTuning();
        const UDA_HitZoneMultipliers& zones = *UCombatLibrary::getHitZones();
        const float torso = zones.getMultiplier(E_HitZone::Torso);
        APawn* player = playerPawnOf(world, 0);
        const FVector origin = (player != nullptr ? player->GetActorLocation() : FVector::ZeroVector) + FVector(600.0f, 0.0f, 150.0f);
        const FGameplayTag melee = T_DamageType_Melee.GetTag();
        const FGameplayTag fall = T_DamageType_Fall.GetTag();

        // Doc B12 registers the real faction seam, and ACombatTestDummy is not an AI character: the actor-tag stub answers for this run only.
        UInventoryServices* registry = UInventoryServices::get(world);
        UObject* realFaction = registry != nullptr ? registry->getSeam(UBPI_CombatFaction::StaticClass()) : nullptr;
        if(registry != nullptr){
            registry->registerSeam(UBPI_CombatFaction::StaticClass(), NewObject<UStubCombatFaction>(registry));
        }
        ON_SCOPE_EXIT{
            if(registry != nullptr && realFaction != nullptr){
                registry->registerSeam(UBPI_CombatFaction::StaticClass(), realFaction);
            }
        };

        // Six dummies, 250 cm apart so that the bomb of check F reaches only one of them.
        TArray<ACombatTestDummy*> spawned;
        for(int32 slot = 0; slot < 6; slot++){
            // Slot 2 dies in one hit (check C), slot 3 is for the depletion outside the order (check E), the rest take a beating.
            const float maxHP = slot == 2 ? 30.0f : (slot == 3 ? 20.0f : 10000.0f);
            const float armor = slot == 1 ? 50.0f : 0.0f;
            ACombatTestDummy* dummy = spawnSelfTestDummy(world, origin + FVector(0.0f, 250.0f * slot, 0.0f), maxHP, armor, slot == 4);
            if(dummy == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("SelfTest stopped: a dummy could not be spawned."));
                for(ACombatTestDummy* made : spawned){
                    made->Destroy();
                }
                run.expect(TEXT("setup: six dummies spawn"), false, TEXT("a dummy could not be spawned"));
                return run;
            }
            spawned.Add(dummy);
        }
        ACombatTestDummy* dummyA = spawned[0];
        ACombatTestDummy* dummyB = spawned[1];
        ACombatTestDummy* dummyC = spawned[2];
        ACombatTestDummy* dummyE = spawned[3];
        ACombatTestDummy* dummyD = spawned[4];
        ACombatTestDummy* dummyF = spawned[5];

        // ---- A: no armor, 10000 health: zones, dodge, block, refusals ----
        const FVector fromFront = -dummyA->GetActorForwardVector();
        const FVector fromBehind = dummyA->GetActorForwardVector();
        UAbilitySystemComponent* ascA = dummyA->GetAbilitySystemComponent();
        auto hitA = [&](const FGameplayTag& type, float amount, FName bone, const FVector& direction){
            return UCombatLibrary::applyDamage(dummyA, makeSelfTestEvent(dummyA, nullptr, type, amount, bone, direction));
        };

        run.checkNumber(TEXT("A1 no bone counts as torso"), hitA(melee, 10.0f, NAME_None, fromFront).amountApplied, expectedAttack(10.0f, torso, 0.0f, 0.0f, tuning));
        run.checkNumber(TEXT("A2 head zone"), hitA(melee, 10.0f, FName(TEXT("head")), fromFront).amountApplied, expectedAttack(10.0f, zones.getMultiplier(E_HitZone::Head), 0.0f, 0.0f, tuning));
        run.checkNumber(TEXT("A3 arm zone"), hitA(melee, 10.0f, FName(TEXT("upperarm_l")), fromFront).amountApplied, expectedAttack(10.0f, zones.getMultiplier(E_HitZone::Arm), 0.0f, 0.0f, tuning));
        run.checkNumber(TEXT("A4 leg zone"), hitA(melee, 10.0f, FName(TEXT("calf_r")), fromFront).amountApplied, expectedAttack(10.0f, zones.getMultiplier(E_HitZone::Leg), 0.0f, 0.0f, tuning));
        run.checkNumber(TEXT("A5 an unlisted bone with no skeleton counts as torso"), hitA(melee, 10.0f, FName(TEXT("index_01_l")), fromFront).amountApplied, expectedAttack(10.0f, torso, 0.0f, 0.0f, tuning));
        run.checkNumber(TEXT("A6 body and environment damage ignores zones"), hitA(fall, 10.0f, FName(TEXT("head")), fromFront).amountApplied, 10.0f);

        const FS_DamageResult invalid = UCombatLibrary::applyDamage(dummyA, makeSelfTestEvent(dummyA, nullptr, FGameplayTag(), 10.0f, NAME_None, fromFront));
        run.expect(TEXT("A7 no damage type is refused"), invalid.isRefused && invalid.failReason == T_Combat_FailReason_InvalidRequest.GetTag(), invalid.failReason.ToString());

        ascA->SetLooseGameplayTagCount(T_Action_State_DodgeInvulnerable, 1);
        const FS_DamageResult dodged = hitA(melee, 10.0f, NAME_None, fromFront);
        run.expect(TEXT("A8 a dodged attack is not refused and does nothing"), dodged.isDodged && !dodged.isRefused && dodged.amountApplied == 0.0f, FString::Printf(TEXT("dodged=%d refused=%d applied=%.2f"), dodged.isDodged, dodged.isRefused, dodged.amountApplied));
        run.checkNumber(TEXT("A9 body and environment damage ignores a dodge"), hitA(fall, 10.0f, NAME_None, fromFront).amountApplied, 10.0f);
        ascA->SetLooseGameplayTagCount(T_Action_State_DodgeInvulnerable, 0);

        ascA->SetLooseGameplayTagCount(T_Action_Block, 1);
        const FS_DamageResult blockedFront = hitA(melee, 20.0f, NAME_None, fromFront);
        run.expect(TEXT("A10 block from the front"), blockedFront.isBlocked && FMath::IsNearlyEqual(blockedFront.amountApplied, expectedAttack(20.0f, torso, 0.0f, tuning.blockMitigationFraction, tuning), 0.01f), FString::Printf(TEXT("blocked=%d applied=%.2f"), blockedFront.isBlocked, blockedFront.amountApplied));
        const FS_DamageResult blockedBehind = hitA(melee, 20.0f, NAME_None, fromBehind);
        run.expect(TEXT("A11 block does not work from behind"), !blockedBehind.isBlocked && FMath::IsNearlyEqual(blockedBehind.amountApplied, expectedAttack(20.0f, torso, 0.0f, 0.0f, tuning), 0.01f), FString::Printf(TEXT("blocked=%d applied=%.2f"), blockedBehind.isBlocked, blockedBehind.amountApplied));
        const FS_DamageResult fallWhileBlocking = hitA(fall, 10.0f, NAME_None, fromFront);
        run.expect(TEXT("A12 block does not touch body and environment damage"), !fallWhileBlocking.isBlocked && FMath::IsNearlyEqual(fallWhileBlocking.amountApplied, 10.0f, 0.01f), FString::Printf(TEXT("blocked=%d applied=%.2f"), fallWhileBlocking.isBlocked, fallWhileBlocking.amountApplied));
        ascA->SetLooseGameplayTagCount(T_Action_Block, 0);

        ascA->SetLooseGameplayTagCount(T_Player_State_Incapacitated, 1);
        const FS_DamageResult incapacitated = hitA(melee, 10.0f, NAME_None, fromFront);
        run.expect(TEXT("A13 an Incapacitated target is refused"), incapacitated.isRefused && incapacitated.failReason == T_Combat_FailReason_TargetProtected.GetTag(), incapacitated.failReason.ToString());
        ascA->SetLooseGameplayTagCount(T_Player_State_Incapacitated, 0);
        ascA->SetLooseGameplayTagCount(T_Dialogue_State_Active, 1);
        const FS_DamageResult inDialogue = hitA(fall, 10.0f, NAME_None, fromFront);
        run.expect(TEXT("A14 a target in a dialogue is refused, whatever the source"), inDialogue.isRefused && inDialogue.failReason == T_Combat_FailReason_TargetProtected.GetTag(), inDialogue.failReason.ToString());
        ascA->SetLooseGameplayTagCount(T_Dialogue_State_Active, 0);
        ascA->SetLooseGameplayTagCount(T_Stats_Dev_God, 1);
        const FS_DamageResult god = hitA(melee, 10.0f, NAME_None, fromFront);
        run.expect(TEXT("A15 the dev God flag is refused before anything is spent"), god.isRefused && god.failReason == T_Combat_FailReason_TargetProtected.GetTag(), god.failReason.ToString());
        ascA->SetLooseGameplayTagCount(T_Stats_Dev_God, 0);

        // ---- B: armor 50: the arithmetic and the minimum ----
        auto hitB = [&](float amount){
            return UCombatLibrary::applyDamage(dummyB, makeSelfTestEvent(dummyB, nullptr, melee, amount, NAME_None, fromFront)).amountApplied;
        };
        run.checkNumber(TEXT("B1 armor above the damage leaves the minimum"), hitB(10.0f), expectedAttack(10.0f, torso, 50.0f, 0.0f, tuning));
        run.checkNumber(TEXT("B2 armor takes its share off a big hit"), hitB(100.0f), expectedAttack(100.0f, torso, 50.0f, 0.0f, tuning));

        // ---- C, E: the order of the events on a death, and a depletion that does not come through the order ----
        TArray<FString> order;
        AActor* watched = nullptr;
        UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(world);
        FGameplayMessageListenerHandle appliedHandle;
        FGameplayMessageListenerHandle depletedHandle;
        FGameplayMessageListenerHandle deathHandle;
        if(messages != nullptr){
            appliedHandle = messages->RegisterListener<FS_DamageEvent>(T_Combat_DamageApplied.GetTag(), [&order, &watched](FGameplayTag channel, const FS_DamageEvent& message){
                if(message.victim == watched){
                    order.Add(TEXT("DamageApplied"));
                }
            });
            depletedHandle = messages->RegisterListener<FS_HPDepletedMessage>(T_Combat_HPDepleted.GetTag(), [&order, &watched](FGameplayTag channel, const FS_HPDepletedMessage& message){
                if(message.victim == watched){
                    order.Add(TEXT("HPDepleted"));
                }
            });
            deathHandle = messages->RegisterListener<FS_DeathMessage>(T_Combat_Death.GetTag(), [&order, &watched](FGameplayTag channel, const FS_DeathMessage& message){
                if(message.victim == watched){
                    order.Add(TEXT("Death"));
                }
            });

            watched = dummyC;
            const FS_DamageResult lethal = UCombatLibrary::applyDamage(dummyC, makeSelfTestEvent(dummyC, nullptr, melee, 40.0f, NAME_None, fromFront));
            run.expect(TEXT("C1 a lethal hit depletes health"), lethal.isDepleted && healthOf(dummyC) <= 0.0f, FString::Printf(TEXT("depleted=%d health=%.2f"), lethal.isDepleted, healthOf(dummyC)));
            run.expect(TEXT("C2 DamageApplied, then HPDepleted, then Death"), FString::Join(order, TEXT(",")) == TEXT("DamageApplied,HPDepleted,Death"), FString::Join(order, TEXT(",")));
            const UCombatComponent* combatC = UCombatLibrary::findCombat(dummyC);
            run.expect(TEXT("C3 an NPC death is confirmed at once"), combatC != nullptr && combatC->isDeathConfirmed(), TEXT("isDeathConfirmed"));
            const FS_DamageResult corpse = UCombatLibrary::applyDamage(dummyC, makeSelfTestEvent(dummyC, nullptr, melee, 10.0f, NAME_None, fromFront));
            run.expect(TEXT("C4 a dead target is refused"), corpse.isRefused && corpse.failReason == T_Combat_FailReason_TargetProtected.GetTag(), corpse.failReason.ToString());

            order.Reset();
            watched = dummyE;
            UStatsLibrary::modifyHP(dummyE, -9999.0f, T_DamageType_Poison.GetTag(), nullptr);
            run.expect(TEXT("E1 a depletion outside the order still sends HPDepleted and Death, and no DamageApplied"), FString::Join(order, TEXT(",")) == TEXT("HPDepleted,Death"), FString::Join(order, TEXT(",")));

            appliedHandle.Unregister();
            depletedHandle.Unregister();
            deathHandle.Unregister();
        }else{
            UE_LOG(LogAwakenCombat, Warning, TEXT("SelfTest C and E skipped: no message subsystem."));
            run.skipped.Add(TEXT("C and E: no message subsystem"));
        }

        // ---- D: a friendly NPC ----
        if(player != nullptr){
            const FS_DamageResult byPlayer = UCombatLibrary::applyDamage(dummyD, makeSelfTestEvent(dummyD, player, melee, 10.0f, NAME_None, fromFront));
            run.expect(TEXT("D1 a player cannot damage a friendly NPC"), byPlayer.isRefused && byPlayer.failReason == T_Combat_FailReason_TargetProtected.GetTag(), byPlayer.failReason.ToString());
        }else{
            UE_LOG(LogAwakenCombat, Log, TEXT("SelfTest D1 SKIPPED: no player 0 pawn to act as the attacker"));
            run.skipped.Add(TEXT("D1: no player 0 pawn"));
        }
        const FS_DamageResult byWorld = UCombatLibrary::applyDamage(dummyD, makeSelfTestEvent(dummyD, nullptr, fall, 10.0f, NAME_None, fromFront));
        run.expect(TEXT("D2 the environment can still hurt a friendly NPC"), !byWorld.isRefused && FMath::IsNearlyEqual(byWorld.amountApplied, 10.0f, 0.01f), FString::Printf(TEXT("refused=%d applied=%.2f"), byWorld.isRefused, byWorld.amountApplied));

        // ---- F: a bomb ----
        const float healthBeforeBomb = healthOf(dummyF);
        const int32 bombHits = UCombatLibrary::applyExplosion(world, dummyF->GetActorLocation(), 100.0f, 10.0f, nullptr, NAME_None);
        run.expect(TEXT("F1 a bomb hits the one character in its radius, as an attack with no zone"), bombHits == 1 && FMath::IsNearlyEqual(healthBeforeBomb - healthOf(dummyF), expectedAttack(10.0f, torso, 0.0f, 0.0f, tuning), 0.01f), FString::Printf(TEXT("hits=%d lost=%.2f"), bombHits, healthBeforeBomb - healthOf(dummyF)));

        for(ACombatTestDummy* dummy : spawned){
            dummy->Destroy();
        }
        UE_LOG(LogAwakenCombat, Log, TEXT("SelfTest finished: %d passed, %d failed"), run.passed, run.failed);
        return run;
    }

    FAutoConsoleCommandWithWorldAndArgs cmdHit(TEXT("Awaken.Combat.Hit"), TEXT("Awaken.Combat.Hit <DamageType> <amount> [bone] [playerIndex]. Host. Damage with NO instigator on a player (default player 0), through the full damage order. Example: Awaken.Combat.Hit DamageType.Fall 10"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.Hit"))){
                return;
            }
            if(args.Num() < 2){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Usage: Awaken.Combat.Hit <DamageType> <amount> [bone] [playerIndex]"));
                return;
            }
            APawn* pawn = playerPawnOf(world, args.Num() > 3 ? FCString::Atoi(*args[3]) : 0);
            if(pawn == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.Hit: that player has no pawn."));
                return;
            }
            FS_DamageEvent damageEvent;
            damageEvent.victim = pawn;
            damageEvent.amountBefore = FCString::Atof(*args[1]);
            damageEvent.damageTypeTag = FGameplayTag::RequestGameplayTag(FName(*args[0]), false);
            damageEvent.hitBone = args.Num() > 2 ? FName(*args[2]) : NAME_None;
            damageEvent.hitLocation = pawn->GetActorLocation();
            // A hit from the front, so Block can be tried: the hit runs against the way the victim faces.
            damageEvent.hitDirection = -pawn->GetActorForwardVector();
            const FS_DamageResult result = UCombatLibrary::applyDamage(pawn, damageEvent);
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.Hit %s %s: %s"), roleOf(world), *args[0], *args[1], *describe(result));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdHitNearest(TEXT("Awaken.Combat.HitNearest"), TEXT("Awaken.Combat.HitNearest <amount> [bone] [DamageType]. Host. Player 0 hits the nearest character that is not a player, as an attack with the held weapon's penetration. Default type DamageType.Melee."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.HitNearest"))){
                return;
            }
            APawn* attacker = playerPawnOf(world, 0);
            if(attacker == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Usage: Awaken.Combat.HitNearest <amount> [bone] [DamageType] (needs a player 0 pawn)"));
                return;
            }
            APawn* nearest = nullptr;
            float nearestDistance = TNumericLimits<float>::Max();
            for(TActorIterator<APawn> iterator(world); iterator; ++iterator){
                APawn* candidate = *iterator;
                if(candidate == attacker || UCombatLibrary::isPlayerActor(candidate) || UCombatLibrary::findCombat(candidate) == nullptr){
                    continue;
                }
                const float distance = FVector::Dist(candidate->GetActorLocation(), attacker->GetActorLocation());
                if(distance < nearestDistance){
                    nearestDistance = distance;
                    nearest = candidate;
                }
            }
            if(nearest == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.HitNearest: no NPC with a Combat component in the level."));
                return;
            }
            const UCombatComponent* combat = UCombatLibrary::findCombat(attacker);
            const UDA_ItemDefinition* weapon = combat != nullptr ? combat->getResolvedWeapon() : nullptr;
            FS_DamageEvent damageEvent;
            damageEvent.instigator = attacker;
            damageEvent.victim = nearest;
            damageEvent.amountBefore = FCString::Atof(*args[0]);
            damageEvent.damageTypeTag = FGameplayTag::RequestGameplayTag(FName(args.Num() > 2 ? *args[2] : TEXT("DamageType.Melee")), false);
            damageEvent.weaponItemId = weapon != nullptr ? weapon->itemId : NAME_None;
            damageEvent.hitBone = args.Num() > 1 ? FName(*args[1]) : NAME_None;
            damageEvent.hitLocation = nearest->GetActorLocation();
            damageEvent.hitDirection = (nearest->GetActorLocation() - attacker->GetActorLocation()).GetSafeNormal();
            const FS_DamageResult result = UCombatLibrary::applyDamage(nearest, damageEvent);
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.HitNearest on %s (%.0f cm): %s"), roleOf(world), *nearest->GetName(), nearestDistance, *describe(result));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdExplode(TEXT("Awaken.Combat.Explode"), TEXT("Awaken.Combat.Explode <radius> <damage>. Host. A bomb 300 cm in front of player 0, thrown by player 0. Every character in the radius is hit as DamageType.Explosion."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.Explode"))){
                return;
            }
            APawn* pawn = playerPawnOf(world, 0);
            if(pawn == nullptr || args.Num() < 2){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Usage: Awaken.Combat.Explode <radius> <damage> (needs a player 0 pawn)"));
                return;
            }
            const FVector center = pawn->GetActorLocation() + pawn->GetActorForwardVector() * 300.0f;
            const int32 hits = UCombatLibrary::applyExplosion(world, center, FCString::Atof(*args[0]), FCString::Atof(*args[1]), pawn, NAME_None);
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.Explode radius %s damage %s: %d target(s) hit"), roleOf(world), *args[0], *args[1], hits);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdSpawnDummy(TEXT("Awaken.Combat.SpawnDummy"), TEXT("Awaken.Combat.SpawnDummy [maxHP] [armor] [friendly|enemy] [blueprintClassPath]. Host. Spawns a test NPC 400 cm in front of player 0 (default 100 HP, armor 0, enemy). 'friendly' tags it so a player cannot damage it. A Blueprint child with a mesh: /Game/Combat/BP_CombatDummy.BP_CombatDummy_C"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.SpawnDummy"))){
                return;
            }
            APawn* pawn = playerPawnOf(world, 0);
            if(pawn == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.SpawnDummy: player 0 has no pawn."));
                return;
            }
            UClass* dummyClass = ACombatTestDummy::StaticClass();
            if(args.Num() > 3){
                UClass* loaded = StaticLoadClass(ACombatTestDummy::StaticClass(), nullptr, *args[3]);
                if(loaded == nullptr){
                    UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.SpawnDummy: no ACombatTestDummy class at '%s'."), *args[3]);
                    return;
                }
                dummyClass = loaded;
            }
            const FVector location = pawn->GetActorLocation() + pawn->GetActorForwardVector() * 400.0f;
            const FRotator rotation = (-pawn->GetActorForwardVector()).Rotation();
            FActorSpawnParameters spawnParameters;
            spawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
            ACombatTestDummy* dummy = world->SpawnActorDeferred<ACombatTestDummy>(dummyClass, FTransform(rotation, location), nullptr, nullptr, spawnParameters.SpawnCollisionHandlingOverride);
            if(dummy == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.SpawnDummy: the spawn failed."));
                return;
            }
            dummy->maxHP = args.Num() > 0 ? FCString::Atof(*args[0]) : 100.0f;
            dummy->armor = args.Num() > 1 ? FCString::Atof(*args[1]) : 0.0f;
            if(args.Num() > 2 && args[2].Equals(TEXT("friendly"), ESearchCase::IgnoreCase)){
                dummy->Tags.Add(FName(TEXT("Awaken.FriendlyNpc")));
            }
            dummy->FinishSpawning(FTransform(rotation, location));
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.SpawnDummy: %s, maxHP %.0f armor %.0f"), roleOf(world), *dummy->GetName(), dummy->maxHP, dummy->armor);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdClearDummies(TEXT("Awaken.Combat.ClearDummies"), TEXT("Awaken.Combat.ClearDummies. Host. Destroys every test dummy, so Awaken.Combat.HitNearest cannot pick an older one."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.ClearDummies"))){
                return;
            }
            TArray<ACombatTestDummy*> dummies;
            for(TActorIterator<ACombatTestDummy> iterator(world); iterator; ++iterator){
                dummies.Add(*iterator);
            }
            for(ACombatTestDummy* dummy : dummies){
                dummy->Destroy();
            }
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.ClearDummies: %d destroyed"), roleOf(world), dummies.Num());
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdSetState(TEXT("Awaken.Combat.SetState"), TEXT("Awaken.Combat.SetState <block|dodge|clear>. Host. Puts every test dummy into Block (Action.Block), into the dodge window (Action.State.DodgeInvulnerable), or clears both. A dummy has no abilities, so this adds the loose tag the real ability would add."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.SetState"))){
                return;
            }
            if(args.Num() < 1){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Usage: Awaken.Combat.SetState <block|dodge|clear>"));
                return;
            }
            int32 changed = 0;
            for(TActorIterator<ACombatTestDummy> iterator(world); iterator; ++iterator){
                UAbilitySystemComponent* asc = iterator->GetAbilitySystemComponent();
                if(asc == nullptr){
                    continue;
                }
                // Clear first, so the command can be repeated and never stacks a tag.
                asc->SetLooseGameplayTagCount(T_Action_Block, 0);
                asc->SetLooseGameplayTagCount(T_Action_State_DodgeInvulnerable, 0);
                if(args[0].Equals(TEXT("block"), ESearchCase::IgnoreCase)){
                    asc->SetLooseGameplayTagCount(T_Action_Block, 1);
                }else if(args[0].Equals(TEXT("dodge"), ESearchCase::IgnoreCase)){
                    asc->SetLooseGameplayTagCount(T_Action_State_DodgeInvulnerable, 1);
                }
                changed++;
            }
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.SetState %s: %d dummy(ies)"), roleOf(world), *args[0], changed);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdWeapon(TEXT("Awaken.Combat.Weapon"), TEXT("Awaken.Combat.Weapon [playerIndex]. Logs the weapon the Combat component resolves for that player (default 0), and whether an attack is allowed now."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            APawn* pawn = playerPawnOf(world, args.Num() > 0 ? FCString::Atoi(*args[0]) : 0);
            UCombatComponent* combat = UCombatLibrary::findCombat(pawn);
            if(combat == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.Weapon: no pawn with a Combat component."));
                return;
            }
            const UDA_ItemDefinition* weapon = combat->getResolvedWeapon();
            FGameplayTag failReason;
            const bool canAttack = combat->canAttack(failReason);
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.Weapon: item=%s type=%s damage=%.2f attackSpeed=%.2f penetration=%.2f ammo=%s | canAttack=%d (%s) charging=%d charge=%.2f"),
                roleOf(world), weapon != nullptr ? *weapon->itemId.ToString() : TEXT("none"), weapon != nullptr ? *StaticEnum<E_WeaponType>()->GetNameStringByValue(static_cast<int64>(weapon->weaponType)) : TEXT("none"),
                weapon != nullptr ? weapon->damage : 0.0f, weapon != nullptr ? weapon->attackSpeed : 0.0f, weapon != nullptr ? weapon->armorPenetrationPercent : 0.0f,
                weapon != nullptr ? *weapon->ammoItemId.ToString() : TEXT("none"), canAttack, *failReason.ToString(), combat->isCharging(), combat->getChargeFraction());
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdZones(TEXT("Awaken.Combat.Zones"), TEXT("Awaken.Combat.Zones. Logs the four zone multipliers and the tuning numbers in use (the assets, or the built-in defaults)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            const UDA_HitZoneMultipliers* zones = UCombatLibrary::getHitZones();
            const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
            UE_LOG(LogAwakenCombat, Log, TEXT("Awaken.Combat.Zones: Head %.2f Torso %.2f Arm %.2f Leg %.2f | minimumAttackDamage %.2f blockMitigation %.2f blockArc %.0f reach %.0f"),
                zones->getMultiplier(E_HitZone::Head), zones->getMultiplier(E_HitZone::Torso), zones->getMultiplier(E_HitZone::Arm), zones->getMultiplier(E_HitZone::Leg),
                tuning->minimumAttackDamage, tuning->blockMitigationFraction, tuning->blockArcHalfAngleDegrees, tuning->meleeReach);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdResetLife(TEXT("Awaken.Combat.ResetLife"), TEXT("Awaken.Combat.ResetLife [playerIndex]. Host. Clears the confirmed death of that player so the next one can be confirmed (Doc B02 will do this on a respawn)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.ResetLife"))){
                return;
            }
            UCombatComponent* combat = UCombatLibrary::findCombat(playerPawnOf(world, args.Num() > 0 ? FCString::Atoi(*args[0]) : 0));
            if(combat == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.ResetLife: no pawn with a Combat component."));
                return;
            }
            combat->resetLifeState();
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.ResetLife: done"), roleOf(world));
        }));
    FAutoConsoleCommandWithWorldAndArgs cmdSelfTest(TEXT("Awaken.Combat.SelfTest"), TEXT("Awaken.Combat.SelfTest. Host. Spawns six test dummies near player 0 and runs the damage order against them: zones, dodge, block, armor and the minimum, every refusal of step 1, the order of the events on a death, a depletion outside the order, a friendly NPC and a bomb. Logs PASS or FAIL for each check and a summary, then removes the dummies."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.SelfTest"))){
                return;
            }
            runSelfTest(world);
        }));
}
}

// SIM-COMBAT-002: the same checks as Awaken.Combat.SelfTest, for the automation spec (Tests/CombatSelfTestSpec.cpp).
FS_CombatSelfTestResult CombatSelfTest::run(UWorld* world){
    FS_CombatSelfTestResult result;
    if(world == nullptr || UCombatLibrary::getTuning() == nullptr || UCombatLibrary::getHitZones() == nullptr){
        result.failures.Add(TEXT("setup: no world, or no combat tuning or hit zone asset"));
        result.failed = 1;
        return result;
    }
    const CombatCheatCommands::FS_CombatSelfTest checks = CombatCheatCommands::runSelfTest(world);
    result.passed = checks.passed;
    result.failed = checks.failed;
    result.failures = checks.failures;
    result.skipped = checks.skipped;
    return result;
}

#endif
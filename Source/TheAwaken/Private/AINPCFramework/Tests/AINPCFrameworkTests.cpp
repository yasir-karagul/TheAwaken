// Private/AINPCFramework/Tests/AINPCFrameworkTests.cpp
// Doc B12 guide section 8.4: the automation specs of the AI & NPC framework (tiers 1 and 2 of Doc B22 3.7). Tier 3 (listen server + client)
// is the manual two-player check of 8.5.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestCharacter.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UInventorySettings.h"
#include "AINPCFramework/AIMemoryComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AIServices.h"
#include "AINPCFramework/AISimulationSubsystem.h"
#include "AINPCFramework/AIStateTreeTasks.h"
#include "AINPCFramework/AwarenessRegistry.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/DA_DutyDefinition.h"
#include "AINPCFramework/DA_FactionDefinition.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/EnemyZoneSubsystem.h"
#include "AINPCFramework/FactionRelationshipSubsystem.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/NPCRecordSubsystem.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/WeaponSelectionComponent.h"
#include "AINPCFramework/WoundedComponent.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "GameFrameworkClassTable/RelevanceSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Engine/GameInstance.h"
#include "GameplayTagsManager.h"
#include "StructUtils/InstancedStruct.h"

namespace AINPCSpecHelpers{
    FGameplayTag tag(const TCHAR* name){
        return UGameplayTagsManager::Get().RequestGameplayTag(FName(name), false);
    }

    UDA_FactionDefinition* makeFaction(const FGameplayTag& factionTag, const TArray<TPair<FGameplayTag, E_FactionRelationship>>& relations){
        UDA_FactionDefinition* faction = NewObject<UDA_FactionDefinition>(GetTransientPackage());
        faction->factionTag = factionTag;
        for(const TPair<FGameplayTag, E_FactionRelationship>& relation : relations){
            FS_FactionRelation row;
            row.otherFactionTag = relation.Key;
            row.relation = relation.Value;
            faction->relations.Add(row);
        }
        return faction;
    }

    // The three starting relations of A100 plus the Player faction.
    void registerTestFactions(UWorld* world){
        UFactionRelationshipSubsystem* factions = UFactionRelationshipSubsystem::get(world);
        factions->resetForTest();
        const FGameplayTag player = T_Faction_Player;
        factions->registerFaction(makeFaction(player, {{tag(TEXT("Faction.Bandit")), E_FactionRelationship::Hostile}, {tag(TEXT("Faction.Survivor")), E_FactionRelationship::Friendly}}));
        factions->registerFaction(makeFaction(tag(TEXT("Faction.Bandit")), {{player, E_FactionRelationship::Hostile}, {tag(TEXT("Faction.Survivor")), E_FactionRelationship::Hostile}}));
        factions->registerFaction(makeFaction(tag(TEXT("Faction.Survivor")), {{player, E_FactionRelationship::Friendly}, {tag(TEXT("Faction.Bandit")), E_FactionRelationship::Hostile}}));
        factions->registerFaction(makeFaction(tag(TEXT("Faction.Wildlife.Passive")), {}));
    }

    UDA_DutyDefinition* makeDuty(const FGameplayTag& dutyTag){
        UDA_DutyDefinition* duty = NewObject<UDA_DutyDefinition>(GetTransientPackage());
        duty->dutyTag = dutyTag;
        return duty;
    }

    UDA_NPCProfile* makeProfile(const TCHAR* factionName){
        UDA_NPCProfile* profile = NewObject<UDA_NPCProfile>(GetTransientPackage());
        profile->factionTag = tag(factionName);
        profile->maxHP = 100.0f;
        profile->duties = {makeDuty(T_AI_Duty_GatherWood), makeDuty(T_AI_Duty_Standby), makeDuty(T_AI_Duty_FollowPlayer)};
        profile->defaultDuty = T_AI_Duty_GatherWood;
        return profile;
    }

    // SpawnActorDeferred + prepareSpawn + FinishSpawning + initializeFromSpawn: R14's order (Step 4 item 4).
    ABaseAICharacter* spawnNpc(UWorld* world, UDA_NPCProfile* profile, const FVector& location){
        const FTransform transform(FRotator::ZeroRotator, location);
        ABaseAICharacter* character = world->SpawnActorDeferred<ABaseAICharacter>(ABaseAICharacter::StaticClass(), transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        FS_NPCSpawnContext context;
        context.npcId = FGuid::NewGuid();
        character->prepareSpawn(profile, context);
        character->FinishSpawning(transform);
        character->initializeFromSpawn(context);
        return character;
    }

    FS_WoundedThreshold threshold(E_NPCWoundedState state, float fraction){
        FS_WoundedThreshold row;
        row.state = state;
        row.atOrBelowHealthFraction = fraction;
        return row;
    }

    void setHealthFraction(ABaseAICharacter* character, float fraction){
        const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(character);
        UStatsLibrary::modifyHP(character, vitals->getMaxHP() * fraction - vitals->getCurrentHP(), T_DamageType_Melee.GetTag(), nullptr);
        character->getWounded()->evaluateFromHealth();
    }
}

using namespace AINPCSpecHelpers;

BEGIN_DEFINE_SPEC(FAINPCSpec, "Awaken.AI", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
    TUniquePtr<FInventoryTestFixture> fixture;
    UWorld* world = nullptr;
END_DEFINE_SPEC(FAINPCSpec)

void FAINPCSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
        fixture = MakeUnique<FInventoryTestFixture>();
        world = fixture->world();
        registerTestFactions(world);
        UDA_ItemDefinition* unarmed = fixture->addInstanced(UInventorySettings::get()->unarmedItemId, 1, 0.0f);
        unarmed->weaponType = E_WeaponType::Melee;
    });
    AfterEach([this](){
        world = nullptr;
        fixture.Reset();
    });

    Describe("Seams and factions", [this](){
        It("register B12 as the faction, noise and guard seam, and answer Combat from the faction table (problems 6, 7)", [this](){
            // No StateTree asset in a spec: the tree never starts, and the controller says so once per NPC.
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
            UAIServices* services = UAIServices::get(world);
            TestNotNull(TEXT("UAIServices exists"), services);
            TestTrue(TEXT("the faction seam is B12"), fixture->services()->getSeam(UBPI_CombatFaction::StaticClass()) == services);
            TestTrue(TEXT("the noise seam is B12"), fixture->services()->getSeam(UBPI_CombatNoise::StaticClass()) == services);
            ABaseAICharacter* bandit = spawnNpc(world, makeProfile(TEXT("Faction.Bandit")), FVector(0, 0, 100));
            ABaseAICharacter* survivor = spawnNpc(world, makeProfile(TEXT("Faction.Survivor")), FVector(500, 0, 100));
            ABaseAICharacter* deer = spawnNpc(world, makeProfile(TEXT("Faction.Wildlife.Passive")), FVector(1000, 0, 100));
            TestTrue(TEXT("a bandit is an enemy"), IBPI_CombatFaction::Execute_isEnemy(services, bandit));
            TestFalse(TEXT("a bandit is not a friendly NPC"), IBPI_CombatFaction::Execute_isFriendlyNpc(services, bandit));
            TestTrue(TEXT("a survivor is a friendly NPC"), IBPI_CombatFaction::Execute_isFriendlyNpc(services, survivor));
            TestFalse(TEXT("passive wildlife is neither (Neutral)"), IBPI_CombatFaction::Execute_isEnemy(services, deer) || IBPI_CombatFaction::Execute_isFriendlyNpc(services, deer));
            TestEqual(TEXT("bandits and survivors fight each other (3.5)"), UAINPCLibrary::getRelation(bandit, survivor), E_FactionRelationship::Hostile);
            TestEqual(TEXT("a missing pair reads Neutral"), UAINPCLibrary::getRelation(deer, bandit), E_FactionRelationship::Neutral);
            TestTrue(TEXT("the npcId lookup finds the loaded NPC"), UAINPCLibrary::findByNpcId(world, survivor->getNpcId()) == survivor);
        });
    });

    Describe("Weapon selection (test 1)", [this](){
        It("takes the first usable choice, never a firearm, and falls back to Unarmed", [this](){
            // No StateTree asset in a spec: the tree never starts, and the controller says so once per NPC.
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
            fixture->addInstanced(TEXT("Spear"), 1, 100.0f)->weaponType = E_WeaponType::Melee;
            fixture->addInstanced(TEXT("Axe"), 1, 100.0f)->weaponType = E_WeaponType::Melee;
            fixture->addInstanced(TEXT("Rifle"), 1, 100.0f)->weaponType = E_WeaponType::Firearm;
            fixture->addInstanced(TEXT("Knife"), 1, 100.0f)->weaponType = E_WeaponType::Melee;
            UDA_NPCProfile* profile = makeProfile(TEXT("Faction.Survivor"));
            FS_CarriedWeapon spear;
            spear.itemId = TEXT("Spear");
            FS_CarriedWeapon rifle;
            rifle.itemId = TEXT("Rifle");
            rifle.ammoCount = 10;
            FS_CarriedWeapon knife;
            knife.itemId = TEXT("Knife");
            profile->carriedWeapons = {spear, rifle, knife};
            profile->defaultWeaponPriority.orderedItemIds = {TEXT("Rifle"), TEXT("Axe"), TEXT("Spear")};   // a firearm, an uncarried axe, then the spear
            ABaseAICharacter* npc = spawnNpc(world, profile, FVector(0, 0, 100));
            UWeaponSelectionComponent* weapons = npc->getWeaponSelection();
            TestEqual(TEXT("the firearm and the uncarried axe are skipped: Spear"), weapons->getSelectedWeaponItemId(), FName(TEXT("Spear")));

            FS_WeaponPriorityList knifeFirst;
            knifeFirst.orderedItemIds = {TEXT("Knife")};
            knifeFirst.isPlayerAssigned = true;
            weapons->restorePlayerPriority(knifeFirst);
            TestEqual(TEXT("the player list beats the default"), weapons->getSelectedWeaponItemId(), FName(TEXT("Knife")));

            AInventoryTestPlayerState* player = fixture->makePlayer();
            FS_WeaponPriorityList withFirearm;
            withFirearm.orderedItemIds = {TEXT("Rifle")};
            TestEqual(TEXT("a firearm in a player list is refused (A116)"), weapons->requestWeaponPriority(player, withFirearm), T_AI_FailReason_FirearmNotAllowed.GetTag());

            weapons->clearPlayerPriority();
            UDA_NPCProfile* empty = makeProfile(TEXT("Faction.Bandit"));
            ABaseAICharacter* unarmedNpc = spawnNpc(world, empty, FVector(500, 0, 100));
            TestTrue(TEXT("an empty list gives Unarmed"), unarmedNpc->getWeaponSelection()->getSelectedWeaponItemId().IsNone());
            TestNotNull(TEXT("never null"), unarmedNpc->getWeaponSelection()->getSelectedDefinition());
            TestTrue(TEXT("Combat resolves the NPC's weapon from the selection (problem 18)"), npc->getCombat()->getResolvedWeapon() == weapons->getSelectedDefinition());
        });
    });

    Describe("Threat response (test 2)", [this](){
        It("is not universal: the situation, fear and fearlessness decide", [this](){
            // No StateTree asset in a spec: the tree never starts, and the controller says so once per NPC.
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
            UDA_NPCProfile* profile = makeProfile(TEXT("Faction.Survivor"));
            FS_ThreatWarning warning;
            warning.knownFactionTag = tag(TEXT("Faction.Bandit"));
            ABaseAICharacter* inside = spawnNpc(world, profile, FVector(0, 0, 100));
            TestEqual(TEXT("inside its base: Defend, never flee toward base"), inside->getGoal()->evaluateThreatResponse(warning), E_ThreatResponse::Defend);

            ABaseAICharacter* away = spawnNpc(world, profile, FVector(500, 0, 100));
            away->getGoal()->setBasePost(FVector(20000, 0, 0));
            TestEqual(TEXT("away on a duty: Flee"), away->getGoal()->evaluateThreatResponse(warning), E_ThreatResponse::Flee);

            ABaseAICharacter* follower = spawnNpc(world, profile, FVector(1000, 0, 100));
            follower->getGoal()->setBasePost(FVector(20000, 0, 0));
            AInventoryTestPlayerState* player = fixture->makePlayer();
            TestFalse(TEXT("the follow order is accepted"), follower->getGoal()->requestOrder(player, T_AI_Duty_FollowPlayer).IsValid());
            TestEqual(TEXT("following a player: Defend"), follower->getGoal()->evaluateThreatResponse(warning), E_ThreatResponse::Defend);

            UDA_NPCProfile* cowardly = makeProfile(TEXT("Faction.Survivor"));
            FS_FearEntry fear;
            fear.sourceTag = tag(TEXT("Faction.Bandit"));
            fear.reaction = E_FearReaction::Hide;
            cowardly->fearSources = {fear};
            ABaseAICharacter* coward = spawnNpc(world, cowardly, FVector(1500, 0, 100));
            TestEqual(TEXT("the cowardly one hides"), coward->getGoal()->evaluateThreatResponse(warning), E_ThreatResponse::Hide);

            UDA_NPCProfile* brave = makeProfile(TEXT("Faction.Survivor"));
            brave->fearSources = {fear};
            brave->fearless = true;
            ABaseAICharacter* fearless = spawnNpc(world, brave, FVector(2000, 0, 100));
            TestEqual(TEXT("the fearless one ignores fear"), fearless->getGoal()->evaluateThreatResponse(warning), E_ThreatResponse::Defend);
        });
    });

    Describe("Noise (test 3)", [this](){
        It("uses the radius of the tag's row times loudness; a tag with no row is not heard and warns once", [this](){
            const UAINPCSettings* settings = UAINPCSettings::get();
            TestTrue(TEXT("a firearm is heard farther than a sprint"), settings->findNoiseRadius(T_Noise_Firearm) > settings->findNoiseRadius(T_Noise_Sprint));
            TestTrue(TEXT("a sprint farther than a crouch"), settings->findNoiseRadius(T_Noise_Sprint) > settings->findNoiseRadius(T_Noise_Crouch));
            UAIServices* services = UAIServices::get(world);
            services->resetNoiseWarningsForTest();
            AActor* instigator = world->SpawnActor<AActor>();
            AddExpectedError(TEXT("has no row in the noise list"), EAutomationExpectedErrorFlags::Contains, 1);
            const FGameplayTag unknown = T_AI_Memory_Resource;   // any tag with no noise row
            IBPI_CombatNoise::Execute_reportNoise(services, FVector::ZeroVector, 1.0f, unknown, instigator);
            IBPI_CombatNoise::Execute_reportNoise(services, FVector::ZeroVector, 1.0f, unknown, instigator);
            TestEqual(TEXT("warned once per tag"), services->getNoiseWarningCountForTest(), 1);
            IBPI_CombatNoise::Execute_reportNoise(services, FVector::ZeroVector, 1.0f, T_Noise_Firearm, instigator);
            TestEqual(TEXT("a known tag warns nothing"), services->getNoiseWarningCountForTest(), 1);
        });
    });

    Describe("Aware-hostile gates (test 4)", [this](){
        It("refuse the save within 30 m inclusive, the Talk at any distance, and count a fresh memory", [this](){
            // No StateTree asset in a spec: the tree never starts, and the controller says so once per NPC.
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
            AInventoryTestPlayerState* player = fixture->makePlayer();
            APawn* pawn = fixture->makeCharacterFor(player);
            pawn->SetActorLocation(FVector::ZeroVector);
            UAwarenessRegistry* registry = UAwarenessRegistry::get(world);
            UAIServices* services = UAIServices::get(world);
            ABaseAICharacter* bandit = spawnNpc(world, makeProfile(TEXT("Faction.Bandit")), FVector(2990, 0, 0));
            bandit->SetActorLocation(FVector(2990, 0, 0));
            registry->addAwareness(bandit, pawn);
            TestTrue(TEXT("29.9 m: detected"), UAINPCLibrary::isPlayerDetected(player));
            TestEqual(TEXT("the save is refused with EnemyAware"), IBPI_SaveGateSource::Execute_getSaveRefusalReason(services, player), T_Interaction_FailReason_EnemyAware.GetTag());
            bandit->SetActorLocation(FVector(3000, 0, 0));
            TestTrue(TEXT("exactly 30 m counts (S5-F36)"), UAINPCLibrary::isPlayerDetected(player));
            bandit->SetActorLocation(FVector(3010, 0, 0));
            TestFalse(TEXT("30.1 m: allowed"), UAINPCLibrary::isPlayerDetected(player));
            TestFalse(TEXT("the save is allowed"), IBPI_SaveGateSource::Execute_getSaveRefusalReason(services, player).IsValid());
            TestTrue(TEXT("Talk is refused at any distance (hunted)"), UAINPCLibrary::isPlayerHunted(player));
            TestTrue(TEXT("measured from a reference point (the sleep object)"), UAINPCLibrary::isPlayerDetected(player, FVector(2500, 0, 0), true));

            registry->removeAwareness(bandit);
            TestFalse(TEXT("no longer hunted"), UAINPCLibrary::isPlayerHunted(player));
            bandit->SetActorLocation(FVector(1000, 0, 0));
            registry->addRemembered(bandit, pawn);
            TestTrue(TEXT("a fresh memory record within 30 m counts (S5-F24)"), UAINPCLibrary::isPlayerDetected(player));
            TestFalse(TEXT("but a remembered record does not hunt"), UAINPCLibrary::isPlayerHunted(player));
            registry->removeRemembered(bandit, pawn);
            TestFalse(TEXT("the record aged out"), UAINPCLibrary::isPlayerDetected(player));

            ABaseAICharacter* survivor = spawnNpc(world, makeProfile(TEXT("Faction.Survivor")), FVector(100, 0, 0));
            registry->addAwareness(survivor, pawn);
            TestFalse(TEXT("a friendly NPC aware of the player is no gate"), UAINPCLibrary::isPlayerDetected(player));
        });

        It("acquire a hostile target once and lose it when its record decays", [this](){
            // No StateTree asset in a spec: the tree never starts, and the controller says so once per NPC.
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
            AInventoryTestPlayerState* player = fixture->makePlayer();
            APawn* pawn = fixture->makeCharacterFor(player);
            ABaseAICharacter* bandit = spawnNpc(world, makeProfile(TEXT("Faction.Bandit")), FVector(500, 0, 0));
            UAIMemoryComponent* memory = bandit->getAIController()->getMemory();
            int32 acquired = 0;
            UGameplayMessageSubsystem& router = *fixture->world()->GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>();
            const FGameplayMessageListenerHandle handle = router.RegisterListener<FS_AIPerceptionMessage>(T_AI_Target_Acquired, [&acquired](FGameplayTag, const FS_AIPerceptionMessage&){
                acquired++;
            });
            FS_PerceptionRecord record;
            record.subject = pawn;
            record.senseTag = T_Perception_Sense_Vision;
            record.recordTypeTag = T_AI_Memory_Enemy;
            record.confidence = 1.0f;
            record.decayRate = 1000.0f;   // decays within a millisecond of world time
            record.location = pawn->GetActorLocation();
            memory->writeRecord(record, E_FactionRelationship::Hostile);
            memory->writeRecord(record, E_FactionRelationship::Hostile);
            TestTrue(TEXT("the player is the acquired target"), memory->getAcquiredTarget() == pawn);
            TestEqual(TEXT("AI.Target.Acquired raised once"), acquired, 1);
            TestTrue(TEXT("the registry knows"), UAINPCLibrary::isPlayerHunted(player));
            TestEqual(TEXT("the aware state is Aware"), bandit->getEnemyAwareState(), E_EnemyAwareState::Aware);
            memory->forgetSubject(pawn);
            TestNull(TEXT("lost when forgotten"), memory->getAcquiredTarget());
            TestFalse(TEXT("the registry forgot"), UAINPCLibrary::isPlayerHunted(player));
            TestEqual(TEXT("the aware state is Idle"), bandit->getEnemyAwareState(), E_EnemyAwareState::Idle);
            router.UnregisterListener(handle);
        });
    });

    Describe("Enemy zones (test 5)", [this](){
        It("clear once, stay not clear with pending guards, and keep killed placed residents dead after a re-garrison", [this](){
            UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(world);
            zones->resetForTest();
            const FGuid first = FGuid::NewGuid();
            const FGuid second = FGuid::NewGuid();
            const FName zoneId(TEXT("TestCamp"));
            zones->addZoneForTest(zoneId, {first, second});
            int32 cleared = 0;
            UGameplayMessageSubsystem& router = *world->GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>();
            const FGameplayMessageListenerHandle handle = router.RegisterListener<FS_AIZoneMessage>(T_AI_Zone_Cleared, [&cleared](FGameplayTag, const FS_AIZoneMessage&){
                cleared++;
            });
            zones->onResidentDied(first);
            TestFalse(TEXT("one of two killed: still occupied"), zones->isZoneClear(zoneId));
            TestTrue(TEXT("the dead one stays dead"), zones->isDeadResident(first));
            zones->onResidentDied(second);
            TestTrue(TEXT("both killed: cleared"), zones->isZoneClear(zoneId));
            zones->onResidentDied(second);
            TestEqual(TEXT("AI.Zone.Cleared raised once"), cleared, 1);
            TestTrue(TEXT("B02's seam reads the record"), IBPI_CheckpointGuardService::Execute_isZoneClear(UAIServices::get(world), zoneId));

            const FGuid guard = FGuid::NewGuid();
            zones->addPendingResidents(zoneId, {{guard, 0}});
            TestFalse(TEXT("pending guards: not clear before any actor exists (S5-F05)"), zones->isZoneClear(zoneId));
            zones->beginRegarrison(zoneId);
            TestTrue(TEXT("a killed placed resident stays dead after a re-garrison (problem 56)"), zones->isDeadResident(first));

            const FGuid lost = FGuid::NewGuid();
            zones->addPendingResidents(zoneId, {{lost, INDEX_NONE}});
            zones->linkLoadedResident(zoneId, lost, nullptr, INDEX_NONE);
            zones->markResidentLost(lost);
            zones->onResidentDied(lost);
            TestTrue(TEXT("a lost resident killed later enters the dead set"), zones->isDeadResident(lost));
            router.UnregisterListener(handle);
        });

        It("keep a half-cleared zone across a save round trip", [this](){
            UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(world);
            zones->resetForTest();
            const FGuid first = FGuid::NewGuid();
            const FGuid second = FGuid::NewGuid();
            zones->addZoneForTest(TEXT("HalfCamp"), {first, second});
            zones->onResidentDied(first);
            FInstancedStruct snapshot;
            TestTrue(TEXT("a snapshot is written"), IBPI_SaveParticipant::Execute_getSnapshotForSave(zones, snapshot));
            zones->resetForTest();
            TestTrue(TEXT("restored"), IBPI_SaveParticipant::Execute_restoreFromSnapshot(zones, snapshot, 1));
            TestTrue(TEXT("the dead one is still dead"), zones->isDeadResident(first));
            TestFalse(TEXT("the living one is alive"), zones->isDeadResident(second));
            TestFalse(TEXT("still not cleared"), zones->isZoneClear(TEXT("HalfCamp")));
        });
    });

    Describe("Wounded and Essential (test 6)", [this](){
        It("move through each profile's own thresholds and recover an Essential NPC after one in-game hour", [this](){
            // No StateTree asset in a spec: the tree never starts, and the controller says so once per NPC.
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
            UDA_NPCProfile* first = makeProfile(TEXT("Faction.Survivor"));
            first->woundedThresholds = {threshold(E_NPCWoundedState::Injured, 0.75f), threshold(E_NPCWoundedState::Wounded, 0.4f), threshold(E_NPCWoundedState::Downed, 0.15f)};
            UDA_NPCProfile* second = makeProfile(TEXT("Faction.Survivor"));
            second->woundedThresholds = {threshold(E_NPCWoundedState::Wounded, 0.6f), threshold(E_NPCWoundedState::Critical, 0.3f)};
            ABaseAICharacter* a = spawnNpc(world, first, FVector(0, 0, 100));
            ABaseAICharacter* b = spawnNpc(world, second, FVector(500, 0, 100));
            setHealthFraction(a, 0.5f);
            setHealthFraction(b, 0.5f);
            TestEqual(TEXT("profile 1 at 50%: Injured"), a->getWounded()->getWoundedState(), E_NPCWoundedState::Injured);
            TestEqual(TEXT("profile 2 at 50%: Wounded"), b->getWounded()->getWoundedState(), E_NPCWoundedState::Wounded);
            setHealthFraction(a, 0.15f);
            TestEqual(TEXT("exactly 15%: Downed (inclusive)"), a->getWounded()->getWoundedState(), E_NPCWoundedState::Downed);
            TestTrue(TEXT("a Downed ally can be carried"), a->getWounded()->isCarryable());
            TestFalse(TEXT("a Wounded one cannot"), b->getWounded()->isCarryable());

            UWoundedComponent* wounded = a->getWounded();
            wounded->setEssentialFloorSinceGameTime(1000);
            TestFalse(TEXT("59:59 later: not yet"), wounded->isEssentialRecoveryDue(1000 + 3599));
            TestTrue(TEXT("one in-game hour later: due (A100)"), wounded->isEssentialRecoveryDue(1000 + 3600));
            wounded->setEssentialFloorSinceGameTime(-1);
            TestFalse(TEXT("not at the floor: never due"), wounded->isEssentialRecoveryDue(1000000));
        });
    });

    Describe("Rescue and the hold set (tests 7, 8)", [this](){
        It("carries a Downed ally through UCarryComponent and holds its tree while carried", [this](){
            // No StateTree asset in a spec: the tree never starts, and the controller says so once per NPC.
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
            UDA_NPCProfile* rescuerProfile = makeProfile(TEXT("Faction.Survivor"));
            rescuerProfile->capabilities.AddTag(T_AI_Capability_CanCarryWounded);
            UDA_NPCProfile* allyProfile = makeProfile(TEXT("Faction.Survivor"));
            allyProfile->woundedThresholds = {threshold(E_NPCWoundedState::Downed, 0.2f)};
            ABaseAICharacter* rescuer = spawnNpc(world, rescuerProfile, FVector(0, 0, 100));
            ABaseAICharacter* ally = spawnNpc(world, allyProfile, FVector(150, 0, 100));
            TestTrue(TEXT("a healthy ally cannot be carried"), AIRescue::beginCarryAlly(*rescuer, *ally).IsValid());
            setHealthFraction(ally, 0.1f);
            TestFalse(TEXT("a Downed ally is carried"), AIRescue::beginCarryAlly(*rescuer, *ally).IsValid());
            TestTrue(TEXT("the rescuer's carry holds it"), rescuer->getCarry()->getActiveSlotIndex() != INDEX_NONE);
            TestTrue(TEXT("the ally's tree is held (Carried)"), ally->getAIController()->hasHold(T_AI_State_Frozen_Carried));
            FGameplayTag reason;
            TestFalse(TEXT("the rescuer cannot attack while carrying"), rescuer->getCombat()->canAttack(reason));
            AIRescue::dropAlly(*rescuer);
            TestFalse(TEXT("dropped: the ally's hold is released"), ally->getAIController()->hasHold(T_AI_State_Frozen_Carried));
            TestTrue(TEXT("a rescuer without CanCarryWounded refuses"), AIRescue::beginCarryAlly(*ally, *rescuer).IsValid());
        });

        It("resumes only when the last hold reason is removed (problem 57)", [this](){
            // No StateTree asset in a spec: the tree never starts, and the controller says so once per NPC.
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
            ABaseAICharacter* npc = spawnNpc(world, makeProfile(TEXT("Faction.Bandit")), FVector(0, 0, 100));
            ABaseAIController* controller = npc->getAIController();
            controller->addHold(T_AI_State_Frozen_Scene);
            controller->addHold(T_AI_State_Frozen_Dev);
            controller->removeHold(T_AI_State_Frozen_Dev);
            TestTrue(TEXT("still held by the scene"), controller->isHeld());
            controller->removeHold(T_AI_State_Frozen_Scene);
            TestFalse(TEXT("released after the last reason"), controller->isHeld());

            UGoalComponent* goal = npc->getGoal();
            goal->suspendForScene();
            goal->suspendForScene();
            goal->resumeAfterScene();
            TestTrue(TEXT("two overlapping scenes: still suspended after the first ends"), controller->hasHold(T_AI_State_Frozen_Scene));
            goal->resumeAfterScene();
            TestFalse(TEXT("given back after the second"), controller->hasHold(T_AI_State_Frozen_Scene));
            TestEqual(TEXT("the same duty back"), goal->getCurrentDuty(), T_AI_Duty_GatherWood.GetTag());
        });
    });

    Describe("Save round trip (test 9)", [this](){
        It("keeps a friendly NPC's order, list and health, and a killed placed friendly NPC dead", [this](){
            // No StateTree asset in a spec: the tree never starts, and the controller says so once per NPC.
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
            fixture->addInstanced(TEXT("Knife"), 1, 100.0f)->weaponType = E_WeaponType::Melee;
            UDA_NPCProfile* profile = makeProfile(TEXT("Faction.Survivor"));
            FS_CarriedWeapon knife;
            knife.itemId = TEXT("Knife");
            profile->carriedWeapons = {knife};
            ABaseAICharacter* npc = spawnNpc(world, profile, FVector(0, 0, 100));
            AInventoryTestPlayerState* player = fixture->makePlayer();
            npc->getGoal()->requestOrder(player, T_AI_Duty_Standby);
            FS_WeaponPriorityList list;
            list.orderedItemIds = {TEXT("Knife")};
            npc->getWeaponSelection()->requestWeaponPriority(player, list);
            setHealthFraction(npc, 0.5f);
            UNPCRecordSubsystem* records = UNPCRecordSubsystem::get(world);
            records->resetForTest();
            const FGuid deadId = FGuid::NewGuid();
            records->recordDeath(deadId);
            FInstancedStruct snapshot;
            TestTrue(TEXT("a snapshot is written (loaded NPCs refreshed first)"), IBPI_SaveParticipant::Execute_getSnapshotForSave(records, snapshot));
            records->resetForTest();
            TestTrue(TEXT("restored"), IBPI_SaveParticipant::Execute_restoreFromSnapshot(records, snapshot, 1));
            const FS_NPCRecord* record = records->findRecord(npc->getNpcId());
            TestNotNull(TEXT("the NPC's record"), record);
            if(record != nullptr){
                TestEqual(TEXT("the order"), record->orderTag, T_AI_Duty_Standby.GetTag());
                TestEqual(TEXT("the player list"), record->weaponPriority.orderedItemIds.Num(), 1);
                TestTrue(TEXT("half health"), FMath::IsNearlyEqual(record->currentHP, 50.0f, 0.5f));
            }
            TestTrue(TEXT("a killed friendly NPC stays dead (problem 55)"), records->isDeadFriendly(deadId));
        });
    });

    Describe("Data check (test 10)", [this](){
        It("fails each defect with a line naming the asset and the field", [this](){
            fixture->addInstanced(TEXT("Rifle"), 1, 100.0f)->weaponType = E_WeaponType::Firearm;
            UDA_NPCProfile* good = makeProfile(TEXT("Faction.Survivor"));
            TArray<FString> errors;
            TArray<FString> warnings;
            good->behaviorStateTree = TSoftObjectPtr<UStateTree>(FSoftObjectPath(TEXT("/Game/Awaken/AI/ST_Placeholder.ST_Placeholder")));
            good->collectProblems(fixture->catalog(), UFactionRelationshipSubsystem::get(world), errors, warnings);
            TestEqual(TEXT("a sound profile has no error"), errors.Num(), 0);

            UDA_NPCProfile* bad = makeProfile(TEXT("Faction.Bandit"));
            bad->factionTag = FGameplayTag();
            bad->defaultDuty = T_AI_Duty_Patrol;   // no duty provides it
            FS_CarriedWeapon rifle;
            rifle.itemId = TEXT("Rifle");
            bad->carriedWeapons = {rifle};
            bad->defaultWeaponPriority.orderedItemIds = {TEXT("Unknown")};
            bad->woundedThresholds = {threshold(E_NPCWoundedState::Wounded, 0.4f), threshold(E_NPCWoundedState::Injured, 0.7f)};
            bad->canDodge = true;
            errors.Reset();
            bad->collectProblems(fixture->catalog(), UFactionRelationshipSubsystem::get(world), errors, warnings);
            auto has = [&errors](const TCHAR* text){
                return errors.ContainsByPredicate([text](const FString& line){
                    return line.Contains(text);
                });
            };
            TestTrue(TEXT("no faction"), has(TEXT("factionTag")));
            TestTrue(TEXT("no tree"), has(TEXT("behaviorStateTree")));
            TestTrue(TEXT("an unprovided default duty"), has(TEXT("defaultDuty")));
            TestTrue(TEXT("a firearm"), has(TEXT("Firearm")));
            TestTrue(TEXT("an unknown item"), has(TEXT("does not know")));
            TestTrue(TEXT("thresholds out of order"), has(TEXT("out of order")));
            TestTrue(TEXT("canDodge with no ability"), has(TEXT("canDodge")));

            UDA_NPCProfile* hostileEssential = makeProfile(TEXT("Faction.Bandit"));
            hostileEssential->essential = true;
            errors.Reset();
            hostileEssential->collectProblems(fixture->catalog(), UFactionRelationshipSubsystem::get(world), errors, warnings);
            TestTrue(TEXT("Essential on a hostile faction (3.21)"), has(TEXT("essential")));

            TArray<FString> factionErrors;
            UFactionRelationshipSubsystem* factions = UFactionRelationshipSubsystem::get(world);
            factions->registerFaction(makeFaction(tag(TEXT("Faction.Survivor")), {}));   // a second asset with the same tag
            factions->collectProblems(factionErrors);
            TestTrue(TEXT("two faction assets with the same tag"), factionErrors.ContainsByPredicate([](const FString& line){
                return line.Contains(TEXT("both use"));
            }));
        });
    });

    Describe("Relevance tiers (FIX-10, D6)", [this](){
        It("take the tier from URelevanceSubsystem and apply the AI row: Dormant stops movement and pose, Near resumes them, death leaves the table", [this](){
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
            UAISimulationSubsystem* simulation = UAISimulationSubsystem::get(world);
            URelevanceSubsystem* relevance = URelevanceSubsystem::get(world);
            TestNotNull(TEXT("the AI simulation exists"), simulation);
            TestNotNull(TEXT("the relevance owner exists"), relevance);
            if(simulation == nullptr || relevance == nullptr){
                return;
            }
            const UAINPCSettings* settings = UAINPCSettings::get();
            const float farLimit = settings->getTierSettings(E_SimulationTier::Far, true).maxDistanceCm;
            simulation->setPlayerLocationsOverrideForTest({FVector(0, 0, 100)});
            ABaseAICharacter* bandit = spawnNpc(world, makeProfile(TEXT("Faction.Bandit")), FVector(farLimit + 10000.0f, 0, 100));
            TestTrue(TEXT("registerAI registers the AI with the relevance owner"), relevance->isRegistered(bandit));
            TestEqual(TEXT("beyond Far: Dormant, picked by the relevance owner"), relevance->getTier(bandit), E_SimulationTier::Dormant);
            TestEqual(TEXT("the AI simulation reports the same tier"), simulation->getTier(bandit), E_SimulationTier::Dormant);
            TestFalse(TEXT("Dormant: the movement component does not tick"), bandit->GetCharacterMovement()->IsComponentTickEnabled());
            TestFalse(TEXT("Dormant: the pose does not tick"), bandit->GetMesh()->IsComponentTickEnabled());
            TestFalse(TEXT("Dormant: footsteps are off (FIX-21 gate)"), URelevanceSubsystem::areFootstepsAllowed(bandit));

            int32 changes = 0;
            const FDelegateHandle handle = relevance->onTierChanged.AddLambda([&changes](AActor*, E_SimulationTier, E_SimulationTier){
                changes++;
            });
            simulation->setPlayerLocationsOverrideForTest({FVector(farLimit + 10000.0f - 500.0f, 0, 100)});
            simulation->updateTiers();
            relevance->onTierChanged.Remove(handle);
            TestEqual(TEXT("one tier change raised"), changes, 1);
            TestEqual(TEXT("a player 5 m away: Near"), simulation->getTier(bandit), E_SimulationTier::Near);
            TestTrue(TEXT("Near: movement ticks again (the Dormant to Near wake)"), bandit->GetCharacterMovement()->IsComponentTickEnabled());
            TestTrue(TEXT("Near: the pose ticks again"), bandit->GetMesh()->IsComponentTickEnabled());
            TestEqual(TEXT("Near: the pose ticks every frame"), bandit->GetMesh()->GetComponentTickInterval(), 0.0f);
            TestEqual(TEXT("Near: the net rate is the Near row (FIX-3)"), bandit->GetNetUpdateFrequency(), FMath::Max(1.0f, settings->getTierSettings(E_SimulationTier::Near, true).netUpdateFrequency));
            TestTrue(TEXT("Near: footsteps are on"), URelevanceSubsystem::areFootstepsAllowed(bandit));

            bandit->handleDeath(nullptr);
            TestFalse(TEXT("a dead AI leaves the relevance table (SIM-AI-003: no tier wakes it again)"), relevance->isRegistered(bandit));
        });
    });
}

#endif

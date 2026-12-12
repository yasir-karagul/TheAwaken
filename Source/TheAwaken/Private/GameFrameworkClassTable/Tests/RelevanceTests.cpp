// Private/GameFrameworkClassTable/Tests/RelevanceTests.cpp
// FIX-10 (D6): the one relevance owner. Tier assignment from the rows, players (pose slows, never stops), corpses (register themselves), the
// footstep gate. The AI side is in Awaken.AI ("Relevance tiers"); the client side in Awaken.Coop.Relevance.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "GameFrameworkClassTable/RelevanceSettings.h"
#include "GameFrameworkClassTable/RelevanceSubsystem.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/HarvestSourceComponent.h"
#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

namespace RelevanceSpecHelpers{
    float limitOf(const TMap<E_SimulationTier, FS_TierSettings>& rows, E_SimulationTier tier){
        return URelevanceSettings::getRow(rows, tier).maxDistanceCm;
    }
}

using namespace RelevanceSpecHelpers;

BEGIN_DEFINE_SPEC(FRelevanceSpec, "Awaken.Relevance", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
    TUniquePtr<FInventoryTestFixture> fixture;
    UWorld* world = nullptr;
    URelevanceSubsystem* relevance = nullptr;
END_DEFINE_SPEC(FRelevanceSpec)

void FRelevanceSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
        fixture = MakeUnique<FInventoryTestFixture>();
        world = fixture->world();
        relevance = URelevanceSubsystem::get(world);
    });
    AfterEach([this](){
        relevance = nullptr;
        world = nullptr;
        fixture.Reset();
    });

    Describe("Rows", [this](){
        It("pick a tier up to each row's distance (inclusive) and Dormant beyond Far", [this](){
            const TMap<E_SimulationTier, FS_TierSettings>& rows = URelevanceSettings::get()->playerTierSettings;
            const float nearLimit = limitOf(rows, E_SimulationTier::Near);
            const float mediumLimit = limitOf(rows, E_SimulationTier::Medium);
            const float farLimit = limitOf(rows, E_SimulationTier::Far);
            TestTrue(TEXT("the rows grow with distance"), nearLimit < mediumLimit && mediumLimit < farLimit);
            TestEqual(TEXT("0 cm: Near"), URelevanceSettings::pickTierFromRows(rows, 0.0f), E_SimulationTier::Near);
            TestEqual(TEXT("exactly the Near limit: Near"), URelevanceSettings::pickTierFromRows(rows, nearLimit), E_SimulationTier::Near);
            TestEqual(TEXT("just past Near: Medium"), URelevanceSettings::pickTierFromRows(rows, nearLimit + 1.0f), E_SimulationTier::Medium);
            TestEqual(TEXT("exactly the Far limit: Far"), URelevanceSettings::pickTierFromRows(rows, farLimit), E_SimulationTier::Far);
            TestEqual(TEXT("past Far: Dormant"), URelevanceSettings::pickTierFromRows(rows, farLimit + 1.0f), E_SimulationTier::Dormant);
            TestEqual(TEXT("no player at all: Dormant"), URelevanceSettings::pickTierFromRows(rows, TNumericLimits<float>::Max()), E_SimulationTier::Dormant);
            TestEqual(TEXT("an empty table: Dormant"), URelevanceSettings::pickTierFromRows({}, 0.0f), E_SimulationTier::Dormant);
        });

        It("never stop a player's pose, nor a corpse's (D6: no player freezes at a distance)", [this](){
            for(const TMap<E_SimulationTier, FS_TierSettings>* rows : {&URelevanceSettings::get()->playerTierSettings, &URelevanceSettings::get()->corpseTierSettings}){
                for(E_SimulationTier tier : {E_SimulationTier::Near, E_SimulationTier::Medium, E_SimulationTier::Far, E_SimulationTier::Dormant}){
                    TestTrue(FString::Printf(TEXT("%s: the pose ticks"), *UEnum::GetValueAsString(tier)), URelevanceSettings::getRow(*rows, tier).poseTickEnabled);
                }
            }
        });
    });

    Describe("Players", [this](){
        It("slow a remote player's pose with distance, raise one change per tier, and gate its footsteps", [this](){
            TestNotNull(TEXT("every game world has the relevance owner"), relevance);
            if(relevance == nullptr){
                return;
            }
            const TMap<E_SimulationTier, FS_TierSettings>& rows = URelevanceSettings::get()->playerTierSettings;
            const float farLimit = limitOf(rows, E_SimulationTier::Far);
            const float mediumLimit = limitOf(rows, E_SimulationTier::Medium);
            ACharacter* body = world->SpawnActor<ACharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
            TestTrue(TEXT("unregistered: Near (nothing unknown is skipped)"), relevance->getTier(body) == E_SimulationTier::Near);
            TestTrue(TEXT("unregistered: footsteps allowed"), URelevanceSubsystem::areFootstepsAllowed(body));

            relevance->setPlayerLocationsOverrideForTest({FVector(mediumLimit + 100.0f, 0, 0)});
            const E_SimulationTier first = relevance->registerActor(body, E_RelevanceKind::Player);
            TestEqual(TEXT("past Medium, inside Far: Far"), first, E_SimulationTier::Far);
            TestEqual(TEXT("applied at registration: the Far pose interval"), body->GetMesh()->GetComponentTickInterval(), URelevanceSettings::getRow(rows, E_SimulationTier::Far).poseTickInterval);
            TestTrue(TEXT("a body not on screen skips its pose"), body->GetMesh()->VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered);
            TestEqual(TEXT("Far: footsteps follow the row"), URelevanceSubsystem::areFootstepsAllowed(body), URelevanceSettings::getRow(rows, E_SimulationTier::Far).footstepsEnabled);

            int32 changes = 0;
            E_SimulationTier lastTier = E_SimulationTier::Far;
            const FDelegateHandle handle = relevance->onTierChanged.AddLambda([&changes, &lastTier, body](AActor* actor, E_SimulationTier, E_SimulationTier tier){
                if(actor == body){
                    changes++;
                    lastTier = tier;
                }
            });
            relevance->updateTiers();
            TestEqual(TEXT("no move, no change"), changes, 0);

            relevance->setPlayerLocationsOverrideForTest({FVector(100.0f, 0, 0)});
            relevance->updateTiers();
            TestEqual(TEXT("a player 1 m away: one change"), changes, 1);
            TestEqual(TEXT("... to Near"), lastTier, E_SimulationTier::Near);
            TestEqual(TEXT("Near: the pose ticks every frame"), body->GetMesh()->GetComponentTickInterval(), 0.0f);
            TestTrue(TEXT("Near: footsteps on"), URelevanceSubsystem::areFootstepsAllowed(body));

            relevance->setPlayerLocationsOverrideForTest({FVector(farLimit * 4.0f, 0, 0)});
            relevance->updateTiers();
            TestEqual(TEXT("far beyond Far: Dormant"), relevance->getTier(body), E_SimulationTier::Dormant);
            TestTrue(TEXT("Dormant: a player's pose still ticks"), body->GetMesh()->IsComponentTickEnabled());
            TestEqual(TEXT("Dormant: at the Dormant row's interval"), body->GetMesh()->GetComponentTickInterval(), URelevanceSettings::getRow(rows, E_SimulationTier::Dormant).poseTickInterval);
            relevance->onTierChanged.Remove(handle);

            relevance->unregisterActor(body);
            TestFalse(TEXT("unregistered"), relevance->isRegistered(body));
            TestEqual(TEXT("an unregistered body reads Near"), relevance->getTier(body), E_SimulationTier::Near);
        });

        It("drop a destroyed actor on the next pass", [this](){
            if(relevance == nullptr){
                return;
            }
            relevance->setPlayerLocationsOverrideForTest({FVector::ZeroVector});
            ACharacter* body = world->SpawnActor<ACharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
            relevance->registerActor(body, E_RelevanceKind::Player);
            const int32 before = relevance->getRegisteredCount();
            body->Destroy();
            relevance->updateTiers();
            TestEqual(TEXT("one entry fewer"), relevance->getRegisteredCount(), before - 1);
        });
    });

    Describe("Corpses", [this](){
        It("register themselves on BeginPlay, slow their ragdoll bones with distance, and leave on EndPlay", [this](){
            if(relevance == nullptr){
                return;
            }
            UHarvestServices* services = UHarvestServices::get(world);
            UHarvestSubsystem* harvest = UHarvestSubsystem::get(world);
            TestNotNull(TEXT("Harvest exists"), harvest);
            if(services == nullptr || harvest == nullptr){
                return;
            }
            services->resetForTest();
            UDA_HarvestProfile* profile = NewObject<UDA_HarvestProfile>(GetTransientPackage());
            profile->archetypeTag = T_Harvest_Archetype_Animal_Deer;
            profile->despawnSeconds = 600.0f;
            services->registerProfile(profile);

            const TMap<E_SimulationTier, FS_TierSettings>& rows = URelevanceSettings::get()->corpseTierSettings;
            const float farLimit = limitOf(rows, E_SimulationTier::Far);
            relevance->setPlayerLocationsOverrideForTest({FVector(farLimit * 2.0f, 0, 0)});
            AActor* victim = world->SpawnActor<AActor>();
            UHarvestSourceComponent* source = NewObject<UHarvestSourceComponent>(victim);
            source->archetypeTag = T_Harvest_Archetype_Animal_Deer;
            source->RegisterComponent();
            AHarvestableCorpseActor* corpse = harvest->handleDeath(victim, nullptr);
            TestNotNull(TEXT("a corpse"), corpse);
            if(corpse == nullptr){
                return;
            }
            USkeletalMeshComponent* body = corpse->FindComponentByClass<USkeletalMeshComponent>();
            TestTrue(TEXT("the corpse registered itself"), relevance->isRegistered(corpse));
            TestEqual(TEXT("far from every player: Dormant"), relevance->getTier(corpse), E_SimulationTier::Dormant);
            TestTrue(TEXT("Dormant: the bones still sync (never off)"), body->IsComponentTickEnabled());
            TestEqual(TEXT("Dormant: at the Dormant interval"), body->GetComponentTickInterval(), URelevanceSettings::getRow(rows, E_SimulationTier::Dormant).poseTickInterval);
            TestFalse(TEXT("a corpse makes no footsteps"), URelevanceSubsystem::areFootstepsAllowed(corpse));

            relevance->setPlayerLocationsOverrideForTest({corpse->GetActorLocation() + FVector(100.0f, 0, 0)});
            relevance->updateTiers();
            TestEqual(TEXT("a player beside it: Near"), relevance->getTier(corpse), E_SimulationTier::Near);
            TestEqual(TEXT("Near: every frame"), body->GetComponentTickInterval(), 0.0f);

            corpse->Destroy();
            TestFalse(TEXT("EndPlay unregisters it"), relevance->isRegistered(corpse));
        });
    });
}

#endif

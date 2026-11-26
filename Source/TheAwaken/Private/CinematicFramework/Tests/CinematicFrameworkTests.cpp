// Run: Automation RunTests Awaken.Cinematic
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "CinematicFramework/CinematicSubsystem.h"
#include "CinematicFramework/DA_CinematicScene.h"
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "StructUtils/InstancedStruct.h"
#include "UObject/Package.h"
#if WITH_EDITOR
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagsManager.h"
#include "Misc/DataValidation.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCinematicSceneIdTest, "Awaken.Cinematic.SceneId", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCinematicSceneIdTest::RunTest(const FString& parameters){
    TestFalse(TEXT("an invalid tag has no asset id"), UDA_CinematicScene::makeAssetId(FGameplayTag()).IsValid());

    // Any registered tag shows the rule: the type is CinematicScene and the name is the tag string.
    const FGameplayTag tag = T_Cinematic_Source_Start.GetTag();
    const FPrimaryAssetId id = UDA_CinematicScene::makeAssetId(tag);
    TestTrue(TEXT("a valid tag gives a valid id"), id.IsValid());
    TestEqual(TEXT("asset type"), id.PrimaryAssetType.GetName().ToString(), FString(TEXT("CinematicScene")));
    TestEqual(TEXT("asset name is the tag string"), id.PrimaryAssetName.ToString(), tag.ToString());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCinematicSceneDataTest, "Awaken.Cinematic.SceneData", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCinematicSceneDataTest::RunTest(const FString& parameters){
#if WITH_EDITOR
    UDA_CinematicScene* scene = NewObject<UDA_CinematicScene>(GetTransientPackage());
    FDataValidationContext context;
    TestTrue(TEXT("an empty scene asset is invalid"), scene->IsDataValid(context) == EDataValidationResult::Invalid);

    // A tag outside Cinematic.Scene is invalid, whatever else is set.
    UDA_CinematicScene* wrongTag = NewObject<UDA_CinematicScene>(GetTransientPackage());
    wrongTag->sceneTag = T_Cinematic_Source_Start.GetTag();
    FDataValidationContext wrongContext;
    TestTrue(TEXT("a tag outside Cinematic.Scene is invalid"), wrongTag->IsDataValid(wrongContext) == EDataValidationResult::Invalid);
#endif
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCinematicEndRulesTest, "Awaken.Cinematic.EndRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCinematicEndRulesTest::RunTest(const FString& parameters){
    // Doc R17 section 6: only a client report or the safety limit counts as a finished scene.
    TestTrue(TEXT("a client report sets the flag"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::ClientReport));
    TestTrue(TEXT("the time limit sets the flag"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::TimeLimit));
    TestFalse(TEXT("a player who left does not"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::PlayerLeft));
    TestFalse(TEXT("a cleared world does not"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::WorldCleared));
    TestFalse(TEXT("a host stop does not"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::HostStopped));
    TestFalse(TEXT("a failed playback does not"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::PlaybackFailed));
    TestFalse(TEXT("a missing confirmation does not"), UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause::StartTimeout));

    // A scene of 10 s that is not skippable: a report is too early before 9 s (the tolerance is 1 s).
    TestTrue(TEXT("a report at once is too early"), UCinematicSubsystem::isEndReportTooEarly(false, 0.5, 10.0f));
    TestTrue(TEXT("a report at 8.9 s is too early"), UCinematicSubsystem::isEndReportTooEarly(false, 8.9, 10.0f));
    TestFalse(TEXT("a report at 9.5 s is accepted"), UCinematicSubsystem::isEndReportTooEarly(false, 9.5, 10.0f));
    TestFalse(TEXT("a report at 10.2 s is accepted"), UCinematicSubsystem::isEndReportTooEarly(false, 10.2, 10.0f));
    TestFalse(TEXT("a skippable scene is never too early"), UCinematicSubsystem::isEndReportTooEarly(true, 0.0, 10.0f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCinematicSaveRecordTest, "Awaken.Cinematic.SaveRecord", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCinematicSaveRecordTest::RunTest(const FString& parameters){
    const FS_CinematicSaveRecord fresh;
    TestFalse(TEXT("a missing flag reads as false, so the scene plays (Doc R17 section 6)"), fresh.openingSceneDone);
    TestEqual(TEXT("the save version"), fresh.version, 1);

    FS_CinematicSaveRecord done;
    done.openingSceneDone = true;
    const FInstancedStruct snapshot = FInstancedStruct::Make(done);
    const FS_CinematicSaveRecord* restored = snapshot.GetPtr<FS_CinematicSaveRecord>();
    TestNotNull(TEXT("the snapshot holds the record"), restored);
    if(restored != nullptr){
        TestTrue(TEXT("the flag survives the snapshot"), restored->openingSceneDone);
    }
    return true;
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCinematicHostRecordTest, "Awaken.Cinematic.HostRecord", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCinematicHostRecordCheck, FAutomationTestBase*, test);

bool FCinematicHostRecordCheck::Update(){
    UWorld* world = AutomationCommon::GetAnyGameWorld();
    UCinematicSubsystem* cinematic = world != nullptr ? world->GetSubsystem<UCinematicSubsystem>() : nullptr;
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    if(cinematic == nullptr || gameState == nullptr || gameState->PlayerArray.Num() == 0){
        return false;   // the world is not ready yet: this command runs again
    }
    // The last player: the host's own player offline, the client when the test runs as a listen server with a client (tier 3).
    APlayerState* player = gameState->PlayerArray.Last();
    const IAbilitySystemInterface* owner = Cast<IAbilitySystemInterface>(player);
    const UAbilitySystemComponent* abilitySystem = owner != nullptr ? owner->GetAbilitySystemComponent() : nullptr;
    const FGameplayTag sceneTag = UGameplayTagsManager::Get().RequestGameplayTag(TEXT("Cinematic.Scene.Test"), false);
    test->TestTrue(TEXT("the test scene tag exists (Step 10a)"), sceneTag.IsValid());
    test->TestNotNull(TEXT("the player has an Ability System Component"), abilitySystem);
    if(!sceneTag.IsValid() || abilitySystem == nullptr){
        return true;
    }

    const FGameplayTag source = T_Cinematic_Source_Volume.GetTag();
    const FS_CinematicResult first = cinematic->playScene(sceneTag, player, source);
    test->TestTrue(TEXT("the first start is accepted"), first.success);
    test->TestTrue(TEXT("the host holds a record"), cinematic->isPlayerInScene(player));
    test->TestTrue(TEXT("the player is protected while the record is open"), abilitySystem->HasMatchingGameplayTag(T_Player_State_Incapacitated));

    const FS_CinematicResult second = cinematic->playScene(sceneTag, player, source);
    test->TestFalse(TEXT("a second start is refused"), second.success);
    test->TestTrue(TEXT("the reason is AlreadyPlaying"), second.failReason == T_Cinematic_FailReason_AlreadyPlaying.GetTag());

    // Stopping the first scene starts the request the host kept for the second one (Doc R17 4).
    cinematic->stopScene(player);
    test->TestTrue(TEXT("the kept request starts when the first scene closes"), cinematic->isPlayerInScene(player));
    cinematic->stopScene(player);
    test->TestFalse(TEXT("the second stop closes the record"), cinematic->isPlayerInScene(player));
    test->TestFalse(TEXT("the protection tag is gone"), abilitySystem->HasMatchingGameplayTag(T_Player_State_Incapacitated));
    return true;
}

bool FCinematicHostRecordTest::RunTest(const FString& parameters){
    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Awaken/Maps/L_CinematicTest")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FCinematicHostRecordCheck(this));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
#endif

// Run: Automation RunTests Awaken.Audio
// Tier 1 tests need no world and no content assets. Tier 2 tests start Play In Editor on the open map, use the real
// audio subsystem and need an audio output device: without one they log a note and pass.
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

#include "AudioFramework/AudioListenerComponent.h"
#include "AudioFramework/AudioSubsystem.h"
#include "AudioFramework/AudioValidation.h"
#include "AudioFramework/DA_AmbienceBed.h"
#include "AudioFramework/DA_AudioMix.h"
#include "AudioFramework/DA_MusicRules.h"
#include "AudioFramework/DA_SoundDefinition.h"
#include "AudioFramework/DA_VoicePool.h"
#include "AudioFramework/MusicDirector.h"
#include "AudioFramework/01Structs/S_AudioFramework.h"
#include "AudioFramework/02Tags/T_AudioFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h"
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"

#include "AudioDevice.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameplayTagsManager.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_EDITOR
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#endif

// ---------------------------------------------------------------------------------------------------------------
// Tier 1
// ---------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioMixPriorityTest, "Awaken.Audio.Mix.Priority", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAudioMixPriorityTest::RunTest(const FString& parameters){
    TestTrue(TEXT("a higher priority wins whatever the start order"), UAudioSubsystem::outranks(10, 1, 5, 2));
    TestFalse(TEXT("a lower priority loses even when it started later"), UAudioSubsystem::outranks(5, 2, 10, 1));
    TestTrue(TEXT("on equal priority the later start wins"), UAudioSubsystem::outranks(5, 2, 5, 1));
    TestFalse(TEXT("on equal priority the earlier start loses"), UAudioSubsystem::outranks(5, 1, 5, 2));
    TestFalse(TEXT("nothing outranks itself"), UAudioSubsystem::outranks(5, 1, 5, 1));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioVoiceDropTest, "Awaken.Audio.Voice.Drop", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAudioVoiceDropTest::RunTest(const FString& parameters){
    auto candidate = [](E_VoicePriority priority, float distance, double startTime){
        FS_VoiceCandidate result;
        result.priority = priority;
        result.distance = distance;
        result.startTime = startTime;
        return result;
    };

    TestEqual(TEXT("an empty list drops nothing"), UAudioSubsystem::chooseVoiceToDrop(TArray<FS_VoiceCandidate>()), static_cast<int32>(INDEX_NONE));

    // The lowest class goes first; among equals the farthest.
    TArray<FS_VoiceCandidate> mixed = { candidate(E_VoicePriority::Dialogue, 100.0f, 1.0), candidate(E_VoicePriority::Combat, 500.0f, 2.0),
        candidate(E_VoicePriority::Ambient, 300.0f, 3.0), candidate(E_VoicePriority::Ambient, 200.0f, 4.0) };
    TestEqual(TEXT("the farthest of the lowest class is dropped"), UAudioSubsystem::chooseVoiceToDrop(mixed), 2);

    // Dialogue is never dropped for an ambient voice: the new ambient voice (last entry) is the one dropped.
    TArray<FS_VoiceCandidate> dialogue = { candidate(E_VoicePriority::Dialogue, 100.0f, 1.0), candidate(E_VoicePriority::Dialogue, 900.0f, 2.0),
        candidate(E_VoicePriority::Dialogue, 400.0f, 3.0), candidate(E_VoicePriority::Ambient, 50.0f, 4.0) };
    TestEqual(TEXT("the new ambient voice loses to three dialogue lines"), UAudioSubsystem::chooseVoiceToDrop(dialogue), 3);

    // Same class and the same distance: the oldest goes.
    TArray<FS_VoiceCandidate> equal = { candidate(E_VoicePriority::Combat, 100.0f, 5.0), candidate(E_VoicePriority::Combat, 100.0f, 2.0),
        candidate(E_VoicePriority::Combat, 100.0f, 9.0) };
    TestEqual(TEXT("the oldest of equals is dropped"), UAudioSubsystem::chooseVoiceToDrop(equal), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioMusicHysteresisTest, "Awaken.Audio.Music.Hysteresis", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAudioMusicHysteresisTest::RunTest(const FString& parameters){
    UDA_MusicRules* rules = NewObject<UDA_MusicRules>(GetTransientPackage());
    rules->tensionEnter = 0.3f;
    rules->tensionExit = 0.2f;
    rules->combatEnter = 0.7f;
    rules->combatExit = 0.5f;
    rules->minHoldSeconds.Add(E_MusicState::Combat, 5.0f);

    auto input = [](E_MusicState current, float danger, double seconds){
        FS_MusicInput result;
        result.isInWorld = true;
        result.current = current;
        result.danger = danger;
        result.secondsInCurrent = seconds;
        return result;
    };

    TestTrue(TEXT("Combat is entered at combatEnter"), FMusicDirectorLogic::decide(input(E_MusicState::Tension, 0.7f, 100.0), *rules) == E_MusicState::Combat);
    TestTrue(TEXT("just below combatEnter stays Tension"), FMusicDirectorLogic::decide(input(E_MusicState::Tension, 0.69f, 100.0), *rules) == E_MusicState::Tension);
    TestTrue(TEXT("Combat holds between exit and enter"), FMusicDirectorLogic::decide(input(E_MusicState::Combat, 0.6f, 100.0), *rules) == E_MusicState::Combat);
    TestTrue(TEXT("Combat is left below combatExit"), FMusicDirectorLogic::decide(input(E_MusicState::Combat, 0.4f, 100.0), *rules) == E_MusicState::Tension);
    TestTrue(TEXT("Tension holds between exit and enter"), FMusicDirectorLogic::decide(input(E_MusicState::Tension, 0.25f, 100.0), *rules) == E_MusicState::Tension);
    TestTrue(TEXT("Calm below tensionEnter"), FMusicDirectorLogic::decide(input(E_MusicState::Calm, 0.29f, 100.0), *rules) == E_MusicState::Calm);
    TestTrue(TEXT("Tension is entered at tensionEnter"), FMusicDirectorLogic::decide(input(E_MusicState::Calm, 0.3f, 100.0), *rules) == E_MusicState::Tension);

    TestTrue(TEXT("the hold keeps Combat for its minimum time"), FMusicDirectorLogic::decide(input(E_MusicState::Combat, 0.0f, 1.0), *rules) == E_MusicState::Combat);
    TestTrue(TEXT("after the hold Combat falls to Calm"), FMusicDirectorLogic::decide(input(E_MusicState::Combat, 0.0f, 6.0), *rules) == E_MusicState::Calm);

    FS_MusicInput scene = input(E_MusicState::Combat, 1.0f, 0.0);
    scene.isSceneActive = true;
    TestTrue(TEXT("a scene wins at once, inside a hold"), FMusicDirectorLogic::decide(scene, *rules) == E_MusicState::Scene);
    FS_MusicInput menu = input(E_MusicState::Combat, 1.0f, 0.0);
    menu.isInMenu = true;
    menu.isInWorld = false;
    TestTrue(TEXT("the menu wins at once"), FMusicDirectorLogic::decide(menu, *rules) == E_MusicState::Menu);

    FS_MusicInput silence = input(E_MusicState::None, 1.0f, 100.0);
    silence.isSilenceHeld = true;
    TestTrue(TEXT("None stays while silence is held"), FMusicDirectorLogic::decide(silence, *rules) == E_MusicState::None);
    silence.isSilenceHeld = false;
    TestTrue(TEXT("None is left once the hold flag is cleared"), FMusicDirectorLogic::decide(silence, *rules) != E_MusicState::None);

    FS_MusicInput gap = input(E_MusicState::Calm, 0.9f, 100.0);
    gap.isInWorld = false;
    TestTrue(TEXT("the gap between two worlds changes nothing"), FMusicDirectorLogic::decide(gap, *rules) == E_MusicState::Calm);

    FS_MusicInput location = input(E_MusicState::Calm, 0.0f, 100.0);
    location.isTensionLocation = true;
    TestTrue(TEXT("a tension location counts as Tension"), FMusicDirectorLogic::decide(location, *rules) == E_MusicState::Tension);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioDangerScoreTest, "Awaken.Audio.Danger.Score", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAudioDangerScoreTest::RunTest(const FString& parameters){
    auto sample = [](E_AudioDangerLevel level, float weight){
        FS_DangerSample result;
        result.level = level;
        result.weight = weight;
        return result;
    };
    TestEqual(TEXT("no enemies, no danger"), UAudioListenerComponent::computeDangerScore(TArray<FS_DangerSample>(), 4.0f, 0.5f), 0.0f);
    TestEqual(TEXT("an idle enemy adds nothing"), UAudioListenerComponent::computeDangerScore({ sample(E_AudioDangerLevel::Idle, 5.0f) }, 4.0f, 0.5f), 0.0f);
    TestEqual(TEXT("an aware enemy counts awareFactor of its weight"), UAudioListenerComponent::computeDangerScore({ sample(E_AudioDangerLevel::Aware, 2.0f) }, 4.0f, 0.5f), 0.25f);
    TestEqual(TEXT("fighting plus aware sums to the full score"), UAudioListenerComponent::computeDangerScore({ sample(E_AudioDangerLevel::Fighting, 3.0f), sample(E_AudioDangerLevel::Aware, 2.0f) }, 4.0f, 0.5f), 1.0f);
    TestEqual(TEXT("the score is clamped at 1"), UAudioListenerComponent::computeDangerScore({ sample(E_AudioDangerLevel::Fighting, 10.0f) }, 4.0f, 0.5f), 1.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioTagsRegisteredTest, "Awaken.Audio.Tags.Registered", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAudioTagsRegisteredTest::RunTest(const FString& parameters){
    const TArray<FNativeGameplayTag*> natives = {
        &T_Audio_Source_Combat, &T_Audio_Source_Building, &T_Audio_Source_Items, &T_Audio_Source_AI, &T_Audio_Source_Checkpoint,
        &T_Audio_Source_Weather, &T_Audio_Source_World, &T_Audio_Source_Voice, &T_Audio_Source_UI, &T_Audio_Source_Music, &T_Audio_Source_Ambience,
        &T_Audio_Mix_VoiceDuck, &T_Audio_Mix_Downed, &T_Audio_Mix_Underwater, &T_Audio_Mix_Sheltered, &T_Audio_Mix_Scene, &T_Audio_Mix_Pause, &T_Audio_Mix_Sleep,
        &T_Audio_Voice_Started, &T_Audio_Voice_Ended, &T_Audio_Music_StateChanged, &T_Audio_Music_Stinger_Unlock,
        &T_Audio_Surface_Ice, &T_Audio_Surface_ShallowWater, &T_Audio_Surface_Snow,
        &T_Audio_FailReason_UnregisteredSoundTag, &T_Audio_FailReason_SoundAssetUnresolved, &T_Audio_FailReason_VoiceLimitReached,
        &T_Audio_FailReason_ConcurrencyLimitReached, &T_Audio_FailReason_SpeakerBusy };
    for(const FNativeGameplayTag* native : natives){
        TestTrue(TEXT("a native tag resolves"), native->GetTag().IsValid());
    }

    const TArray<FGameplayTag>& sources = AudioTags::getSourceTags();
    TestEqual(TEXT("the eleven sources have no duplicates"), TSet<FGameplayTag>(sources).Num(), sources.Num());
    TestEqual(TEXT("there are eleven sources"), sources.Num(), 11);
    const TArray<FGameplayTag>& mixes = AudioTags::getMixTags();
    TestEqual(TEXT("the seven mixes have no duplicates"), TSet<FGameplayTag>(mixes).Num(), mixes.Num());
    TestEqual(TEXT("there are seven mixes"), mixes.Num(), 7);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioAssetIdsTest, "Awaken.Audio.Assets.Ids", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAudioAssetIdsTest::RunTest(const FString& parameters){
    const FGameplayTag tag = T_Audio_Source_Combat.GetTag();   // any valid tag: the id is built from the tag name

    UDA_SoundDefinition* sound = NewObject<UDA_SoundDefinition>(GetTransientPackage());
    sound->soundTag = tag;
    TestTrue(TEXT("sound definition: the id matches makeAssetId"), sound->GetPrimaryAssetId() == UDA_SoundDefinition::makeAssetId(tag));
    TestTrue(TEXT("sound definition: the type"), sound->GetPrimaryAssetId().PrimaryAssetType == UDA_SoundDefinition::getAssetType());

    UDA_VoicePool* pool = NewObject<UDA_VoicePool>(GetTransientPackage());
    pool->voiceTag = tag;
    TestTrue(TEXT("voice pool: the id matches makeAssetId"), pool->GetPrimaryAssetId() == UDA_VoicePool::makeAssetId(tag));

    UDA_AmbienceBed* bed = NewObject<UDA_AmbienceBed>(GetTransientPackage());
    bed->bedTag = tag;
    TestTrue(TEXT("ambience bed: the id matches makeAssetId"), bed->GetPrimaryAssetId() == UDA_AmbienceBed::makeAssetId(tag));

    UDA_AudioMix* mix = NewObject<UDA_AudioMix>(GetTransientPackage());
    mix->mixTag = tag;
    TestTrue(TEXT("audio mix: the id matches makeAssetId"), mix->GetPrimaryAssetId() == UDA_AudioMix::makeAssetId(tag));

    UDA_MusicRules* rules = NewObject<UDA_MusicRules>(GetTransientPackage());
    TestTrue(TEXT("music rules: the id is built from the asset name"), rules->GetPrimaryAssetId() == UDA_MusicRules::makeAssetId(rules->GetFName()));

    TestFalse(TEXT("an empty tag makes no id"), UDA_SoundDefinition::makeAssetId(FGameplayTag()).IsValid());
    TestTrue(TEXT("the five types are different"), UDA_SoundDefinition::getAssetType() != UDA_VoicePool::getAssetType()
        && UDA_AmbienceBed::getAssetType() != UDA_AudioMix::getAssetType() && UDA_MusicRules::getAssetType() != UDA_AudioMix::getAssetType());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioMappingValidateTest, "Awaken.Audio.Mapping.Validate", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace{
    UDataTable* makeMappingTable(const TArray<FS_AudioMappingRow>& rows){
        UDataTable* table = NewObject<UDataTable>(GetTransientPackage());
        table->RowStruct = FS_AudioMappingRow::StaticStruct();
        int32 number = 0;
        for(const FS_AudioMappingRow& row : rows){
            table->AddRow(FName(*FString::Printf(TEXT("Row%d"), number++)), row);
        }
        return table;
    }

    bool hasError(const TArray<FString>& errors, const TCHAR* phrase){
        for(const FString& error : errors){
            if(error.Contains(phrase)){
                return true;
            }
        }
        return false;
    }
}

bool FAudioMappingValidateTest::RunTest(const FString& parameters){
    const FGameplayTag testSound = FGameplayTag::RequestGameplayTag(TEXT("Audio.Sound.Test.Beep"), false);

    auto baseRow = [&](const FGameplayTag& channel){
        FS_AudioMappingRow row;
        row.sourceMessageTag = channel;
        row.payloadTag = T_Cosmetic_Event_Combat_Hit.GetTag();
        row.soundTag = testSound;
        row.sourceTag = T_Audio_Source_Combat.GetTag();
        return row;
    };

    {
        TArray<FString> errors, warnings;
        AudioValidation::validateMappingTable(makeMappingTable({ baseRow(T_Hotbar_Changed.GetTag()) }), errors, warnings);
        TestTrue(TEXT("a sound tag with no definition fails"), hasError(errors, TEXT("DA_SoundDefinition")) || hasError(errors, TEXT("soundTag")));
    }
    {
        const FGameplayTag serverOnly = FGameplayTag::RequestGameplayTag(TEXT("Combat.DamageApplied"), false);
        if(serverOnly.IsValid()){
            TArray<FString> errors, warnings;
            AudioValidation::validateMappingTable(makeMappingTable({ baseRow(serverOnly) }), errors, warnings);
            TestTrue(TEXT("a server-only channel fails"), hasError(errors, TEXT("server only")));
        }else{
            AddInfo(TEXT("Combat.DamageApplied is not defined in this project: that case was skipped"));
        }
    }
    {
        FS_AudioMappingRow row = baseRow(T_Cosmetic_Received.GetTag());
        row.payloadTag = FGameplayTag();
        TArray<FString> errors, warnings;
        AudioValidation::validateMappingTable(makeMappingTable({ row }), errors, warnings);
        TestTrue(TEXT("a Cosmetic.Received row with no event tag fails"), hasError(errors, TEXT("payloadTag")));
    }
    {
        TArray<FString> errors, warnings;
        AudioValidation::validateMappingTable(makeMappingTable({ baseRow(T_Hotbar_Changed.GetTag()), baseRow(T_Hotbar_Changed.GetTag()) }), errors, warnings);
        TestTrue(TEXT("two identical rows fail"), hasError(errors, TEXT("duplicates")));
    }
    {
        TArray<FString> errors, warnings;
        AudioValidation::validateMappingTable(makeMappingTable({ baseRow(T_Progression_UnlockGranted.GetTag()) }), errors, warnings);
        TestTrue(TEXT("a Progression.UnlockGranted row fails"), hasError(errors, TEXT("UnlockGranted")));
    }
    {
        TArray<FString> errors, warnings;
        AudioValidation::validateMappingTable(makeMappingTable({ baseRow(T_Audio_Source_Combat.GetTag()) }), errors, warnings);
        TestTrue(TEXT("a channel with no adapter fails"), hasError(errors, TEXT("no adapter")));
    }
    {
        FS_AudioMappingRow row = baseRow(T_Hotbar_Changed.GetTag());
        row.minValue = 5.0f;
        row.maxValue = 1.0f;
        TArray<FString> errors, warnings;
        AudioValidation::validateMappingTable(makeMappingTable({ row }), errors, warnings);
        TestTrue(TEXT("min above max fails"), hasError(errors, TEXT("minValue")));
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Tier 2: Play In Editor. Each test is a chain of latent commands; a step that returns false runs again next frame.
// ---------------------------------------------------------------------------------------------------------------

#if WITH_EDITOR
namespace{
    DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FAudioStepCommand, FAutomationTestBase*, test, TFunction<bool(FAutomationTestBase*)>, step);

    bool FAudioStepCommand::Update(){
        return step(test);
    }

    UAudioSubsystem* findAudio(){
        UWorld* world = AutomationCommon::GetAnyGameWorld();
        return world != nullptr ? UAudioSubsystem::get(world) : nullptr;
    }

    bool hasAudioOutput(){
        return GEngine != nullptr && GEngine->GetMainAudioDeviceRaw() != nullptr;
    }

    USoundMix* makeMix(USoundClass* soundClass, float volume){
        USoundMix* mix = NewObject<USoundMix>(GetTransientPackage());
        FSoundClassAdjuster adjuster;
        adjuster.SoundClassObject = soundClass;
        adjuster.VolumeAdjuster = volume;
        adjuster.PitchAdjuster = 1.0f;
        adjuster.bApplyToChildren = true;
        mix->SoundClassEffects.Add(adjuster);
        mix->FadeInTime = 0.01f;
        return mix;
    }

    float classVolume(USoundClass* soundClass, bool& isFound){
        FAudioDevice* device = GEngine != nullptr ? GEngine->GetMainAudioDeviceRaw() : nullptr;
        FSoundClassProperties* properties = device != nullptr ? device->GetSoundClassCurrentProperties(soundClass) : nullptr;
        isFound = properties != nullptr;
        return properties != nullptr ? properties->Volume : 0.0f;
    }

    struct FMixTestState{
        TStrongObjectPtr<USoundClass> soundClass;
        TStrongObjectPtr<USoundMix> low;
        TStrongObjectPtr<USoundMix> high;
        FS_SoundHandle lowHandle;
        FS_SoundHandle highHandle;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioMixEngineTest, "Awaken.Audio.Mix.Engine", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Verifies the three engine behaviours of Step 7: the highest priority wins (no product of two mixes), popping it
// brings the lower one back, and the stack survives pushes in either order.
bool FAudioMixEngineTest::RunTest(const FString& parameters){
    const TSharedRef<FMixTestState> state = MakeShared<FMixTestState>();
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FAudioStepCommand(this, [state](FAutomationTestBase* test){
        UAudioSubsystem* audio = findAudio();
        if(audio == nullptr){
            return false;
        }
        if(!hasAudioOutput()){
            test->AddInfo(TEXT("No audio output device: the mix test was skipped"));
            return true;
        }
        state->soundClass = TStrongObjectPtr<USoundClass>(NewObject<USoundClass>(GetTransientPackage()));
        state->low = TStrongObjectPtr<USoundMix>(makeMix(state->soundClass.Get(), 0.5f));
        state->high = TStrongObjectPtr<USoundMix>(makeMix(state->soundClass.Get(), 0.2f));
        // The low mix is pushed first, then the high one: the stack ranks them by priority, not by push order.
        state->lowHandle = audio->devPushMixObject(state->low.Get(), 1, TEXT("TestLow"));
        state->highHandle = audio->devPushMixObject(state->high.Get(), 5, TEXT("TestHigh"));
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
    ADD_LATENT_AUTOMATION_COMMAND(FAudioStepCommand(this, [state](FAutomationTestBase* test){
        UAudioSubsystem* audio = findAudio();
        if(audio == nullptr || !state->soundClass.IsValid()){
            return true;
        }
        bool isFound = false;
        const float volume = classVolume(state->soundClass.Get(), isFound);
        test->TestTrue(TEXT("the engine knows the sound class"), isFound);
        if(isFound){
            test->TestTrue(TEXT("the high mix wins alone (0.2), not the product of both (0.1)"), FMath::IsNearlyEqual(volume, 0.2f, 0.05f));
        }
        audio->popMix(state->highHandle);
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
    ADD_LATENT_AUTOMATION_COMMAND(FAudioStepCommand(this, [state](FAutomationTestBase* test){
        UAudioSubsystem* audio = findAudio();
        if(audio == nullptr || !state->soundClass.IsValid()){
            return true;
        }
        bool isFound = false;
        const float volume = classVolume(state->soundClass.Get(), isFound);
        if(isFound){
            test->TestTrue(TEXT("after popping the high mix the low one is back (0.5)"), FMath::IsNearlyEqual(volume, 0.5f, 0.05f));
        }
        audio->popMix(state->lowHandle);
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioSettingsVolumesTest, "Awaken.Audio.Settings.Volumes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// The mechanism of applyUserVolumes: a class override of 0 in the user-volume mix silences the class. The full path from the
// slider to the class is a manual check (Step 14, item 1), because it needs the project's tuning asset and the saved settings.
bool FAudioSettingsVolumesTest::RunTest(const FString& parameters){
    const TSharedRef<FMixTestState> state = MakeShared<FMixTestState>();
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FAudioStepCommand(this, [state](FAutomationTestBase* test){
        UAudioSubsystem* audio = findAudio();
        if(audio == nullptr){
            return false;
        }
        if(!hasAudioOutput()){
            test->AddInfo(TEXT("No audio output device: the volume test was skipped"));
            return true;
        }
        state->soundClass = TStrongObjectPtr<USoundClass>(NewObject<USoundClass>(GetTransientPackage()));
        state->low = TStrongObjectPtr<USoundMix>(NewObject<USoundMix>(GetTransientPackage()));   // empty at rest, like SM_UserVolumes
        audio->devSetUserVolume(state->low.Get(), state->soundClass.Get(), 0.0f);
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
    ADD_LATENT_AUTOMATION_COMMAND(FAudioStepCommand(this, [state](FAutomationTestBase* test){
        if(!state->soundClass.IsValid()){
            return true;
        }
        bool isFound = false;
        const float volume = classVolume(state->soundClass.Get(), isFound);
        test->TestTrue(TEXT("the engine knows the sound class"), isFound);
        if(isFound){
            test->TestTrue(TEXT("a stored volume of 0 gives class volume 0"), FMath::IsNearlyEqual(volume, 0.0f, 0.01f));
        }
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioMessageAdaptersTest, "Awaken.Audio.Messages.Adapters", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAudioMessageAdaptersTest::RunTest(const FString& parameters){
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FAudioStepCommand(this, [](FAutomationTestBase* test){
        UAudioSubsystem* audio = findAudio();
        UGameplayMessageSubsystem* messages = audio != nullptr ? audio->getMessages() : nullptr;
        if(audio == nullptr || messages == nullptr){
            return false;
        }
        // One mapped row. The sound tag is only a stand-in: the request is counted before the sound is resolved.
        FS_AudioMappingRow row;
        row.sourceMessageTag = T_Cosmetic_Received.GetTag();
        row.payloadTag = T_Cosmetic_Event_Combat_Hit.GetTag();
        row.soundTag = T_Audio_Source_Combat.GetTag();
        row.sourceTag = T_Audio_Source_Combat.GetTag();
        UDataTable* table = NewObject<UDataTable>(GetTransientPackage());
        table->RowStruct = FS_AudioMappingRow::StaticStruct();
        table->AddRow(TEXT("TestRow"), row);
        audio->devSetMappingTable(table);

        const int32 before = audio->devGetRequestCount();
        FS_CosmeticEvent event;
        event.eventTag = T_Cosmetic_Event_Combat_Hit.GetTag();
        messages->BroadcastMessage(T_Cosmetic_Received.GetTag(), event);
        test->TestEqual(TEXT("a mapped cosmetic event requests exactly one sound"), audio->devGetRequestCount() - before, 1);

        FS_CosmeticEvent other;
        other.eventTag = T_Cosmetic_Event_Combat_ArmorBroken.GetTag();
        messages->BroadcastMessage(T_Cosmetic_Received.GetTag(), other);
        test->TestEqual(TEXT("an unmapped event requests none"), audio->devGetRequestCount() - before, 1);

        // Combat.WeaponBroke has no listener in Audio: the cosmetic event already reaches the owner.
        const FGameplayTag weaponBroke = FGameplayTag::RequestGameplayTag(TEXT("Combat.WeaponBroke"), false);
        if(weaponBroke.IsValid()){
            messages->BroadcastMessage(weaponBroke, FS_CosmeticEvent());
            test->TestEqual(TEXT("a WeaponBroke message requests none"), audio->devGetRequestCount() - before, 1);
        }

        // A hotbar change of a player who is not local is not heard here.
        messages->BroadcastMessage(T_Hotbar_Changed.GetTag(), FS_HotbarChangedMessage());
        test->TestEqual(TEXT("a hotbar change with no local player requests none"), audio->devGetRequestCount() - before, 1);
        audio->devSetMappingTable(nullptr);
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAudioWorldReleaseTest, "Awaken.Audio.World.Release", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAudioWorldReleaseTest::RunTest(const FString& parameters){
    const TSharedRef<FMixTestState> state = MakeShared<FMixTestState>();
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FAudioStepCommand(this, [state](FAutomationTestBase* test){
        UAudioSubsystem* audio = findAudio();
        UGameplayMessageSubsystem* messages = audio != nullptr ? audio->getMessages() : nullptr;
        if(audio == nullptr || messages == nullptr){
            return false;
        }
        state->soundClass = TStrongObjectPtr<USoundClass>(NewObject<USoundClass>(GetTransientPackage()));
        state->low = TStrongObjectPtr<USoundMix>(makeMix(state->soundClass.Get(), 0.5f));
        audio->devPushMixObject(state->low.Get(), 1, TEXT("TestWorld"));
        TArray<FS_MixInfo> mixes;
        audio->getMixInfo(mixes);
        test->TestTrue(TEXT("a mix is on the stack before the simulated world change"), mixes.Num() > 0);

        messages->BroadcastMessage(T_GameFlow_LoadStarted.GetTag(), FS_GameFlowLoadStartedMessage());
        audio->getMixInfo(mixes);
        test->TestEqual(TEXT("the mix stack is empty after GameFlow.LoadStarted"), mixes.Num(), 0);
        test->TestEqual(TEXT("no thunder is pending"), audio->getPendingThunderCount(), 0);
        test->TestTrue(TEXT("world sounds are held while the cover is up"), audio->isCoverBlocking(T_Audio_Source_World.GetTag()));

        messages->BroadcastMessage(T_Loading_Finished.GetTag(), FS_LoadingMessage());
        test->TestFalse(TEXT("Loading.Finished opens the gate again"), audio->isCoverBlocking(T_Audio_Source_World.GetTag()));

        // Put the music state of the running editor session back.
        messages->BroadcastMessage(T_GameFlow_ReadyForGameplay.GetTag(), FS_GameFlowEmptyMessage());
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
#endif

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "UIHUDSettingsFramework/AwakenUISettings.h"
#include "UIHUDSettingsFramework/DA_UIConfig.h"
#include "UIHUDSettingsFramework/DA_HUDElement.h"
#include "UIHUDSettingsFramework/HUDMinimapController.h"
#include "UIHUDSettingsFramework/00Enums/E_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"

// Tier 1 tests of the UI framework (Doc B22 3.7): pure rules, no widgets and no world.

// ---------------------------------------------------------------------------
// Awaken.UI.InputModePriority
// Loading beats Scene beats Chat beats Dialogue beats an input overlay beats the top screen beats Build
// beats Gameplay; chat inside a dialogue gives Menu.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenUIInputModePriorityTest, "Awaken.UI.InputModePriority", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenUIInputModePriorityTest::RunTest(const FString& parameters){
    // A reference written a different way from the manager: a list of (flag, result) pairs, first set flag wins.
    const E_UIInputMode topMode = E_UIInputMode::Screen;
    int32 checked = 0;
    for(int32 bits = 0; bits < 128; bits++){
        const bool loading = (bits & 1) != 0;
        const bool scene = (bits & 2) != 0;
        const bool chat = (bits & 4) != 0;
        const bool dialogue = (bits & 8) != 0;
        const bool overlay = (bits & 16) != 0;
        const bool hasTop = (bits & 32) != 0;
        const bool build = (bits & 64) != 0;

        E_UIInputMode expected = E_UIInputMode::Gameplay;
        if(loading){
            expected = E_UIInputMode::Loading;
        }else if(scene){
            expected = E_UIInputMode::Scene;
        }else if(chat){
            expected = E_UIInputMode::Menu;
        }else if(dialogue){
            expected = E_UIInputMode::Dialogue;
        }else if(overlay){
            expected = E_UIInputMode::Screen;
        }else if(hasTop){
            expected = topMode;
        }else if(build){
            expected = E_UIInputMode::Build;
        }

        const E_UIInputMode actual = ULocalUIManager::pickInputMode(loading, scene, chat, dialogue, overlay, hasTop, topMode, build);
        if(actual != expected){
            AddError(FString::Printf(TEXT("flags %d: expected mode %d, got %d"), bits, static_cast<int32>(expected), static_cast<int32>(actual)));
        }
        checked++;
    }
    TestEqual(TEXT("every flag combination was checked"), checked, 128);

    // The named cases of the table.
    TestEqual(TEXT("chat inside a dialogue gives Menu"),
        ULocalUIManager::pickInputMode(false, false, true, true, false, false, E_UIInputMode::Screen, false), E_UIInputMode::Menu);
    TestEqual(TEXT("nothing set gives Gameplay"),
        ULocalUIManager::pickInputMode(false, false, false, false, false, false, E_UIInputMode::Screen, false), E_UIInputMode::Gameplay);
    TestEqual(TEXT("the top screen's own mode is used"),
        ULocalUIManager::pickInputMode(false, false, false, false, false, true, E_UIInputMode::Menu, false), E_UIInputMode::Menu);
    TestEqual(TEXT("an open screen beats Build"),
        ULocalUIManager::pickInputMode(false, false, false, false, false, true, E_UIInputMode::Screen, true), E_UIInputMode::Screen);
    return true;
}

// ---------------------------------------------------------------------------
// Awaken.UI.NoticeQueue
// Order is failures first; equal kind and key merge into one line with a count; pickNoticeToDrop never picks a
// failed save; a full queue of failed saves keeps all of them.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenUINoticeQueueTest, "Awaken.UI.NoticeQueue", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenUINoticeQueueTest::RunTest(const FString& parameters){
    TMap<E_UINoticeKind, int32> order;
    order.Add(E_UINoticeKind::SaveFailed, 0);
    order.Add(E_UINoticeKind::Refusal, 1);
    order.Add(E_UINoticeKind::WorldOlderThanCharacter, 2);
    order.Add(E_UINoticeKind::ItemDidNotFit, 3);
    order.Add(E_UINoticeKind::Unlocked, 4);
    order.Add(E_UINoticeKind::SaveSucceeded, 5);

    // pickNoticeToDrop: the highest order number goes; a failed save never does.
    {
        TArray<E_UINoticeKind> waiting;
        waiting.Add(E_UINoticeKind::SaveFailed);
        waiting.Add(E_UINoticeKind::Refusal);
        waiting.Add(E_UINoticeKind::SaveSucceeded);
        waiting.Add(E_UINoticeKind::Unlocked);
        TestEqual(TEXT("the save-succeeded line is dropped first"), ULocalUIManager::pickNoticeToDrop(waiting, order), 2);
    }
    {
        TArray<E_UINoticeKind> waiting;
        waiting.Add(E_UINoticeKind::SaveFailed);
        waiting.Add(E_UINoticeKind::Refusal);
        TestEqual(TEXT("with only a refusal and a failed save, the refusal is dropped"), ULocalUIManager::pickNoticeToDrop(waiting, order), 1);
    }
    {
        TArray<E_UINoticeKind> waiting;
        for(int32 index = 0; index < 8; index++){
            waiting.Add(E_UINoticeKind::SaveFailed);
        }
        TestEqual(TEXT("a full queue of failed saves drops nothing"), ULocalUIManager::pickNoticeToDrop(waiting, order), -1);
    }
    {
        TArray<E_UINoticeKind> waiting;
        TestEqual(TEXT("an empty queue drops nothing"), ULocalUIManager::pickNoticeToDrop(waiting, order), -1);
    }

    // The queue itself. SIM-UI-002: ULocalUIManager is ClassWithin=LocalPlayer, so it is created inside a bare local player (which is
    // ClassWithin=Engine). The queue needs nothing else from it.
    ULocalPlayer* localPlayer = GEngine != nullptr ? NewObject<ULocalPlayer>(GEngine) : nullptr;
    ULocalUIManager* manager = localPlayer != nullptr ? NewObject<ULocalUIManager>(localPlayer) : nullptr;
    if(manager == nullptr){
        AddError(TEXT("could not create a ULocalUIManager"));
        return false;
    }

    const UAwakenUISettings* uiSettings = GetDefault<UAwakenUISettings>();
    const UDA_UIConfig* config = (uiSettings != nullptr) ? uiSettings->config.LoadSynchronous() : nullptr;
    const int32 limit = (config != nullptr) ? config->noticeQueueLength : 8;

    // The first request shows at once (it is not in the waiting list).
    FS_UINoticeRequest first;
    first.kind = E_UINoticeKind::SaveSucceeded;
    first.textKey = FName("Test.First");
    manager->queueNotice(first);
    TestEqual(TEXT("the first notice shows at once and nothing waits"), manager->getWaitingNoticeKinds().Num(), 0);

    // Order: a later failure goes in front of an earlier unlock.
    FS_UINoticeRequest unlocked;
    unlocked.kind = E_UINoticeKind::Unlocked;
    unlocked.textKey = FName("Test.Unlocked");
    manager->queueNotice(unlocked);

    FS_UINoticeRequest failed;
    failed.kind = E_UINoticeKind::SaveFailed;
    failed.textKey = FName("Test.Failed");
    manager->queueNotice(failed);

    TArray<E_UINoticeKind> waiting = manager->getWaitingNoticeKinds();
    if(waiting.Num() == 2){
        TestEqual(TEXT("the failed save is first in the waiting list"), waiting[0], E_UINoticeKind::SaveFailed);
        TestEqual(TEXT("the unlock is second"), waiting[1], E_UINoticeKind::Unlocked);
    }else{
        AddError(FString::Printf(TEXT("expected 2 waiting notices, got %d"), waiting.Num()));
    }

    // Merge: the same kind and key waiting twice is one line.
    manager->queueNotice(unlocked);
    TestEqual(TEXT("an equal kind and key merges into the waiting line"), manager->getWaitingNoticeKinds().Num(), 2);

    // Overflow: many different lines never grow the list past the limit, and the failed save stays.
    for(int32 index = 0; index < limit + 6; index++){
        FS_UINoticeRequest flood;
        flood.kind = E_UINoticeKind::Unlocked;
        flood.textKey = FName(*FString::Printf(TEXT("Test.Flood%d"), index));
        manager->queueNotice(flood);
    }
    waiting = manager->getWaitingNoticeKinds();
    TestTrue(TEXT("the waiting list never passes the limit"), waiting.Num() <= limit);
    TestTrue(TEXT("the failed save is still waiting after the overflow"), waiting.Contains(E_UINoticeKind::SaveFailed));
    if(waiting.Num() > 0){
        TestEqual(TEXT("the failed save is still first"), waiting[0], E_UINoticeKind::SaveFailed);
    }

    manager->Deinitialize();
    return true;
}


// ---------------------------------------------------------------------------
// Awaken.UI.HUDWarningState
// The warning state of a HUD element (Step 7.7, D-74): a fraction warns at or below its limit, a tier warns
// at its limit or worse, and an asset left at the defaults never warns (older assets keep their look).

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenUIHUDWarningStateTest, "Awaken.UI.HUDWarningState", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenUIHUDWarningStateTest::RunTest(const FString& Parameters){
    UDA_HUDElement* element = NewObject<UDA_HUDElement>(GetTransientPackage());

    // Defaults: never warns.
    TestFalse(TEXT("default fraction never warns, even at zero"), element->warnsAtFraction(0.0f, 100.0f));
    TestFalse(TEXT("default tier never warns, even at a high tier"), element->warnsAtTier(10));

    // Fractions (health, stamina, armor wear).
    element->warningFraction = 0.25f;
    TestFalse(TEXT("above the limit does not warn"), element->warnsAtFraction(26.0f, 100.0f));
    TestTrue(TEXT("at the limit warns"), element->warnsAtFraction(25.0f, 100.0f));
    TestTrue(TEXT("below the limit warns"), element->warnsAtFraction(10.0f, 100.0f));
    TestTrue(TEXT("empty warns"), element->warnsAtFraction(0.0f, 100.0f));
    TestFalse(TEXT("a zero maximum never warns (no divide by zero)"), element->warnsAtFraction(0.0f, 0.0f));
    TestTrue(TEXT("armor wear is passed as a fraction over 1"), element->warnsAtFraction(0.2f, 1.0f));
    TestFalse(TEXT("full armor wear does not warn"), element->warnsAtFraction(1.0f, 1.0f));

    // Tiers (hunger, thirst).
    element->warningTier = 2;
    TestFalse(TEXT("a better tier does not warn"), element->warnsAtTier(1));
    TestTrue(TEXT("the limit tier warns"), element->warnsAtTier(2));
    TestTrue(TEXT("a worse tier warns"), element->warnsAtTier(3));
    element->warningTier = 0;
    TestTrue(TEXT("a zero tier limit warns from the first tier"), element->warnsAtTier(0));
    return true;
}

// ---------------------------------------------------------------------------
// Awaken.UI.MinimapMarker
// Where a friend's ring is drawn (Step 7.13): north is up, a friend inside the range sits where he is, a friend out of range
// (or inside the rim band) is pinned to the rim in his direction.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenUIMinimapMarkerTest, "Awaken.UI.MinimapMarker", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenUIMinimapMarkerTest::RunTest(const FString& Parameters){
    const float range = 15000.0f;   // 150 m
    const float canvas = 140.0f;
    const float rim = 0.943f;
    bool pinned = false;
    bool outOfRange = false;

    // On top of the player: the centre.
    FVector2D p = UHUDMinimapController::computeMarkerPosition(FVector2D(0.0, 0.0), 0.0f, range, canvas, rim, pinned, outOfRange);
    TestTrue(TEXT("at the player: x is the centre"), FMath::IsNearlyEqual(p.X, 70.0, 0.01));
    TestTrue(TEXT("at the player: y is the centre"), FMath::IsNearlyEqual(p.Y, 70.0, 0.01));
    TestFalse(TEXT("at the player: not pinned"), pinned);

    // 75 m north (world +X) is half way up.
    p = UHUDMinimapController::computeMarkerPosition(FVector2D(7500.0, 0.0), 0.0f, range, canvas, rim, pinned, outOfRange);
    TestTrue(TEXT("north is up"), FMath::IsNearlyEqual(p.Y, 35.0, 0.01) && FMath::IsNearlyEqual(p.X, 70.0, 0.01));
    TestFalse(TEXT("half way is not pinned"), pinned);
    TestFalse(TEXT("half way is in range"), outOfRange);

    // 75 m east (world +Y) is half way to the right.
    p = UHUDMinimapController::computeMarkerPosition(FVector2D(0.0, 7500.0), 0.0f, range, canvas, rim, pinned, outOfRange);
    TestTrue(TEXT("east is right"), FMath::IsNearlyEqual(p.X, 105.0, 0.01) && FMath::IsNearlyEqual(p.Y, 70.0, 0.01));

    // 400 m west is out of range: pinned at the rim (66 of 70), to the left.
    p = UHUDMinimapController::computeMarkerPosition(FVector2D(0.0, -40000.0), 0.0f, range, canvas, rim, pinned, outOfRange);
    TestTrue(TEXT("far friend is pinned"), pinned);
    TestTrue(TEXT("far friend is out of range"), outOfRange);
    TestTrue(TEXT("far west friend sits on the left rim"), FMath::IsNearlyEqual(p.X, 70.0 - 70.0 * rim, 0.01) && FMath::IsNearlyEqual(p.Y, 70.0, 0.01));

    // 148 m: inside the range but inside the rim band, so pinned yet not out of range.
    p = UHUDMinimapController::computeMarkerPosition(FVector2D(14800.0, 0.0), 0.0f, range, canvas, rim, pinned, outOfRange);
    TestTrue(TEXT("rim band is pinned"), pinned);
    TestFalse(TEXT("rim band is still in range"), outOfRange);

    // A different north yaw turns the picture: with north at yaw 90 (world +Y), a friend to the world +Y is up.
    p = UHUDMinimapController::computeMarkerPosition(FVector2D(0.0, 7500.0), 90.0f, range, canvas, rim, pinned, outOfRange);
    TestTrue(TEXT("north yaw 90: world +Y is up"), FMath::IsNearlyEqual(p.Y, 35.0, 0.05) && FMath::IsNearlyEqual(p.X, 70.0, 0.05));
    return true;
}

// ---------------------------------------------------------------------------
// Awaken.UI.TabletRules
// The pure rules of the field tablet (B17 v5, Step 5.5, 5.6, 9.1): a Downed, Restrained, Arriving or dead player may use only the
// Settings page; only the Settings page pauses; a page key lowers its own page, switches to another, and does nothing when the
// tablet is not on top or the chat is open. The page keys in a running game are tested by hand (Awaken.UI.TabletPages, B22).
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenUITabletRulesTest, "Awaken.UI.TabletRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenUITabletRulesTest::RunTest(const FString& Parameters){
    const E_TabletPage pages[] = { E_TabletPage::Blueprints, E_TabletPage::Map, E_TabletPage::Settings };

    // Incapacitated: only Settings. Healthy: every page.
    for(int32 index = 0; index < 3; index++){
        TestTrue(TEXT("a healthy player may use every page"), ULocalUIManager::isTabletPageAllowed(pages[index], false));
        TestEqual(TEXT("an incapacitated player may use only Settings"), ULocalUIManager::isTabletPageAllowed(pages[index], true), pages[index] == E_TabletPage::Settings);
    }

    // Pause: only an open tablet on Settings.
    for(int32 index = 0; index < 3; index++){
        TestFalse(TEXT("a closed tablet never pauses"), ULocalUIManager::isPausePage(false, pages[index]));
        TestEqual(TEXT("an open tablet pauses only on Settings"), ULocalUIManager::isPausePage(true, pages[index]), pages[index] == E_TabletPage::Settings);
    }

    // Keys. Closed: any page key opens. Open and on top: the shown page's key lowers, another page's key switches.
    for(int32 shown = 0; shown < 3; shown++){
        for(int32 pressed = 0; pressed < 3; pressed++){
            TestEqual(TEXT("closed: a page key opens"), ULocalUIManager::pickTabletKeyAction(false, pages[shown], pages[pressed], false, false), E_TabletKeyAction::OpenOrSwitch);
            const E_TabletKeyAction expected = (shown == pressed) ? E_TabletKeyAction::Lower : E_TabletKeyAction::OpenOrSwitch;
            TestEqual(TEXT("open on top: same page lowers, another page switches"), ULocalUIManager::pickTabletKeyAction(true, pages[shown], pages[pressed], true, false), expected);
            TestEqual(TEXT("open but not on top: the key does nothing"), ULocalUIManager::pickTabletKeyAction(true, pages[shown], pages[pressed], false, false), E_TabletKeyAction::Ignore);
            TestEqual(TEXT("chat open: the key does nothing, open or closed"), ULocalUIManager::pickTabletKeyAction(false, pages[shown], pages[pressed], false, true), E_TabletKeyAction::Ignore);
            TestEqual(TEXT("chat open: the key does nothing on top"), ULocalUIManager::pickTabletKeyAction(true, pages[shown], pages[pressed], true, true), E_TabletKeyAction::Ignore);
        }
    }
    return true;
}

#endif

// FIX-9: the fan-out router hands a message only to the entries waiting for its key.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GameFrameworkClassTable/MessageFanOutSubsystem.h"
#include "GameFrameworkClassTable/Tests/FanOutTestListener.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMessageFanOutVictimOnly, "Awaken.Framework.FanOut.VictimOnly", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMessageFanOutVictimOnly::RunTest(const FString& parameters){
    FInventoryTestFixture::expectForeignStartupErrors(*this);
    FInventoryTestFixture fixture;
    UWorld* world = fixture.world();
    UMessageFanOutSubsystem* fanOut = UMessageFanOutSubsystem::get(world);
    if(fanOut == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        AddError(TEXT("no fan-out router or no message router in the fixture world"));
        return false;
    }
    AActor* victimA = world->SpawnActor<AActor>();
    AActor* victimB = world->SpawnActor<AActor>();
    UFanOutTestListener* listenerA = NewObject<UFanOutTestListener>();
    UFanOutTestListener* listenerB = NewObject<UFanOutTestListener>();
    auto byVictim = [](const FS_DamageEvent& damage){ return FS_FanOutKey::ofObject(damage.victim); };
    const FGameplayTag channel = T_Combat_DamageApplied.GetTag();
    FAwakenFanOutHandle handleA = fanOut->listen<FS_DamageEvent>(channel, FS_FanOutKey::ofObject(victimA), listenerA, &UFanOutTestListener::onDamage, byVictim);
    FAwakenFanOutHandle handleB = fanOut->listen<FS_DamageEvent>(channel, FS_FanOutKey::ofObject(victimB), listenerB, &UFanOutTestListener::onDamage, byVictim);
    TestEqual(TEXT("two entries on the channel"), fanOut->countEntries(channel), 2);

    FS_DamageEvent hit;
    hit.victim = victimA;
    hit.amount = 5.0f;
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, hit);
    TestEqual(TEXT("the victim's listener ran once"), listenerA->calls, 1);
    TestEqual(TEXT("the other character's listener did not run"), listenerB->calls, 0);
    TestTrue(TEXT("with the right payload"), listenerA->lastVictim.Get() == victimA);

    FS_DamageEvent nobody;
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, nobody);
    TestEqual(TEXT("a message with no victim reaches nobody"), listenerA->calls + listenerB->calls, 1);

    handleA.Unregister();
    TestFalse(TEXT("the handle is cleared"), handleA.IsValid());
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, hit);
    TestEqual(TEXT("an unregistered entry gets nothing"), listenerA->calls, 1);
    TestEqual(TEXT("one entry left"), fanOut->countEntries(channel), 1);
    handleB.Unregister();
    return true;
}

#endif

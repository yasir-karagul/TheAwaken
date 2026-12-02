#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "ItemTransportFramework/TransportMath.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransportMathDirectionTest, "Awaken.Transport.Math.Direction", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FTransportMathDirectionTest::RunTest(const FString& Parameters){
    // 3.6: the designer's example (35 m and 30 m) runs both ways; exactly the margin too (inclusive, S4-F35); 1 cm more does not.
    TestTrue(TEXT("35 m and 30 m run both ways"), FTransportMath::runsBothWays(FVector(0.0f, 0.0f, 3500.0f), FVector(1000.0f, 0.0f, 3000.0f), false, 1000.0f));
    TestTrue(TEXT("exactly the margin runs both ways"), FTransportMath::runsBothWays(FVector(0.0f, 0.0f, 1000.0f), FVector(1000.0f, 0.0f, 0.0f), false, 1000.0f));
    TestFalse(TEXT("1 cm over the margin is one way"), FTransportMath::runsBothWays(FVector(0.0f, 0.0f, 1001.0f), FVector(1000.0f, 0.0f, 0.0f), false, 1000.0f));
    TestTrue(TEXT("an advanced line runs both ways at any height"), FTransportMath::runsBothWays(FVector(0.0f, 0.0f, 5000.0f), FVector(1000.0f, 0.0f, 0.0f), true, 1000.0f));
    TestTrue(TEXT("the lower end"), FTransportMath::getLowerEnd(FVector(0.0f, 0.0f, 1500.0f), FVector(1000.0f, 0.0f, 0.0f)) == E_LineEnd::B);
    TestTrue(TEXT("one way: leaves the higher end"), FTransportMath::canLeaveFrom(E_LineEnd::A, false, E_LineEnd::B));
    TestFalse(TEXT("one way: never leaves the lower end"), FTransportMath::canLeaveFrom(E_LineEnd::B, false, E_LineEnd::B));
    TestTrue(TEXT("a free line allows either way"), FTransportMath::directionAllows(E_LineDirection::Free, E_LineDirection::BToA));
    TestTrue(TEXT("a locked line allows its own way"), FTransportMath::directionAllows(E_LineDirection::AToB, E_LineDirection::AToB));
    TestFalse(TEXT("a locked line refuses the other way (S4-F14)"), FTransportMath::directionAllows(E_LineDirection::AToB, E_LineDirection::BToA));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransportMathDestinationTest, "Awaken.Transport.Math.Destination", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FTransportMathDestinationTest::RunTest(const FString& Parameters){
    const float length = 4000.0f;
    const float zone = 300.0f;
    // One-way: always the lower end, from anywhere (A97, the 40 m rope example).
    TestTrue(TEXT("one way, middle -> lower end"), FTransportMath::getDestinationFrom(0.5f, length, false, E_LineEnd::B, zone) == E_LineEnd::B);
    TestTrue(TEXT("one way, near the lower end -> lower end"), FTransportMath::getDestinationFrom(0.95f, length, false, E_LineEnd::A, zone) == E_LineEnd::A);
    // Both ways: the closer end (A109), A on an exact tie.
    TestTrue(TEXT("both ways, 30 percent -> A"), FTransportMath::getDestinationFrom(0.3f, length, true, E_LineEnd::B, zone) == E_LineEnd::A);
    TestTrue(TEXT("both ways, 70 percent -> B"), FTransportMath::getDestinationFrom(0.7f, length, true, E_LineEnd::B, zone) == E_LineEnd::B);
    TestTrue(TEXT("both ways, exact tie -> A"), FTransportMath::getDestinationFrom(0.5f, length, true, E_LineEnd::B, zone) == E_LineEnd::A);
    // TD13: at an end, the far end.
    TestTrue(TEXT("both ways, standing at A -> B"), FTransportMath::getDestinationFrom(0.02f, length, true, E_LineEnd::B, zone) == E_LineEnd::B);
    TestTrue(TEXT("both ways, standing at B -> A"), FTransportMath::getDestinationFrom(0.99f, length, true, E_LineEnd::B, zone) == E_LineEnd::A);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransportMathTravelTest, "Awaken.Transport.Math.Travel", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FTransportMathTravelTest::RunTest(const FString& Parameters){
    // A100: from the middle, half the time.
    TestEqual(TEXT("half the line, half the time"), FTransportMath::travelDuration(10.0f, 0.5f, 1.0f), 5.0f);
    TestEqual(TEXT("the whole line, the whole time"), FTransportMath::travelDuration(10.0f, 1.0f, 0.0f), 10.0f);
    // 3.3: position from start time and duration only.
    TestEqual(TEXT("not started"), FTransportMath::fractionAt(100.0, 100.0, 10.0f, 0.0f, 1.0f), 0.0f);
    TestEqual(TEXT("halfway in time"), FTransportMath::fractionAt(105.0, 100.0, 10.0f, 0.0f, 1.0f), 0.5f);
    TestEqual(TEXT("clamped after arrival"), FTransportMath::fractionAt(130.0, 100.0, 10.0f, 1.0f, 0.0f), 0.0f);
    TestEqual(TEXT("a partway start"), FTransportMath::fractionAt(102.5, 100.0, 5.0f, 0.5f, 1.0f), 0.75f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransportMathGeometryTest, "Awaken.Transport.Math.Geometry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FTransportMathGeometryTest::RunTest(const FString& Parameters){
    const FVector a(0.0f, 0.0f, 1000.0f);
    const FVector b(4000.0f, 0.0f, 1000.0f);
    // S4-F12: standing under the middle of a 40 m rope and looking up boards at the middle.
    const float under = FTransportMath::boardingFraction(a, b, FVector(2000.0f, 0.0f, 170.0f), FVector(0.0f, 0.0f, 1.0f), 2000.0f);
    TestTrue(TEXT("under the middle boards at the middle"), FMath::IsNearlyEqual(under, 0.5f, 0.01f));
    TestTrue(TEXT("projection"), FMath::IsNearlyEqual(FTransportMath::projectFraction(a, b, FVector(1000.0f, 300.0f, 0.0f)), 0.25f, 0.001f));
    // A104 B09-03: the straight line, never the sag.
    TestTrue(TEXT("a tree box on the line touches it"), FTransportMath::segmentTouchesBox(a, b, 8.0f, FBox(FVector(1900.0f, -100.0f, 0.0f), FVector(2100.0f, 100.0f, 995.0f))));
    TestFalse(TEXT("a tree box below the line does not"), FTransportMath::segmentTouchesBox(a, b, 8.0f, FBox(FVector(1900.0f, -100.0f, 0.0f), FVector(2100.0f, 100.0f, 900.0f))));
    return true;
}

#endif

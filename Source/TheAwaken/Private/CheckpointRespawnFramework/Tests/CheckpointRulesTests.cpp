// Doc B02 guide CP10.3: tier-1 tests (Doc B22 3.7 "ClassifyDeath").
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CheckpointRespawnFramework/BFL_CheckpointValidation.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/DA_CheckpointRules.h"

namespace CheckpointRulesTests{
    FS_CheckpointRecord makeRecord(E_CheckpointType type, const FVector& location, FName dungeonId, int32 order, bool isGameStart = false){
        FS_CheckpointRecord record;
        record.checkpointId = FGuid::NewGuid();
        record.checkpointType = type;
        record.transform = FTransform(location);
        record.dungeonId = dungeonId;
        record.placementOrder = order;
        record.isGameStartCheckpoint = isGameStart;
        return record;
    }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCheckpointClassifyTest, "Awaken.Checkpoint.Rules.Classify", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCheckpointClassifyTest::RunTest(const FString& Parameters){
    TestEqual(TEXT("killed by an enemy: Enemy"), UCheckpointSubsystem::classify(true, false), E_CheckpointType::Enemy);
    TestEqual(TEXT("thirst, a fall, another player: Friendly"), UCheckpointSubsystem::classify(false, false), E_CheckpointType::Friendly);
    TestEqual(TEXT("any death in a dungeon: Enemy"), UCheckpointSubsystem::classify(false, true), E_CheckpointType::Enemy);
    TestEqual(TEXT("an enemy in a dungeon: Enemy"), UCheckpointSubsystem::classify(true, true), E_CheckpointType::Enemy);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCheckpointNearestTest, "Awaken.Checkpoint.Rules.Nearest", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCheckpointNearestTest::RunTest(const FString& Parameters){
    TArray<FS_CheckpointRecord> records;
    records.Add(makeRecord(E_CheckpointType::Friendly, FVector(3000.0f, 0.0f, 0.0f), NAME_None, 0));
    records.Add(makeRecord(E_CheckpointType::Friendly, FVector(1000.0f, 0.0f, 0.0f), NAME_None, 5));
    records.Add(makeRecord(E_CheckpointType::Friendly, FVector(-1000.0f, 0.0f, 0.0f), NAME_None, 2));   // same distance, placed earlier
    records.Add(makeRecord(E_CheckpointType::Enemy, FVector(100.0f, 0.0f, 0.0f), NAME_None, 1));
    records.Add(makeRecord(E_CheckpointType::Enemy, FVector(50.0f, 0.0f, 0.0f), TEXT("CaveA"), 3));
    records.Add(makeRecord(E_CheckpointType::Friendly, FVector(10.0f, 0.0f, 0.0f), NAME_None, 4, true));  // the game start
    TestEqual(TEXT("nearest Friendly, tie to the earliest placed"), UCheckpointSubsystem::pickNearest(records, FVector::ZeroVector, E_CheckpointType::Friendly, NAME_None), 2);
    TestEqual(TEXT("the main-world Enemy, not the cave's"), UCheckpointSubsystem::pickNearest(records, FVector::ZeroVector, E_CheckpointType::Enemy, NAME_None), 3);
    TestEqual(TEXT("in the cave only the cave's"), UCheckpointSubsystem::pickNearest(records, FVector::ZeroVector, E_CheckpointType::Enemy, TEXT("CaveA")), 4);
    TestEqual(TEXT("no Friendly in a dungeon"), UCheckpointSubsystem::pickNearest(records, FVector::ZeroVector, E_CheckpointType::Friendly, TEXT("CaveA")), (int32)INDEX_NONE);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCheckpointDataCheckTest, "Awaken.Checkpoint.Rules.DataCheck", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCheckpointDataCheckTest::RunTest(const FString& Parameters){
    TArray<FString> errors;
    TArray<FString> warnings;
    TArray<FS_CheckpointRecord> records;
    records.Add(makeRecord(E_CheckpointType::Enemy, FVector::ZeroVector, NAME_None, 0));
    UBFL_CheckpointValidation::validateRecords(records, {}, errors, warnings);
    const bool hasFriendlyError = errors.ContainsByPredicate([](const FString& error){
        return error.Contains(TEXT("S2-F15"));
    });
    TestTrue(TEXT("S2-F15: no Friendly checkpoint in the main world fails"), hasFriendlyError);
    errors.Reset();
    records.Add(makeRecord(E_CheckpointType::Friendly, FVector::ZeroVector, NAME_None, 1));
    records.Add(makeRecord(E_CheckpointType::Friendly, FVector::ZeroVector, TEXT("CaveA"), 2));
    UBFL_CheckpointValidation::validateRecords(records, {TEXT("CaveA")}, errors, warnings);
    TestEqual(TEXT("a Friendly checkpoint inside a dungeon is the one error"), errors.Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCheckpointRulesAssetTest, "Awaken.Checkpoint.Rules.RulesAsset", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCheckpointRulesAssetTest::RunTest(const FString& Parameters){
    // Doc B02 guide CP10.3, fourth test: the rules asset's own run-time check (CD21).
    UDA_CheckpointRules* rules = NewObject<UDA_CheckpointRules>();
    TestEqual(TEXT("the defaults are valid"), rules->validate().Num(), 0);
    rules->respawnHealthPercent = 0.0f;
    const TArray<FString> percentErrors = rules->validate();
    TestTrue(TEXT("S2-F16: a 0 percent respawn health is refused"), percentErrors.Num() == 1 && percentErrors[0].Contains(TEXT("S2-F16")));
    rules->respawnHealthPercent = 50.0f;
    rules->bleedOutSeconds = 900.0f;   // equal to the away hold of Doc R13
    const TArray<FString> holdErrors = rules->validate();
    TestTrue(TEXT("S2-F07: a bleed-out as long as the away hold is refused"), holdErrors.ContainsByPredicate([](const FString& error){
        return error.Contains(TEXT("S2-F07"));
    }));
    return true;
}

}   // namespace CheckpointRulesTests

#endif

#include "GameFlowSaveSlotFramework/GameFlowRestoreOrder.h"

namespace{
    // saveKey nullptr = a TODO_ row: the framework that owns it is not built, so there is no key to restore yet.
    FS_GameFlowRestoreStep makeStep(const TCHAR* number, const TCHAR* label, const TCHAR* saveKey, bool isWorldBags = false, bool skipWhenBagless = false){
        FS_GameFlowRestoreStep step;
        step.number = number;
        step.label = label;
        step.saveKey = saveKey != nullptr ? FName(saveKey) : NAME_None;
        step.isWorldBags = isWorldBags;
        step.skipWhenBagless = skipWhenBagless;
        return step;
    }
}

const TArray<FS_GameFlowRestoreStep>& FGameFlowRestoreOrder::world(){
    static const TArray<FS_GameFlowRestoreStep> order = [](){
        TArray<FS_GameFlowRestoreStep> rows;
        rows.Add(makeStep(TEXT("2"),  TEXT("Difficulty and Peaceful options (B13)"), TEXT("Difficulty")));   // before any system that reads difficulty
        rows.Add(makeStep(TEXT("2b"), TEXT("Server password hash and ban list (B20)"), TEXT("Session")));   // Doc B20 G3
        rows.Add(makeStep(TEXT("3"),  TEXT("Time: clock, day count, season, Snowy flag (R12)"), TEXT("Time")));   // first simulation system: every later timer is an absolute time on this clock (Doc02 19.4)
        rows.Add(makeStep(TEXT("4"),  TEXT("Weather and water bodies (B14)"), TEXT("Weather")));
        rows.Add(makeStep(TEXT("5"),  TEXT("Enemy zones (B12)"), TEXT("AI.Zones")));   // Doc B12 guide Step 23
        rows.Add(makeStep(TEXT("5b"), TEXT("Spawn records and garrison timers (R14)"), TEXT("Spawn")));   // Doc R14 guide Step 17: records only, actors at WorldRestored
        rows.Add(makeStep(TEXT("6"),  TEXT("Buildings: registry, blueprint sites, one integrity pass (B01)"), TEXT("Building")));   // Doc B01 guide BU13.4
        rows.Add(makeStep(TEXT("7"),  TEXT("Processing jobs, soil plots, station stacks (B10)"), TEXT("Processing.World")));   // Doc B10: after Buildings (its stations are B01 pieces)
        rows.Add(makeStep(TEXT("8"),  TEXT("Container contents (R01); rope and slider lines (B09)"), TEXT("Inventory.World")));   // rope and slider lines: TODO_B09
        rows.Add(makeStep(TEXT("9"),  TEXT("Trees: cut state and regrowth (B08)"), TEXT("Harvest.Trees")));   // Doc B08 HV10: after Time, so regrowth reads the restored clock
        rows.Add(makeStep(TEXT("10"), TEXT("NPC records by NPCId (B12; R16, R14 read them)"), TEXT("AI.NPCs")));   // Doc B12 guide Step 23
        rows.Add(makeStep(TEXT("11"), TEXT("Bags lying in the world (B02, R01)"), nullptr, true));   // restoreWorldBags, needs Save's bag provider (TODO_B02)
        rows.Add(makeStep(TEXT("11b"), TEXT("Carried items, back as loose items at the carriers' feet (B07, K23)"), TEXT("Carry")));   // after Time (spoil times) and Inventory
        rows.Add(makeStep(TEXT("12"), TEXT("Unlocked set and story progression (R06)"), TEXT("Progression")));
        rows.Add(makeStep(TEXT("12b"), TEXT("Seen dialogue (R11)"), TEXT("DialogueSeen")));   // SIM-SAVE-004: saved in every save, never restored before
        return rows;
    }();
    return order;
}

bool FGameFlowRestoreOrder::isLoadTraceInOrder(const TArray<FString>& trace, FString& problem){
    int32 lastWorldStep = INDEX_NONE;
    int32 worldRestored = INDEX_NONE;
    int32 firstPlayerEntry = INDEX_NONE;
    int32 lastPlayerEntry = INDEX_NONE;
    int32 loadCompleted = INDEX_NONE;
    int32 coverGone = INDEX_NONE;
    for(int32 index = 0; index < trace.Num(); index++){
        const FString& entry = trace[index];
        if(entry.Len() > 1 && entry[0] == TEXT('W') && FChar::IsDigit(entry[1])){
            lastWorldStep = index;   // "W3", "W2b skipped"
        }else if(entry == TEXT("WorldRestored")){
            worldRestored = index;
        }else if(entry.Len() > 1 && entry[0] == TEXT('P') && FChar::IsDigit(entry[1])){
            firstPlayerEntry = firstPlayerEntry == INDEX_NONE ? index : firstPlayerEntry;   // "P1 name", "P3 rung", "P5c"
            lastPlayerEntry = index;
        }else if(entry == TEXT("LoadCompleted")){
            loadCompleted = index;
        }else if(entry == TEXT("CoverGone")){
            coverGone = index;
        }
    }
    if(worldRestored == INDEX_NONE){
        problem = TEXT("WorldRestored never came");
        return false;
    }
    if(lastWorldStep > worldRestored){
        problem = TEXT("a World restore step ran after WorldRestored");
        return false;
    }
    if(firstPlayerEntry != INDEX_NONE && firstPlayerEntry < worldRestored){
        problem = TEXT("a player restore began before the world was restored");
        return false;
    }
    if(loadCompleted == INDEX_NONE){
        problem = TEXT("LoadCompleted never came");
        return false;
    }
    if(lastPlayerEntry > loadCompleted){
        problem = TEXT("a player restore ran after LoadCompleted: the cover would open before the characters were restored");
        return false;
    }
    if(coverGone != INDEX_NONE && coverGone < loadCompleted){
        problem = TEXT("the cover was gone before LoadCompleted");
        return false;
    }
    problem.Reset();
    return true;
}

const TArray<FS_GameFlowRestoreStep>& FGameFlowRestoreOrder::player(){
    static const TArray<FS_GameFlowRestoreStep> order = [](){
        TArray<FS_GameFlowRestoreStep> rows;
        // R04-R08-IG15: timed effects and survival tier effects that lower the maximum stamina restore BEFORE the stats,
        // so a restored current value is clamped to the right maximum. The rest are not ordered (none reads another).
        rows.Add(makeStep(TEXT("P5a"), TEXT("Survival meters, blood and survival tier effects (B03)"), TEXT("Survival.Character")));
        rows.Add(makeStep(TEXT("P5b"), TEXT("Timed effects, health, stamina, stats (R04, R08)"), TEXT("Vitals.Character")));   // K9: UVitalsSaveParticipant
        rows.Add(makeStep(TEXT("P5c"), TEXT("Bag contents and hotbar bindings (R01)"), TEXT("Inventory.Character"), false, true));   // skipped when the world bag won (R13 3.6)
        rows.Add(makeStep(TEXT("P5d"), TEXT("Worn armor and clothes (R05)"), TEXT("Equipment.Character")));
        rows.Add(makeStep(TEXT("P5e"), TEXT("Opening scene done (R17, B19 3.2)"), TEXT("Cinematic")));   // SIM-SAVE-004: saved in every save, never restored before
        return rows;
    }();
    return order;
}

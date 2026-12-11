#pragma once

#include "CoreMinimal.h"

class UWorld;

#if !UE_BUILD_SHIPPING

// SIM-COMBAT-002: what one run of the damage-order self-test found. The checks live in CombatCheatCommands.cpp (Awaken.Combat.SelfTest);
// the automation spec Awaken.Combat.SelfTest.DamageOrder runs the same function, so the two never drift apart.
struct FS_CombatSelfTestResult{
    int32 passed = 0;
    int32 failed = 0;
    TArray<FString> failures;   // "<check name> (<got / expected>)"
    TArray<FString> skipped;    // checks that need something the world does not have (a player pawn, the message subsystem)
};

namespace CombatSelfTest{
    // Host or standalone world. Spawns six ACombatTestDummy actors, runs the damage order against them, and destroys them.
    FS_CombatSelfTestResult run(UWorld* world);
}

#endif

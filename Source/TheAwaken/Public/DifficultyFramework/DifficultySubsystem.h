// Difficulty Framework (Doc B13): the subsystem that holds the current difficulty and
// answers every query. A GameInstanceSubsystem because difficulty is world-wide and must
// survive the Main Menu to Game transition (Doc00 3, Doc B19 3.5).
//
// This class is the API and the logic. The replicated state lives on the GameState in
// UDifficultyCarrierComponent (Doc02 19.1). No other system keeps its own copy of the
// difficulty or of any multiplier (Doc B13 3.3).
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DifficultyFramework/00Enums/E_DifficultyFramework.h"
#include "DifficultyFramework/01Structs/S_DifficultyFramework.h"
#include "DifficultySubsystem.generated.h"

class UDifficultyProfile;
class UDifficultyCarrierComponent;

UCLASS()
class THEAWAKEN_API UDifficultySubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    // Names Unreal defines (Doc02 20.5).
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    // The same getter pattern as UTimeSubsystem::get. Null when there is no game instance yet.
    static UDifficultySubsystem* get(const UObject* worldContext);

    // ---- Static helpers kept from the temporary stub ----
    // The Stats framework already calls these three names (AS_CoreVitals.cpp, StatsLibrary.cpp),
    // so they stay, now reading the real profile. With no subsystem or no profile loaded they
    // return what the stub returned: true, 1.0 and 1.0.
    static bool canPlayerDie(const UObject* worldContext);
    static float getHealthFloor(const UObject* worldContext);
    static float getEnemyHealthMultiplier(const UObject* worldContext);
    static float getEnemyDamageMultiplier(const UObject* worldContext);

    // ---- Read-only queries (Doc B13 3.3) ----

    // Current difficulty.
    UFUNCTION(BlueprintPure, Category="Difficulty")
    E_Difficulty getDifficulty() const;

    // The active profile, read-only. Null only when the profile assets are missing
    // (a configuration error that is logged at startup).
    UFUNCTION(BlueprintPure, Category="Difficulty")
    const UDifficultyProfile* getProfile() const;

    // True if the profile lists the meter. On Peaceful the matching switch in
    // peacefulOptions must also be on. Doc B03 converts its E_SurvivalMeterType to the tag.
    UFUNCTION(BlueprintPure, Category="Difficulty")
    bool isMeterActive(FGameplayTag meterTag) const;

    // The profile's deathAllowed.
    UFUNCTION(BlueprintPure, Category="Difficulty")
    bool canPlayerDie() const;

    // The profile's rule, read by Doc B12 and Doc R14. Doc R14 also needs sleepCount,
    // which it reads through getProfile() (PROPOSED).
    UFUNCTION(BlueprintPure, Category="Difficulty")
    E_NPCRespawnRule getFriendlyNPCRespawnRule() const;

    // Current Peaceful options. PROPOSED; used by the save record and the UI.
    UFUNCTION(BlueprintPure, Category="Difficulty")
    FS_PeacefulOptions getPeacefulOptions() const;

    // ---- The one way to change difficulty after the game has started ----

    // Checks in order (guide step 8): authority, same value, Peaceful lock, then apply.
    // Returns an empty tag when the change is accepted or is a no-op,
    // and a Difficulty.FailReason.* tag when it is refused. PROPOSED return shape.
    UFUNCTION(BlueprintCallable, Category="Difficulty")
    FGameplayTag requestChangeDifficulty(E_Difficulty newDifficulty);

    // ---- Entry points for Doc B06 only (guide step 9) ----
    // They set a STARTING value, so they bypass the Peaceful lock. Nobody else may call
    // them. Kept out of Blueprint on purpose; expose them later only if B06 is Blueprint.

    // New game, and Continue of a never-saved slot: the first setup step before the level
    // opens. No GameState exists yet, so only the subsystem is written; the carrier takes
    // the value at GameState begin play. Raises no Difficulty.Changed (PROPOSED).
    void applyChosenDifficulty(E_Difficulty difficulty, const FS_PeacefulOptions& newPeacefulOptions);

    // Restore step 2, right after level streaming and before Time, Spawn and everything
    // else that reads difficulty. Also writes the carrier, which exists by then.
    // Raises no Difficulty.Changed (PROPOSED).
    void applyLoadedDifficulty(E_Difficulty difficulty, const FS_PeacefulOptions& newPeacefulOptions);

    // ---- Save (Doc02 9, Doc R13 3.7, guide step 10) ----
    // UDifficultySaveParticipant (on the GameState, like Time, Weather and Progression) owns the
    // SaveKey and the snapshot version and registers with Save. It calls these two.

    // One record: difficulty and Peaceful options. Never profile values.
    FS_DifficultySaveRecord getSnapshotForSave() const;

    // Only forwards to applyLoadedDifficulty, so there is a single restore path.
    void restoreFromSnapshot(const FS_DifficultySaveRecord& record);

    // The identifier tag of a difficulty (Difficulty.Normal, ...). Used by the slot header.
    static FGameplayTag getTagFor(E_Difficulty value);

    // ---- Called by UDifficultyCarrierComponent only ----

    // The carrier registers itself when it begins play and unregisters when it ends.
    void registerCarrier(UDifficultyCarrierComponent* newCarrier);
    void unregisterCarrier(UDifficultyCarrierComponent* oldCarrier);

    // A client's carrier pushes the host's value here. raiseMessage is false for the first
    // value a client ever receives (the initial value is not a change, PROPOSED).
    void receiveCarrierState(E_Difficulty newDifficulty, const FS_PeacefulOptions& newPeacefulOptions, bool raiseMessage);

    // For the Dump command and tests.
    const UDifficultyCarrierComponent* getCarrier() const;

    // "Normal", "Hard", ... for log lines.
    static FString toDebugString(E_Difficulty value);

private:
    // The two things this subsystem stores (guide step 6). Nothing else.
    E_Difficulty currentDifficulty = E_Difficulty::Normal;
    FS_PeacefulOptions peacefulOptions;

    // The four profiles, indexed by difficulty. Kept alive here.
    UPROPERTY(Transient)
    TMap<E_Difficulty, TObjectPtr<UDifficultyProfile>> profiles;

    // The GameState carrier, when one exists. Weak: it belongs to the level.
    TWeakObjectPtr<UDifficultyCarrierComponent> carrier;

    void loadProfiles();
    bool hasAuthority() const;
    void writeCarrier();
    void broadcastChanged(E_Difficulty oldDifficulty, E_Difficulty newDifficulty) const;
};
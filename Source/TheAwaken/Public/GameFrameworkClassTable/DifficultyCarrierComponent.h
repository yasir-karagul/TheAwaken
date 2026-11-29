// Public/GameFrameworkClassTable/DifficultyCarrierComponent.h
// Difficulty Framework (Doc B13 5, Doc02 19.1): the replicated carrier on the GameState.
// The subsystem is the logic; this component is the state clients read.
//
// AAwakenGameState already creates it as a default subobject ("DifficultyCarrier"), so its first
// values arrive with the GameState, before BeginPlay. This file replaces the empty stub of the same
// name. The class name is PROPOSED (Doc B19 3.1 calls the carrier "Difficulty").
//
// Replication (Doc02 19.1): difficulty and peacefulOptions use COND_None, because late
// joiners need them and they change rarely. PROPOSED. Profiles never replicate.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DifficultyFramework/00Enums/E_DifficultyFramework.h"
#include "DifficultyFramework/01Structs/S_DifficultyFramework.h"
#include "SessionLobbyFramework/03Interfaces/BPI_WorldStateCarrier.h"
#include "DifficultyCarrierComponent.generated.h"

class UDifficultySubsystem;

UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API UDifficultyCarrierComponent : public UActorComponent, public IBPI_WorldStateCarrier{
    GENERATED_BODY()

public:
    UDifficultyCarrierComponent();

    // Names Unreal defines (Doc02 20.5).
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // G7 (Doc B20): true once this carrier's FIRST state has arrived. The server sets it in BeginPlay and it replicates with the first bunch,
    // so a guest that sees it true has also received the state declared after it. Not an "OnRep fired" test: a default value never fires one.
    // Declared before the state members so their order (and the OnRep order) is unchanged.
    UPROPERTY(Replicated)
    bool initialized = false;
    virtual bool hasInitialState_Implementation() const override{
        return initialized;
    }

    // The UI reads the label from here when it opens (Doc B17).
    UFUNCTION(BlueprintPure, Category="Difficulty")
    E_Difficulty getDifficulty() const;

    UFUNCTION(BlueprintPure, Category="Difficulty")
    FS_PeacefulOptions getPeacefulOptions() const;

    // Server only. Called by UDifficultySubsystem; nothing else should call it.
    void setState(E_Difficulty newDifficulty, const FS_PeacefulOptions& newPeacefulOptions);

protected:
    UPROPERTY(ReplicatedUsing=OnRep_difficulty)
    E_Difficulty difficulty = E_Difficulty::Normal;

    UPROPERTY(ReplicatedUsing=OnRep_peacefulOptions)
    FS_PeacefulOptions peacefulOptions;

    // Names Unreal forces: OnRep_ plus the variable name (Doc02 20.5).
    UFUNCTION()
    void OnRep_difficulty();

    UFUNCTION()
    void OnRep_peacefulOptions();

private:
    // Client only. False until BeginPlay, so anything that arrives before it is the
    // initial value and raises no Difficulty.Changed.
    bool hasInitialValue = false;

    UDifficultySubsystem* findSubsystem() const;
    void pushToSubsystem(bool raiseMessage);
};

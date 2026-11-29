#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "DownedComponent.generated.h"

// B02 4.4: the Downed state of one Character (co-op only). Lives on the PAWN, so it keeps running when the player leaves
// and Doc B20 keeps the pawn (3.5, EX5; CD16). Created by AAwakenCharacter as `downed`.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UDownedComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UDownedComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    static UDownedComponent* findOn(const AActor* pawn);

    // ---- B02 4.4, host ----
    // EnterDownedState: holds HP at 1, locks everything (the life state), starts the bleed-out.
    // bleedOutSeconds below zero = the rules' bleedOutSeconds (CP9.2: a returned player continues the same bleed-out).
    void enterDownedState(AActor* lethalInstigator, const FGameplayTag& damageTypeTag, float bleedOutSeconds = -1.0f);
    // ReviveFromDowned: the revive hold's completion. False when the revive no longer counts (CD15).
    bool reviveFromDowned(AActor* reviver);

    // ---- queries, every machine ----
    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") bool isDowned() const;
    // B02 GetBleedOutTimeRemaining: backs the countdown for the player and nearby teammates.
    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") float getBleedOutTimeRemaining() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") FS_DownedState getDownedState() const;

    // ---- the revive interaction (forwarded by AAwakenCharacter, CD14) ----
    bool canBeRevivedBy(const AActor* reviver, FGameplayTag& failReason) const;
    float getReviveHoldSeconds() const;

    // What Combat recorded at the lethal hit (review B02-02: LastLethalInstigator).
    AActor* getLethalInstigator() const;
    FGameplayTag getLethalDamageType() const;
    double getBleedOutEndServerSeconds() const;

    // The classification made at the LETHAL moment (3.5 EVENT FLOW: the recorded instigator classifies). Stored as a value, so
    // an enemy that dies or despawns during the bleed-out cannot turn the death into a Friendly one. Host.
    void setClassification(E_CheckpointType checkpointType, FName dungeonId);
    bool getClassification(E_CheckpointType& outType, FName& outDungeonId) const;

protected:
    void onBleedOutEnded();
    double getServerSeconds() const;

    UPROPERTY(Replicated) bool isCurrentlyDowned = false;
    // Server world time when the bleed-out ends (replicated, so every machine can show the countdown).
    UPROPERTY(Replicated) double bleedOutEndServerSeconds = 0.0;

    // Host only.
    TWeakObjectPtr<AActor> lethalInstigator;
    FGameplayTag lethalDamageType;
    bool hasClassification = false;
    E_CheckpointType classifiedType = E_CheckpointType::Friendly;
    FName classifiedDungeonId;
    // CD16: the identity of the player, captured at the start, for an outcome while they are away.
    FString ownerIdentity;
    FTimerHandle bleedOutTimer;
};

// Public/AINPCFramework/AIServices.h
// PROPOSED (guide, problem 6). Doc B12 guide Step 5. The owner of B12's four seams: IBPI_CombatFaction, IBPI_CombatNoise,
// IBPI_CheckpointGuardService (registered in R01's seam registry) and IBPI_SaveGateSource (registered with Save). It also owns the one server
// listener for Combat.Death and Combat.DamageApplied for every AI character, and the npcId lookup of loaded AI characters (every machine).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "CombatFramework/03Interfaces/BPI_CombatFaction.h"
#include "CombatFramework/03Interfaces/BPI_CombatNoise.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_CheckpointGuardService.h"
#include "SaveFramework/03Interfaces/BPI_SaveGateSource.h"
#include "AIServices.generated.h"

class ABaseAICharacter;
struct FS_DamageEvent;
struct FS_DeathMessage;

UCLASS()
class THEAWAKEN_API UAIServices : public UGameInstanceSubsystem, public IBPI_CombatFaction, public IBPI_CombatNoise,
                                  public IBPI_CheckpointGuardService, public IBPI_SaveGateSource{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    static UAIServices* get(const UObject* worldContext);

    // ---- IBPI_CombatFaction (Combat steps 1 and 5) ----
    virtual bool isFriendlyNpc_Implementation(AActor* actor) override;
    virtual bool isEnemy_Implementation(AActor* actor) override;

    // ---- IBPI_CombatNoise: the one hearing entry point of the project (problem 8) ----
    virtual void reportNoise_Implementation(FVector location, float loudness, FGameplayTag noiseTag, AActor* instigator) override;

    // ---- IBPI_CheckpointGuardService (B02) ----
    virtual bool isZoneClear_Implementation(FName zoneId) override;
    virtual int32 requestGuards_Implementation(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation) override;

    // ---- IBPI_SaveGateSource (3.22) ----
    virtual FGameplayTag getSaveRefusalReason_Implementation(APlayerState* requester) const override;
    virtual bool shouldKeepPreviousCharacterFile_Implementation(APlayerState* player) const override;

    // ---- the server listeners (public so tests drive them without a router) ----
    void handleDeath(AActor* victim, AActor* instigator, const FGameplayTag& damageTypeTag);
    void handleDamageApplied(const FS_DamageEvent& damageEvent);

    // ---- the npcId lookup (every machine, problem 4) ----
    static void registerLoadedAI(ABaseAICharacter* character);
    static void unregisterLoadedAI(ABaseAICharacter* character);
    ABaseAICharacter* findLoadedAI(const FGuid& npcId) const;
    TArray<ABaseAICharacter*> getLoadedAI() const;

    // The population seam (R14) or its stand-in.
    UObject* getPopulationService() const;
    // Tests: forget the "warned once" noise tags.
    void resetNoiseWarningsForTest(){
        warnedNoiseTags.Reset();
    }
    int32 getNoiseWarningCountForTest() const{
        return warnedNoiseTags.Num();
    }

private:
    void registerListeners();
    void unregisterListeners();

    TMap<FGuid, TWeakObjectPtr<ABaseAICharacter>> loadedByNpcId;
    mutable TSet<FGameplayTag> warnedNoiseTags;
    FGameplayMessageListenerHandle deathHandle;
    FGameplayMessageListenerHandle damageHandle;
    bool isGateRegistered = false;
};

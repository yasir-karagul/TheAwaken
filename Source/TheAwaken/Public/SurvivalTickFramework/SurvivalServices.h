// Public/SurvivalTickFramework/SurvivalServices.h
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ItemInventoryFramework/03Interfaces/BPI_SurvivalService.h"
#include "SurvivalTickFramework/00Enums/E_SurvivalTickFramework.h"
#include "SurvivalServices.generated.h"

class APlayerState;
class UDA_SurvivalMeterDefinition;
class UDA_SurvivalTuning;
class UInventoryServices;
class USurvivalMeterComponent;

// Doc B03. A GameInstance subsystem that:
//   - loads the meter definitions and the tuning asset once, from the Awaken Survival project settings, and holds them;
//   - replaces Doc R01's UStubSurvivalService: it registers itself as the real IBPI_SurvivalService seam (the same way
//     UCombatServices replaced UStubHealthService), so Item's ModifyMeter, RegisterIllnessSource and "is Illness on" calls reach the meters.
UCLASS()
class THEAWAKEN_API USurvivalServices : public UGameInstanceSubsystem, public IBPI_SurvivalService{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    static USurvivalServices* get(const UObject* worldContext);

    // True when at least one valid meter definition and the tuning asset are loaded.
    bool isReady() const;

    const TArray<TObjectPtr<UDA_SurvivalMeterDefinition>>& getDefinitions() const{
        return definitions;
    }

    const UDA_SurvivalMeterDefinition* findDefinition(E_SurvivalMeterType meterType) const;
    const UDA_SurvivalTuning* getTuning() const{
        return tuning;
    }

    // Doc B13: false when the player's difficulty switched the meter off (Peaceful options). True when Difficulty is not running at all.
    bool isMeterActive(E_SurvivalMeterType meterType) const;

    static FGameplayTag meterTagFor(E_SurvivalMeterType meterType);
    static bool meterTypeFromTag(const FGameplayTag& meterTag, E_SurvivalMeterType& outType);

    // ---- IBPI_SurvivalService: the seam Doc R01 calls ----
    virtual void modifyMeter_Implementation(APlayerState* player, FGameplayTag meterTag, float delta, FGameplayTag sourceTag) override;
    virtual void registerIllnessSource_Implementation(APlayerState* player, FGameplayTag sourceTag, float durationHours) override;
    virtual bool isIllnessActive_Implementation(APlayerState* player) override;

private:
    void loadData();
    UInventoryServices* getRegistry() const;
    static USurvivalMeterComponent* findComponent(APlayerState* player);

    UPROPERTY()
    TArray<TObjectPtr<UDA_SurvivalMeterDefinition>> definitions;

    UPROPERTY()
    TObjectPtr<UDA_SurvivalTuning> tuning;
};

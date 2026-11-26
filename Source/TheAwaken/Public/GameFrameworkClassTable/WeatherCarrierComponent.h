// Public/GameFrameworkClassTable/WeatherCarrierComponent.h
#pragma once
#include "Components/ActorComponent.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "SessionLobbyFramework/03Interfaces/BPI_WorldStateCarrier.h"
#include "WeatherCarrierComponent.generated.h"

UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API UWeatherCarrierComponent : public UActorComponent, public IBPI_WorldStateCarrier{
    GENERATED_BODY()
public:
    UWeatherCarrierComponent();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // G7 (Doc B20): true once this carrier's FIRST state has arrived. The server sets it in BeginPlay and it replicates with the first bunch,
    // so a guest that sees it true has also received the state declared after it. Not an "OnRep fired" test: a default value never fires one.
    // Declared before the state members so their order (and the OnRep order) is unchanged.
    UPROPERTY(Replicated)
    bool initialized = false;
    virtual bool hasInitialState_Implementation() const override{
        return initialized;
    }

    // COND_None: every player must see the same weather (Doc02 8, 19.1)
    UPROPERTY(ReplicatedUsing=OnRep_weatherState)
    FS_WeatherState weatherState;

    UPROPERTY(ReplicatedUsing=OnRep_waterBodies)
    TArray<FS_WaterBodyState> waterBodies;

    UFUNCTION()
    void OnRep_weatherState(const FS_WeatherState& previous);

    UFUNCTION()
    void OnRep_waterBodies(const TArray<FS_WaterBodyState>& previous);
};
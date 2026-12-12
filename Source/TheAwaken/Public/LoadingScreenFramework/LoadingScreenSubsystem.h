#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"   // ETravelFailure, used by onTravelFailure
#include "LoadingScreenFramework/00Enums/E_LoadingScreenFramework.h"
#include "LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h"
#include "LoadingScreenSubsystem.generated.h"

class ULoadingCoverWidget;
class ULoadingFailureWidget;
class UWorld;

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenLoading, Log, All);   // Doc B22 3.6 names the category LogAwakenLoading

UCLASS()
class THEAWAKEN_API ULoadingScreenSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;

    // ---- Commands (B16 3.2) ----
    /** COMMAND. Puts the cover up on this machine. A cover already up is kept and only its reason changes. A reason with no cover does nothing. */
    UFUNCTION(BlueprintCallable, Category = "Loading")
    void showLoading(FGameplayTag reasonTag);

    /** COMMAND. A framework says its gate is ready. Ignored when no cover is up. When every required gate is open the cover begins to lift. */
    UFUNCTION(BlueprintCallable, Category = "Loading")
    void openGate(FGameplayTag gateTag);

    /** COMMAND. A gate timed out, the map failed to load, or a save failed validation. Shows the failure dialogue (B16 3.6). */
    UFUNCTION(BlueprintCallable, Category = "Loading")
    void failLoading(FGameplayTag reasonTag, FGameplayTag failCode);

    /** COMMAND. The failure dialogue (step 5) calls it when a button is pressed. */
    UFUNCTION(BlueprintCallable, Category = "Loading")
    void chooseFailureAction(E_LoadingFailChoice choice);

    /** COMMAND. A one-time line on the cover, for example that the previous save was loaded (B16 3.6). */
    UFUNCTION(BlueprintCallable, Category = "Loading")
    void showLoadingNotice(FName textKey);

    // ---- Queries (never mutate) ----
    /** QUERY. True while a cover is up, lifting, or showing the failure dialogue. */
    UFUNCTION(BlueprintPure, Category = "Loading")
    bool isLoading() const;

    UFUNCTION(BlueprintPure, Category = "Loading")
    bool isGateOpen(FGameplayTag gateTag) const;

    UFUNCTION(BlueprintPure, Category = "Loading")
    FS_LoadingState getState() const;

    UFUNCTION(BlueprintPure, Category = "Loading")
    FS_LoadingPresentation getPresentation() const;

    /** QUERY. What the engine-level bridge screen draws. The cover's own screen while a cover is up; the main screen when none is (quit to the Main Menu). Never changes any state. */
    UFUNCTION(BlueprintPure, Category = "Loading")
    FS_LoadingPresentation getBridgePresentation() const;

    // ---- Events: four local Gameplay Messages, no delegates (Doc02 11 and 19.2) ----
    // Loading.Finished, Loading.Failed, Loading.RetryRequested and Loading.ReturnToMenuRequested.
    // The payload is FS_LoadingMessage. Listeners register on the Gameplay Message Subsystem (see steps 8, 9 and 11).

private:
    void chooseScreen(FGameplayTag reasonTag);
    FS_LoadingPresentation buildPresentation(FGameplayTag reasonTag, FName& outScreenId, float& outMinimumShowSeconds) const;
    void createCover();
    void removeCover();
    void createFailureWidget(const FText& message);
    void removeFailureWidget();
    UObject* findLayerHost() const;
    // OPT-LDS-002: the host found by the last search (a full object walk), kept until it goes away.
    mutable TWeakObjectPtr<UObject> cachedLayerHost;
    bool allRequiredOpen() const;
    void evaluate();
    void beginLift();
    void finishLoading();
    void sendMessage(FGameplayTag channel, FGameplayTag reasonTag, FGameplayTag failCode = FGameplayTag());
    void checkGroundReady();
    void checkSleepSkipDone();
    void checkShadersReady();   // FIX-6
    void startTicker();
    void stopTicker();
    bool onLoadingTick(float deltaSeconds);
    void onPostLoadMap(UWorld* loadedWorld);
    void onTravelFailure(UWorld* world, ETravelFailure::Type failureType, const FString& errorString);

    UPROPERTY(Transient)
    FS_LoadingState loadingState;

    UPROPERTY(Transient)
    FS_LoadingPresentation currentPresentation;

    UPROPERTY(Transient)
    TObjectPtr<ULoadingCoverWidget> cover;

    UPROPERTY(Transient)
    TObjectPtr<ULoadingFailureWidget> failureWidget;

    FText pendingNotice;
    double liftEndTime = 0.0;
    int32 groundStableCount = 0;
    bool coverClassMissing = false;

    FTSTicker::FDelegateHandle tickerHandle;
    FDelegateHandle postLoadMapHandle;
    FDelegateHandle travelFailureHandle;
};

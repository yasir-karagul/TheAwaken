#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h"
#include "MoviePlayerBridgeSubsystem.generated.h"

class ULoadingBridgeWidget;
class UWorld;

UCLASS()
class THEAWAKEN_API UMoviePlayerBridgeSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;

private:
    void onPreLoadMap(const FString& mapName);
    void onPostLoadMap(UWorld* loadedWorld);

    /** Listener for the Loading.Finished message. */
    void onLoadingFinished(FGameplayTag channel, const FS_LoadingMessage& message);

    /** Held so the garbage collector keeps it alive while the engine screen shows it. With no cover, nothing releases it until the next map switch replaces it. */
    UPROPERTY(Transient)
    TObjectPtr<ULoadingBridgeWidget> bridgeWidget;

    /** False until the first map load of the process has passed. That load is the game starting and gets no bridge. */
    bool firstMapSeen = false;

    FDelegateHandle preLoadMapHandle;
    FDelegateHandle postLoadMapHandle;
    FGameplayMessageListenerHandle finishedHandle;
};

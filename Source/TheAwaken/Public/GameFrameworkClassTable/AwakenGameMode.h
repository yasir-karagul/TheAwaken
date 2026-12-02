// Public/GameFrameworkClassTable/AwakenGameMode.h
#pragma once
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "AwakenGameMode.generated.h"

class UGameFlowSubsystem;
class USessionHandshakeSubsystem;
struct FS_CinematicSceneMessage;
struct FS_SessionPlayerMessage;
class USessionSubsystem;
class APlayerState;

UCLASS()
class THEAWAKEN_API AAwakenGameMode : public AGameModeBase{
    GENERATED_BODY()
public:
    AAwakenGameMode();

    // The engine door (Session Handshake guide, step 10). The three overrides must stay together:
    // without ChangeName a client can rename itself, without PostLogin nobody gets an identity, without PreLogin the door is open.
    virtual void PreLogin(const FString& options, const FString& address, const FUniqueNetIdRepl& uniqueId, FString& errorMessage) override;
    virtual void PostLogin(APlayerController* newPlayer) override;
    virtual void ChangeName(AController* controller, const FString& newName, bool nameChange) override;
    virtual void Logout(AController* exiting) override;

    // Doc R17 9c: the listener of Cinematic.SceneStarted is registered here and released in EndPlay.
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    virtual void StartPlay() override;   // Doc B06 3.6: hands the level to the Game Flow subsystem
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* newPlayer) override;

    // Called by Doc B06 when World restore step 13 is reached, also for a new game with no restore.
    void onWorldRestoreFinished();
    // Doc B12 (guide problem 52): AI characters that begin play before the World restore wait for GameFlow.WorldRestored.
    bool isWorldRestored() const{
        return worldRestored;
    }

private:
    void beginPlayerRestore(APlayerController* player);
    // Doc R17 decision 22: a scene that starts removes the player from the sleep wait.
    void onCinematicSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message);
    USessionHandshakeSubsystem* getHandshake() const;
    UGameFlowSubsystem* getGameFlow() const;
    USessionSubsystem* getSession() const;

    // Doc B20 Step 10 and 13. Session.PlayerLeft is raised on the host by the session's leave pipeline; the cleanups of every framework that holds
    // state for a player run from this one listener, while the pawn is still the player's.
    void onSessionPlayerLeft(FGameplayTag channel, const FS_SessionPlayerMessage& message);
    void runLeaveCleanups(APlayerState* player);
    // The cleanups that ran in Logout before B20 existed. Still used when the session does not own the leave (offline, a local player, a travel).
    void runStandInCleanups(AController* exiting);

    bool worldRestored = false;
    TArray<TWeakObjectPtr<APlayerController>> pendingPlayers;
    FGameplayMessageListenerHandle cinematicStartedHandle;
    FGameplayMessageListenerHandle sessionLeftHandle;
};
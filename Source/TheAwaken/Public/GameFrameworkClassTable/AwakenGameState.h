// Public/GameFrameworkClassTable/AwakenGameState.h
#pragma once
#include "GameFramework/GameStateBase.h"
#include "AwakenGameState.generated.h"

class UTimeCarrierComponent;
class UWeatherCarrierComponent;
class UDifficultyCarrierComponent;
class UBuildingRegistryCarrierComponent;
class UProgressionComponent;
class UCutTreesCarrierComponent;
class UEnemyZoneCarrierComponent;
class UTimeSaveParticipant;
class UWeatherSaveParticipant;
class UProgressionSaveParticipant;
class UDifficultySaveParticipant;
class USessionSaveParticipant;
class UDialogueSaveParticipant;
class UCarrySaveParticipant;
class UBuildingSaveParticipant;

UCLASS()
class THEAWAKEN_API AAwakenGameState : public AGameStateBase{
    GENERATED_BODY()
public:
    AAwakenGameState();

    UTimeCarrierComponent* getTime() const{
        return timeCarrier;
    }

    UWeatherCarrierComponent* getWeather() const{
        return weatherCarrier;
    }

    UDifficultyCarrierComponent* getDifficulty() const{
        return difficultyCarrier;
    }

    UBuildingRegistryCarrierComponent* getBuildingRegistry() const{
        return buildingRegistryCarrier;
    }

    UProgressionComponent* getProgression() const{
        return progression;
    }

    UCutTreesCarrierComponent* getCutTrees() const{
        return cutTreesCarrier;
    }

    UEnemyZoneCarrierComponent* getEnemyZones() const{
        return enemyZoneCarrier;
    }

    UTimeSaveParticipant* getTimeSave() const{
        return timeSave;
    }

    UWeatherSaveParticipant* getWeatherSave() const{
        return weatherSave;
    }

    UProgressionSaveParticipant* getProgressionSave() const{
        return progressionSave;
    }

    UDifficultySaveParticipant* getDifficultySave() const{
        return difficultySave;
    }

    USessionSaveParticipant* getSessionSave() const{
        return sessionSave;
    }

    UDialogueSaveParticipant* getDialogueSave() const{
        return dialogueSave;
    }

    UCarrySaveParticipant* getCarrySave() const{
        return carrySave;
    }

    UBuildingSaveParticipant* getBuildingSave() const{
        return buildingSave;
    }

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UTimeCarrierComponent> timeCarrier;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UWeatherCarrierComponent> weatherCarrier;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDifficultyCarrierComponent> difficultyCarrier;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBuildingRegistryCarrierComponent> buildingRegistryCarrier;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProgressionComponent> progression;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCutTreesCarrierComponent> cutTreesCarrier;

    // Doc B12 (guide problem 31): the cleared enemy zones, for the base-cleared feedback.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UEnemyZoneCarrierComponent> enemyZoneCarrier;

    // World-scope save participant of Doc R12 (Time guide step 13). It exists on every machine and registers with Save on the host only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UTimeSaveParticipant> timeSave;

    // World-scope save participant of Doc B14 (Weather guide, Step 16). It exists on every machine and registers with Save on the host only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UWeatherSaveParticipant> weatherSave;

    // World-scope save participant of Doc R06 (Progression guide, Step 9). It exists on every machine and registers with Save on the host only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProgressionSaveParticipant> progressionSave;

    // World-scope save participant of Doc B13 (Difficulty guide, Step 10). It exists on every machine and registers with Save on the host only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDifficultySaveParticipant> difficultySave;

    // World-scope save participant of Doc B20 (Session guide, G3): the server password hash and the ban list. Key Session. It exists on every machine and registers with Save on the host only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USessionSaveParticipant> sessionSave;

    // World-scope save participant of Doc R11 (Dialogue guide, G3): the granting nodes reached, per NPC. Key DialogueSeen. It exists on every machine and registers with Save on the host only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDialogueSaveParticipant> dialogueSave;

    // K23: world-scope save participant of Doc B07. Key Carry: what players carried at the save, put back as loose items at their feet.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCarrySaveParticipant> carrySave;

    // World-scope save participant of Doc B01 (Building guide BU13). Key Building. It exists on every machine and registers with Save on the host only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBuildingSaveParticipant> buildingSave;
};

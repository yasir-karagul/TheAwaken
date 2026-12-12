// Private/GameFrameworkClassTable/AwakenGameState.cpp
#include "GameFrameworkClassTable/AwakenGameState.h"
#include "CarryEncumbranceFramework/CarrySaveParticipant.h"
#include "GameFrameworkClassTable/TimeCarrierComponent.h"
#include "GameFrameworkClassTable/WeatherCarrierComponent.h"
#include "GameFrameworkClassTable/DifficultyCarrierComponent.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "GameFrameworkClassTable/CutTreesCarrierComponent.h"
#include "AINPCFramework/EnemyZoneCarrierComponent.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "TimeFramework/TimeSaveParticipant.h"
#include "WeatherFramework/WeatherSaveParticipant.h"
#include "ProgressionFramework/ProgressionSaveParticipant.h"
#include "DifficultyFramework/DifficultySaveParticipant.h"
#include "SessionLobbyFramework/SessionSaveParticipant.h"
#include "DialogueFramework/DialogueSaveParticipant.h"
#include "BuildingFramework/BuildingSaveParticipant.h"

AAwakenGameState::AAwakenGameState(){
    timeCarrier = CreateDefaultSubobject<UTimeCarrierComponent>(TEXT("TimeCarrier"));
    weatherCarrier = CreateDefaultSubobject<UWeatherCarrierComponent>(TEXT("WeatherCarrier"));
    difficultyCarrier = CreateDefaultSubobject<UDifficultyCarrierComponent>(TEXT("DifficultyCarrier"));
    buildingRegistryCarrier = CreateDefaultSubobject<UBuildingRegistryCarrierComponent>(TEXT("BuildingRegistryCarrier"));
    progression = CreateDefaultSubobject<UProgressionComponent>(TEXT("Progression"));
    cutTreesCarrier = CreateDefaultSubobject<UCutTreesCarrierComponent>(TEXT("CutTreesCarrier"));
    enemyZoneCarrier = CreateDefaultSubobject<UEnemyZoneCarrierComponent>(TEXT("EnemyZoneCarrier"));
    timeSave = CreateDefaultSubobject<UTimeSaveParticipant>(TEXT("TimeSave"));
    weatherSave = CreateDefaultSubobject<UWeatherSaveParticipant>(TEXT("WeatherSave"));
    progressionSave = CreateDefaultSubobject<UProgressionSaveParticipant>(TEXT("ProgressionSave"));
    difficultySave = CreateDefaultSubobject<UDifficultySaveParticipant>(TEXT("DifficultySave"));
    sessionSave = CreateDefaultSubobject<USessionSaveParticipant>(TEXT("SessionSave"));
    dialogueSave = CreateDefaultSubobject<UDialogueSaveParticipant>(TEXT("DialogueSave"));
    carrySave = CreateDefaultSubobject<UCarrySaveParticipant>(TEXT("CarrySave"));   // K23
    buildingSave = CreateDefaultSubobject<UBuildingSaveParticipant>(TEXT("BuildingSave"));
}

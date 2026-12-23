// The fog rules of FWeatherSimulation. Plain C++, run by both normal time and a sleep skip.
#include "WeatherFramework/WeatherSimulation.h"
#include "WeatherFramework/WeatherMathLibrary.h"
#include "WeatherFramework/DA_WeatherTuning.h"

// Named so a unity build cannot merge these helpers with another file's.
namespace WeatherFogRules{
static constexpr int64 gameSecondsPerDay = 24 * gameSecondsPerHour;

static int64 hoursToSeconds(float hours){
    return static_cast<int64>(hours * static_cast<float>(gameSecondsPerHour));
}

static bool isDryType(E_WeatherType type){
    return type == E_WeatherType::Clear || type == E_WeatherType::Cloudy;
}

}
using namespace WeatherFogRules;

const FS_FogSeasonChances* FWeatherSimulation::findFogChances() const{
    return tuning->fogChancesBySeason.Find(activeSeasonKey);
}

void FWeatherSimulation::scheduleMorningRoll(int64 gameTime){
    if(tuning == nullptr || fogMemory.nextMorningRollGameTime > 0){
        return;
    }
    const int64 secondOfDay = (gameTime + timeOfDayOffsetSeconds) % gameSecondsPerDay;
    int64 wait = hoursToSeconds(tuning->fogMorningStartHour) - secondOfDay;
    if(wait <= 0){
        wait += gameSecondsPerDay;
    }
    fogMemory.nextMorningRollGameTime = gameTime + wait;
}

int64 FWeatherSimulation::getNextEventGameTime() const{
    int64 next = state.periodEndGameTime;
    if(state.fogAmount > 0.0f){
        next = FMath::Min(next, state.fogEndGameTime);
    }
    if(fogMemory.pendingStartGameTime > 0){
        next = FMath::Min(next, fogMemory.pendingStartGameTime);
    }
    if(fogMemory.nextMorningRollGameTime > 0){
        next = FMath::Min(next, fogMemory.nextMorningRollGameTime);
    }
    return next;
}

void FWeatherSimulation::startFog(float amount, int64 endGameTime){
    state.fogAmount = amount;
    state.fogEndGameTime = endGameTime;
}

void FWeatherSimulation::clearFog(){
    state.fogAmount = 0.0f;
    state.fogEndGameTime = 0;
    fogMemory.pendingStartGameTime = 0;
    fogMemory.pendingEndGameTime = 0;
    fogMemory.pendingAmount = 0.0f;
}

void FWeatherSimulation::resetFog(){
    clearFog();
    fogMemory.lastRainEndGameTime = -1;
    fogMemory.nextMorningRollGameTime = 0;
}

void FWeatherSimulation::updateFog(int64 gameTime){
    while(fogMemory.nextMorningRollGameTime > 0 && fogMemory.nextMorningRollGameTime <= gameTime){
        rollMorningFog(fogMemory.nextMorningRollGameTime);
        fogMemory.nextMorningRollGameTime += gameSecondsPerDay;
    }
    if(fogMemory.pendingStartGameTime > 0 && fogMemory.pendingStartGameTime <= gameTime){
        startFog(fogMemory.pendingAmount, fogMemory.pendingEndGameTime);
        fogMemory.pendingStartGameTime = 0;
    }
    // Expiry comes last, so the next event is always later than gameTime.
    if(state.fogAmount > 0.0f && state.fogEndGameTime <= gameTime){
        state.fogAmount = 0.0f;
        state.fogEndGameTime = 0;
    }
}

void FWeatherSimulation::rollMorningFog(int64 gameTime){
    // Rain and snow have their own chances. Storm and Blizzard never have fog.
    const FS_FogSeasonChances* chances = findFogChances();
    if(chances == nullptr || state.fogAmount > 0.0f || fogMemory.pendingStartGameTime > 0 || !isDryType(state.type)){
        return;
    }
    const float startHour = tuning->fogMorningStartHour;
    const float latestOffset = FMath::Max(0.0f, tuning->fogMorningLatestStartHour - startHour);
    const int64 start = gameTime + hoursToSeconds(fogRandom.FRandRange(0.0f, latestOffset));

    if(fogRandom.FRand() < chances->longDay){
        const float endHour = fogRandom.FRandRange(tuning->fogLongDayEndMinHour, tuning->fogLongDayEndMaxHour);
        fogMemory.pendingStartGameTime = start;
        fogMemory.pendingEndGameTime = gameTime + hoursToSeconds(endHour - startHour);
        fogMemory.pendingAmount = fogRandom.FRandRange(0.8f, 1.0f);
        return;
    }

    const bool isGroundWet = fogMemory.lastRainEndGameTime >= 0
        && gameTime - fogMemory.lastRainEndGameTime <= hoursToSeconds(tuning->fogWetGroundHours);
    const float chance = isGroundWet ? chances->wetMorning : chances->morning;
    if(fogRandom.FRand() < chance){
        // Lifts in the last hour of the window.
        const int64 latestEnd = gameTime + hoursToSeconds(tuning->fogMorningEndHour - startHour);
        const int64 earliestEnd = FMath::Max(start + gameSecondsPerHour, latestEnd - gameSecondsPerHour);
        const float spread = static_cast<float>(FMath::Max(static_cast<int64>(0), latestEnd - earliestEnd));
        fogMemory.pendingStartGameTime = start;
        fogMemory.pendingEndGameTime = FMath::Min(latestEnd, earliestEnd + static_cast<int64>(fogRandom.FRandRange(0.0f, spread)));
        fogMemory.pendingAmount = fogRandom.FRandRange(0.5f, 1.0f);
    }
}

void FWeatherSimulation::requestFog(float chance, float minAmount, float maxAmount, int64 gameTime){
    if(state.fogAmount > 0.0f || fogRandom.FRand() >= chance){
        return;
    }
    const float hours = fogRandom.FRandRange(tuning->fogEventMinHours, FMath::Max(tuning->fogEventMinHours, tuning->fogEventMaxHours));
    startFog(fogRandom.FRandRange(minAmount, maxAmount), gameTime + hoursToSeconds(hours));
}

void FWeatherSimulation::onPeriodStartedForFog(E_WeatherType oldType, int64 gameTime){
    if(tuning == nullptr){
        return;
    }
    const E_WeatherType newType = state.type;
    const bool wasRain = UWeatherMathLibrary::isRainType(oldType);
    const bool isRain = UWeatherMathLibrary::isRainType(newType);
    const bool wasSnow = UWeatherMathLibrary::isSnowType(oldType);
    const bool isSnow = UWeatherMathLibrary::isSnowType(newType);
    if(wasRain && !isRain){
        fogMemory.lastRainEndGameTime = gameTime;
    }

    // Strong wind, or the Fog type of the dev command, which draws its own fog.
    if(newType == E_WeatherType::Storm || newType == E_WeatherType::Blizzard || newType == E_WeatherType::Fog){
        clearFog();
        return;
    }
    const FS_FogSeasonChances* found = findFogChances();
    const FS_FogSeasonChances chances = found ? *found : FS_FogSeasonChances();
    if(isRain && !wasRain){
        clearFog();
        requestFog(chances.rainStarted, 0.3f, 0.6f, gameTime);
    }else if(isSnow && !wasSnow){
        clearFog();
        requestFog(chances.snowStarted, 0.3f, 0.6f, gameTime);
    }else if(isDryType(newType) && wasRain){
        requestFog(chances.rainStopped, 0.5f, 1.0f, gameTime);
    }else if(isDryType(newType) && wasSnow){
        requestFog(chances.snowStopped, 0.3f, 0.6f, gameTime);
    }
}

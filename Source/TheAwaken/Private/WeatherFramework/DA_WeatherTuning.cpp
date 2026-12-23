#include "WeatherFramework/DA_WeatherTuning.h"

UDA_WeatherTuning::UDA_WeatherTuning(){
    // Fall is the foggiest season, then spring. Order: morning, wet morning, rain stopped, rain started, long day, snow started, snow stopped.
    {
        FS_FogSeasonChances chances;
        chances.morning = 0.4f;
        chances.wetMorning = 0.6f;
        chances.rainStopped = 0.5f;
        chances.rainStarted = 0.08f;
        chances.longDay = 0.02f;
        chances.snowStarted = 0.01f;
        chances.snowStopped = 0.02f;
        fogChancesBySeason.Add(E_WeatherSeasonKey::Fall, chances);
    }
    {
        FS_FogSeasonChances chances;
        chances.morning = 0.32f;
        chances.wetMorning = 0.48f;
        chances.rainStopped = 0.4f;
        chances.rainStarted = 0.064f;
        chances.longDay = 0.016f;
        chances.snowStarted = 0.01f;
        chances.snowStopped = 0.02f;
        fogChancesBySeason.Add(E_WeatherSeasonKey::Spring, chances);
    }
    {
        FS_FogSeasonChances chances;
        chances.morning = 0.24f;
        chances.wetMorning = 0.36f;
        chances.rainStopped = 0.3f;
        chances.rainStarted = 0.048f;
        chances.longDay = 0.012f;
        chances.snowStarted = 0.01f;
        chances.snowStopped = 0.02f;
        fogChancesBySeason.Add(E_WeatherSeasonKey::Winter, chances);
    }
    {
        FS_FogSeasonChances chances;
        chances.morning = 0.14f;
        chances.wetMorning = 0.21f;
        chances.rainStopped = 0.175f;
        chances.rainStarted = 0.028f;
        chances.longDay = 0.007f;
        chances.snowStarted = 0.01f;
        chances.snowStopped = 0.02f;
        fogChancesBySeason.Add(E_WeatherSeasonKey::Summer, chances);
    }
    {
        FS_FogSeasonChances chances;
        chances.morning = 0.06f;
        chances.wetMorning = 0.09f;
        chances.rainStopped = 0.075f;
        chances.rainStarted = 0.012f;
        chances.longDay = 0.003f;
        chances.snowStarted = 0.01f;
        chances.snowStopped = 0.02f;
        fogChancesBySeason.Add(E_WeatherSeasonKey::Snowy, chances);
    }
    coldRateBySeason.Add(E_WeatherSeasonKey::Spring, 0.0f);
    coldRateBySeason.Add(E_WeatherSeasonKey::Summer, 0.0f);
    coldRateBySeason.Add(E_WeatherSeasonKey::Fall, 0.0f);
    coldRateBySeason.Add(E_WeatherSeasonKey::Winter, 0.0f);
    coldRateBySeason.Add(E_WeatherSeasonKey::Snowy, 0.0f);
}

FPrimaryAssetId UDA_WeatherTuning::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType("WeatherTuning"), GetFName());
}

float UDA_WeatherTuning::getColdBaseRate(E_WeatherSeasonKey key) const{
    const float* rate = coldRateBySeason.Find(key);
    if(rate == nullptr){
        return 0.0f;
    }
    return *rate;
}

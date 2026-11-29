#include "AudioFramework/DA_MusicRules.h"
#include "AudioFramework/DA_AudioTuning.h"
#include "Sound/SoundBase.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

namespace{
    // How many conditions a rule sets. The most specific matching rule wins.
    int32 specificity(const FS_MusicRule& rule){
        int32 count = 0;
        count += rule.phases.Num() > 0 ? 1 : 0;
        count += rule.seasons.Num() > 0 ? 1 : 0;
        count += rule.weatherTypes.Num() > 0 ? 1 : 0;
        count += rule.locationTags.Num() > 0 ? 1 : 0;
        count += rule.sceneTag.IsValid() ? 1 : 0;
        return count;
    }

    bool matches(const FS_MusicRule& rule, const FS_MusicContext& context){
        const bool needsWorld = rule.phases.Num() > 0 || rule.seasons.Num() > 0 || rule.weatherTypes.Num() > 0;
        if(needsWorld && !context.hasWorldValues){
            return false;
        }
        if(rule.phases.Num() > 0 && !rule.phases.Contains(context.phase)){
            return false;
        }
        if(rule.seasons.Num() > 0 && !rule.seasons.Contains(context.season)){
            return false;
        }
        if(rule.weatherTypes.Num() > 0 && !rule.weatherTypes.Contains(context.weather)){
            return false;
        }
        if(rule.locationTags.Num() > 0){
            if(!context.locationTag.IsValid() || !context.locationTag.MatchesAny(rule.locationTags)){
                return false;
            }
        }
        if(rule.sceneTag.IsValid() && !context.sceneTag.MatchesTagExact(rule.sceneTag)){
            return false;
        }
        return true;
    }
}

FPrimaryAssetType UDA_MusicRules::getAssetType(){
    return FPrimaryAssetType(TEXT("MusicRules"));
}

FPrimaryAssetId UDA_MusicRules::makeAssetId(const FName& name){
    if(name.IsNone()){
        return FPrimaryAssetId();
    }
    return FPrimaryAssetId(getAssetType(), name);
}

FPrimaryAssetId UDA_MusicRules::GetPrimaryAssetId() const{
    return makeAssetId(GetFName());
}

const UDA_MusicRules* UDA_MusicRules::get(){
    const UDA_AudioTuning* tuning = UDA_AudioTuning::get();
    if(tuning == nullptr || tuning->musicRules.IsNull()){
        return nullptr;
    }
    return tuning->musicRules.LoadSynchronous();
}

const FS_MusicRule* UDA_MusicRules::findRule(E_MusicState state, const FS_MusicContext& context) const{
    const FS_MusicRule* best = nullptr;
    int32 bestSpecificity = -1;
    for(const FS_MusicRule& rule : rules){
        if(rule.state != state || !matches(rule, context)){
            continue;
        }
        const int32 score = specificity(rule);
        if(score > bestSpecificity){
            best = &rule;
            bestSpecificity = score;
        }
    }
    return best;
}

TSoftObjectPtr<USoundBase> UDA_MusicRules::getTrack(E_MusicState state, const FS_MusicContext& context) const{
    const FS_MusicRule* rule = findRule(state, context);
    return rule != nullptr ? rule->track : TSoftObjectPtr<USoundBase>();
}

float UDA_MusicRules::getFadeSeconds(E_MusicState state, const FS_MusicContext& context) const{
    const FS_MusicRule* rule = findRule(state, context);
    return rule != nullptr ? rule->crossfadeSeconds : 0.0f;
}

float UDA_MusicRules::getMinHoldSeconds(E_MusicState state) const{
    const float* hold = minHoldSeconds.Find(state);
    return hold != nullptr ? *hold : 0.0f;
}

bool UDA_MusicRules::isTensionLocation(const FGameplayTag& locationTag) const{
    return locationTag.IsValid() && locationTag.MatchesAny(tensionLocations);
}

const FS_MusicStinger* UDA_MusicRules::findStinger(const FGameplayTag& stingerTag) const{
    for(const FS_MusicStinger& stinger : stingers){
        if(stinger.stingerTag == stingerTag){
            return &stinger;
        }
    }
    return nullptr;
}

#if WITH_EDITOR
EDataValidationResult UDA_MusicRules::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };

    // Every state except None needs a default rule (a rule with no condition).
    const E_MusicState needDefault[] = { E_MusicState::Menu, E_MusicState::Calm, E_MusicState::Tension, E_MusicState::Combat, E_MusicState::Scene };
    for(E_MusicState state : needDefault){
        bool hasDefault = false;
        for(const FS_MusicRule& rule : rules){
            if(rule.state == state && specificity(rule) == 0){
                hasDefault = true;
                if(rule.track.IsNull() && state != E_MusicState::Scene){
                    context.AddWarning(FText::FromString(FString::Printf(TEXT("The default rule of %s has no track: that state plays silence."), *UEnum::GetValueAsString(state))));
                }
            }
        }
        if(!hasDefault){
            fail(FString::Printf(TEXT("State %s has no default rule (a rule with no condition)."), *UEnum::GetValueAsString(state)));
        }
    }

    for(int32 i = 0; i < rules.Num(); ++i){
        if(rules[i].state == E_MusicState::None){
            fail(FString::Printf(TEXT("rules[%d] uses the state None. None is entered only by a hard silence request."), i));
        }
        if(rules[i].crossfadeSeconds <= 0.0f){
            fail(FString::Printf(TEXT("rules[%d]: crossfadeSeconds must be above 0."), i));
        }
    }

    for(const TPair<E_MusicState, float>& pair : minHoldSeconds){
        if(pair.Value < 0.0f){
            fail(FString::Printf(TEXT("minHoldSeconds of %s is negative."), *UEnum::GetValueAsString(pair.Key)));
        }
    }
    if(tensionExit > tensionEnter){
        fail(TEXT("tensionExit is above tensionEnter: the state would leave before it entered."));
    }
    if(combatExit > combatEnter){
        fail(TEXT("combatExit is above combatEnter: the state would leave before it entered."));
    }
    if(tensionEnter > combatEnter){
        fail(TEXT("tensionEnter is above combatEnter: Combat would be reached before Tension."));
    }

    TSet<FGameplayTag> seenStingers;
    for(int32 i = 0; i < stingers.Num(); ++i){
        if(!stingers[i].stingerTag.IsValid() || stingers[i].sound.IsNull()){
            fail(FString::Printf(TEXT("stingers[%d] needs a tag and a sound."), i));
        }
        if(seenStingers.Contains(stingers[i].stingerTag)){
            fail(FString::Printf(TEXT("stingers[%d]: the tag %s is listed twice."), i, *stingers[i].stingerTag.ToString()));
        }
        seenStingers.Add(stingers[i].stingerTag);
    }
    return result;
}
#endif

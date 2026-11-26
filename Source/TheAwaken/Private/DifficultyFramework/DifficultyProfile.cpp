#include "DifficultyFramework/DifficultyProfile.h"
#include "DifficultyFramework/02Tags/T_DifficultyFramework.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

FPrimaryAssetType UDifficultyProfile::getPrimaryAssetType(){
    return FPrimaryAssetType(StaticClass()->GetFName());
}

bool UDifficultyProfile::tryGetDifficulty(E_Difficulty& outDifficulty) const{
    if(!difficultyTag.IsValid()){
        return false;
    }

    if(difficultyTag.MatchesTagExact(T_Difficulty_Normal.GetTag())){
        outDifficulty = E_Difficulty::Normal;
        return true;
    }

    if(difficultyTag.MatchesTagExact(T_Difficulty_Hard.GetTag())){
        outDifficulty = E_Difficulty::Hard;
        return true;
    }

    if(difficultyTag.MatchesTagExact(T_Difficulty_Survival.GetTag())){
        outDifficulty = E_Difficulty::Survival;
        return true;
    }

    if(difficultyTag.MatchesTagExact(T_Difficulty_Peaceful.GetTag())){
        outDifficulty = E_Difficulty::Peaceful;
        return true;
    }

    return false;
}

bool UDifficultyProfile::validateProfileSet(const TArray<const UDifficultyProfile*>& profileList, TArray<FString>& errors){
    // How many profiles name each difficulty. Index = the enum value.
    int32 countPerDifficulty[4] = {0, 0, 0, 0};

    for(const UDifficultyProfile* profile : profileList){
        if(profile == nullptr){
            continue;
        }

        E_Difficulty difficulty = E_Difficulty::Normal;
        if(!profile->tryGetDifficulty(difficulty)){
            errors.Add(FString::Printf(TEXT("Difficulty profile %s has an empty or unknown difficultyTag."), *profile->GetName()));
            continue;
        }

        countPerDifficulty[static_cast<uint8>(difficulty)]++;
    }

    const UEnum* enumType = StaticEnum<E_Difficulty>();
    for(int32 index = 0; index < 4; index++){
        const FString name = enumType->GetNameStringByValue(index);

        if(countPerDifficulty[index] == 0){
            errors.Add(FString::Printf(TEXT("No difficulty profile exists for %s."), *name));
        }else if(countPerDifficulty[index] > 1){
            errors.Add(FString::Printf(TEXT("%d difficulty profiles exist for %s; exactly one is allowed."), countPerDifficulty[index], *name));
        }
    }

    return errors.IsEmpty();
}

#if WITH_EDITOR
EDataValidationResult UDifficultyProfile::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    if(result == EDataValidationResult::NotValidated){
        result = EDataValidationResult::Valid;
    }

    E_Difficulty difficulty = E_Difficulty::Normal;
    const bool hasKnownDifficulty = tryGetDifficulty(difficulty);

    if(!hasKnownDifficulty){
        context.AddError(FText::FromString(TEXT("difficultyTag must be one of Difficulty.Normal, Difficulty.Hard, Difficulty.Survival or Difficulty.Peaceful.")));
        result = EDataValidationResult::Invalid;
    }

    // On Peaceful there are no hostile spawns and the player cannot die.
    if(hasKnownDifficulty && difficulty == E_Difficulty::Peaceful){
        if(enemiesExist){
            context.AddError(FText::FromString(TEXT("On Peaceful, enemiesExist must be false.")));
            result = EDataValidationResult::Invalid;
        }

        if(deathAllowed){
            context.AddError(FText::FromString(TEXT("On Peaceful, deathAllowed must be false.")));
            result = EDataValidationResult::Invalid;
        }
    }

    // An Essential NPC uses the floor on every difficulty, so it is at least 1 everywhere.
    if(healthFloor < 1.0f){
        context.AddError(FText::FromString(TEXT("healthFloor must be at least 1 on every profile.")));
        result = EDataValidationResult::Invalid;
    }

    if(friendlyNPCRespawnRule == E_NPCRespawnRule::AfterNSleeps && sleepCount < 1){
        context.AddError(FText::FromString(TEXT("friendlyNPCRespawnRule is AfterNSleeps, so sleepCount must be at least 1.")));
        result = EDataValidationResult::Invalid;
    }

    // Multipliers only matter where hostile enemies exist.
    if(enemiesExist){
        if(enemyHealthMultiplier <= 0.0f || enemyDamageMultiplier <= 0.0f || enemyCountMultiplier <= 0.0f){
            context.AddError(FText::FromString(TEXT("All three enemy multipliers must be greater than zero when enemiesExist is true.")));
            result = EDataValidationResult::Invalid;
        }
    }

    return result;
}
#endif
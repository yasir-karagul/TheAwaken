#include "CinematicFramework/DA_CinematicScene.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#include "LevelSequence.h"
#include "MovieScene.h"

namespace{
    // PROPOSED. How far lengthSeconds may differ from the sequence (decision 21). It must stay below the early-report tolerance in CinematicSubsystem.cpp.
    constexpr double lengthToleranceSeconds = 0.5;
}
#endif

FPrimaryAssetId UDA_CinematicScene::makeAssetId(const FGameplayTag& tag){
    return tag.IsValid() ? FPrimaryAssetId(FPrimaryAssetType("CinematicScene"), tag.GetTagName()) : FPrimaryAssetId();
}

FPrimaryAssetId UDA_CinematicScene::GetPrimaryAssetId() const{
    return makeAssetId(sceneTag);
}

#if WITH_EDITOR
EDataValidationResult UDA_CinematicScene::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const TCHAR* text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(!sceneTag.IsValid() || !sceneTag.ToString().StartsWith(TEXT("Cinematic.Scene."))){
        fail(TEXT("sceneTag must be a leaf under Cinematic.Scene"));
    }
    if(levelSequence.IsNull()){
        fail(TEXT("levelSequence is empty"));
    }
    if(lengthSeconds <= 0.0f || safetyMarginSeconds < 0.0f){
        fail(TEXT("lengthSeconds must be above 0 and safetyMarginSeconds must not be negative"));
    }
    // lengthSeconds must match the sequence. Shorter: the safety limit would cut the scene. Longer: the host would refuse the end report as too early (decision 21).
    const ULevelSequence* sequence = levelSequence.LoadSynchronous();
    const UMovieScene* movieScene = sequence != nullptr ? sequence->GetMovieScene() : nullptr;
    if(movieScene != nullptr){
        const FFrameNumber frames = movieScene->GetPlaybackRange().Size<FFrameNumber>();
        const double sequenceSeconds = movieScene->GetTickResolution().AsSeconds(FFrameTime(frames));
        if(FMath::Abs(lengthSeconds - sequenceSeconds) > lengthToleranceSeconds){
            fail(TEXT("lengthSeconds must match the Level Sequence length: shorter cuts the scene at the safety limit, longer makes the host refuse the end report as too early"));
        }
    }
    return result;
}
#endif

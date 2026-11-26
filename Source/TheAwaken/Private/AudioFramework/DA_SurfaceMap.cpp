#include "AudioFramework/DA_SurfaceMap.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const FS_SurfaceEntry* UDA_SurfaceMap::findEntry(const UPhysicalMaterial* material) const{
    if(material == nullptr){
        return nullptr;
    }
    const FSoftObjectPath materialPath(material);
    for(const FS_SurfaceEntry& entry : entries){
        if(entry.material.ToSoftObjectPath() == materialPath){
            return &entry;
        }
    }
    return nullptr;
}

#if WITH_EDITOR
EDataValidationResult UDA_SurfaceMap::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };

    static const FGameplayTag surfaceRoot = FGameplayTag::RequestGameplayTag(TEXT("Audio.Surface"), false);
    auto isSurfaceTag = [](const FGameplayTag& tag){
        return tag.IsValid() && surfaceRoot.IsValid() && tag.MatchesTag(surfaceRoot) && !tag.MatchesTagExact(surfaceRoot);
    };

    if(!isSurfaceTag(defaultSurface)){
        fail(TEXT("defaultSurface must be a tag under Audio.Surface. It is used when the trace finds no known material."));
    }

    TSet<FSoftObjectPath> seen;
    for(int32 i = 0; i < entries.Num(); ++i){
        const FS_SurfaceEntry& entry = entries[i];
        if(entry.material.IsNull()){
            fail(FString::Printf(TEXT("entries[%d] has no material."), i));
            continue;
        }
        if(!isSurfaceTag(entry.surfaceTag)){
            fail(FString::Printf(TEXT("entries[%d] needs a surfaceTag under Audio.Surface."), i));
        }
        if(seen.Contains(entry.material.ToSoftObjectPath())){
            fail(FString::Printf(TEXT("entries[%d]: the material %s is listed twice."), i, *entry.material.ToString()));
        }
        seen.Add(entry.material.ToSoftObjectPath());
    }
    return result;
}
#endif

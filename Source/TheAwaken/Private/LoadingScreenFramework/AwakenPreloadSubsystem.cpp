#include "LoadingScreenFramework/AwakenPreloadSubsystem.h"
#include "Engine/AssetManager.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogAwakenPreload, Log, All);

namespace{
    const FName moduleScriptPackage(TEXT("/Script/TheAwaken"));

    bool isModuleClass(const UClass* type){
        for(const UClass* cursor = type; cursor != nullptr; cursor = cursor->GetSuperClass()){
            if(cursor->GetOutermost()->GetFName() == moduleScriptPackage){
                return true;
            }
        }
        return false;
    }

    void addPath(const FSoftObjectPath& path, TArray<FSoftObjectPath>& outPaths){
        if(path.IsValid()){
            outPaths.AddUnique(path);
        }
    }

    void collectFromValue(const FProperty* property, const void* value, TArray<FSoftObjectPath>& outPaths, int32 depth);

    void collectFromStruct(const UStruct* type, const void* container, TArray<FSoftObjectPath>& outPaths, int32 depth){
        if(depth > 4){
            return;   // deep enough for every data layout in the project; guards against cycles
        }
        for(TFieldIterator<FProperty> iterator(type); iterator; ++iterator){
            const FProperty* property = *iterator;
            for(int32 index = 0; index < property->ArrayDim; index++){
                collectFromValue(property, property->ContainerPtrToValuePtr<void>(container, index), outPaths, depth);
            }
        }
    }

    void collectFromValue(const FProperty* property, const void* value, TArray<FSoftObjectPath>& outPaths, int32 depth){
        if(const FSoftObjectProperty* soft = CastField<FSoftObjectProperty>(property)){   // also FSoftClassProperty
            addPath(soft->GetPropertyValue(value).ToSoftObjectPath(), outPaths);
        }else if(const FStructProperty* structProperty = CastField<FStructProperty>(property)){
            if(structProperty->Struct == TBaseStructure<FSoftObjectPath>::Get() || structProperty->Struct == TBaseStructure<FSoftClassPath>::Get()){
                addPath(*static_cast<const FSoftObjectPath*>(value), outPaths);
            }else{
                collectFromStruct(structProperty->Struct, value, outPaths, depth + 1);
            }
        }else if(const FArrayProperty* arrayProperty = CastField<FArrayProperty>(property)){
            FScriptArrayHelper helper(arrayProperty, value);
            for(int32 index = 0; index < helper.Num(); index++){
                collectFromValue(arrayProperty->Inner, helper.GetRawPtr(index), outPaths, depth + 1);
            }
        }else if(const FSetProperty* setProperty = CastField<FSetProperty>(property)){
            FScriptSetHelper helper(setProperty, value);
            for(FScriptSetHelper::FIterator iterator(helper); iterator; ++iterator){
                collectFromValue(setProperty->ElementProp, helper.GetElementPtr(iterator), outPaths, depth + 1);
            }
        }else if(const FMapProperty* mapProperty = CastField<FMapProperty>(property)){
            FScriptMapHelper helper(mapProperty, value);
            for(FScriptMapHelper::FIterator iterator(helper); iterator; ++iterator){
                collectFromValue(mapProperty->KeyProp, helper.GetKeyPtr(iterator), outPaths, depth + 1);
                collectFromValue(mapProperty->ValueProp, helper.GetValuePtr(iterator), outPaths, depth + 1);
            }
        }
    }
}

void UAwakenPreloadSubsystem::collectSoftPaths(const UObject* object, TArray<FSoftObjectPath>& outPaths){
    if(object != nullptr){
        collectFromStruct(object->GetClass(), object, outPaths, 0);
    }
}

UAwakenPreloadSubsystem* UAwakenPreloadSubsystem::get(const UObject* worldContext){
    UGameInstance* gameInstance = worldContext != nullptr ? UGameplayStatics::GetGameInstance(worldContext) : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UAwakenPreloadSubsystem>() : nullptr;
}

void UAwakenPreloadSubsystem::Deinitialize(){
    if(phaseOneHandle.IsValid()){
        phaseOneHandle->CancelHandle();
    }
    if(phaseTwoHandle.IsValid()){
        phaseTwoHandle->CancelHandle();
    }
    phaseOneHandle.Reset();
    phaseTwoHandle.Reset();
    Super::Deinitialize();
}

void UAwakenPreloadSubsystem::beginPreload(){
    if(preloadStarted || !UAssetManager::IsInitialized()){
        preloadComplete = preloadComplete || !UAssetManager::IsInitialized();
        return;
    }
    preloadStarted = true;
    UAssetManager& assetManager = UAssetManager::Get();

    // Phase 1a: every primary data asset of this module (items, pieces, recipes, NPC profiles, tree types, effect definitions...).
    TArray<FPrimaryAssetTypeInfo> types;
    assetManager.GetPrimaryAssetTypeInfoList(types);
    for(const FPrimaryAssetTypeInfo& info : types){
        const UClass* baseClass = info.AssetBaseClassLoaded != nullptr ? info.AssetBaseClassLoaded.Get() : nullptr;
        if(baseClass == nullptr || !isModuleClass(baseClass)){
            continue;
        }
        TArray<FPrimaryAssetId> ids;
        assetManager.GetPrimaryAssetIdList(info.PrimaryAssetType, ids);
        for(const FPrimaryAssetId& id : ids){
            addPath(assetManager.GetPrimaryAssetPath(id), phaseOnePaths);
        }
    }
    // Phase 1b: what the module's settings name (mesh pool, movement tuning, damage table, UI config, screen registry, loading table...).
    for(TObjectIterator<UClass> iterator; iterator; ++iterator){
        UClass* settingsClass = *iterator;
        if(!settingsClass->IsChildOf(UDeveloperSettings::StaticClass()) || settingsClass->HasAnyClassFlags(CLASS_Abstract) || !isModuleClass(settingsClass)){
            continue;
        }
        collectSoftPaths(settingsClass->GetDefaultObject(), phaseOnePaths);
    }
    UE_LOG(LogAwakenPreload, Log, TEXT("Preload phase 1: %d data asset(s) and setting reference(s)."), phaseOnePaths.Num());
    if(phaseOnePaths.IsEmpty()){
        onPhaseOneLoaded();
        return;
    }
    phaseOneHandle = assetManager.GetStreamableManager().RequestAsyncLoad(phaseOnePaths,
        FStreamableDelegate::CreateUObject(this, &UAwakenPreloadSubsystem::onPhaseOneLoaded), FStreamableManager::AsyncLoadHighPriority);
    if(!phaseOneHandle.IsValid()){
        onPhaseOneLoaded();   // everything was already loaded or nothing could be found
    }
}

void UAwakenPreloadSubsystem::onPhaseOneLoaded(){
    // Phase 2: the meshes, classes, effects and trees the loaded data assets name.
    TArray<FSoftObjectPath> phaseTwoPaths;
    for(const FSoftObjectPath& path : phaseOnePaths){
        if(const UObject* loaded = path.ResolveObject()){
            collectSoftPaths(loaded, phaseTwoPaths);
        }
    }
    phaseTwoPaths.RemoveAll([this](const FSoftObjectPath& path){
        return phaseOnePaths.Contains(path);
    });
    preloadedCount = phaseOnePaths.Num() + phaseTwoPaths.Num();
    UE_LOG(LogAwakenPreload, Log, TEXT("Preload phase 2: %d asset(s) named by the data."), phaseTwoPaths.Num());
    if(phaseTwoPaths.IsEmpty()){
        onPhaseTwoLoaded();
        return;
    }
    phaseTwoHandle = UAssetManager::Get().GetStreamableManager().RequestAsyncLoad(phaseTwoPaths,
        FStreamableDelegate::CreateUObject(this, &UAwakenPreloadSubsystem::onPhaseTwoLoaded), FStreamableManager::AsyncLoadHighPriority);
    if(!phaseTwoHandle.IsValid()){
        onPhaseTwoLoaded();
    }
}

void UAwakenPreloadSubsystem::onPhaseTwoLoaded(){
    preloadComplete = true;
    UE_LOG(LogAwakenPreload, Log, TEXT("Preload done: %d asset(s) held for the session."), preloadedCount);
}

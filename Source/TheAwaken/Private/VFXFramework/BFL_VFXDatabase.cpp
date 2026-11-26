#include "VFXFramework/BFL_VFXDatabase.h"

#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "VFXFramework/DA_VFXEffectDefinition.h"
#include "VFXFramework/VFXLog.h"
#include "VFXFramework/VFXSubsystem.h"

int32 UBFL_VFXDatabase::loadDefinitions(TArray<UDA_VFXEffectDefinition*>& definitions, TSharedPtr<FStreamableHandle>& handle){
    definitions.Reset();
    handle.Reset();

    if(!UAssetManager::IsInitialized()){
        UE_LOG(LogAwakenVFX, Error, TEXT("The Asset Manager is not initialized. No effect definitions were loaded."));
        return 0;
    }

    UAssetManager& manager = UAssetManager::Get();

    TArray<FPrimaryAssetId> assetIds;
    manager.GetPrimaryAssetIdList(UDA_VFXEffectDefinition::getPrimaryAssetType(), assetIds);

    if(assetIds.Num() == 0){
        UE_LOG(LogAwakenVFX, Warning, TEXT("No effect definitions found. Register the VFXEffect primary asset type in Project Settings > Asset Manager (Step 12)."));
        return 0;
    }

    // Definitions are small: the Niagara systems inside them are soft references, so loading all is cheap.
    handle = manager.LoadPrimaryAssets(assetIds);
    if(handle.IsValid()){
        handle->WaitUntilComplete();
    }

    for(const FPrimaryAssetId& assetId : assetIds){
        UDA_VFXEffectDefinition* definition = manager.GetPrimaryAssetObject<UDA_VFXEffectDefinition>(assetId);
        if(definition != nullptr){
            definitions.Add(definition);
        }
    }

    return definitions.Num();
}

UDA_VFXEffectDefinition* UBFL_VFXDatabase::findDefinition(const UObject* worldContextObject, FGameplayTag effectTag){
    if(GEngine == nullptr){
        return nullptr;
    }

    UWorld* world = GEngine->GetWorldFromContextObject(worldContextObject, EGetWorldErrorMode::ReturnNull);
    if(world == nullptr){
        return nullptr;
    }

    UVFXSubsystem* subsystem = world->GetSubsystem<UVFXSubsystem>();
    if(subsystem == nullptr){
        return nullptr;
    }

    return subsystem->getDefinition(effectTag);
}

bool UBFL_VFXDatabase::isEffectRegistered(const UObject* worldContextObject, FGameplayTag effectTag){
    return findDefinition(worldContextObject, effectTag) != nullptr;
}

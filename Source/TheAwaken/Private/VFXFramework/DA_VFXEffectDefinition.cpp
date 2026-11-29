#include "VFXFramework/DA_VFXEffectDefinition.h"

#include "NiagaraSystem.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/DataValidation.h"
#endif

FPrimaryAssetType UDA_VFXEffectDefinition::getPrimaryAssetType(){
    return FPrimaryAssetType(FName(TEXT("VFXEffect")));
}

FPrimaryAssetId UDA_VFXEffectDefinition::GetPrimaryAssetId() const{
    if(HasAnyFlags(RF_ClassDefaultObject)){
        return Super::GetPrimaryAssetId();
    }

    return FPrimaryAssetId(getPrimaryAssetType(), GetFName());
}

#if WITH_EDITOR
const UDA_VFXEffectDefinition* UDA_VFXEffectDefinition::findDefinitionInEditor(const FGameplayTag& effectTag){
    if(!effectTag.IsValid()){
        return nullptr;
    }

    FAssetRegistryModule& registryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
    TArray<FAssetData> assets;
    registryModule.Get().GetAssetsByClass(UDA_VFXEffectDefinition::StaticClass()->GetClassPathName(), assets, true);

    for(const FAssetData& asset : assets){
        const UDA_VFXEffectDefinition* definition = Cast<UDA_VFXEffectDefinition>(asset.GetAsset());
        if(definition != nullptr && definition->effectTag == effectTag){
            return definition;
        }
    }

    return nullptr;
}

EDataValidationResult UDA_VFXEffectDefinition::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = CombineDataValidationResults(Super::IsDataValid(context), EDataValidationResult::Valid);

    FAssetRegistryModule& registryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));

    // Required: a tag under VFX.Effect.
    if(!effectTag.IsValid()){
        context.AddError(FText::FromString(TEXT("effectTag is empty.")));
        result = EDataValidationResult::Invalid;
    }else if(!effectTag.ToString().StartsWith(TEXT("VFX.Effect."))){
        context.AddError(FText::FromString(TEXT("effectTag must be a leaf under VFX.Effect.")));
        result = EDataValidationResult::Invalid;
    }

    // Required: the Niagara system, and it must exist.
    if(niagaraSystem.IsNull()){
        context.AddError(FText::FromString(TEXT("niagaraSystem is empty.")));
        result = EDataValidationResult::Invalid;
    }else{
        const FAssetData systemAsset = registryModule.Get().GetAssetByObjectPath(niagaraSystem.ToSoftObjectPath());
        if(!systemAsset.IsValid()){
            context.AddError(FText::FromString(FString::Printf(TEXT("niagaraSystem points to an asset that does not exist: %s."), *niagaraSystem.ToString())));
            result = EDataValidationResult::Invalid;
        }
    }

    // Optional, but if set it must be a category.
    if(category.IsValid() && !category.ToString().StartsWith(TEXT("VFX.Category."))){
        context.AddError(FText::FromString(TEXT("category must be a leaf under VFX.Category.")));
        result = EDataValidationResult::Invalid;
    }

    // Persistent effects come from an owner's state callback, never from a one-shot event (Doc R15 3.4).
    if(lifetimeMode == E_EffectLifetimeMode::Persistent && cosmeticTriggers.Num() > 0){
        context.AddError(FText::FromString(TEXT("A Persistent effect cannot have cosmetic triggers. Persistent effects are asked for by the owner's state callback.")));
        result = EDataValidationResult::Invalid;
    }

    for(const FS_VFXCosmeticTrigger& trigger : cosmeticTriggers){
        if(!trigger.eventTag.IsValid() || !trigger.eventTag.ToString().StartsWith(TEXT("Cosmetic.Event."))){
            context.AddError(FText::FromString(TEXT("A cosmetic trigger needs an eventTag under Cosmetic.Event.")));
            result = EDataValidationResult::Invalid;
        }

        if(!trigger.sourceTag.IsValid() || !trigger.sourceTag.ToString().StartsWith(TEXT("VFX.Source."))){
            context.AddError(FText::FromString(TEXT("A cosmetic trigger needs a sourceTag under VFX.Source.")));
            result = EDataValidationResult::Invalid;
        }
    }

    // Naming convention: DA_VFXEffect_*.
    if(!GetName().StartsWith(TEXT("DA_VFXEffect_"))){
        context.AddWarning(FText::FromString(TEXT("The asset name should start with DA_VFXEffect_.")));
    }

    // Duplicate tag: another definition may not use the same effectTag.
    if(effectTag.IsValid()){
        TArray<FAssetData> assets;
        registryModule.Get().GetAssetsByClass(UDA_VFXEffectDefinition::StaticClass()->GetClassPathName(), assets, true);

        for(const FAssetData& asset : assets){
            if(asset.GetSoftObjectPath() == FSoftObjectPath(this)){
                continue;
            }

            const UDA_VFXEffectDefinition* other = Cast<UDA_VFXEffectDefinition>(asset.GetAsset());
            if(other != nullptr && other->effectTag == effectTag){
                context.AddError(FText::FromString(FString::Printf(TEXT("effectTag %s is also used by %s."), *effectTag.ToString(), *asset.AssetName.ToString())));
                result = EDataValidationResult::Invalid;
            }
        }
    }

    return result;
}
#endif

#include "CharacterAnimationFramework/CharacterAnimationValidation.h"
#include "CharacterAnimationFramework/DA_CharacterMeshPool.h"
#include "CharacterAnimationFramework/DA_ClimbAnimSet.h"
#include "CharacterAnimationFramework/DA_ClimbKind.h"
#include "CharacterAnimationFramework/DA_ContextMontageMapping.h"
#include "CharacterAnimationFramework/DA_MovementTuning.h"
#include "CharacterAnimationFramework/DA_WeaponAnimSet.h"
#include "CharacterAnimationFramework/UCharacterAnimationSettings.h"
#include "CharacterAnimationFramework/02Tags/T_CharacterAnimationFramework.h"
#include "Engine/AssetManager.h"
#include "GameplayTagsManager.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

namespace CharacterAnimationValidationLocal{
    void checkAsset(const UObject* asset, TArray<FString>& outErrors){
#if WITH_EDITOR
        if(asset == nullptr){
            return;
        }
        FDataValidationContext context;
        if(asset->IsDataValid(context) == EDataValidationResult::Invalid){
            TArray<FText> warnings;
            TArray<FText> errors;
            context.SplitIssues(warnings, errors);
            for(const FText& error : errors){
                outErrors.Add(FString::Printf(TEXT("%s: %s"), *asset->GetName(), *error.ToString()));
            }
        }
#endif
    }

    template<typename AssetClass>
    TArray<const AssetClass*> loadAll(const FPrimaryAssetType& type){
        TArray<const AssetClass*> result;
        UAssetManager* manager = UAssetManager::GetIfInitialized();
        if(manager == nullptr){
            return result;
        }
        TArray<FPrimaryAssetId> ids;
        manager->GetPrimaryAssetIdList(type, ids);
        for(const FPrimaryAssetId& id : ids){
            if(const AssetClass* asset = Cast<AssetClass>(manager->GetPrimaryAssetPath(id).TryLoad())){
                result.Add(asset);
            }
        }
        return result;
    }
}

int32 FCharacterAnimationValidation::validateAll(TArray<FString>& outErrors){
    using namespace CharacterAnimationValidationLocal;
    outErrors.Reset();
    const UCharacterAnimationSettings* settings = UCharacterAnimationSettings::get();
    if(settings->meshPool.IsNull() || settings->movementTuning.IsNull() || settings->contextMontageMapping.IsNull()){
        outErrors.Add(TEXT("Project Settings > Awaken Character Animation: the mesh pool, the movement tuning and the context montage mapping must all be set"));
    }
    checkAsset(settings->loadMeshPool(), outErrors);
    checkAsset(settings->loadMovementTuning(), outErrors);
    checkAsset(settings->loadContextMontageMapping(), outErrors);

    // One DA_WeaponAnimSet per E_WeaponType other than None (3.2).
    const TArray<const UDA_WeaponAnimSet*> sets = loadAll<UDA_WeaponAnimSet>(UDA_WeaponAnimSet::getPrimaryAssetType());
    const UEnum* weaponEnum = StaticEnum<E_WeaponType>();
    for(int32 index = 0; index < weaponEnum->NumEnums() - 1; index++){
        const E_WeaponType type = static_cast<E_WeaponType>(weaponEnum->GetValueByIndex(index));
        if(type == E_WeaponType::None){
            continue;
        }
        const bool hasSet = sets.ContainsByPredicate([type](const UDA_WeaponAnimSet* set){
            return set->weaponType == type;
        });
        if(!hasSet){
            outErrors.Add(FString::Printf(TEXT("E_WeaponType %s has no DA_WeaponAnimSet (3.2)"), *weaponEnum->GetNameStringByIndex(index)));
        }
    }
    for(const UDA_WeaponAnimSet* set : sets){
        checkAsset(set, outErrors);
    }

    // Every Locomotion.ClimbKind leaf has one DA_ClimbKind; no two assets share a kindTag (3.17).
    const TArray<const UDA_ClimbKind*> kinds = loadAll<UDA_ClimbKind>(UDA_ClimbKind::getPrimaryAssetType());
    TSet<FGameplayTag> seen;
    for(const UDA_ClimbKind* kind : kinds){
        if(seen.Contains(kind->kindTag)){
            outErrors.Add(FString::Printf(TEXT("two DA_ClimbKind assets share %s"), *kind->kindTag.ToString()));
        }
        seen.Add(kind->kindTag);
        checkAsset(kind, outErrors);
        checkAsset(kind->animSet.LoadSynchronous(), outErrors);
    }
    for(const FGameplayTag& leaf : {T_Locomotion_ClimbKind_Ladder.GetTag(), T_Locomotion_ClimbKind_Rope.GetTag()}){
        if(!seen.Contains(leaf)){
            outErrors.Add(FString::Printf(TEXT("%s has no DA_ClimbKind (3.17)"), *leaf.ToString()));
        }
    }
    return outErrors.Num();
}

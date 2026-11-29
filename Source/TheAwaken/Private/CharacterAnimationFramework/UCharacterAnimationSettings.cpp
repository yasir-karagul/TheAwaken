#include "CharacterAnimationFramework/UCharacterAnimationSettings.h"
#include "CharacterAnimationFramework/DA_CharacterMeshPool.h"
#include "CharacterAnimationFramework/DA_ClimbKind.h"
#include "CharacterAnimationFramework/DA_ContextMontageMapping.h"
#include "CharacterAnimationFramework/DA_MovementTuning.h"
#include "CharacterAnimationFramework/DA_WeaponAnimSet.h"
#include "Engine/AssetManager.h"

namespace CharacterAnimationSettingsCache{
    // Kinds made in a test world, found before the Asset Manager list.
    TArray<TWeakObjectPtr<const UDA_ClimbKind>> testKinds;

    template<typename AssetClass>
    void forEachAsset(const FPrimaryAssetType& type, TFunctionRef<bool(const AssetClass&)> visit){
        UAssetManager* manager = UAssetManager::GetIfInitialized();
        if(manager == nullptr){
            return;
        }
        TArray<FPrimaryAssetId> ids;
        manager->GetPrimaryAssetIdList(type, ids);
        for(const FPrimaryAssetId& id : ids){
            const AssetClass* asset = Cast<AssetClass>(manager->GetPrimaryAssetPath(id).TryLoad());
            if(asset != nullptr && visit(*asset)){
                return;
            }
        }
    }
}

UCharacterAnimationSettings::UCharacterAnimationSettings(){
    CategoryName = TEXT("Game");
}

const UDA_CharacterMeshPool* UCharacterAnimationSettings::loadMeshPool() const{
    return meshPool.LoadSynchronous();
}

const UDA_MovementTuning* UCharacterAnimationSettings::loadMovementTuning() const{
    return movementTuning.LoadSynchronous();
}

const UDA_ContextMontageMapping* UCharacterAnimationSettings::loadContextMontageMapping() const{
    return contextMontageMapping.LoadSynchronous();
}

const UDA_ClimbKind* UCharacterAnimationSettings::findClimbKind(const FGameplayTag& kindTag){
    if(!kindTag.IsValid()){
        return nullptr;
    }
    for(const TWeakObjectPtr<const UDA_ClimbKind>& kind : CharacterAnimationSettingsCache::testKinds){
        if(kind.IsValid() && kind->kindTag == kindTag){
            return kind.Get();
        }
    }
    const UDA_ClimbKind* found = nullptr;
    CharacterAnimationSettingsCache::forEachAsset<UDA_ClimbKind>(UDA_ClimbKind::getPrimaryAssetType(), [&found, &kindTag](const UDA_ClimbKind& kind){
        if(kind.kindTag == kindTag){
            found = &kind;
            return true;
        }
        return false;
    });
    return found;
}

const UDA_WeaponAnimSet* UCharacterAnimationSettings::findWeaponAnimSet(E_WeaponType weaponType){
    const E_WeaponType resolved = weaponType == E_WeaponType::None ? E_WeaponType::Melee : weaponType;
    const UDA_WeaponAnimSet* found = nullptr;
    CharacterAnimationSettingsCache::forEachAsset<UDA_WeaponAnimSet>(UDA_WeaponAnimSet::getPrimaryAssetType(), [&found, resolved](const UDA_WeaponAnimSet& set){
        if(set.weaponType == resolved){
            found = &set;
            return true;
        }
        return false;
    });
    return found;
}

void UCharacterAnimationSettings::registerClimbKindForTest(const UDA_ClimbKind* kind){
    CharacterAnimationSettingsCache::testKinds.Add(kind);
}

void UCharacterAnimationSettings::resetForTest(){
    CharacterAnimationSettingsCache::testKinds.Reset();
}

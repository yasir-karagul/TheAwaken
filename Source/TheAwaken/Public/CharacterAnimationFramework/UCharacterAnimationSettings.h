#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "ItemInventoryFramework/00Enums/E_ItemInventoryFramework.h"
#include "UCharacterAnimationSettings.generated.h"

class UDA_CharacterMeshPool;
class UDA_ClimbKind;
class UDA_ContextMontageMapping;
class UDA_MovementTuning;
class UDA_WeaponAnimSet;

// PROPOSED (guide, problem 31): Project Settings -> Game -> Awaken Character Animation. Nothing is read from a Blueprint class default.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Character Animation"))
class THEAWAKEN_API UCharacterAnimationSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UCharacterAnimationSettings();

    static const UCharacterAnimationSettings* get(){
        return GetDefault<UCharacterAnimationSettings>();
    }

    UPROPERTY(Config, EditAnywhere, Category = "Data") TSoftObjectPtr<UDA_CharacterMeshPool> meshPool;
    UPROPERTY(Config, EditAnywhere, Category = "Data") TSoftObjectPtr<UDA_MovementTuning> movementTuning;
    UPROPERTY(Config, EditAnywhere, Category = "Data") TSoftObjectPtr<UDA_ContextMontageMapping> contextMontageMapping;

    const UDA_CharacterMeshPool* loadMeshPool() const;
    const UDA_MovementTuning* loadMovementTuning() const;
    const UDA_ContextMontageMapping* loadContextMontageMapping() const;

    // The climb kind asset of a Locomotion.ClimbKind tag (asset type ClimbKind, scanned by the Asset Manager). Null when none.
    static const UDA_ClimbKind* findClimbKind(const FGameplayTag& kindTag);
    // The weapon animation set of a type (asset type WeaponAnimSet). None resolves to Melee (Unarmed, Step 12).
    static const UDA_WeaponAnimSet* findWeaponAnimSet(E_WeaponType weaponType);
    // Tests: the kinds and sets made in a test world, used before the Asset Manager list.
    static void registerClimbKindForTest(const UDA_ClimbKind* kind);
    static void resetForTest();
};

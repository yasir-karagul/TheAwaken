#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ItemInventoryFramework/00Enums/E_ItemInventoryFramework.h"
#include "DA_WeaponAnimSet.generated.h"

class UAnimInstance;
class UAnimMontage;

// R07 3.2: one set per E_WeaponType (not per item). None resolves to Unarmed, which is a Melee weapon (Step 12).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_WeaponAnimSet : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("WeaponAnimSet"));
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), GetFName());
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") E_WeaponType weaponType = E_WeaponType::Melee;
    // The linked animation layer (LinkAnimClassLayers).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") TSoftClassPtr<UAnimInstance> animLayer;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") TArray<TSoftObjectPtr<UAnimMontage>> attackMontages;
    // Bow, Crossbow.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") TSoftObjectPtr<UAnimMontage> drawMontage;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") TSoftObjectPtr<UAnimMontage> releaseMontage;
    // Crossbow, Firearm.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") TSoftObjectPtr<UAnimMontage> reloadMontage;
    // Firearm.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") TSoftObjectPtr<UAnimMontage> shotMontage;
    // R07 3.10: when the weapon breaks.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") TSoftObjectPtr<UAnimMontage> breakMontage;
};

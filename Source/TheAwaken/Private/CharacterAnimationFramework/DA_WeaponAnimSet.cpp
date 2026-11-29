#include "CharacterAnimationFramework/DA_WeaponAnimSet.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_WeaponAnimSet::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    if(weaponType == E_WeaponType::None){
        context.AddError(FText::FromString(TEXT("weaponType None has no set of its own: it resolves to Melee (Unarmed, Step 12).")));
        result = EDataValidationResult::Invalid;
    }
    if(animLayer.IsNull()){
        context.AddError(FText::FromString(TEXT("the animation layer is empty (R07 3.2).")));
        result = EDataValidationResult::Invalid;
    }
    return result;
}
#endif

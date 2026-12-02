#include "CharacterAnimationFramework/DA_CharacterMeshPool.h"

#if WITH_EDITOR
#include "Engine/SkeletalMesh.h"
#include "Misc/DataValidation.h"

EDataValidationResult UDA_CharacterMeshPool::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(meshes.Num() == 0){
        fail(TEXT("the mesh pool is empty (R07 3.1)."));
    }
    const USkeleton* skeleton = projectSkeleton.LoadSynchronous();
    for(int32 index = 0; index < meshes.Num(); index++){
        if(meshes[index].IsNull()){
            fail(FString::Printf(TEXT("mesh %d is empty."), index));
            continue;
        }
        const USkeletalMesh* mesh = meshes[index].LoadSynchronous();
        if(mesh != nullptr && skeleton != nullptr && mesh->GetSkeleton() != skeleton){
            fail(FString::Printf(TEXT("mesh %d (%s) does not use the project skeleton."), index, *mesh->GetName()));
        }
    }
    return result;
}
#endif

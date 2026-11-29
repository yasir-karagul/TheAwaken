#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"
#include "AnimNotify_VFX.generated.h"

UCLASS()
class THEAWAKEN_API UAnimNotify_VFX : public UAnimNotify{
    GENERATED_BODY()

public:
    UAnimNotify_VFX();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Effect"))
    FGameplayTag effectTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Source"))
    FGameplayTag sourceTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX")
    FName socket;

    // Offset from the socket (or the actor root when there is no socket).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX")
    FVector locationOffset = FVector::ZeroVector;

    virtual void Notify(USkeletalMeshComponent* meshComponent, UAnimSequenceBase* animation, const FAnimNotifyEventReference& eventReference) override;
    virtual FString GetNotifyName_Implementation() const override;
};

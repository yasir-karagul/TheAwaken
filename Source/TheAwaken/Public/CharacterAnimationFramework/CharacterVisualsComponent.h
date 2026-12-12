#pragma once

#include "CoreMinimal.h"
#include "GameFrameworkClassTable/MessageFanOutSubsystem.h"
#include "Components/ActorComponent.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "CharacterVisualsComponent.generated.h"

class APlayerState;
class UPrimitiveComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
struct FS_ArmorChangedMessage;
struct FS_ClothesChangedMessage;

// PROPOSED (guide, Steps 4 and 14): what a character wears and holds, on every machine. It never decides anything: it follows the
// Equipment messages (local on every machine, Doc R05), the held item (UHeldItemComponent, COND_None) and the cosmetic mesh.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UCharacterVisualsComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UCharacterVisualsComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    // The Character hands over its outfit mesh (created in its constructor, follows the body by leader pose).
    void setOutfitMesh(USkeletalMeshComponent* newOutfitMesh);
    // Step 4: the body mesh changed (cosmetic mesh assigned). Re-applies leader pose and the owner's head hiding.
    void onBodyMeshChanged();
    // Reads the current equipment once (a message that fired before this component started is lost, Doc B04 3.4).
    void refreshAll();
    // Parts attached to the head (a helmet): hidden from the owner's own camera.
    void addHeadAttachedPart(UPrimitiveComponent* part);

    UStaticMeshComponent* getHeldItemMesh() const{
        return heldItemMesh;
    }

protected:
    UFUNCTION()
    void onHeldItemChanged();
    void onArmorMessage(FGameplayTag channel, const FS_ArmorChangedMessage& message);
    void onClothesMessage(FGameplayTag channel, const FS_ClothesChangedMessage& message);
    void refreshClothes();
    void refreshArmor();
    void refreshHeldItem();
    APlayerState* getOwnerPlayerState() const;
    USkeletalMeshComponent* getBodyMesh() const;

    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> outfitMesh;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> heldItemMesh;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> armorMeshes;
    UPROPERTY(Transient) TArray<TObjectPtr<UPrimitiveComponent>> headAttachedParts;
    FAwakenFanOutHandle armorEquippedHandle;   // FIX-9: keyed by this character (the message player's pawn)
    FAwakenFanOutHandle armorUnequippedHandle;
    FAwakenFanOutHandle clothesHandle;
};

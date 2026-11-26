#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Engine/StreamableManager.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "VFXFramework/00Enums/E_VFXFramework.h"
#include "VFXFramework/01Structs/S_VFXFramework.h"
#include "VFXSubsystem.generated.h"

class AActor;
class UDA_VFXEffectDefinition;
class UNiagaraComponent;
class USceneComponent;

UCLASS()
class THEAWAKEN_API UVFXSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    // ---- Commands ----

    // The one entry point (Doc R15 section 4). owner is the object that started the effect:
    // it is what destroyAllForSource matches. Pass nullptr for a one-shot nobody will clean up.
    UFUNCTION(BlueprintCallable, Category="VFX", meta=(AdvancedDisplay="owner"))
    FS_EffectHandle requestEffect(FGameplayTag effectTag, const FTransform& transform, AActor* attachTarget, FName socket, FGameplayTag sourceTag, UObject* owner = nullptr);

    UFUNCTION(BlueprintCallable, Category="VFX", meta=(AdvancedDisplay="owner"))
    FS_EffectHandle spawnEffect(const UDA_VFXEffectDefinition* definition, const FTransform& transform, AActor* attachTarget, FName socket, FGameplayTag sourceTag, UObject* owner = nullptr);

    UFUNCTION(BlueprintCallable, Category="VFX")
    void destroyEffect(const FS_EffectHandle& handle, bool immediate = false);

    UFUNCTION(BlueprintCallable, Category="VFX")
    void attachEffect(const FS_EffectHandle& handle, AActor* target, FName socket);

    UFUNCTION(BlueprintCallable, Category="VFX")
    void detachEffect(const FS_EffectHandle& handle);

    // Owner-scoped cleanup (designer-approved, Index A112). Returns the number of effects removed.
    UFUNCTION(BlueprintCallable, Category="VFX")
    int32 destroyAllForSource(FGameplayTag sourceTag, UObject* owner);

    // Cleanup by tag alone. World teardown and dev tools only. Returns the number removed.
    UFUNCTION(BlueprintCallable, Category="VFX")
    int32 destroyAllForSourceTag(FGameplayTag sourceTag, bool immediate = true);

    UFUNCTION(BlueprintCallable, Category="VFX")
    void setEffectFloat(const FS_EffectHandle& handle, FName parameterName, float value);

    UFUNCTION(BlueprintCallable, Category="VFX")
    void setEffectVector(const FS_EffectHandle& handle, FName parameterName, FVector value);

    // ---- Queries ----

    UFUNCTION(BlueprintPure, Category="VFX")
    bool isEffectActive(const FS_EffectHandle& handle) const;

    UFUNCTION(BlueprintPure, Category="VFX")
    int32 getRegisteredEffectCount() const;

    UFUNCTION(BlueprintPure, Category="VFX")
    int32 getActiveEffectCount() const;

    // Tag to definition. Null when unregistered.
    UDA_VFXEffectDefinition* getDefinition(FGameplayTag effectTag) const;

    // Every definition that has a cosmetic trigger for this event tag (used by the bridge in Step 16).
    void getCosmeticDefinitions(FGameplayTag eventTag, TArray<UDA_VFXEffectDefinition*>& outDefinitions) const;

private:
    bool isDedicatedServer() const;
    FString getRoleName() const;
    FS_EffectHandle refuse(FGameplayTag reason, FGameplayTag effectTag, FGameplayTag sourceTag) const;
    bool wouldExceedBudget(const UDA_VFXEffectDefinition& definition) const;
    USceneComponent* resolveAttachComponent(AActor* target, FGameplayTag effectTag, FName& socket) const;
    void pruneInactive();
    void stopEffect(FS_ActiveEffect& active, bool immediate);
    void buildIndexes();
    void bindAttachedActor(FS_ActiveEffect& active, AActor* actor);

    // An attached effect lives and dies with the actor it is attached to.
    UFUNCTION()
    void onAttachedActorEndPlay(AActor* actor, EEndPlayReason::Type endPlayReason);

    // The loaded definitions by tag. Transient: rebuilt on every world start.
    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UDA_VFXEffectDefinition>> definitions;

    // Cosmetic event tag to the definitions that react to it. Weak: the map above keeps them alive.
    TMultiMap<FGameplayTag, TWeakObjectPtr<UDA_VFXEffectDefinition>> cosmeticIndex;

    // Running effects by handle id. Never saved, never replicated.
    TMap<int32, FS_ActiveEffect> activeEffects;

    // Keeps the definitions loaded.
    TSharedPtr<FStreamableHandle> definitionsHandle;

    int32 nextEffectId = 1;
};

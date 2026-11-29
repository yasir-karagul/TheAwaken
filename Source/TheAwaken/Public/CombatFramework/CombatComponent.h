#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatComponent.generated.h"

class APawn;
class APlayerState;
class UAbilitySystemComponent;
class UAS_CoreVitals;
class UDA_ItemDefinition;
class UInputComponent;
struct FHitResult;
struct FS_ItemInstanceState;

// Doc R03 4.1. One Combat component on every character (players and NPCs): it resolves that character's attacks and runs the damage order for hits that land on it.
// This is the final version. It replaces the temporary component that Stats (S2) and Ability & Action (A10) were built against.
// The five functions in the first block keep their names and signatures, because those two frameworks already call them.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UCombatComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UCombatComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // ---- Kept from the temporary component ----
    // Stats calls this from the health attribute's post-effect hook, once, when health reaches zero (R03 3.10). Detecting it there means a
    // periodic effect cannot bypass it. The context carries the instigator, the tags carry the DamageType.* of the effect.
    virtual void onHealthDepleted(const FGameplayEffectContextHandle& context, const FGameplayTagContainer& damageTags);
    // Doc R04 reads this from the abilities that start an attack (R03 3.6, one check for both frameworks).
    virtual bool isAttackAllowed() const;
    // Doc R04 GA_WeaponCharge calls these three (R03 3.4). The server owns the charge; the release is what fires.
    virtual void beginWeaponCharge();
    virtual void releaseWeaponCharge();
    virtual void cancelWeaponCharge();

    // ---- Queries ----
    FVector getAimTraceOrigin() const;
    FVector getAimTraceDirection() const;
    // The weapon every action of this component uses: the held item, or the Unarmed entry when the hand is empty (R03 3.1).
    const UDA_ItemDefinition* getResolvedWeapon() const;
    // R03 3.6: carry lockout, Incapacitated, dialogue, mid-dodge, holding Block, dead. failReason says which.
    bool canAttack(FGameplayTag& failReason) const;
    // GA_WeaponCharge asks this before it starts: a bow or crossbow is wielded and has something to shoot (R03 3.4).
    bool canBeginWeaponCharge(FGameplayTag& failReason) const;
    bool isCharging() const;
    // 0 to 1, computed from the replicated start time on every machine.
    float getChargeFraction() const;
    bool isDeathConfirmed() const;

    // ---- Commands ----
    // Local. Binds the attack press of the owning player (called from AAwakenCharacter::SetupPlayerInputComponent).
    void bindInput(UInputComponent* playerInputComponent);
    // Server. Each returns an empty tag when accepted and the reason tag when refused (Doc02 6).
    FGameplayTag requestAttack(const FS_HitReport& report);
    FGameplayTag requestFireShot(const FS_HitReport& report);
    FGameplayTag requestReleaseCharge(const FS_HitReport& report);
    // Server. R03 3.7: the damage order, steps 1 to 9, for a hit that lands on this character.
    FS_DamageResult applyDamage(const FS_DamageEvent& damageEvent);
    // Server. R03 3.5: wear on the weapon after a successful attack. Raises Combat.WeaponBroke when it breaks.
    void applyDurabilityLoss(const FGuid& weaponInstanceId, FName weaponItemId);
    // Server. R03 3.10: called by this component at once for an NPC, and by Doc B02 for a player.
    void confirmDeath(AActor* victim, AActor* instigator, const FGameplayTag& damageTypeTag);
    // Server. Doc B02 calls this on a respawn or revive so the next death can be confirmed.
    void resetLifeState();
    // Server. A hit on something that is not a character (a building piece, a harvestable). Returns false until Doc B01 and B08 are built.
    bool routeHitToObject(AActor* hitActor, const FS_DamageEvent& damageEvent);

    // Local. Raised when this machine's player starts a swing or a shot, so Animation (Doc R07) can play it at once.
    UPROPERTY(BlueprintAssignable, Category = "Awaken|Combat")
    FD_CombatAttackStarted onAttackStarted;

protected:
    // ---- The owning client asks, the host decides (R03 3.3) ----
    UFUNCTION(Server, Reliable)
    void serverRequestAttack(const FS_HitReport& report);
    UFUNCTION(Server, Reliable)
    void serverRequestFireShot(const FS_HitReport& report);
    UFUNCTION(Server, Reliable)
    void serverReleaseCharge(const FS_HitReport& report);
    // The recoil of the accepted shot, applied to the camera of the shooter only.
    UFUNCTION(Client, Reliable)
    void clientShotFired(float recoilPitch, float recoilYaw);
    // Combat.WeaponBroke, local to the owning player (UI, Audio).
    UFUNCTION(Client, Reliable)
    void clientWeaponBroke(FName itemId, FGuid instanceId);

private:
    // ---- CombatComponent.cpp ----
    APawn* getPawn() const;
    APlayerState* getPlayerState() const;
    bool isLocallyControlledPawn() const;
    double getServerTime() const;
    FRotator getAimRotationFallback() const;
    FGameplayTag getStance() const;
    FGameplayTag validateAim(const FS_HitReport& report) const;
    FS_HitReport buildLocalReport() const;
    bool getWieldedInstance(FGuid& instanceId, FS_ItemInstanceState& state) const;
    int32 getAmmoCount(FName ammoItemId) const;
    // The swing or shot rate (R03 3.2). isAttackWindowOpen only looks; commitAttackWindow starts the wait. A firearm checks first, spends the
    // round, and commits last, so a refused spend never costs the player a window. consumeAttackWindow does both for a melee swing.
    bool isAttackWindowOpen(const UDA_ItemDefinition& weapon) const;
    void commitAttackWindow(const UDA_ItemDefinition& weapon);
    bool consumeAttackWindow(const UDA_ItemDefinition& weapon);
    void clearCharge();
    void onAttackPressed();
    void startLocalAttack(const UDA_ItemDefinition& weapon);

    // ---- CombatComponentWeapons.cpp ----
    void sweepMelee(const FVector& origin, const FVector& direction, const UDA_ItemDefinition& weapon, const FGuid& instanceId);
    void strikeTarget(AActor* target, const FHitResult& hit, const FVector& origin, const UDA_ItemDefinition& weapon, const FGuid& instanceId);
    bool isProjectileDataValid(const UDA_ItemDefinition& weapon, bool isBullet) const;
    void spawnProjectileFor(const FS_HitReport& report, const UDA_ItemDefinition& weapon, const FGuid& instanceId, float damage, float spreadDegrees, bool isBullet);

    // ---- CombatComponentDamage.cpp ----
    bool isTargetProtected(const UAbilitySystemComponent& asc, const UAS_CoreVitals& vitals, const FS_DamageEvent& damageEvent, FName& reason) const;
    void dispatchDepletion();
    void raiseBloodSplash(const FS_DamageEvent& damageEvent);
    void raiseWeaponBroke(FName itemId, const FGuid& instanceId);

    // The draw of a bow or crossbow. Replicated so other players see it (R03 8).
    UPROPERTY(Replicated)
    FS_ChargeState charge;

    // Cooldowns. The local one only stops the owning player from spamming requests; the server one is the real limit.
    double nextAttackLocalTime = 0.0;
    double nextAttackServerTime = 0.0;

    // R03 3.10: the most recent enemy that hurt this character, for damage with no instigator of its own.
    TWeakObjectPtr<AActor> lastEnemyInstigator;
    double lastEnemyHitTime = -1000000.0;

    // R03 3.7 step 9: a depletion that happens inside applyDamage is sent AFTER Combat.DamageApplied.
    bool isResolvingDamage = false;
    bool hasPendingDepletion = false;
    TWeakObjectPtr<AActor> lethalInstigator;
    FGameplayTag lethalDamageType;
    bool deathConfirmed = false;
};

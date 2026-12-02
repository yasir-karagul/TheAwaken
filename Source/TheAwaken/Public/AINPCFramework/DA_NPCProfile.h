// Public/AINPCFramework/DA_NPCProfile.h
// Doc B12 8.1, guide Step 3. Adding a creature is authoring one of these, never writing C++ (8.1, §13). Primary asset type NPCProfile.
// The first eight fields keep the names of the old TEMPORARY header: Stats (R08) and Ability (R04) read them.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "CombatFramework/00Enums/E_CombatFramework.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "DA_NPCProfile.generated.h"

class UDA_AbilityLoadout;
class UDA_BossPhaseDefinition;
class UDA_CoreVitalsDefinition;
class UDA_DutyDefinition;
class UDA_GroupProfile;
class UFactionRelationshipSubsystem;
class UItemCatalogSubsystem;
class USenseModule;
class UStateTree;

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_NPCProfile : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;   // engine name: type NPCProfile
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    // ---- kept from the TEMPORARY header: Stats (R08) and Ability (R04) read these names ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals", meta = (ClampMin = "1")) float maxHP = 100.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals", meta = (ClampMin = "0")) float armor = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals") bool usesStamina = false;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals") bool essential = false;      // 3.21, A95: health stops at the floor, it recovers
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities") bool canDodge = false;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities") bool canBlock = false;    // name PROPOSED (R04-R08-IG31)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities") TObjectPtr<UDA_AbilityLoadout> abilityLoadout;
    // Used for maxStamina when usesStamina is true.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vitals") TObjectPtr<UDA_CoreVitalsDefinition> vitalsDefinition;

    // ---- identity and behavior ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity", meta = (Categories = "Faction")) FGameplayTag factionTag;
    // Doc R14 guide problem 39 (optional): the class Awaken.AI.Spawn creates for this profile. Empty = USpawnSettings::defaultAIClass.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity") TSoftClassPtr<class ABaseAICharacter> spawnClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Behavior") TSoftObjectPtr<UStateTree> behaviorStateTree;   // §14.1 (PROPOSED name)
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Behavior", meta = (Categories = "AI.Capability")) FGameplayTagContainer capabilities;   // 3.1
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Behavior", meta = (Categories = "AI.Duty")) FGameplayTag defaultDuty;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Behavior") TArray<TSoftObjectPtr<UDA_DutyDefinition>> duties;   // the duties it can do
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Behavior") TArray<FS_ThreatResponseRow> threatResponseOverrides; // replaces rows of the defaults
    // PROPOSED (guide, Step 12 item 4): friendly NPCs within this distance of this NPC receive its warnings. 0 = the settings value.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Behavior", meta = (ClampMin = "0")) float warningRadiusCm = 0.0f;

    // ---- senses (3.2): instanced modules, so see-but-not-hear is just a missing entry ----
    UPROPERTY(EditDefaultsOnly, Instanced, BlueprintReadOnly, Category = "Perception") TArray<TObjectPtr<USenseModule>> senses;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Perception", meta = (Categories = "AI.Memory")) TMap<FGameplayTag, float> memoryDecayPerSecond;   // AI.Memory.* -> decay
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Perception", meta = (Categories = "AI.Memory")) TMap<FGameplayTag, float> memoryImportance;

    // ---- fear (3.4), wounded and pain (3.9) ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fear") TArray<FS_FearEntry> fearSources;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fear") bool fearless = false;                 // brave or fanatical: every fear source ignored
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wounded") TArray<FS_WoundedThreshold> woundedThresholds;   // health fraction -> state, least severe first
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wounded") E_PainBehavior painBehavior = E_PainBehavior::StaySilent;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wounded", meta = (ClampMin = "0")) float recoveryDelaySeconds = 0.0f;  // 0 = no recovery
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wounded", meta = (ClampMin = "0", ClampMax = "1")) float recoveryHealthFraction = 0.0f;
    // PROPOSED (guide, Step 16 items 4 and 6): the state from which recovery starts and from which the NPC can be carried.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wounded") E_NPCWoundedState incapacitatedState = E_NPCWoundedState::Downed;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wounded", meta = (ClampMin = "0")) int32 woundedCarrySlotCost = 0;   // problem 26: 0 = all carry slots

    // ---- weapons (3.12) ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapons") FS_WeaponPriorityList defaultWeaponPriority;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapons") TArray<FS_CarriedWeapon> carriedWeapons;   // problem 19: item id + ammo count

    // ---- day and night (3.14) ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Activity") bool activeAtDay = true;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Activity") bool activeAtNight = true;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Activity") bool invisibleAtDay = false;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Activity") bool invisibleAtNight = false;

    // ---- hit zones (8.1, A112) ----
    // 8.1: a bone with no entry counts as Torso. Combat applies R03's existing rule first: an unlisted bone takes the zone of its nearest
    // listed ancestor (a finger counts as its arm), and only a bone with no listed ancestor is Torso. An empty map = R03's shared table.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat") TMap<FName, E_HitZone> hitZoneMap;

    // ---- groups and bosses ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Group") TSoftObjectPtr<UDA_GroupProfile> groupProfile;        // optional
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss") TSoftObjectPtr<UDA_BossPhaseDefinition> bossPhases;    // optional
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio", meta = (ClampMin = "0")) float dangerWeight = 1.0f;   // R09 3.8

    // ---- other frameworks' data kept on the one profile ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Harvest", meta = (Categories = "Harvest.Archetype")) FGameplayTag harvestArchetypeTag;   // B08
    // PROPOSED (guide, problem 23): this creature leaves a body. Without harvestArchetypeTag the data check warns.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Harvest") bool leavesBody = false;
    // R16 3.5 and 4 (problem 36). PROPOSED (guide) rename: R16's CooldownMin, CooldownMax, EligibilityRadius get the bark prefix.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Barks") FGameplayTag ambientVoiceTag;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Barks", meta = (ClampMin = "0")) float barkCooldownMin = 16.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Barks", meta = (ClampMin = "0")) float barkCooldownMax = 24.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Barks", meta = (ClampMin = "0")) float barkEligibilityRadius = 1500.0f;

    // ---- queries ----
    bool hasCapability(const FGameplayTag& capability) const{
        return capabilities.HasTagExact(capability);
    }
    const FS_ThreatResponseRow* findResponseOverride(const FGameplayTag& situationTag) const;
    const FS_FearEntry* findFearSource(const FGameplayTag& sourceTag) const;
    const FS_CarriedWeapon* findCarriedWeapon(FName itemId) const;
    float getMemoryDecay(const FGameplayTag& recordTypeTag) const;   // the profile's value, or the settings default
    float getMemoryImportance(const FGameplayTag& recordTypeTag) const;   // the profile's value, or 1
    // The first sense module of this class, or null.
    template<typename SenseClass>
    const SenseClass* findSense() const{
        for(const USenseModule* sense : senses){
            if(const SenseClass* typed = Cast<SenseClass>(sense)){
                return typed;
            }
        }
        return nullptr;
    }
    bool hasVision() const;

    // The data check of Step 3 item 7 for this asset. The catalog and the faction table are optional (the editor's IsDataValid has neither):
    // without them the item-id, Firearm and Essential-hostile checks are skipped. Each line names the field. Errors fail Awaken.AI.Validate.
    void collectProblems(const UItemCatalogSubsystem* catalog, const UFactionRelationshipSubsystem* factions, TArray<FString>& errors, TArray<FString>& warnings) const;
};

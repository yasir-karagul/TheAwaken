// Private/AINPCFramework/DA_NPCProfile.cpp
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/DA_DutyDefinition.h"
#include "AINPCFramework/SenseModules.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/FactionRelationshipSubsystem.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "AbilityActionFramework/DA_AbilityLoadout.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "StateTree.h"

FPrimaryAssetId UDA_NPCProfile::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType(TEXT("NPCProfile")), GetFName());
}

const FS_ThreatResponseRow* UDA_NPCProfile::findResponseOverride(const FGameplayTag& situationTag) const{
    return threatResponseOverrides.FindByPredicate([&situationTag](const FS_ThreatResponseRow& row){
        return row.situationTag == situationTag;
    });
}

const FS_FearEntry* UDA_NPCProfile::findFearSource(const FGameplayTag& sourceTag) const{
    if(!sourceTag.IsValid()){
        return nullptr;
    }
    // An exact entry first, then the nearest parent (an entry for AI.Fear.Weapon covers every weapon type).
    const FS_FearEntry* best = nullptr;
    int32 bestDepth = -1;
    for(const FS_FearEntry& entry : fearSources){
        if(entry.sourceTag == sourceTag){
            return &entry;
        }
        if(entry.sourceTag.IsValid() && sourceTag.MatchesTag(entry.sourceTag)){
            const int32 depth = entry.sourceTag.GetGameplayTagParents().Num();
            if(depth > bestDepth){
                best = &entry;
                bestDepth = depth;
            }
        }
    }
    return best;
}

const FS_CarriedWeapon* UDA_NPCProfile::findCarriedWeapon(FName itemId) const{
    return carriedWeapons.FindByPredicate([itemId](const FS_CarriedWeapon& weapon){
        return weapon.itemId == itemId;
    });
}

float UDA_NPCProfile::getMemoryDecay(const FGameplayTag& recordTypeTag) const{
    const float* found = memoryDecayPerSecond.Find(recordTypeTag);
    return found != nullptr ? FMath::Max(0.0f, *found) : UAINPCSettings::get()->defaultMemoryDecayPerSecond;
}

float UDA_NPCProfile::getMemoryImportance(const FGameplayTag& recordTypeTag) const{
    const float* found = memoryImportance.Find(recordTypeTag);
    return found != nullptr ? FMath::Max(0.0f, *found) : 1.0f;
}

bool UDA_NPCProfile::hasVision() const{
    return findSense<UVisionSense>() != nullptr;
}

void UDA_NPCProfile::collectProblems(const UItemCatalogSubsystem* catalog, const UFactionRelationshipSubsystem* factions, TArray<FString>& errors, TArray<FString>& warnings) const{
    const FString name = GetName();
    if(!factionTag.IsValid()){
        errors.Add(FString::Printf(TEXT("%s: factionTag is empty"), *name));
    }
    if(behaviorStateTree.IsNull()){
        errors.Add(FString::Printf(TEXT("%s: behaviorStateTree is not set"), *name));
    }
    if(defaultDuty.IsValid()){
        bool provided = false;
        for(const TSoftObjectPtr<UDA_DutyDefinition>& soft : duties){
            const UDA_DutyDefinition* duty = soft.LoadSynchronous();
            if(duty != nullptr && duty->dutyTag == defaultDuty){
                provided = true;
                break;
            }
        }
        if(!provided){
            errors.Add(FString::Printf(TEXT("%s: defaultDuty %s is not provided by any entry of duties"), *name, *defaultDuty.ToString()));
        }
    }

    // 3.12, A116, problem 21: no Firearm for any NPC; every id must be known to the catalog.
    if(catalog != nullptr){
        auto checkItem = [&](FName itemId, const TCHAR* field){
            const UDA_ItemDefinition* definition = catalog->getDefinition(itemId);
            if(definition == nullptr){
                errors.Add(FString::Printf(TEXT("%s: %s names %s, which the item catalog does not know"), *name, field, *itemId.ToString()));
            }else if(definition->weaponType == E_WeaponType::Firearm){
                errors.Add(FString::Printf(TEXT("%s: %s names the Firearm %s (A116: no firearm for any NPC)"), *name, field, *itemId.ToString()));
            }
        };
        for(const FName& itemId : defaultWeaponPriority.orderedItemIds){
            checkItem(itemId, TEXT("defaultWeaponPriority"));
        }
        for(const FS_CarriedWeapon& weapon : carriedWeapons){
            checkItem(weapon.itemId, TEXT("carriedWeapons"));
        }
    }

    // Thresholds least severe first: the state rises and the fraction falls, each inside 0 to 1.
    for(int32 index = 0; index < woundedThresholds.Num(); index++){
        const FS_WoundedThreshold& threshold = woundedThresholds[index];
        if(threshold.atOrBelowHealthFraction < 0.0f || threshold.atOrBelowHealthFraction > 1.0f){
            errors.Add(FString::Printf(TEXT("%s: woundedThresholds[%d] is outside 0 to 1"), *name, index));
        }
        if(threshold.state == E_NPCWoundedState::Healthy || threshold.state == E_NPCWoundedState::Dead){
            errors.Add(FString::Printf(TEXT("%s: woundedThresholds[%d] uses Healthy or Dead (Dead comes only from Combat.Death)"), *name, index));
        }
        if(index > 0){
            const FS_WoundedThreshold& previous = woundedThresholds[index - 1];
            if(threshold.state <= previous.state || threshold.atOrBelowHealthFraction >= previous.atOrBelowHealthFraction){
                errors.Add(FString::Printf(TEXT("%s: woundedThresholds[%d] is out of order (least severe first, falling fractions)"), *name, index));
            }
        }
    }

    // 3.21: Essential is only for friendly story NPCs.
    if(essential && factions != nullptr && factionTag.IsValid() && factions->isHostileToPlayers(factionTag)){
        errors.Add(FString::Printf(TEXT("%s: essential is set but faction %s is hostile to the Player faction"), *name, *factionTag.ToString()));
    }

    // canDodge / canBlock need the matching ability in the loadout.
    auto loadoutHas = [this](const FGameplayTag& actionTag){
        if(abilityLoadout == nullptr){
            return false;
        }
        return abilityLoadout->entries.ContainsByPredicate([&actionTag](const FS_AbilityLoadoutEntry& entry){
            return entry.actionTag == actionTag && entry.definition != nullptr;
        });
    };
    if(canDodge && !loadoutHas(T_Action_Dodge)){
        errors.Add(FString::Printf(TEXT("%s: canDodge is set but abilityLoadout has no Action.Dodge entry"), *name));
    }
    if(canBlock && !loadoutHas(T_Action_Block)){
        errors.Add(FString::Printf(TEXT("%s: canBlock is set but abilityLoadout has no Action.Block entry"), *name));
    }

    if(barkCooldownMax < barkCooldownMin){
        errors.Add(FString::Printf(TEXT("%s: barkCooldownMax is below barkCooldownMin"), *name));
    }
    if(recoveryDelaySeconds > 0.0f && !hasCapability(T_AI_Capability_CanRecover)){
        warnings.Add(FString::Printf(TEXT("%s: recoveryDelaySeconds is set but capabilities lack AI.Capability.CanRecover (no recovery)"), *name));
    }
    // Problem 23: only a Warning, the body is removed after bodyRemovalDelaySeconds.
    if(leavesBody && !harvestArchetypeTag.IsValid()){
        warnings.Add(FString::Printf(TEXT("%s: leavesBody is set but harvestArchetypeTag is empty: the body is removed after bodyRemovalDelaySeconds"), *name));
    }
}

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_NPCProfile::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    TArray<FString> errors;
    TArray<FString> warnings;
    collectProblems(nullptr, nullptr, errors, warnings);   // the catalog and factions are checked by Awaken.AI.Validate
    for(const FString& line : errors){
        context.AddError(FText::FromString(line));
    }
    for(const FString& line : warnings){
        context.AddWarning(FText::FromString(line));
    }
    return errors.Num() > 0 ? EDataValidationResult::Invalid : result;
}
#endif

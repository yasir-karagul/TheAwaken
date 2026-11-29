#include "AudioFramework/AudioValidation.h"
#include "AudioFramework/01Structs/S_AudioFramework.h"
#include "AudioFramework/02Tags/T_AudioFramework.h"
#include "AudioFramework/DA_SoundDefinition.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "CraftingFramework/02Tags/T_CraftingFramework.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "Engine/AssetManager.h"
#include "Engine/DataTable.h"

// GameFlow.WorldRestored is raised once the saved world is back and carries nothing Audio needs: the music and the
// ambience read the live world, not a record. Audio therefore adds nothing to a save, and the data check below has
// no save field to validate. Do not add one (Doc R09 3.13).

namespace{
    FGameplayTag findAudioTag(const TCHAR* name){
        return FGameplayTag::RequestGameplayTag(FName(name), false);
    }

    bool hasDefinition(const FGameplayTag& soundTag){
        if(!soundTag.IsValid() || !UAssetManager::IsInitialized()){
            return false;
        }
        return UAssetManager::Get().GetPrimaryAssetPath(UDA_SoundDefinition::makeAssetId(soundTag)).IsValid();
    }

    bool isUnderRoot(const FGameplayTag& tag, const TCHAR* rootName){
        const FGameplayTag root = findAudioTag(rootName);
        return tag.IsValid() && root.IsValid() && tag.MatchesTag(root) && !tag.MatchesTagExact(root);
    }
}

const TArray<FGameplayTag>& AudioValidation::getServerOnlyChannels(){
    static TArray<FGameplayTag> channels;
    if(channels.Num() == 0){
        const TCHAR* names[] = {
            TEXT("Combat.DamageApplied"), TEXT("Combat.Death"), TEXT("AI.Zone.Cleared"), TEXT("AI.Phase.Changed"),
            TEXT("Water.Entered"), TEXT("Water.Exited"), TEXT("Interaction.GrabBegun"), TEXT("Interaction.GrabEnded")
        };
        for(const TCHAR* name : names){
            const FGameplayTag tag = findAudioTag(name);
            if(tag.IsValid()){
                channels.Add(tag);
            }
        }
    }
    return channels;
}

const TArray<FGameplayTag>& AudioValidation::getAdapterChannels(){
    static TArray<FGameplayTag> channels;
    if(channels.Num() == 0){
        channels.Add(T_Cosmetic_Received.GetTag());
        channels.Add(T_Hotbar_Changed.GetTag());
        channels.Add(T_Crafting_ItemCrafted.GetTag());
        channels.Add(T_Interaction_ToggleStateChanged.GetTag());
    }
    return channels;
}

bool AudioValidation::validateMappingTable(const UDataTable* table, TArray<FString>& errors, TArray<FString>& warnings){
    if(table == nullptr){
        errors.Add(TEXT("The mapping table is empty."));
        return false;
    }
    if(table->GetRowStruct() != FS_AudioMappingRow::StaticStruct()){
        errors.Add(TEXT("The mapping table does not use the row struct FS_AudioMappingRow."));
        return false;
    }

    TSet<FString> seenRows;
    table->ForeachRow<FS_AudioMappingRow>(TEXT("AudioValidation::validateMappingTable"), [&](const FName& name, const FS_AudioMappingRow& rowRef){
        const FS_AudioMappingRow* row = &rowRef;
        const FString rowName = name.ToString();

        if(!row->sourceMessageTag.IsValid()){
            errors.Add(FString::Printf(TEXT("Row %s: sourceMessageTag is empty."), *rowName));
            return;
        }
        if(AudioValidation::getServerOnlyChannels().Contains(row->sourceMessageTag)){
            errors.Add(FString::Printf(TEXT("Row %s: %s is raised on the server only, so a client never hears this row. Map the Cosmetic.Received event of Doc B21 instead."),
                *rowName, *row->sourceMessageTag.ToString()));
        }
        else if(row->sourceMessageTag.MatchesTagExact(T_Progression_UnlockGranted.GetTag())){
            errors.Add(FString::Printf(TEXT("Row %s: Progression.UnlockGranted has no mapping row. Its stinger is fixed in code (Audio.Music.Stinger.Unlock)."), *rowName));
        }
        else if(!AudioValidation::getAdapterChannels().Contains(row->sourceMessageTag)){
            errors.Add(FString::Printf(TEXT("Row %s: %s has no adapter in the audio subsystem, so the row would never play. Add the adapter first (Step 8)."),
                *rowName, *row->sourceMessageTag.ToString()));
        }

        if(row->sourceMessageTag.MatchesTagExact(T_Cosmetic_Received.GetTag()) && !row->payloadTag.IsValid()){
            errors.Add(FString::Printf(TEXT("Row %s: a Cosmetic.Received row needs the event tag in payloadTag."), *rowName));
        }
        if(!isUnderRoot(row->soundTag, TEXT("Audio.Sound"))){
            errors.Add(FString::Printf(TEXT("Row %s: soundTag must be a tag under Audio.Sound."), *rowName));
        }
        else if(!hasDefinition(row->soundTag)){
            errors.Add(FString::Printf(TEXT("Row %s: no DA_SoundDefinition is registered for %s."), *rowName, *row->soundTag.ToString()));
        }
        if(!row->sourceTag.IsValid() || !AudioTags::getSourceTags().Contains(row->sourceTag)){
            errors.Add(FString::Printf(TEXT("Row %s: sourceTag must be one of the Audio.Source tags."), *rowName));
        }
        if(row->minValue > row->maxValue){
            errors.Add(FString::Printf(TEXT("Row %s: minValue is above maxValue."), *rowName));
        }
        if(row->maxPerSecond < 0){
            errors.Add(FString::Printf(TEXT("Row %s: maxPerSecond is negative."), *rowName));
        }

        const FString key = FString::Printf(TEXT("%s|%s|%g|%g|%s"), *row->sourceMessageTag.ToString(), *row->payloadTag.ToString(),
            row->minValue, row->maxValue, *row->soundTag.ToString());
        if(seenRows.Contains(key)){
            errors.Add(FString::Printf(TEXT("Row %s duplicates another row (same channel, payload, range and sound)."), *rowName));
        }
        seenRows.Add(key);
    });
    return errors.Num() == 0;
}

bool AudioValidation::validateFootstepTable(const UDataTable* table, TArray<FString>& errors, TArray<FString>& warnings){
    if(table == nullptr){
        errors.Add(TEXT("The footstep table is empty."));
        return false;
    }
    if(table->GetRowStruct() != FS_FootstepRow::StaticStruct()){
        errors.Add(TEXT("The footstep table does not use the row struct FS_FootstepRow."));
        return false;
    }

    TSet<FString> seenPairs;
    table->ForeachRow<FS_FootstepRow>(TEXT("AudioValidation::validateFootstepTable"), [&](const FName& name, const FS_FootstepRow& rowRef){
        const FS_FootstepRow* row = &rowRef;
        const FString rowName = name.ToString();

        if(!row->stateTag.IsValid()){
            errors.Add(FString::Printf(TEXT("Row %s: stateTag is empty."), *rowName));
        }
        if(!isUnderRoot(row->surfaceTag, TEXT("Audio.Surface"))){
            errors.Add(FString::Printf(TEXT("Row %s: surfaceTag must be a tag under Audio.Surface."), *rowName));
        }
        if(!isUnderRoot(row->soundTag, TEXT("Audio.Sound"))){
            errors.Add(FString::Printf(TEXT("Row %s: soundTag must be a tag under Audio.Sound."), *rowName));
        }
        else if(!hasDefinition(row->soundTag)){
            errors.Add(FString::Printf(TEXT("Row %s: no DA_SoundDefinition is registered for %s."), *rowName, *row->soundTag.ToString()));
        }
        if(row->magnitude < 0.0f || row->magnitude > 1.0f){
            errors.Add(FString::Printf(TEXT("Row %s: magnitude must be between 0 and 1."), *rowName));
        }

        const FString key = row->stateTag.ToString() + TEXT("|") + row->surfaceTag.ToString();
        if(seenPairs.Contains(key)){
            errors.Add(FString::Printf(TEXT("Row %s repeats the pair %s on %s: the first row wins and this one is never used."),
                *rowName, *row->stateTag.ToString(), *row->surfaceTag.ToString()));
        }
        seenPairs.Add(key);
    });
    return errors.Num() == 0;
}

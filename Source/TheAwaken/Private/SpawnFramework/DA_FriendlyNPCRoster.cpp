// Private/SpawnFramework/DA_FriendlyNPCRoster.cpp
#include "SpawnFramework/DA_FriendlyNPCRoster.h"

const FS_FriendlyNPCRosterRow* UDA_FriendlyNPCRoster::findRow(const FGuid& npcId) const{
    return rows.FindByPredicate([&npcId](const FS_FriendlyNPCRosterRow& row){
        return row.npcId == npcId;
    });
}

const FS_FriendlyNPCRosterRow* UDA_FriendlyNPCRoster::findByDiscoveryTag(const FGameplayTag& discoveryTag) const{
    if(!discoveryTag.IsValid()){
        return nullptr;
    }
    return rows.FindByPredicate([&discoveryTag](const FS_FriendlyNPCRosterRow& row){
        return row.discoveryTag == discoveryTag;
    });
}

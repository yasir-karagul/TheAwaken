// Private/SpawnFramework/DA_SpawnPointIndex.cpp
#include "SpawnFramework/DA_SpawnPointIndex.h"

const FS_SpawnPointIndexRow* UDA_SpawnPointIndex::findRow(const FGuid& spawnPointId) const{
    return rows.FindByPredicate([&spawnPointId](const FS_SpawnPointIndexRow& row){
        return row.spawnPointId == spawnPointId;
    });
}

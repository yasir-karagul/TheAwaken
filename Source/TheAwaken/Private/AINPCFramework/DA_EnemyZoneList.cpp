// Private/AINPCFramework/DA_EnemyZoneList.cpp
#include "AINPCFramework/DA_EnemyZoneList.h"

FPrimaryAssetId UDA_EnemyZoneList::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType(TEXT("EnemyZoneList")), GetFName());
}

const FS_EnemyZoneListRow* UDA_EnemyZoneList::findZone(FName zoneId) const{
    return zones.FindByPredicate([zoneId](const FS_EnemyZoneListRow& row){
        return row.zoneId == zoneId;
    });
}

void UDA_EnemyZoneList::collectProblems(TArray<FString>& errors) const{
    TSet<FName> zoneIds;
    TMap<FGuid, FName> residentZone;
    for(const FS_EnemyZoneListRow& row : zones){
        if(row.zoneId.IsNone()){
            errors.Add(FString::Printf(TEXT("%s: a zone has no zoneId"), *GetName()));
            continue;
        }
        if(zoneIds.Contains(row.zoneId)){
            errors.Add(FString::Printf(TEXT("%s: zone id %s is used twice"), *GetName(), *row.zoneId.ToString()));
        }
        zoneIds.Add(row.zoneId);
        if(row.placedResidentIds.Num() == 0){
            errors.Add(FString::Printf(TEXT("%s: zone %s has no placed resident"), *GetName(), *row.zoneId.ToString()));
        }
        for(const FGuid& id : row.placedResidentIds){
            if(const FName* other = residentZone.Find(id)){
                errors.Add(FString::Printf(TEXT("%s: resident %s is in zones %s and %s"), *GetName(), *id.ToString(), *other->ToString(), *row.zoneId.ToString()));
            }else{
                residentZone.Add(id, row.zoneId);
            }
        }
    }
}

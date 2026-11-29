#include "BuildingFramework/BuildPreviewActor.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

ABuildPreviewActor::ABuildPreviewActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = false;
    mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(mesh);
    mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    mesh->SetCastShadow(false);
    mesh->SetMobility(EComponentMobility::Movable);
}

void ABuildPreviewActor::setPreviewMesh(UStaticMesh* newMesh){
    mesh->SetStaticMesh(newMesh);
    UMaterialInterface* material = UBuildingSettings::get()->previewMaterial.LoadSynchronous();
    tintMaterial = material != nullptr ? UMaterialInstanceDynamic::Create(material, this) : nullptr;
    if(tintMaterial != nullptr && newMesh != nullptr){
        for(int32 index = 0; index < newMesh->GetStaticMaterials().Num(); index++){
            mesh->SetMaterial(index, tintMaterial);
        }
    }
}

void ABuildPreviewActor::setValid(bool isValid){
    if(tintMaterial != nullptr){
        const UBuildingSettings* settings = UBuildingSettings::get();
        tintMaterial->SetVectorParameterValue(settings->previewTintParameter, isValid ? settings->validTint : settings->invalidTint);
    }
}

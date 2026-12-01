// Private/AINPCFramework/EnemyZoneActor.cpp
#include "AINPCFramework/EnemyZoneActor.h"
#include "AINPCFramework/EnemyZoneSubsystem.h"
#include "Components/BoxComponent.h"

AEnemyZoneActor::AEnemyZoneActor(){
    PrimaryActorTick.bCanEverTick = false;
    box = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
    box->SetBoxExtent(FVector(1000.0f, 1000.0f, 400.0f));
    box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    box->SetCanEverAffectNavigation(false);
    RootComponent = box;
    bIsEditorOnlyActor = false;
}

void AEnemyZoneActor::BeginPlay(){
    Super::BeginPlay();
    if(HasAuthority()){
        if(UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(this)){
            zones->registerZoneActor(this);   // only the loaded view: the record is seeded from the baked list
        }
    }
}

bool AEnemyZoneActor::containsPoint(const FVector& location) const{
    if(box == nullptr){
        return false;
    }
    const FVector local = box->GetComponentTransform().InverseTransformPosition(location);
    const FVector extent = box->GetUnscaledBoxExtent();
    return FMath::Abs(local.X) <= extent.X && FMath::Abs(local.Y) <= extent.Y && FMath::Abs(local.Z) <= extent.Z;
}

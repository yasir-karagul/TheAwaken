#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildPreviewActor.generated.h"

class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;

// B01 3.1 / 4.3 / §12: the ghost. Exists only on the owning client, has no collision, never replicates.
// §14: the look (translucent material, tint) is a Blueprint-friendly choice: subclass it to change the presentation.
UCLASS(Blueprintable, NotPlaceable)
class THEAWAKEN_API ABuildPreviewActor : public AActor{
    GENERATED_BODY()

public:
    ABuildPreviewActor();

    void setPreviewMesh(UStaticMesh* mesh);
    // Red where it cannot be built, the same convention as blueprints (3.1).
    void setValid(bool isValid);

protected:
    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UStaticMeshComponent> mesh;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> tintMaterial;
};

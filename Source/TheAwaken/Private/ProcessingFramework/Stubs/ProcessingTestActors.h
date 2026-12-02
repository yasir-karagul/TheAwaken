#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/BuildingLightPieceActor.h"
#include "ProcessingTestActors.generated.h"

class UProcessingComponent;

// Test only: a B01 light piece (a campfire) that is a heat-source station, as the content Blueprint of PR2.3 is.
UCLASS()
class AProcessingTestCampfire : public ABuildingLightPieceActor{
    GENERATED_BODY()

public:
    AProcessingTestCampfire();

    UPROPERTY(VisibleAnywhere) TObjectPtr<UProcessingComponent> processing;
};

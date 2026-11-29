#include "ProcessingFramework/Stubs/ProcessingTestActors.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"

AProcessingTestCampfire::AProcessingTestCampfire(){
    processing = CreateDefaultSubobject<UProcessingComponent>(TEXT("Processing"));
    processing->stationTags.AddTag(T_Station_HeatSource);
    processing->requiresLitHost = true;
}

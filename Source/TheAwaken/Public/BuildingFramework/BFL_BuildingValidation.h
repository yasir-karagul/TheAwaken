#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BFL_BuildingValidation.generated.h"

class UDA_BlueprintDefinition;

UCLASS()
class THEAWAKEN_API UBFL_BuildingValidation : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    // Every check below. Returns the number of errors; each is one line in outErrors and in LogAwakenBuilding.
    static int32 validateCatalog(const UObject* worldContext, TArray<FString>& outErrors);
    // 3.9 / B22: every slot of step k rests on the local ground (bottom at z <= tolerance) or touches a slot of a step <= k
    // that does; step 0 must stand on its own (S4-F02).
    static bool checkStepSupport(const UObject* worldContext, const UDA_BlueprintDefinition& blueprint, FString& outProblem);
};

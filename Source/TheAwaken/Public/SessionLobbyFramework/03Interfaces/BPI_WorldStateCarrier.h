#pragma once
#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_WorldStateCarrier.generated.h"

/** G7. A GameState carrier (Time, Weather, Difficulty) says "my first state arrived". */
UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_WorldStateCarrier : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_WorldStateCarrier{
    GENERATED_BODY()

public:
    /** True once this carrier has received its first replicated state. Always true on the host.
     *  Back it with a server-set replicated "initialized" flag, never with "my first OnRep_ fired" (G7). */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Session")
    bool hasInitialState() const;
};

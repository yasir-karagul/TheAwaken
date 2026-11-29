#pragma once
#include "CoreMinimal.h"
#include "SessionLobbyFramework/SessionTransport.h"
#include "EosSessionTransport.generated.h"

/** Step 22. The skeleton fails closed like EosAuthProvider: it overrides nothing yet, so every function reports failure
 *  through the base class until its SDK call is written. Fill the functions in the order of the table in Step 22 and test each
 *  with this class's own log before the next. Needs OnlineSubsystem, OnlineSubsystemUtils and the EOS plugin modules in
 *  TheAwaken.Build.cs, and two real PCs to test. Nothing else in B20 changes. */
UCLASS()
class THEAWAKEN_API UEosSessionTransport : public USessionTransport{
    GENERATED_BODY()
};

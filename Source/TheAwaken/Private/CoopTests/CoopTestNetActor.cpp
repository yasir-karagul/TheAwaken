// Private/CoopTests/CoopTestNetActor.cpp
#include "CoopTests/CoopTestNetActor.h"
#include "Net/UnrealNetwork.h"

ACoopTestNetActor::ACoopTestNetActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    bAlwaysRelevant = true;
    SetNetUpdateFrequency(10.0f);
}

void ACoopTestNetActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACoopTestNetActor, testId);
    DOREPLIFETIME(ACoopTestNetActor, value);
}

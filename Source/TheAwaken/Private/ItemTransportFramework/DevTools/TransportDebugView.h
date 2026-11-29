#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

class UWorld;

namespace TransportDebugView{
    // Doc B22 3.5: the rope / slider part of Awaken.Debug.Carry (owners B07 and B09). Called by B07's view (TR11.6)
    // on its own 0.25 s ticker, only while the view is on. Local, never replicated.
    void appendCarryView(const UWorld* world, int32& messageKey);
}

#endif

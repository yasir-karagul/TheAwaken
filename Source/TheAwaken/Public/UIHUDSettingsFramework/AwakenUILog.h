#pragma once

#include "CoreMinimal.h"

class UWorld;

// The category Doc B22 3.6 fixes for this framework (the settings framework logs here too).
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenUI, Log, All);

// "Host", "Client" or "Offline". Every UE_LOG of this framework starts with [%s] for it (Doc B22 3.6).
FString getUIRoleName(const UWorld* world);

class UGameInstance;
class UObject;

// The game instance of a widget. Widgets reach it through their world, the way the Loading Screen
// widgets do, so this does not depend on a GetGameInstance() member of the widget classes.
UGameInstance* getUIGameInstance(const UObject* worldContext);

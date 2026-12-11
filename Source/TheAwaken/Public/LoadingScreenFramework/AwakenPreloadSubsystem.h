// Public/LoadingScreenFramework/AwakenPreloadSubsystem.h
// FIX-7 (OPT-CLS-002, OPT-CMB-001, OPT-ABL-001, OPT-HRV-002, OPT-TRN-002, OPT-BLD-004, OPT-SPN-001, OPT-AI-006, OPT-ANI-004, OPT-VFX-001,
// OPT-UI-001, OPT-UI-002). A soft reference resolved with LoadSynchronous the first time something appears in play stalls the game thread
// (FlushAsyncLoading) outside any cover. The project's data already names everything that can appear, so this subsystem loads all of it
// behind the loading cover and keeps it loaded for the session. A LoadSynchronous on an asset that is already loaded returns at once, so the
// use sites need no change. Phase 1 loads every primary data asset of the module and the soft references of the module's settings; phase 2
// loads the soft references those data assets hold. The cover's ShadersReady gate (FIX-6) waits for isPreloadComplete().
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/StreamableManager.h"
#include "AwakenPreloadSubsystem.generated.h"

UCLASS()
class THEAWAKEN_API UAwakenPreloadSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()
public:
    virtual void Deinitialize() override;

    /** Starts the preload (once per session; later calls do nothing). B16 calls it when a cover goes up. */
    void beginPreload();
    /** Both phases have finished (or there was nothing to load). */
    bool isPreloadComplete() const{
        return preloadComplete;
    }
    int32 getPreloadedCount() const{
        return preloadedCount;
    }

    static UAwakenPreloadSubsystem* get(const UObject* worldContext);
    /** The soft object and soft class paths one object's properties name (structs, arrays, sets and maps are walked). Public for tests. */
    static void collectSoftPaths(const UObject* object, TArray<FSoftObjectPath>& outPaths);

private:
    void onPhaseOneLoaded();
    void onPhaseTwoLoaded();

    bool preloadStarted = false;
    bool preloadComplete = false;
    int32 preloadedCount = 0;
    TArray<FSoftObjectPath> phaseOnePaths;
    TSharedPtr<FStreamableHandle> phaseOneHandle;   // holding the handles keeps every loaded asset alive for the session
    TSharedPtr<FStreamableHandle> phaseTwoHandle;
};

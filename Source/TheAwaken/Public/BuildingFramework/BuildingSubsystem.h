#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "BuildingFramework/BuildingGeometry.h"
#include "BuildingFramework/BuildingSupportGraph.h"
#include "BuildingFramework/00Enums/E_BuildingFramework.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "Containers/Ticker.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "BuildingSubsystem.generated.h"

class ABlueprintSiteActor;
class ABuildingLineActor;
class ABuildingPieceActor;
class APlayerState;
class UBuildingRegistryCarrierComponent;
class UDA_BlueprintDefinition;
class UDA_BuildingPieceDefinition;

// Doc B09 guide TR4. Host only. Raised just before a line record is removed, while it can still be read.
DECLARE_MULTICAST_DELEGATE_TwoParams(FD_BuildingLineRemoved, const FS_LineRecord&, E_LineRemovalCause);
// Doc B09 guide TR4. Host only. Raised at the start of clearAll() (a restore), while every record can still be read.
DECLARE_MULTICAST_DELEGATE(FD_BuildingLinesCleared);

// What the placement checks know about one nearby piece: on the host from a record, on a client from a loaded actor.
struct FS_BuildingNeighbour{
    FGuid id;
    FS_BuildingBox box;
    bool providesSupport = true;
    bool canHangBelow = false;
    float score = 0.0f;
};

// What a check may skip: dev commands and tests only.
struct FS_BuildCheckOptions{
    bool skipPlayerChecks = false;
    bool skipUnlock = false;
    bool skipCost = false;
};

// What probeGround found under a box (3.2).
struct FS_GroundContact{
    // Real ground: landscape, or an actor or component tagged UBuildingSettings::groundTag (terrain, rock).
    bool touchesGround = false;
    // Frozen water: never ground (Doc B14 3.7).
    bool touchesIce = false;
};

// B01 4.1: the API and logic of the building registry and the support graph (BD1). One per game world, on every machine:
// the host runs every command; a client uses only the queries and the preview check.
UCLASS()
class THEAWAKEN_API UBuildingSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UBuildingSubsystem* get(const UObject* worldContext);

    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void OnWorldBeginPlay(UWorld& inWorld) override;
    /** D7 rule 8: a collapse's views are still being taken down; build requests are refused until it ends (the client can retry). */
    bool isCollapseInProgress() const{
        return takedownQueue.Num() > 0;
    }

    // ---- queries ----
    bool isServer() const;
    const UDA_BuildingPieceDefinition* getPieceDefinition(FName pieceId) const;
    // Host: the record. Null on a client: records are host-only (BD1).
    const FS_PieceSaveRecord* findPieceRecord(const FGuid& pieceId) const;
    /** QUERY, host. FIX-8 (OPT-AI-003): is any piece that counts as a player base within radius of location? Reads the records and the
     *  spatial index, no physics query, so its cost follows the pieces near the point, not every primitive in the scene. */
    bool hasPlayerBasePieceWithin(const FVector& location, float radiusCm) const;
    ABuildingPieceActor* findPieceActor(const FGuid& pieceId) const;
    // B01 GetIntegrityScore: the host reads the graph, a client the replicated actor.
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") float getIntegrityScore(const FGuid& pieceId) const;
    // ---- D8 (FIX-13): the client's copy of scores the host sent for its build preview ----
    /** Client. Stores the host's answer to a preview request. */
    void receiveClientScores(const TArray<FGuid>& pieceIds, const TArray<float>& scores);
    /** Client. Drops a cached score (its piece changed state). */
    void forgetClientScore(const FGuid& pieceId);
    const FBuildingSupportGraph& getGraph() const;
    int32 getPieceCount() const;
    UBuildingRegistryCarrierComponent* getCarrier() const;
    // The support box of a definition at a transform (BD3).
    static FS_BuildingBox makePieceBox(const UDA_BuildingPieceDefinition& definition, const FTransform& transform);
    // Every piece whose box touches `box` within padding. Host: records; client: loaded actors.
    void gatherNeighbours(const FS_BuildingBox& box, float padding, TArray<FS_BuildingNeighbour>& outNeighbours) const;

    // ---- views (BD25) ----
    // TEMPORARY until Doc02 18.1 streaming exists: every area counts as loaded.
    bool isAreaLoaded(const FVector& location) const;
    ABuildingPieceActor* spawnViewFor(const FS_PieceSaveRecord& record);
    void removeView(const FGuid& pieceId);
    // A client's loaded actor puts its box in the index so the preview sees it (called by the actor).
    void registerClientView(ABuildingPieceActor* actor);
    void unregisterClientView(ABuildingPieceActor* actor);

    // ---- keep-out sources (BD15). An implementer of IBPI_BuildKeepOut registers in BeginPlay, unregisters in EndPlay. ----
    void registerKeepOut(UObject* source);
    void unregisterKeepOut(UObject* source);

    // ---- messages (Doc02 11, 19.2) and cosmetic events (Doc B21) ----
    template<typename MessageType>
    void broadcast(const FGameplayTag& channel, const MessageType& message) const;
    void raiseCosmetic(const FGameplayTag& eventTag, const FVector& location, AActor* instigator) const;

    // ---- small helpers shared by every section ----
    // A pawn, controller or PlayerState becomes its PlayerState. Null for anything else.
    static APlayerState* toPlayerState(const AActor* requester);
    // The informational placer id (Doc R01 character id). Invalid for no player.
    static FGuid getCharacterIdOf(const APlayerState* player);
    // BD28: the door / window / fence / furniture state into the record. Host.
    void writeObjectState(const FGuid& pieceId, int32 newState);

    // ---- B01 4.1 / 10.1 placement (Section 5) ----
    // B01 CanPlaceAt: the full check without spawning. The preview calls it on the owning client (not authoritative);
    // requestPlacePiece runs it again on the host.
    FS_BuildValidationResult canPlaceAt(APlayerState* player, const FS_BuildPlacementRequest& request) const;
    // B01 RequestPlacePiece. Host. On success outPieceId is the new piece (or, in two-point mode, the new line).
    FS_BuildValidationResult requestPlacePiece(APlayerState* player, const FS_BuildPlacementRequest& request, FGuid& outPieceId, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    FS_BuildValidationResult validatePlacement(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildCheckOptions& options) const;

    // ---- shared checks, reused by demolition, repair, blueprints, lines and lights ----
    // Doc02 19.6 / BD4: yaw only, scale 1. Every transform a client sends goes through this.
    static FTransform sanitiseTransform(const FTransform& transform);
    // Step 0 (Doc02 19.6). targetActor (optional) is ignored by the line-of-sight trace. Empty tag = allowed.
    FGameplayTag checkPlayer(APlayerState* player, const FVector& target, float range, bool requiresBag, const AActor* targetActor) const;
    // 3.5 through Doc R06 (BD14). Empty tag = always unlocked.
    bool isUnlocked(const FGameplayTag& blueprintTag) const;
    // 3.4: carried units first, then the bag, the bag only for non-heavy items.
    int32 countAvailable(APlayerState* player, FName itemId) const;
    bool hasMaterials(APlayerState* player, const TArray<FS_BuildMaterialCost>& cost) const;
    // Host. Hands first, then bag. Call only after hasMaterials passed in the same frame.
    void consumeMaterials(APlayerState* player, const TArray<FS_BuildMaterialCost>& cost);
    // Step 3 for one box. ignoreActors are left out of the world test.
    FGameplayTag checkOverlap(const FS_BuildingBox& box, bool mayTouchStaticGround, const TArray<const AActor*>& ignoreActors) const;
    FGameplayTag checkKeepOut(const FS_BuildingBox& box) const;
    // Step 4 for one box: fills isAnchor, supporters, supported, predictedIntegrity, resolvedParentPieceId.
    FGameplayTag checkSupport(const FS_BuildingBox& box, const UDA_BuildingPieceDefinition& definition, FS_BuildValidationResult& inOutResult) const;
    FGameplayTag checkClimbSpace(const UDA_BuildingPieceDefinition& definition, const FTransform& transform) const;

    // Static level geometry within contactTolerance of the box (3.2: terrain or rock). Ice is never ground (Doc B14 3.7).
    FS_GroundContact probeGround(const FS_BuildingBox& box) const;
    // BD36: real ground only: a landscape, or an actor or component tagged UBuildingSettings::groundTag.
    static bool isGroundActor(const AActor* actor, const UPrimitiveComponent* component = nullptr);

    // ---- Section 6: detach, recompute, collapse, damage (host) ----
    // Removes a piece for any reason and starts the localized recompute (3.3). removedByPlayerId is the player behind it
    // (Building.Piece.Collapsed carries it for the pieces that fall as a result, A111).
    void removePiece(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag = FGameplayTag());
    // B01 6.1, from IBPI_Buildable::applyDamage. At zero durability the piece is destroyed (Building.Piece.Destroyed).
    void damagePiece(const FGuid& pieceId, float amount, const FGameplayTag& sourceTag);
    // True while a recompute or a batch of collapses is still pending.
    bool isIntegrityBusy() const;
    // Finishes every pending recompute and collapse now (tests, the save capture, dev commands).
    void flushIntegrity();
    // A103 S4-F21: "moved furniture updates its record transform and re-checks support". Host. Doc B11 calls it when a
    // grab of a furniture piece ends. The new spot passes the placement checks (no cost, the piece itself ignored); the old
    // place is a detach, the new one an attach. (A cut fence is a demolition: removePiece(id, Demolished, player), no refund.)
    FS_BuildValidationResult movePiece(APlayerState* player, const FGuid& pieceId, const FTransform& newTransform, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());

    // ---- Section 7: demolition, refunds, repair (host) ----
    // B01 RequestDemolishPiece. Any player, any piece (§16). A Bagless player may demolish (S4-F07).
    FS_BuildCommandResult requestDemolishPiece(APlayerState* player, const FGuid& pieceId, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // B01 RequestRepairPiece: restores to full (BD16).
    FS_BuildCommandResult requestRepairPiece(APlayerState* player, const FGuid& pieceId, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // 3.6: why this piece cannot be demolished by hand now, the support chain included (S4-F03). Empty = it can.
    FGameplayTag findDemolishBlocker(const FGuid& pieceId) const;
    // Pure (tests). BD9: everything (manual, demolishRefundPercent) or half rounded down per line (blueprint).
    static TArray<FS_BuildMaterialCost> computeRefund(const TArray<FS_BuildMaterialCost>& spent, bool builtFromBlueprint, float manualPercent, float blueprintFraction);
    // Pure (tests). BD37: adds `spent` to the structure's ledger and returns what is now owed, so the structure as a whole
    // returns floor(half) per material line however its pieces are demolished.
    static TArray<FS_BuildMaterialCost> computeStructureRefund(FS_StructureRefundRecord& ledger, const TArray<FS_BuildMaterialCost>& spent, float blueprintFraction);
    // Pure (tests). BD16.
    static TArray<FS_BuildMaterialCost> computeRepairCost(const TArray<FS_BuildMaterialCost>& baseCost, float missingFraction, float costFraction);
    // 3.6 S4-F07, Doc02 19.5: heavy items loose at the site; the rest through GrantOrDrop (bag first, surplus at the feet);
    // everything loose at the site when the player is Bagless.
    void returnItems(APlayerState* player, const TArray<FS_InventoryEntry>& entries, const FVector& siteLocation);
    static FS_InventoryEntry makeStackEntry(FName itemId, int32 quantity);

    // ---- Section 8: prebuilt blueprints (host unless noted) ----
    // Places a site after the whole-structure test of 3.9 (S4-F02). Nothing is spent.
    FS_BuildCommandResult requestPlaceBlueprint(APlayerState* player, FName blueprintId, const FTransform& transform, bool hasSecondTransform, const FTransform& secondTransform, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // B01 DepositToBlueprint. itemId None = whatever fits: what is in the hands first, then the bag (3.4, BD11).
    FS_BuildCommandResult depositToBlueprint(APlayerState* player, const FGuid& siteId, FName itemId, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // Returns every deposited item (amendment Q1-Q21). Never refused for holding items. A Bagless player may cancel.
    FS_BuildCommandResult cancelBlueprint(APlayerState* player, const FGuid& siteId, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // Turns a finished site into pieces. Called by the last deposit and by Awaken.Build.CompleteBlueprint.
    void completeBlueprint(const FGuid& siteId, APlayerState* player);
    // B01 GetBlueprintNextRequirement. Every machine (a client reads the replicated site).
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FS_BlueprintRequirement getBlueprintNextRequirement(const FGuid& siteId) const;
    // B01 GetTotalRemainingMaterials (3.11): every unfinished blueprint in the world. Every machine (the carrier replicates it).
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") TArray<FS_BuildMaterialCost> getTotalRemainingMaterials() const;
    // The test of 3.9, also used by the preview. Empty tag = the finished structure would stand.
    FGameplayTag checkBlueprintSite(const UDA_BlueprintDefinition& blueprint, const FTransform& transform, const FTransform& secondTransform) const;
    ABlueprintSiteActor* findSiteActor(const FGuid& siteId) const;
    // A client's loaded site registers itself (the host fills siteViews when it spawns them).
    void registerSiteView(ABlueprintSiteActor* site);
    void unregisterSiteView(ABlueprintSiteActor* site);
    // Tells the requesting player why (Section 12 sends it to their machine). Host.
    void notifyRefusal(APlayerState* player, const FGameplayTag& reason) const;

    // ---- Section 9: two-point lines (3.13) ----
    // The first press with the rope tool: fixes the first end, held on the host for this player only, never saved (S4-F33).
    FS_BuildCommandResult fixLineStart(APlayerState* player, FName definitionId, const FVector& point, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // Discards the held first point. Called by a cancel, and by the pawn's EndPlay (death, Downed, disconnect, scene: BU12.4).
    void cancelLineStart(APlayerState* player);
    const FS_LineRecord* findLineRecord(const FGuid& lineId) const;
    // 3.13 steps 4 and 5. endA / endB may be invalid (a prebuilt line before its ends exist).
    // ignoreActor: the requester's pawn, standing at one end.
    FGameplayTag checkLineGeometry(const UDA_BuildingPieceDefinition& definition, const FVector& pointA, const FVector& pointB, const FGuid& endA, const FGuid& endB, const AActor* ignoreActor = nullptr) const;
    // Doc B09 guide TR4. Host. Removes one line record and its view. No refund of its own (S4-F16).
    // Raises onLineRemoved first, so Transport drops what is on the line at the break point (ST-06).
    void removeLine(const FGuid& lineId, E_LineRemovalCause cause);
    // Doc B09 guide TR4. Host: the loaded view of a line, or null.
    ABuildingLineActor* findLineActor(const FGuid& lineId) const;
    // Doc B09 guide TR4. Host only. Bound by UTransportSubsystem.
    FD_BuildingLineRemoved onLineRemoved;
    // Doc B09 guide TR4. Host only. clearAll() empties carrier->lines without removeLine (no per-line message, no drops):
    // Transport discards every packet and ends every ride, because nothing in transit survives a load (B09 3.9, 8, A93).
    FD_BuildingLinesCleared onLinesCleared;

    // ---- Section 10: lights (3.7) ----
    FS_BuildCommandResult setLightLit(APlayerState* player, const FGuid& pieceId, bool lit, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // One fuel item from the hands, then the bag (3.7: "restoring FuelRemaining rather than requiring full replacement").
    FS_BuildCommandResult refuelLight(APlayerState* player, const FGuid& pieceId, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // Pure (tests). BD17.
    static float computeFuelRemaining(bool isLit, bool requiresFuel, float fuelAtReference, int64 referenceGameTime, int64 now);
    float getFuelRemaining(const FGuid& pieceId) const;
    // Doc R12's GameTime (Doc02 19.4). Tests set testGameTime instead.
    int64 getGameTimeNow() const;
    TOptional<int64> testGameTime;

    // ---- Section 13: the Doc R13 contract ----
    // B01 GetSnapshotForSave. Finishes pending collapses first (so a collapsing piece is written as collapsed).
    void getSnapshotForSave(FS_BuildingWorldSnapshot& outSnapshot);
    // B01 RestoreFromSnapshot: no validation (the state was valid when saved), placement order, one full pass, no collapse.
    bool restoreFromSnapshot(const FS_BuildingWorldSnapshot& snapshot);
    // False until a restore ran or something was built: an empty registry must not overwrite a real save.
    bool isReadyForSave() const;
    // Doc B06 safe spot (GameFlowSafeSpot TODO_B01): every Save Point piece, loaded or not, with its placement number.
    void getSavePointSpots(TArray<TPair<FVector, int64>>& outSpots) const;
    // Removes every record and view. Restore and tests.
    void clearAll();

protected:
    FS_BuildValidationResult validateLinePlacement(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildCheckOptions& options, const UDA_BuildingPieceDefinition& definition) const;
    FS_BuildValidationResult placeLine(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildValidationResult& validation, const FS_BuildCheckOptions& options, FGuid& outLineId);

    void finishPendingRecompute();
    void harvestRecompute();
    // One step of the work. Returns true while more remains. Safe to call directly (removePiece, flushIntegrity).
    bool tickIntegrity(float deltaTime);
    // What the core ticker calls: tickIntegrity, and forgets the handle when the work is done.
    bool tickIntegrityFromTicker(float deltaTime);
    void ensureIntegrityTicker();
    // Record, view, contents, debris damage, messages. The graph is the caller's business.
    void takeDownPiece(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag = FGameplayTag());
    void dropContents(const FS_PieceSaveRecord& record);
    void applyDebrisDamage(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition);
    void spawnDebris(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition);
    // ---- D7 (FIX-12, OPT-BLD-001): a collapse takes its records down at once and its views over frames ----
    struct FQueuedTakedown{
        FS_PieceSaveRecord record;
        E_PieceRemovalReason reason = E_PieceRemovalReason::Collapsed;
        FGuid removedByPlayerId;
        FGameplayTag reasonTag;
    };
    TArray<FQueuedTakedown> takedownQueue;
    bool drainViewsInTick = true;   // false while flushIntegrity settles the records: the view queue never runs in one frame
    /** Records part (at once): lines, light timer, record, index, carrier. Returns false when the piece has no record. */
    bool takeDownRecord(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag, FQueuedTakedown& outTakedown);
    /** View part (queued for collapses): station, contents, debris damage, recovered materials, the actor, the message, the cosmetic event. */
    void finishTakedown(const FQueuedTakedown& takedown);
    /** Runs up to maxCount queued takedowns. Returns true while some remain. */
    bool drainTakedowns(int32 maxCount);
    /** D7 collapse recovery: the piece's materials as loose items, at most its demolish refund. */
    void recoverMaterials(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition);
    /** D7 local debris: every machine spawns its own, from the collapse cosmetic event. */
    void onCosmeticReceived(FGameplayTag channel, const struct FS_CosmeticEvent& event);
    FGameplayMessageListenerHandle cosmeticListener;
    // Hooks that Sections 9 and 10 fill: lines on a removed end, a removed light's timer.
    void removeLinesAttachedTo(const FGuid& pieceId);
    void cancelLightTimer(const FGuid& pieceId);

    FTSTicker::FDelegateHandle integrityTicker;
    // Fallen pieces waiting to be taken down, each with the player whose cut made it fall (A111).
    TMap<FGuid, FGuid> pendingCollapses;
    FGuid recomputeCause;

    // InUse or NotEmpty for one piece, loaded or not. Empty = free.
    FGameplayTag findBlockerOnPiece(const FGuid& pieceId) const;

    ABlueprintSiteActor* spawnSiteView(const FS_BlueprintSiteRecord& record);
    void recomputeTotals();
    TMap<FGuid, TWeakObjectPtr<ABlueprintSiteActor>> siteViews;

    void onBlueprintCompletedLine(const FS_BlueprintSiteRecord& site, const UDA_BlueprintDefinition& blueprint, const TMap<FIntPoint, FGuid>& pieceOfSlot);

    struct FS_PendingLineStart{
        FName definitionId;
        FVector point = FVector::ZeroVector;
        FGuid endPieceId;
    };
    // The placed piece a line end touches (within contactTolerance), or an invalid id.
    FGuid findEndPieceAt(const FVector& point) const;
    void registerLine(const FS_LineRecord& record);
    ABuildingLineActor* spawnLineView(const FS_LineRecord& record);

    TMap<TWeakObjectPtr<APlayerState>, FS_PendingLineStart> pendingLineStarts;
    TMap<FGuid, TWeakObjectPtr<ABuildingLineActor>> lineViews;

    void scheduleExtinguish(const FGuid& pieceId);
    void onExtinguishDue(const FS_TimerHandle& handle, int64 gameTime);
    // raiseMessage false is never used today; kept so a restore could stay silent if the designer asks.
    // atGameTime: the moment the light went out. -1 = now. Doc B10 guide PR4: the fuel-out timer passes its own due time,
    // so a fuel that ends during a sleep skip is recorded at the moment it ended (B10 3.5, A95 UD24).
    void extinguishLight(const FGuid& pieceId, bool raiseMessage, int64 atGameTime = -1);
    void raiseLightMessage(const FGuid& pieceId, bool lit) const;
    TMap<FGuid, FS_TimerHandle> lightTimers;
    TMap<FGuid, FGuid> lightOfTimer;

    bool restoredOrBuilt = false;

    // ---- registry plumbing (host) ----
    FS_PieceSaveRecord* findPieceRecordMutable(const FGuid& pieceId);
    // Carrier + box cache + index + graph node + edges from contact (3.14). No score is computed here.
    void registerPieceRecord(const FS_PieceSaveRecord& record);
    // Carrier + box cache + index. The graph is the caller's business (Section 6).
    void unregisterPieceRecord(const FGuid& pieceId);
    void connectEdges(const FGuid& pieceId);
    FS_BuildingSupportNode makeNode(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition) const;
    // Pushes the graph's score, and the state that follows from it, to the loaded actor.
    void syncIntegrityToActor(const FGuid& pieceId);
    E_PieceIntegrityState stateForScore(const UDA_BuildingPieceDefinition& definition, float score) const;

    // ---- the index ----
    FIntVector cellOf(const FVector& location) const;
    void addToIndex(const FGuid& id, const FS_BuildingBox& box);
    void removeFromIndex(const FGuid& id);
    void queryIndex(const FBox& bounds, TArray<FGuid>& outIds) const;

    FBuildingSupportGraph graph;
    TMap<FGuid, FS_BuildingBox> pieceBoxes;
    TMap<FGuid, TArray<FIntVector>> indexCellsOf;
    TMap<FIntVector, TArray<FGuid>> index;
    TMap<FGuid, TWeakObjectPtr<ABuildingPieceActor>> pieceViews;
    // D8: scores the host sent to this client, with the time they arrived, and the ids waiting to be asked for (one request per frame).
    struct FClientScore{
        float score = 0.0f;
        double time = 0.0;
    };
    mutable TMap<FGuid, FClientScore> clientScores;
    mutable TSet<FGuid> pendingScoreRequests;
    mutable bool scoreRequestQueued = false;
    void sendPendingScoreRequests() const;
    TArray<TWeakObjectPtr<UObject>> keepOutSources;
    UPROPERTY() mutable TObjectPtr<UBuildingRegistryCarrierComponent> fallbackCarrier;
    mutable TWeakObjectPtr<UBuildingRegistryCarrierComponent> cachedCarrier;
};

template<typename MessageType>
void UBuildingSubsystem::broadcast(const FGameplayTag& channel, const MessageType& message) const{
    UWorld* world = GetWorld();
    // Never call HasInstance without a world: it asserts (the integration crash in IMPLEMENTATION_STATUS.md).
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
}

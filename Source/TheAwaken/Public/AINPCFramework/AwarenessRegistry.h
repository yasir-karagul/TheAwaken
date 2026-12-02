// Public/AINPCFramework/AwarenessRegistry.h
// Doc B12 3.22, guide Step 8. One server-side answer to "is any hostile aware of this player?" that never scans NPCs, used by the save, sleep
// and Talk gates. Keyed by target actor (players and NPCs alike, problem 13). Clients have no registry.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AwarenessRegistry.generated.h"

class ABaseAICharacter;
class APlayerState;

UCLASS()
class THEAWAKEN_API UAwarenessRegistry : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;

    static UAwarenessRegistry* get(const UObject* worldContext);

    // ---- updates (only from the memory component, Step 7) ----
    void addAwareness(ABaseAICharacter* npc, AActor* target);
    void removeAwareness(ABaseAICharacter* npc);
    void addRemembered(ABaseAICharacter* npc, AActor* target);
    void removeRemembered(ABaseAICharacter* npc, AActor* target);
    // Death, destruction, streaming out: every entry of this NPC.
    void removeNpc(ABaseAICharacter* npc);
    // A target died or was destroyed: the NPCs that had it acquired (they then lose it).
    TArray<ABaseAICharacter*> getNpcsAwareOf(const AActor* target) const;

    // ---- queries (server only; they say nothing about which NPC is aware) ----
    bool isPlayerDetected(const APlayerState* player, const FVector& referenceLocation, bool hasReference) const;
    bool isPlayerHunted(const APlayerState* player) const;
    // PROPOSED (guide, problem 13): a hostile that has this actor acquired is within the nearby distance of it.
    bool isActorThreatened(const AActor* actor) const;
    // Debug: the distance of the nearest hostile aware of the player (or that remembers it), or -1.
    float getNearestAwareHostileDistance(const APlayerState* player) const;

private:
    using FNpcSet = TSet<TWeakObjectPtr<ABaseAICharacter>>;
    TMap<TWeakObjectPtr<AActor>, FNpcSet> awareByTarget;
    TMap<TWeakObjectPtr<ABaseAICharacter>, TWeakObjectPtr<AActor>> targetByNpc;
    TMap<TWeakObjectPtr<AActor>, FNpcSet> rememberedByTarget;
    TMap<TWeakObjectPtr<ABaseAICharacter>, TSet<TWeakObjectPtr<AActor>>> rememberedByNpc;
};

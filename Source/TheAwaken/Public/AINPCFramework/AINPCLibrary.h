// Public/AINPCFramework/AINPCLibrary.h
// Doc B12 guide Step 5 item 4: the facade other frameworks call. Queries only; every rule lives in its owner.
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTagContainer.h"
#include "CombatFramework/00Enums/E_CombatFramework.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCLibrary.generated.h"

class ABaseAICharacter;
class APlayerState;
class USkeletalMeshComponent;

UCLASS()
class THEAWAKEN_API UAINPCLibrary : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    // ---- factions (3.5) ----
    // An AI character's own faction; Faction.Player for any pawn with a PlayerState and for any actor that carries Building.Flag.PlayerBase;
    // empty (Neutral to everyone) for anything else.
    UFUNCTION(BlueprintPure, Category = "Awaken|AI") static FGameplayTag getFactionOf(const AActor* actor);
    UFUNCTION(BlueprintPure, Category = "Awaken|AI") static E_FactionRelationship getRelation(const AActor* from, const AActor* to);
    UFUNCTION(BlueprintPure, Category = "Awaken|AI") static E_FactionRelationship getRelationToPlayers(const AActor* actor);
    UFUNCTION(BlueprintPure, Category = "Awaken|AI") static bool isHostileToPlayers(const AActor* actor);
    // Used before the faction component is initialized.
    static bool isFactionHostileToPlayers(const UObject* worldContext, const FGameplayTag& factionTag);
    static bool isFriendlyFaction(const UObject* worldContext, const FGameplayTag& factionTag);
    static E_FactionRelationship getFactionRelation(const UObject* worldContext, const FGameplayTag& factionA, const FGameplayTag& factionB);
    UFUNCTION(BlueprintPure, Category = "Awaken|AI") static bool isFriendlyNpc(const AActor* actor);
    static bool isHostileRelation(E_FactionRelationship relation){
        return relation == E_FactionRelationship::Hostile || relation == E_FactionRelationship::AtWar;
    }
    static bool isFriendlyRelation(E_FactionRelationship relation){
        return relation == E_FactionRelationship::Friendly || relation == E_FactionRelationship::Allied;
    }
    // A pawn a player controls or owns (it has a PlayerState).
    static bool isPlayerPawn(const AActor* actor);
    // A piece of a player base (Building.Flag.PlayerBase, read generically, 3.5).
    static bool isPlayerBasePiece(const AActor* actor);

    // ---- awareness (3.22), server only ----
    // referenceLocation: the point the nearby distance is measured from (the sleep object). Invalid = the player's pawn.
    static bool isPlayerDetected(const APlayerState* player, const FVector& referenceLocation, bool hasReference);
    static bool isPlayerDetected(const APlayerState* player);
    static bool isPlayerHunted(const APlayerState* player);
    static bool isActorThreatened(const AActor* actor);

    // ---- ids ----
    static ABaseAICharacter* findByNpcId(const UObject* worldContext, const FGuid& npcId);
    // The B19 PlayerIdentity primary id (the saved form of a player), or an empty string.
    static FString getPlayerIdentity(const APlayerState* player);
    static APlayerState* findPlayerByIdentity(const UObject* worldContext, const FString& identity);

    // ---- combat (8.1, problem 17) ----
    // The victim's profile hitZoneMap: a listed bone, else the nearest listed ancestor. False when the victim has no profile map
    // (the caller then uses R03's shared table).
    static bool findHitZoneFor(const AActor* victim, FName bone, const USkeletalMeshComponent* mesh, E_HitZone& outZone);
};

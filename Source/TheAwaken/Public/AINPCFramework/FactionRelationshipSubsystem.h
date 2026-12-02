// Public/AINPCFramework/FactionRelationshipSubsystem.h
// Doc B12 3.5, guide Step 5. Every "is this hostile to that" question in the project has one answer: this table.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "FactionRelationshipSubsystem.generated.h"

class UDA_FactionDefinition;

UCLASS()
class THEAWAKEN_API UFactionRelationshipSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type worldType) const override;

    static UFactionRelationshipSubsystem* get(const UObject* worldContext);

    // Same faction = Friendly; a pair neither side states = Neutral; a runtime override wins.
    E_FactionRelationship getRelation(const FGameplayTag& factionA, const FGameplayTag& factionB) const;
    bool isHostileToPlayers(const FGameplayTag& factionTag) const;
    bool isFriendlyToPlayers(const FGameplayTag& factionTag) const;

    // §2: "this capability exists but nothing in the current design requires it on day one". Server only, logs, not saved (PROPOSED).
    void setRuntimeRelation(const FGameplayTag& factionA, const FGameplayTag& factionB, E_FactionRelationship relation);

    // Two faction assets with the same tag, no Faction.Player asset, a relation the two sides disagree on (Step 3 item 7).
    void collectProblems(TArray<FString>& errors) const;
    int32 getFactionCount() const;

    // Tests: start from an empty table (no Asset Manager scan) and add definitions by hand.
    void resetForTest();
    void registerFaction(const UDA_FactionDefinition* definition);

private:
    void ensureLoaded() const;
    static uint64 makePairKey(const FGameplayTag& factionA, const FGameplayTag& factionB);

    UPROPERTY() mutable TArray<TObjectPtr<const UDA_FactionDefinition>> definitions;
    mutable TMap<FGameplayTag, TWeakObjectPtr<const UDA_FactionDefinition>> byTag;
    TMap<uint64, E_FactionRelationship> runtimeRelations;
    mutable bool isLoaded = false;
};

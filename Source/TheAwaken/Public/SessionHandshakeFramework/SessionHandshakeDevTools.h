// Private/SessionHandshakeFramework/SessionHandshakeDevTools.h
// Test objects for the dev commands (SessionHandshakeDevCommands.cpp). Not used by the game.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GameplayTagContainer.h"
#include "SessionHandshakeFramework/00Enums/E_SessionHandshakeFramework.h"
#include "SessionHandshakeFramework/01Structs/S_SessionHandshakeFramework.h"
#include "SessionHandshakeFramework/03Interfaces/BPI_JoinGateSource.h"
#include "SessionHandshakeFramework/03Interfaces/BPI_CharacterLookupSource.h"
#include "SessionHandshakeDevTools.generated.h"

// A join gate that counts its calls. refuse true answers Session.JoinFailReason.Banned, false lets the peer through.
UCLASS()
class UDevJoinGate : public UObject, public IBPI_JoinGateSource{
    GENERATED_BODY()

public:
    bool refuse = true;
    mutable int32 callCount = 0;

    virtual FGameplayTag evaluateJoin_Implementation(const FS_PlayerIdentity& identity) const override;
};

// A returning-player lookup that counts its calls and answers what the command says.
UCLASS()
class UDevCharacterLookup : public UObject, public IBPI_CharacterLookupSource{
    GENERATED_BODY()

public:
    E_ReturningLookup answer = E_ReturningLookup::NewPlayer;
    mutable int32 callCount = 0;

    virtual E_ReturningLookup lookupCharacter_Implementation(const TArray<FString>& lookupIds) const override;
};

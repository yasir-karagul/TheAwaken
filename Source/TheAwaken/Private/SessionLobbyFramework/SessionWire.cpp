#include "SessionLobbyFramework/SessionWire.h"
#include "JsonObjectConverter.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace{
    // Lobby attribute keys. Short, upper case, stable: a renamed key makes old and new builds invisible to each other (that is fine,
    // they could not play together anyway).
    const TCHAR* keyHostName = TEXT("AWK_NAME");
    const TCHAR* keyPlayers = TEXT("AWK_PLAYERS");
    const TCHAR* keyMaxPlayers = TEXT("AWK_MAX");
    const TCHAR* keyBuild = TEXT("AWK_BUILD");
    const TCHAR* keyContentHash = TEXT("AWK_HASH");
    const TCHAR* keyVisibility = TEXT("AWK_VIS");
    const TCHAR* keyPassword = TEXT("AWK_PWD");

    constexpr int32 maxHostNameChars = 64;

    template<typename T>
    FString structToJson(const T& value){
        FString json;
        FJsonObjectConverter::UStructToJsonObjectString(T::StaticStruct(), &value, json, 0, 0, 0, nullptr, false);
        return json;
    }

    template<typename T>
    bool jsonToStruct(const FString& json, T& value){
        T parsed;
        if(json.IsEmpty() || !FJsonObjectConverter::JsonObjectStringToUStruct(json, &parsed, 0, 0)){
            return false;
        }
        value = parsed;
        return true;
    }

    FString oneFieldJson(const TCHAR* field, const FString& text){
        TSharedRef<FJsonObject> object = MakeShared<FJsonObject>();
        object->SetStringField(field, text);
        FString json;
        TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&json);
        FJsonSerializer::Serialize(object, writer);
        return json;
    }

    bool readOneField(const FString& json, const TCHAR* field, FString& text){
        TSharedPtr<FJsonObject> object;
        TSharedRef<TJsonReader<TCHAR>> reader = TJsonReaderFactory<TCHAR>::Create(json);
        if(!FJsonSerializer::Deserialize(reader, object) || !object.IsValid()){
            return false;
        }
        return object->TryGetStringField(field, text);
    }

    bool isKnownKind(uint8 value){
        return value >= static_cast<uint8>(E_SessionWireKind::Claim) && value <= static_cast<uint8>(E_SessionWireKind::RoomEnded);
    }
}

// ============================================================================
// Packets
// ============================================================================

TArray<TArray<uint8>> FSessionWire::splitMessage(E_SessionWireKind kind, uint16 messageId, const FString& payload, int32 maxPacketBytes){
    TArray<TArray<uint8>> packets;
    const int32 pieceBytes = maxPacketBytes - headerBytes;
    if(kind == E_SessionWireKind::None || pieceBytes <= 0){
        return packets;
    }
    const FTCHARToUTF8 utf8(*payload);
    const int32 totalBytes = utf8.Length();
    if(totalBytes > maxMessageBytes){
        return packets;
    }
    const int32 count = FMath::Max(1, FMath::DivideAndRoundUp(totalBytes, pieceBytes));
    if(count > 255){
        return packets;
    }
    const uint8* bytes = reinterpret_cast<const uint8*>(utf8.Get());
    for(int32 index = 0; index < count; index++){
        const int32 offset = index * pieceBytes;
        const int32 length = FMath::Min(pieceBytes, totalBytes - offset);
        TArray<uint8>& packet = packets.AddDefaulted_GetRef();
        packet.Reserve(headerBytes + length);
        packet.Add(magic0);
        packet.Add(magic1);
        packet.Add(version);
        packet.Add(static_cast<uint8>(kind));
        packet.Add(static_cast<uint8>(messageId & 0xFF));
        packet.Add(static_cast<uint8>((messageId >> 8) & 0xFF));
        packet.Add(static_cast<uint8>(index));
        packet.Add(static_cast<uint8>(count));
        if(length > 0){
            packet.Append(bytes + offset, length);
        }
    }
    return packets;
}

FString FSessionWire::claimToPayload(const FS_JoinClaim& claim){
    return structToJson(claim);
}

bool FSessionWire::payloadToClaim(const FString& payload, FS_JoinClaim& claim){
    return jsonToStruct(payload, claim);
}

FString FSessionWire::verdictToPayload(const FS_JoinVerdictPacket& verdict){
    return structToJson(verdict);
}

bool FSessionWire::payloadToVerdict(const FString& payload, FS_JoinVerdictPacket& verdict){
    return jsonToStruct(payload, verdict);
}

FString FSessionWire::startToPayload(const FString& connectAddress){
    return oneFieldJson(TEXT("connectAddress"), connectAddress);
}

bool FSessionWire::payloadToStart(const FString& payload, FString& connectAddress){
    return readOneField(payload, TEXT("connectAddress"), connectAddress);
}

FString FSessionWire::roomEndedToPayload(const FGameplayTag& reason){
    return oneFieldJson(TEXT("reason"), reason.IsValid() ? reason.ToString() : FString());
}

bool FSessionWire::payloadToRoomEnded(const FString& payload, FGameplayTag& reason){
    FString name;
    if(!readOneField(payload, TEXT("reason"), name)){
        return false;
    }
    reason = name.IsEmpty() ? FGameplayTag() : FGameplayTag::RequestGameplayTag(FName(*name), false);   // never a tag this build does not know
    return true;
}

// ============================================================================
// Source keys
// ============================================================================

const TCHAR* FSessionWire::socketName(){
    return TEXT("AwakenSession");   // at most 32 characters, letters and digits (EOS_P2P_SocketId)
}

FString FSessionWire::makeSourceKey(const FString& productUserId){
    return productUserId.ToLower() + TEXT("|") + socketName();
}

FString FSessionWire::remoteIdFromSourceKey(const FString& sourceKey){
    FString id;
    FString socket;
    if(!sourceKey.Split(TEXT("|"), &id, &socket) || socket != socketName() || id.IsEmpty()){
        return FString();
    }
    for(const TCHAR character : id){
        if(!FChar::IsHexDigit(character)){
            return FString();   // a Product User Id is hex
        }
    }
    return id;
}

// ============================================================================
// The room
// ============================================================================

void FSessionWire::roomToAttributes(const FS_RoomInfo& info, TMap<FString, FString>& attributes){
    attributes.Reset();
    attributes.Add(keyHostName, info.hostDisplayName.Left(maxHostNameChars));
    attributes.Add(keyPlayers, FString::FromInt(info.playerCount));
    attributes.Add(keyMaxPlayers, FString::FromInt(info.maxPlayers));
    attributes.Add(keyBuild, FString::FromInt(info.buildNumber));
    attributes.Add(keyContentHash, info.contentHash);
    attributes.Add(keyVisibility, FString::FromInt(static_cast<int32>(info.visibility)));
    attributes.Add(keyPassword, info.hasPassword ? TEXT("1") : TEXT("0"));
}

TArray<FString> FSessionWire::attributeKeys(){
    return {keyHostName, keyPlayers, keyMaxPlayers, keyBuild, keyContentHash, keyVisibility, keyPassword};
}

bool FSessionWire::attributesToRoom(const TMap<FString, FString>& attributes, FS_RoomInfo& info){
    for(const FString& key : attributeKeys()){
        if(!attributes.Contains(key)){
            return false;
        }
    }
    const FString& players = attributes[keyPlayers];
    const FString& maxPlayers = attributes[keyMaxPlayers];
    const FString& build = attributes[keyBuild];
    const FString& visibility = attributes[keyVisibility];
    const FString& password = attributes[keyPassword];
    if(!players.IsNumeric() || !maxPlayers.IsNumeric() || !build.IsNumeric() || !visibility.IsNumeric()){
        return false;
    }
    const int32 visibilityValue = FCString::Atoi(*visibility);
    if(visibilityValue < static_cast<int32>(E_SessionVisibility::Open) || visibilityValue > static_cast<int32>(E_SessionVisibility::Hidden)){
        return false;
    }
    if(password != TEXT("0") && password != TEXT("1")){
        return false;
    }
    FS_RoomInfo parsed = info;   // keeps roomId: the caller sets it from the lobby
    parsed.hostDisplayName = attributes[keyHostName].Left(maxHostNameChars);
    parsed.playerCount = FCString::Atoi(*players);
    parsed.maxPlayers = FCString::Atoi(*maxPlayers);
    parsed.buildNumber = FCString::Atoi(*build);
    parsed.contentHash = attributes[keyContentHash];
    parsed.visibility = static_cast<E_SessionVisibility>(visibilityValue);
    parsed.hasPassword = password == TEXT("1");
    info = parsed;
    return true;
}

bool FSessionWire::isListedFor(E_SessionVisibility visibility, const FString& hostId, const TSet<FString>& localFriendIds){
    switch(visibility){
        case E_SessionVisibility::Open:   return true;
        case E_SessionVisibility::Locked: return !hostId.IsEmpty() && localFriendIds.Contains(hostId.ToLower());
        default:                          return false;   // Hidden: only by link (acceptance 5)
    }
}

int32 FSessionWire::lobbyPermissionFor(E_SessionVisibility visibility){
    return visibility == E_SessionVisibility::Hidden ? 2 : 0;
}

// ============================================================================
// Which transport
// ============================================================================

E_SessionTransportPick FSessionWire::chooseTransport(bool hasConfiguredClass, bool configuredIsEos, bool eosCompiledIn, bool eosReady, FString& why){
    if(hasConfiguredClass && !configuredIsEos){
        why = TEXT("the transport class set in Project Settings > Awaken Session and Lobby");
        return E_SessionTransportPick::Configured;
    }
    if(!eosCompiledIn){
        why = TEXT("this build has no EOS SDK (the EOSShared plugin is off)");
        return E_SessionTransportPick::Null;
    }
    if(!eosReady){
        why = TEXT("no EOS platform is running or no player is signed in to EOS Connect (OnlineSubsystemEOS off, artifact settings empty, or not logged in yet; see FIXPASS_EDITOR_CHANGES.md section 14)");
        return E_SessionTransportPick::Null;
    }
    why = TEXT("EOS is compiled in, its platform is running and a player is signed in");
    return E_SessionTransportPick::Eos;
}

// ============================================================================
// Assembler
// ============================================================================

bool FSessionWireAssembler::addPacket(const FString& senderKey, const uint8* data, int32 size, E_SessionWireKind& kind, FString& payload){
    if(data == nullptr || size < FSessionWire::headerBytes || data[0] != FSessionWire::magic0 || data[1] != FSessionWire::magic1
        || data[2] != FSessionWire::version || !isKnownKind(data[3])){
        partials.Remove(senderKey);
        return false;
    }
    const E_SessionWireKind packetKind = static_cast<E_SessionWireKind>(data[3]);
    const uint16 messageId = static_cast<uint16>(data[4] | (data[5] << 8));
    const uint8 index = data[6];
    const uint8 count = data[7];
    if(count == 0 || index >= count){
        partials.Remove(senderKey);
        return false;
    }

    FPartial* partial = partials.Find(senderKey);
    if(index == 0){
        if(partial == nullptr){
            if(partials.Num() >= maxPendingSenders){
                return false;   // a flood of new senders gets nothing kept
            }
            partial = &partials.Add(senderKey);
        }
        *partial = FPartial();   // a new message replaces an unfinished one
        partial->kind = packetKind;
        partial->messageId = messageId;
        partial->count = count;
    }else if(partial == nullptr || partial->kind != packetKind || partial->messageId != messageId || partial->count != count || partial->nextIndex != index){
        partials.Remove(senderKey);   // out of order or a stray piece: the message is lost, the sender sends again
        return false;
    }

    const int32 pieceBytes = size - FSessionWire::headerBytes;
    if(partial->bytes.Num() + pieceBytes > FSessionWire::maxMessageBytes){
        partials.Remove(senderKey);
        return false;
    }
    partial->bytes.Append(data + FSessionWire::headerBytes, pieceBytes);
    partial->nextIndex = index + 1;
    if(partial->nextIndex < partial->count){
        return false;
    }

    kind = partial->kind;
    const FUTF8ToTCHAR text(reinterpret_cast<const ANSICHAR*>(partial->bytes.GetData()), partial->bytes.Num());
    payload = FString(text.Length(), text.Get());
    partials.Remove(senderKey);
    return true;
}

void FSessionWireAssembler::forgetSender(const FString& senderKey){
    partials.Remove(senderKey);
}

void FSessionWireAssembler::reset(){
    partials.Reset();
}

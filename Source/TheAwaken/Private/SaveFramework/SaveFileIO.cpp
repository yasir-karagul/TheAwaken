#include "SaveFramework/SaveFileIO.h"
#include "SaveFramework/SaveConstants.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "StructUtils/InstancedStruct.h"
#include "UObject/GarbageCollection.h"   // FGCScopeGuard
#include "UObject/PropertyOptional.h"
#include "UObject/UnrealType.h"

namespace{
    constexpr int32 envelopePrefixBytes = sizeof(uint32) + sizeof(int32) + sizeof(int32);   // magic + envelope version + header length
    constexpr int32 maxHeaderBytes = 64 * 1024;
}

bool FSaveFileIO::serializeSave(USaveGame* save, TArray<uint8>& payload){
    payload.Reset();
    if(!save){
        return false;
    }
    if(IsInGameThread()){
        return UGameplayStatics::SaveGameToMemory(save, payload);
    }
    // FIX-14: a worker. No garbage collection while the save object and the struct types it names are read.
    FGCScopeGuard noCollection;
    return UGameplayStatics::SaveGameToMemory(save, payload);
}

// ---- FIX-14: may this save be serialized off the game thread? ----------------------------------------------------------------

namespace{
    enum class E_TypeData : uint8{
        Plain,             // no reference anywhere in the type
        Dynamic,           // holds an FInstancedStruct somewhere: the answer depends on the value
        HoldsReferences    // a hard, weak or lazy object reference, an interface or a delegate
    };

    E_TypeData worst(E_TypeData a, E_TypeData b){
        return static_cast<uint8>(a) > static_cast<uint8>(b) ? a : b;
    }

    // Weak keys: a struct type rebuilt in the editor (a recompiled Blueprint struct) is a new object and is classified again.
    TMap<TWeakObjectPtr<const UStruct>, E_TypeData>& typeCache(){
        static TMap<TWeakObjectPtr<const UStruct>, E_TypeData> cache;   // game thread only (holdsOnlyPlainData checks it)
        return cache;
    }

    E_TypeData classifyStruct(const UStruct* type);

    E_TypeData classifyProperty(const FProperty* property){
        if(property->IsA<FSoftObjectProperty>()){   // FSoftClassProperty derives from it: a path, written as a string
            return E_TypeData::Plain;
        }
        if(property->IsA<FObjectPropertyBase>() || property->IsA<FInterfaceProperty>() || property->IsA<FDelegateProperty>()
            || property->IsA<FMulticastDelegateProperty>()){
            return E_TypeData::HoldsReferences;
        }
        if(const FStructProperty* structProperty = CastField<FStructProperty>(property)){
            return classifyStruct(structProperty->Struct);
        }
        if(const FArrayProperty* arrayProperty = CastField<FArrayProperty>(property)){
            return classifyProperty(arrayProperty->Inner);
        }
        if(const FSetProperty* setProperty = CastField<FSetProperty>(property)){
            // Not walked by value: an instanced struct inside a set or a map counts as a reference (the safe side).
            return classifyProperty(setProperty->ElementProp) == E_TypeData::Plain ? E_TypeData::Plain : E_TypeData::HoldsReferences;
        }
        if(const FMapProperty* mapProperty = CastField<FMapProperty>(property)){
            const E_TypeData inner = worst(classifyProperty(mapProperty->KeyProp), classifyProperty(mapProperty->ValueProp));
            return inner == E_TypeData::Plain ? E_TypeData::Plain : E_TypeData::HoldsReferences;
        }
        if(const FOptionalProperty* optionalProperty = CastField<FOptionalProperty>(property)){
            return classifyProperty(optionalProperty->GetValueProperty()) == E_TypeData::Plain ? E_TypeData::Plain : E_TypeData::HoldsReferences;
        }
        return E_TypeData::Plain;
    }

    E_TypeData classifyStruct(const UStruct* type){
        if(!type){
            return E_TypeData::Plain;
        }
        if(type == FInstancedStruct::StaticStruct()){
            return E_TypeData::Dynamic;
        }
        TMap<TWeakObjectPtr<const UStruct>, E_TypeData>& cache = typeCache();
        const TWeakObjectPtr<const UStruct> key(type);
        if(const E_TypeData* known = cache.Find(key)){
            return *known;
        }
        cache.Add(key, E_TypeData::Plain);   // a type that contains itself (through an array) ends here
        E_TypeData result = E_TypeData::Plain;
        for(TFieldIterator<FProperty> it(type); it && result != E_TypeData::HoldsReferences; ++it){
            result = worst(result, classifyProperty(*it));
        }
        cache.Add(key, result);
        return result;
    }

    bool valueIsPlain(const UStruct* type, const void* data);

    bool propertyValueIsPlain(const FProperty* property, const void* value){
        const E_TypeData kind = classifyProperty(property);
        if(kind != E_TypeData::Dynamic){
            return kind == E_TypeData::Plain;
        }
        if(const FStructProperty* structProperty = CastField<FStructProperty>(property)){
            return valueIsPlain(structProperty->Struct, value);
        }
        if(const FArrayProperty* arrayProperty = CastField<FArrayProperty>(property)){
            FScriptArrayHelper array(arrayProperty, value);
            for(int32 index = 0; index < array.Num(); ++index){
                if(!propertyValueIsPlain(arrayProperty->Inner, array.GetRawPtr(index))){
                    return false;
                }
            }
            return true;
        }
        return false;
    }

    bool valueIsPlain(const UStruct* type, const void* data){
        if(!type || !data){
            return true;
        }
        if(type == FInstancedStruct::StaticStruct()){
            const FInstancedStruct* instanced = static_cast<const FInstancedStruct*>(data);
            return valueIsPlain(instanced->GetScriptStruct(), instanced->GetMemory());
        }
        const E_TypeData kind = classifyStruct(type);
        if(kind != E_TypeData::Dynamic){
            return kind == E_TypeData::Plain;
        }
        for(TFieldIterator<FProperty> it(type); it; ++it){
            const FProperty* property = *it;
            for(int32 element = 0; element < property->ArrayDim; ++element){
                if(!propertyValueIsPlain(property, property->ContainerPtrToValuePtr<void>(data, element))){
                    return false;
                }
            }
        }
        return true;
    }
}

bool FSaveFileIO::holdsOnlyPlainData(const UObject* save){
    check(IsInGameThread());
    return save != nullptr && valueIsPlain(save->GetClass(), save);
}

void FSaveFileIO::buildFileBytes(FS_SaveFileHeader& header, const TArray<uint8>& payload, TArray<uint8>& file){
    header.envelopeVersion = AwakenSave::envelopeVersion;
    header.schemaVersion = AwakenSave::schemaVersion;
    header.buildVersion = FApp::GetBuildVersion();
    header.writtenAtUtc = FDateTime::UtcNow();
    header.payloadSize = payload.Num();
    header.payloadCrc = FCrc::MemCrc32(payload.GetData(), payload.Num());

    TArray<uint8> headerBytes;
    FMemoryWriter headerWriter(headerBytes);
    headerWriter << header;

    file.Reset();
    FMemoryWriter writer(file);
    uint32 magic = AwakenSave::fileMagic;
    int32 envelopeVersion = AwakenSave::envelopeVersion;
    int32 headerLen = headerBytes.Num();
    writer << magic << envelopeVersion << headerLen;
    writer.Serialize(headerBytes.GetData(), headerBytes.Num());
    writer.Serialize(const_cast<uint8*>(payload.GetData()), payload.Num());
}

FGameplayTag FSaveFileIO::parseHeader(const TArray<uint8>& file, FS_SaveFileHeader& header, int32& payloadOffset){
    if(file.Num() < envelopePrefixBytes){
        return T_Save_FailReason_CorruptFile;
    }

    FMemoryReader prefix(file);
    uint32 magic = 0; int32 envelopeVersion = 0; int32 headerLen = 0;
    prefix << magic << envelopeVersion << headerLen;
    if(magic != AwakenSave::fileMagic || envelopeVersion < 1 || headerLen <= 0 || headerLen > maxHeaderBytes
        || static_cast<int64>(envelopePrefixBytes) + headerLen > file.Num()){
        return T_Save_FailReason_CorruptFile;
    }
    // written by a newer game
    if(envelopeVersion > AwakenSave::envelopeVersion){
        return T_Save_FailReason_SchemaTooNew;
    }

    // A private copy of the header bytes: parsing can never run into the payload, and unknown trailing bytes are ignored.
    const TArray<uint8> headerBytes(file.GetData() + envelopePrefixBytes, headerLen);
    FMemoryReader headerReader(headerBytes);
    header = FS_SaveFileHeader();
    header.envelopeVersion = envelopeVersion;
    headerReader << header;
    if(headerReader.IsError() || headerReader.IsCriticalError()){
        return T_Save_FailReason_CorruptFile;
    }

    payloadOffset = envelopePrefixBytes + headerLen;
    return FGameplayTag();
}

FGameplayTag FSaveFileIO::readHeaderFromDisk(const FString& path, FS_SaveFileHeader& header){
    TUniquePtr<FArchive> reader(IFileManager::Get().CreateFileReader(*path));
    if(!reader){
        return T_Save_FailReason_FileMissing;
    }

    const int32 toRead = static_cast<int32>(FMath::Min<int64>(reader->TotalSize(), envelopePrefixBytes + maxHeaderBytes));   // TotalSize: the engine's spelling
    TArray<uint8> prefix;
    prefix.SetNumUninitialized(toRead);
    reader->Serialize(prefix.GetData(), toRead);

    int32 offset = 0;
    return parseHeader(prefix, header, offset);
}

FGameplayTag FSaveFileIO::validateFile(const TArray<uint8>& file, FS_SaveFileHeader& header, int32& payloadOffset, int32 minSchema){
    const FGameplayTag parsed = parseHeader(file, header, payloadOffset);
    if(parsed.IsValid()){
        return parsed;
    }

    if(header.schemaVersion > AwakenSave::schemaVersion){
        return T_Save_FailReason_SchemaTooNew;
    }
    if(header.schemaVersion < minSchema){
        return T_Save_FailReason_MigrationMissing;
    }
    if(header.payloadSize < 0 || static_cast<int64>(payloadOffset) + header.payloadSize != file.Num()){
        return T_Save_FailReason_CorruptFile;
    }
    if(FCrc::MemCrc32(file.GetData() + payloadOffset, header.payloadSize) != header.payloadCrc){
        return T_Save_FailReason_ChecksumMismatch;
    }
    return FGameplayTag();
}

FGameplayTag FSaveFileIO::restampFile(const TArray<uint8>& file, const FGuid& worldId, int32 saveCounter, int32 minSchema, TArray<uint8>& out){
    out.Reset();
    FS_SaveFileHeader header;
    int32 payloadOffset = 0;
    const FGameplayTag reason = validateFile(file, header, payloadOffset, minSchema);
    if(reason.IsValid()){
        return reason;
    }
    header.worldID = worldId;
    header.saveCounter = saveCounter;

    // The header is written back in the envelope version it was read in (operator<< branches on it), so nothing else in it changes.
    TArray<uint8> headerBytes;
    FMemoryWriter headerWriter(headerBytes);
    headerWriter << header;

    FMemoryWriter writer(out);
    uint32 magic = AwakenSave::fileMagic;
    int32 envelopeVersion = header.envelopeVersion;
    int32 headerLen = headerBytes.Num();
    writer << magic << envelopeVersion << headerLen;
    writer.Serialize(headerBytes.GetData(), headerBytes.Num());
    writer.Serialize(const_cast<uint8*>(file.GetData() + payloadOffset), header.payloadSize);
    return FGameplayTag();
}

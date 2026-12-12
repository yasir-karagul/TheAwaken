#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"

class USaveGame;

class THEAWAKEN_API FSaveFileIO{
public:
	/** SaveGameToMemory. On the game thread, or (FIX-14) on a worker for a save that holdsOnlyPlainData said yes to: the worker blocks the
	 *  garbage collector while it runs (FGCScopeGuard), and the save object must not change and must be kept alive by its owner meanwhile. */
	static bool serializeSave(USaveGame* save, TArray<uint8>& payload);

	/** FIX-14. Game thread only (it keeps a type cache). True when nothing the save would serialize is a hard, weak or lazy object reference,
	 *  an interface or a delegate, looking inside every FInstancedStruct by its value. Soft references are paths: plain. Doc R13 3.11 asks
	 *  for plain data only (ids, never actor references), so a false here means a participant breaks that rule; its file is then
	 *  serialized on the game thread, where the references are safe to read. */
	static bool holdsOnlyPlainData(const UObject* save);

	/** Fills schema, build, time, size and CRC in Header, then builds the whole file. */
	static void buildFileBytes(FS_SaveFileHeader& header, const TArray<uint8>& payload, TArray<uint8>& file);

	/** Header only; the payload is not checked. Invalid tag = success. */
	static FGameplayTag parseHeader(const TArray<uint8>& file, FS_SaveFileHeader& header, int32& payloadOffset);

	/** Reads just the first bytes of a file: used by the slot list and the character index. */
	static FGameplayTag readHeaderFromDisk(const FString& path, FS_SaveFileHeader& header);

	/** Header, size, schema and checksum (Doc R13 3.11: a newer schema or a failed checksum is refused). */
	static FGameplayTag validateFile(const TArray<uint8>& file, FS_SaveFileHeader& header, int32& payloadOffset, int32 minSchema);

	/** Host handover (Doc B20 3.10, Doc R13 3.10): the same file with a new worldID and save counter in its header. The payload, the schema,
	 *  the build and the write time are kept as they are, so a file of an older schema still migrates when it is restored. Only a file that
	 *  passes validateFile is restamped; otherwise its reason is returned and out is left empty. Invalid tag = success. */
	static FGameplayTag restampFile(const TArray<uint8>& file, const FGuid& worldId, int32 saveCounter, int32 minSchema, TArray<uint8>& out);
};
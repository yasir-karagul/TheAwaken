# Session Handshake Framework — UE 5.8 Implementation Guide

Oct 15, 2026 · Doc B05 · written to Doc02 section 20

**Revision note (7 Nov 2026, Doc B21 review, PROPOSED).** One addition and no change to written code. **It is NOT DONE:** step 13b adds two small queries to `USessionHandshakeSubsystem`, `makeInstigatorId` and `findPlayerByInstigatorId`, because Doc B21 needs a stable `FGuid` for a player and the primary id is a platform account id, not a GUID. Open items 16 and 17 are new. Nothing else in this guide changes.

**Revision 2, after review.** A second agent reviewed this guide against the specs and found real defects. The valid points are fixed in place:

- **The engine door fails closed.** `PreLogin` refuses any remote peer with no live admission in every mode, and `PostLogin` kicks a remote controller that has none, instead of letting it through when the mode is not co-op host (step 10).
- **Identity is written before `Super::PostLogin`**, so the restore of Doc B06 finds it. A reconnect with the same id succeeds quietly instead of being kicked (steps 7 and 10).
- **`peerId` is now defined** (the Epic Online Services id text), the claim carries the store id, and the verified id must equal `peerId` (steps 2, 9 and 11).
- **No client can rename itself:** `ChangeName` is overridden (step 10).
- **`OnRep_primaryId` added** with a PROPOSED local message, `Session.PlayerIdentity.Replicated` (step 7).
- **No delegates**, because Doc02 §11 forbids a second event system. `refreshLocalIdentity()` now returns the identity (step 4).
- **The host's `Session.PeerJoinRejected` is told apart from the guest's** with `localToRejectedPeer` (steps 2, 10 and 12).
- **Admissions end on a timer**, so a Steam auth session never waits for the next join. `returningLookup` is asked again at the door (step 10).
- **`BuildInfo.json` now has a producer**, and the text says plainly that the hash is self-reported (step 8, part 2).
- **Style:** `in`/`out` prefixes removed; `OutLifetimeProps` kept because the replication macros require that exact name; case-insensitive id compare written out; `unregisterJoinGate` added.
- **Tests:** the pipeline now has automated tests, and the door, replication and reconnect have a manual two-client list (step 14).

A third pass merged five fixes from another agent's version of this guide, after I compared the two: the staging path (\`Content/Awaken/BuildInfo\`, because the setting is relative to Content), peer id normalising (\`normalizePeerId\`), a length limit on the store id, a 15 s admission lifetime, and a note on seamless travel and \`CopyProperties\`. \`ChangeName\` now lets the engine's automatic first name through, and the test table has 29 cases. The list of what is still open is under Open items.

**A fourth pass, after the first compile in UE 5.8 (Windows, Win64 Development Editor).** The code compiled and then failed at the link step with one error, `LNK2019` on `FUniqueNetIdWrapper::ToString`, which `peerIdFromUniqueNetId` called through `uniqueId.ToString()` (step 10). The fix is in place and the project now builds and links. Two small changes that were made in the project at the same time are also folded in, so the guide and the working code agree:

- **`peerIdFromUniqueNetId` reads the id through the pointer** (`GetUniqueNetId()`, then the virtual `FUniqueNetId::ToString()`), so it needs no extra module (step 10).
- **`Initialize` declares its dependency on the message subsystem**, as a Save subsystem does (step 8, part 1), and **`resetHostState` also cancels the admission timers** (step 8, part 1), so a mode change never leaves a timer running for an admission that was just cleared.

**A fifth pass, after the first editor run and a read of the full spec set (Framework v2).** The four automated tests of step 14 pass in the editor (cases 1 to 7), the **Awaken > Session Handshake** settings page appears, and all ten native tags show in the Gameplay Tag Manager. The spec set was then read against this guide. What changed:

- **Open item 7 (tag ownership)** is reworded: the Registry's A89 refresh lists B20 for four tags, but B20's own tag section says they are added to B05's tags, and the Registry only says the first code is "normally" the owner. The fix is one Registry edit.
- **Open item 1 (the channel)** now records that B05 section 9 says the checks use the platform's out-of-band API, while B20 3.4 lists "Connect" before the door checks. Both can be true. It stays open; the recommendation is written there.
- **Open item 3 and the default of `identityFolder`:** the default is now `SaveGames/AwakenIdentity` (a sibling of the slot root `SaveGames/Awaken`), because the Save framework lists every subfolder of its slot root as a slot, so a folder inside the slot root would appear as a slot called Identity.
- **Open item 14** notes that Doc B19 does not mention `PreLogin`, `PostLogin` or `ChangeName`, so nothing in B19 yet says the GameMode keeps them.
- **Step 11** now holds the Steam and Epic skeleton files (they fail closed), and the `CoreOnline` module is no longer in the `Build.cs` block: the project builds without it because the engine already exposes it.
- **A "Still to do" checklist** was added before Files To Create.

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| Dev door (in `AwakenGameMode`, B19) | `Awaken.Handshake.DevAdmitAll` defaults to 0 and the dev guest id is stable (`dev-<peerId>`). Real Steam and Epic auth (K11) is a separate session. | SIM-HAND-001 |
| `SteamAuthProvider`, `EosAuthProvider`, new `PlatformAuthRules`, `EosConnectAuth` | K11 done: guests are verified with an EOS Connect ID token (plus a Steam ticket and licence check on a Steam host). The verified EOS Product User Id is the PlayerIdentity. See the note at the top of step 11. | K11 |

---

## Overview

The handshake is one game-instance subsystem that answers one question at the door of a co-op session: may this peer come in? It runs only when a peer joins a co-op session. Offline play runs none of it (Doc B05 3.1). It owns four things: the ownership check through the platform (Steam or Epic), the build number and content hash check (both must match, no override), the platform name written once into the PlayerState, and the stable PlayerIdentity that Doc R13 keys each Character save on (Doc B05 0.2, 3.2 to 3.5). This guide builds that in 14 numbered steps, in C++ with every public surface that makes sense Blueprint-callable.

What happens at the door, in the order Doc B20 3.4 step 5 fixes:

```text
guest machine                                    host machine (the only machine that decides)
-------------                                    --------------------------------------------
B20: find, pre-check the room, connect  ------>  B20: capacity, password            (before the handshake)
requestLocalAuthToken()  --claim------------->   submitPeerAuthToken(peerId, token, store, storeAccountId)
                                                 requestJoinSession(peerId, buildInfo)
                                                   1 ownership   platform, async, timeout -> OwnershipUnverified / Timeout
                                                   2 join gates  B20's ban, on the verified id -> Banned (the gate's tag)
                                                   3 version     build number AND content hash -> VersionMismatch
                                                   4 name        platform persona name
                                                 admission stored, Session.PeerJoinAccepted (server only)
receiveRemoteVerdict(result)  <--verdict-----    B20 hears Session.PeerJoinAccepted or PeerJoinRejected and sends the verdict down its channel
Session.PeerJoinRejected (local, guest only)
                                                 engine door: GameMode PreLogin asks hasLiveAdmission()
                                                 PostLogin: tryConsumeAdmission(), applyJoinResultToPlayerState()
                                                 B06 P1 to P6: identity known, restore runs (Save)
```

What you build, in order:

| Piece | Kind | Job | Step |
| --- | --- | --- | --- |
| `E_SessionMode`, `E_PlayerIdKind`, `E_StoreKind`, `E_ReturningLookup` | Enums | Closed sets that drive branching (Doc02 §3) | 1 |
| `FS_PeerBuildInfo`, `FS_PlayerIdentity`, `FS_OwnershipResult`, `FS_JoinValidationResult`, and six small ones | Structs | Join data, identity, the claim, the messages | 2 |
| `T_Session_JoinFailReason_*`, `T_Session_PeerJoin*`, `T_Session_PlayerIdentity_Replicated` | Native tags | Rejection reasons and the messages | 3 |
| `UAwakenHandshakeSettings` | Developer settings | Every number as data. There are no delegates (Doc02 §11) | 4 |
| `UBPI_JoinGateSource`, `UBPI_CharacterLookupSource` | Interfaces | How B20 adds the ban check and how Save answers the returning-player lookup | 5 |
| `UPlatformAuthProvider`, `UNullPlatformAuthProvider` | Platform seam | The only code that talks to Steam or Epic; a stand-in for the editor and tests | 6 |
| `UPlayerIdentityComponent` | PlayerState component | Carries PlayerIdentity to every machine and raises the local identity message (Doc B19 3.2) | 7 |
| `USessionHandshakeSubsystem`, `Tools/MakeBuildInfo.py` | Game instance subsystem, build script | Mode, identity, build info, the join pipeline, admissions; the file the version check reads | 8, 9, 10 |
| `USteamAuthProvider`, `UEosAuthProvider` | Providers | What each provider function calls | 11 |
| Blueprint exposure, wiring for B20, B06 and Save, and tests | Integration | Who calls what, and how to check it | 12 to 14 |

The handshake does not own: opening, finding, joining, leaving or ending a session, the capacity check, the password and the ban list (Doc B20); the restore and the order of it (Doc B06, Doc R13); the loading cover (Doc B16); the opening bag scene (Doc R17); any account, profile or achievement data (Doc B05 0.2). It retains nothing between sessions except one small local identity file (step 8). Compile after each of steps 1 to 7. Steps 8 to 10 compile together: the subsystem's .cpp comes in three parts and does not link until the third exists.

## Before you start

**Compile status.** The first draft was written without an Unreal install, against the engine APIs as documented for 5.5 to 5.7 and your own spec set. It has since been built once in UE 5.8 (Windows, Win64 Development Editor): it compiled, and one link error was fixed (step 10, `peerIdFromUniqueNetId`). The four automated tests of step 14 (cases 1 to 7) pass in the editor. **Cases 8 to 28 are still to do**, because they need two clients, timeouts or a packaged build. The places most likely to drift are marked *Verify*. The Steam and Epic calls in step 11 are a map for the platform work, not finished code.

**If you get `LNK2019` on an Online type** (a name such as `FUniqueNetIdWrapper` or `FUniqueNetIdRepl` in the message): do not call member functions on `FUniqueNetIdRepl` itself. Get the pointer with `GetUniqueNetId()` and call the virtual functions of `FUniqueNetId` through it, which need no extra module. If another Online symbol still fails to link, add `"OnlineSubsystem"` to `PublicDependencyModuleNames` (an engine module, which the provider files of step 11 need anyway).

**Read this first: the Save guide you sent is older than Doc02 section 20**

You told me the Save framework will change to match Doc02, and that the agent doing it is not finished. So I did not copy the style of `Save_Framework_UE5_8_Implementation_Guide_v3.md`. This guide follows Doc02 section 20 (checklist 20.7 is applied at the end). Where the two differ:

| Save guide v3 (older) | This guide (Doc02 section 20) |
| --- | --- |
| `GetPlayerIdentity()`, `PreviewCharacterRestore(...)`, `OutPlan` | camelCase, no prefixes: `getPlayerIdentity()`, `plan` (20.1) |
| `bSuccess`, `bHasFiles`, `bWriteInFlight` | No `b` prefix: `success`, `hasFiles`, `writeInFlight` (20.1) |
| `TAG_Save_FailReason_NoIdentity` | `T_Save_FailReason_NoIdentity` (20.2) |
| `ISaveParticipant` / `USaveParticipant` | `IBPI_SaveParticipant` / `UBPI_SaveParticipant` (20.2) |
| `0_Enums/E_SaveScope.h`, one file per type, folders at module root | `Public/SaveFramework/00Enums/E_SaveFramework.h`, one file per category, the same tree under `Private/` (20.3) |
| Allman braces, `if (x) { return; }`, one-line `{ return x; }` bodies | `if(x){`, `}` alone on its line, `}else{`, braces always (20.4) |

The handshake touches Save in a few places only, and all of them go through interfaces or plain data, so the Doc02 rewrite of Save should not force changes here. Step 13 lists each contact point with the v3 name and the name I expect after the rewrite. Those expected names are my guess, so confirm them with the Save agent.

**Assumptions to replace**

- The module API macro is written `AWAKEN_API`. Replace it with your module's macro.
- The class that holds the GameMode, PlayerState and the player restore flow is Doc B19 and Doc B06 territory. Step 10 shows the calls they make; it does not define those classes.
- Everything marked PROPOSED in Doc B05, Doc B20 or Doc R13 is built as proposed and listed under Open items, as Doc00 2.6 asks.
- Sections added to Doc02's code samples: `Blueprintable` and `MinimalAPI` on `UINTERFACE`, and the module API macro on classes. Doc02's sample shows neither. Without `Blueprintable` a Blueprint class cannot implement the interface. These are additions, not a different style.

**Decisions I made where the spec is silent**

| Question | Decision | Why |
| --- | --- | --- |
| How do the guest's auth token and the host's verdict travel before the player is admitted? | The handshake owns neither channel. B20 carries them (its relay and room, B20 3.3 and 3.4). The handshake offers three seams: `submitPeerAuthToken` plus `requestJoinSession` (host in), the two messages `Session.PeerJoinAccepted` and `Session.PeerJoinRejected` (host out), and `receiveRemoteVerdict` (guest in). PROPOSED | B05 section 9: the checks run out of band, before the player is in the replicated session. B20 3.4 puts the door checks between Connect and World state |
| What stops a modified client from skipping the handshake and connecting through the engine? | A passing check creates a single-use admission record with a short life. GameMode `PreLogin` refuses a peer with no live record. PROPOSED | B05 3.2 says there is no partial-access mode. Doc02 19.6: the host validates everything a client sends |
| Where does the ban check sit? | A registered join gate (`UBPI_JoinGateSource`) that the handshake calls after ownership. B20 implements it | B20 3.4 step 5 order: ownership, ban, build and content, name. Doc00 4.2: B05 has no hard dependency on B20 |
| How is the guest's Epic Online Services id verified? | The provider returns an id it verified itself and never copies it from the claim | B05 3.5, review B05-02. PROPOSED |
| What if the name lookup fails or times out? | The join is not refused. A placeholder name is built from the id. PROPOSED | B05 3.4 is silent. Refusing a join over a nickname is not in B05 3.2 |
| What if a request arrives for a peer already being checked? | It does not start a second check. Every listener gets the one verdict, correlated by `peerId` | No new tag is needed. B20 3.5 already limits attempts per connection source |
| Where do the build number and the content hash come from? | A small file the build step writes and stages with the game. The editor uses values from settings. Mods add a named contribution that is folded into the hash | B05 3.5 (PROPOSED): the hash covers the cooked data manifest and is identical on every platform |
| Where is the local identity file kept? | `Saved/SaveGames/AwakenIdentity/identity.json`, a settings value. PROPOSED | B05 3.5 says where it is kept is open. It sits beside the slot root `Saved/SaveGames/Awaken`, not inside it, because Save lists every subfolder of its slot root as a slot. See Open items |
| Who creates the CharacterID? | Not this framework. Save creates and stores it, as v3 already does through `SetCharacterId` | B19 3.2 lists R13 and B05. This guide takes the narrow reading. See Open items |
| Does the cache file need a field beyond the two ids? | One more: `localIdLinkedTo`, the platform id the local id was first linked to | B05 3.5 links the local id to the platform account the first time that person hosts. Without a record, a second account on the same PC could claim the first one's character |

**Build.cs**

```csharp
PublicDependencyModuleNames.AddRange(new string[]
{
    "Core", "CoreUObject", "Engine",
    "GameplayTags", "DeveloperSettings",
    "Json", "JsonUtilities",
    "GameplayMessageRuntime"   // module of the GameplayMessageRouter plugin (Doc02 §1)
});
```

Enable the `GameplayMessageRouter` plugin in the `.uproject` if it is not already. `CoreOnline` is not listed: the project builds and links without it, because `Engine` already exposes it. Add it only if a compile error asks for it. Step 11 adds the platform modules, and only the provider files need them.

**Folder layout** (Doc02 20.3; the same tree under `Public/` and `Private/`)

```text
Source/<YourModule>/
  Public/SessionHandshakeFramework/
    00Enums/        E_SessionHandshakeFramework.h
    01Structs/      S_SessionHandshakeFramework.h
    02Tags/         T_SessionHandshakeFramework.h
    03Interfaces/   BPI_JoinGateSource.h  BPI_CharacterLookupSource.h
    AwakenHandshakeSettings.h
    PlatformAuthProvider.h  NullPlatformAuthProvider.h  SteamAuthProvider.h  EosAuthProvider.h
    PlayerIdentityComponent.h
    SessionHandshakeSubsystem.h
  Private/SessionHandshakeFramework/
    02Tags/         T_SessionHandshakeFramework.cpp
    AwakenHandshakeSettings.cpp
    PlatformAuthProvider.cpp  NullPlatformAuthProvider.cpp  SteamAuthProvider.cpp  EosAuthProvider.cpp
    PlayerIdentityComponent.cpp
    SessionHandshakeSubsystem.cpp
```

Unreal generates `E_SessionHandshakeFramework.generated.h` from the file name, so one file holding several types still has exactly one `.generated.h` include, and it must be the last include of the header.

## Steps 1 to 4: enums, structs, tags and settings

These four steps are data. Nothing talks to the engine yet, so they compile on their own.

### Step 1. Enums

Four closed sets, all in one file (Doc02 20.3). Enum values are PascalCase (20.1).

```cpp
// Public/SessionHandshakeFramework/00Enums/E_SessionHandshakeFramework.h
#pragma once
#include "CoreMinimal.h"
#include "E_SessionHandshakeFramework.generated.h"

/** Doc B05 5. Fixed set that drives the 3.1 branch. DedicatedServer is future: it only changes which machine asks. */
UENUM(BlueprintType)
enum class E_SessionMode : uint8{
    Offline,
    P2PCoop,
    DedicatedServer
};

/** Which kind of id is the primary id of a player (Doc B05 3.5). A local id is marked so it cannot be mistaken for a platform id. */
UENUM(BlueprintType)
enum class E_PlayerIdKind : uint8{
    PlatformAccount,
    CachedPlatformAccount,
    LocalFallback
};

/** Which store verified a peer. Steam and Epic check ownership differently (Doc B05 3.5, review B05-02). */
UENUM(BlueprintType)
enum class E_StoreKind : uint8{
    None,
    Steam,
    Epic
};

/** What the Character-save lookup found for a joining identity (Doc B05 amendment, Index A26 to A45). */
UENUM(BlueprintType)
enum class E_ReturningLookup : uint8{
    NotChecked,
    NewPlayer,
    ReturningPlayer
};
```

### Step 2. Structs

One file, ten structs. Doc B05 6 names two of them (`S_PeerBuildInfo`, `S_JoinValidationResult`); in C++ they are `FS_` and the editor shows `S_` (Doc02 20.2). Three fields of the result are additions, listed under Open items.

```cpp
// Public/SessionHandshakeFramework/01Structs/S_SessionHandshakeFramework.h
#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "SessionHandshakeFramework/00Enums/E_SessionHandshakeFramework.h"
#include "S_SessionHandshakeFramework.generated.h"

class APlayerState;

/** Doc B05 6. Both fields are required. Start build numbers at 1: 0 counts as missing. */
USTRUCT(BlueprintType)
struct FS_PeerBuildInfo{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 buildNumber = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FString contentHash;

    bool isComplete() const{
        return buildNumber > 0 && !contentHash.IsEmpty();
    }
};

/** The key of a Character save (Doc R13 3.10) and the ids that find the same person's file on the host machine. */
USTRUCT(BlueprintType)
struct FS_PlayerIdentity{
    GENERATED_BODY()

    /** Never empty for an admitted player. */
    UPROPERTY(BlueprintReadWrite)
    FString primaryId;

    UPROPERTY(BlueprintReadWrite)
    E_PlayerIdKind kind = E_PlayerIdKind::LocalFallback;

    /** The cached platform id and the local id, when they belong to the same person (Doc R13 3.10). Host side only, never replicated. */
    UPROPERTY(BlueprintReadWrite)
    TArray<FString> linkedIds;

    bool isValid() const{
        return !primaryId.IsEmpty();
    }

    /** The lookup matches either id (Doc B05 3.5). Ids are compared without case: file names on Windows ignore case. */
    bool matchesId(const FString& id) const{
        if(id.IsEmpty()){
            return false;
        }
        if(primaryId.Equals(id, ESearchCase::IgnoreCase)){
            return true;
        }
        for(const FString& linkedId : linkedIds){
            if(linkedId.Equals(id, ESearchCase::IgnoreCase)){
                return true;
            }
        }
        return false;
    }

    /** Primary first, then the linked ids, no duplicates: the list a file lookup walks. */
    void getLookupIds(TArray<FString>& ids) const{
        ids.Reset();
        if(!primaryId.IsEmpty()){
            ids.Add(primaryId);
        }
        for(const FString& linkedId : linkedIds){
            if(!linkedId.IsEmpty()){
                ids.AddUnique(linkedId);
            }
        }
    }
};

/** What a platform provider reports after checking one peer (Doc B05 3.2). */
USTRUCT()
struct FS_OwnershipResult{
    GENERATED_BODY()

    UPROPERTY()
    bool verified = false;

    /** The account id the PROVIDER verified: the Epic Online Services id for both stores (Doc B05 3.5). Never copied from the claim. */
    UPROPERTY()
    FString accountId;

    UPROPERTY()
    E_StoreKind store = E_StoreKind::None;
};

/** Doc B05 6: allowed, failReasonTag, platformDisplayName. PROPOSED additions: peerId, identity, returningLookup. */
USTRUCT(BlueprintType)
struct FS_JoinValidationResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FString peerId;

    UPROPERTY(BlueprintReadOnly)
    bool allowed = false;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag failReasonTag;

    UPROPERTY(BlueprintReadOnly)
    FString platformDisplayName;

    UPROPERTY(BlueprintReadOnly)
    FS_PlayerIdentity identity;

    UPROPERTY(BlueprintReadOnly)
    E_ReturningLookup returningLookup = E_ReturningLookup::NotChecked;
};

/** A passed check waiting for the engine connection (step 10). Single use. Real time, never the game clock (Doc02 19.4). */
USTRUCT()
struct FS_AdmissionRecord{
    GENERATED_BODY()

    UPROPERTY()
    FS_JoinValidationResult result;

    UPROPERTY()
    double expiresAt = 0.0;
};

/** The token a guest sent with its claim. Kept only until the ownership check ends. */
USTRUCT()
struct FS_PeerAuthToken{
    GENERATED_BODY()

    UPROPERTY()
    FString token;

    /** The Steam id (or Epic account id) the guest says the token belongs to. The provider needs it to check the token and must verify it (step 11). */
    UPROPERTY()
    FString storeAccountId;

    UPROPERTY()
    E_StoreKind store = E_StoreKind::None;
};

/** The small local file of step 8 (Doc B05 3.5). */
USTRUCT()
struct FS_IdentityCache{
    GENERATED_BODY()

    /** Created once. Marked with the settings prefix so it cannot be confused with a platform id. */
    UPROPERTY()
    FString localId;

    /** The last platform account id seen on this machine. Offline play uses it. */
    UPROPERTY()
    FString cachedPlatformId;

    /** The platform id the local id was first linked to. Empty until the first co-op host or join with a platform account. */
    UPROPERTY()
    FString localIdLinkedTo;
};

/** Payload of Session.PeerJoinAccepted (Doc B05 8). */
USTRUCT(BlueprintType)
struct FS_PeerJoinAcceptedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FString peerId;

    UPROPERTY(BlueprintReadOnly)
    FString platformDisplayName;
};

/** Payload of Session.PeerJoinRejected (Doc B05 8). */
USTRUCT(BlueprintType)
struct FS_PeerJoinRejectedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FString peerId;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag failReasonTag;

    /** False when the host raises the message (nobody there should see a join-failed screen). True when the joining machine raises it locally
     *  (Doc B05 8: server, then local to the owning player). Doc B17's screen shows only where this is true. PROPOSED field. */
    UPROPERTY(BlueprintReadOnly)
    bool localToRejectedPeer = false;
};

/** PROPOSED local message Session.PlayerIdentity.Replicated: raised on every machine when a PlayerState's identity is known (Doc02 19.2). */
USTRUCT(BlueprintType)
struct FS_PlayerIdentityReplicatedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    TWeakObjectPtr<APlayerState> playerState;

    UPROPERTY(BlueprintReadOnly)
    FString primaryId;

    UPROPERTY(BlueprintReadOnly)
    E_PlayerIdKind kind = E_PlayerIdKind::LocalFallback;
};
```

### Step 3. Native tags

Doc B05 7 and the ripple edit of Index A89 give seven leaves under `Session.JoinFailReason`, plus the two message names of Doc B05 8 and one PROPOSED local message, Session.PlayerIdentity.Replicated, which step 7 raises. They are declared **once**, here. Doc B20 uses `SessionFull`, `WrongPassword`, `Banned` and `NotFriend` and must not declare them again: two definitions of one tag string is a registration error at startup. Tag strings stay `Domain.Noun.Verb`; only the C++ variable uses `T_` (Doc02 20.2).

```cpp
// Public/SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.h
#pragma once
#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_JoinFailReason_OwnershipUnverified);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_JoinFailReason_VersionMismatch);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_JoinFailReason_Timeout);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_JoinFailReason_SessionFull);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_JoinFailReason_WrongPassword);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_JoinFailReason_Banned);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_JoinFailReason_NotFriend);

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_PeerJoinAccepted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_PeerJoinRejected);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_PlayerIdentity_Replicated);   // PROPOSED, step 7 and Open items
```

```cpp
// Private/SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.cpp
#include "SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Session_JoinFailReason_OwnershipUnverified, "Session.JoinFailReason.OwnershipUnverified");
UE_DEFINE_GAMEPLAY_TAG(T_Session_JoinFailReason_VersionMismatch, "Session.JoinFailReason.VersionMismatch");
UE_DEFINE_GAMEPLAY_TAG(T_Session_JoinFailReason_Timeout, "Session.JoinFailReason.Timeout");
UE_DEFINE_GAMEPLAY_TAG(T_Session_JoinFailReason_SessionFull, "Session.JoinFailReason.SessionFull");
UE_DEFINE_GAMEPLAY_TAG(T_Session_JoinFailReason_WrongPassword, "Session.JoinFailReason.WrongPassword");
UE_DEFINE_GAMEPLAY_TAG(T_Session_JoinFailReason_Banned, "Session.JoinFailReason.Banned");
UE_DEFINE_GAMEPLAY_TAG(T_Session_JoinFailReason_NotFriend, "Session.JoinFailReason.NotFriend");

UE_DEFINE_GAMEPLAY_TAG(T_Session_PeerJoinAccepted, "Session.PeerJoinAccepted");
UE_DEFINE_GAMEPLAY_TAG(T_Session_PeerJoinRejected, "Session.PeerJoinRejected");
UE_DEFINE_GAMEPLAY_TAG(T_Session_PlayerIdentity_Replicated, "Session.PlayerIdentity.Replicated");
```

*Verify:* `UE_DECLARE_GAMEPLAY_TAG_EXTERN` has no API macro, which is fine while every user of these tags is in one module. If B20 or Save ends up in another module, add the macro the way your engine version expects. A native tag converts to `FGameplayTag` implicitly; where a call needs the value itself, the code below writes `.GetTag()`.

Compile. Open the Gameplay Tags project settings and confirm `Session.JoinFailReason` shows seven leaves.

### Step 4. Settings

Doc02 §11 allows one event mechanism, the Gameplay Message Subsystem, and says not to create a second one. So this framework declares **no delegates** and has no `04Delegates` file. The first draft of this guide mirrored the messages with two delegates; review removed them. A Blueprint graph listens with the GameplayMessageRouter's async listen node, and the one thing that used to be a delegate (the identity changing) is now the return value of `refreshLocalIdentity()`.

Tuning is data (Doc00 2.7), so every number lives in a developer-settings class. The values are starting points; none of them comes from the designer.

```cpp
// Public/SessionHandshakeFramework/AwakenHandshakeSettings.h
#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AwakenHandshakeSettings.generated.h"

class UPlatformAuthProvider;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Session Handshake"))
class AWAKEN_API UAwakenHandshakeSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UAwakenHandshakeSettings();

    /** The Steam or Epic provider of step 11. Empty means the Null provider, which is refused in a Shipping build. */
    UPROPERTY(Config, EditAnywhere, Category = "Platform")
    TSoftClassPtr<UPlatformAuthProvider> providerClass;

    /** Editor and development builds only: allow the Null provider, which lets every peer pass. */
    UPROPERTY(Config, EditAnywhere, Category = "Platform")
    bool allowNullProvider = true;

    /** Doc B05 3.2: a check that does not answer in this time rejects the join with Timeout. */
    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "1", Units = "s"))
    float ownershipTimeoutSeconds = 10.0f;

    /** A slow name lookup never refuses a join; a placeholder name is used instead. */
    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "0.5", Units = "s"))
    float displayNameTimeoutSeconds = 3.0f;

    /** How long a passed check waits for the engine connection: a second, short window AFTER the checks. It is not B20's 30 s window (3.5),
     *  which starts at the password step and covers the checks. B20 calls releasePeer when its own window ends. */
    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "1", Units = "s"))
    float admissionLifetimeSeconds = 15.0f;

    /** Doc02 19.6: the host validates what a client sends. A longer token is ignored, so the ownership check fails. */
    UPROPERTY(Config, EditAnywhere, Category = "Limits", meta = (ClampMin = "256"))
    int32 maxAuthTokenLength = 8192;

    /** The same rule for the store id (the Steam id) that a claim carries. */
    UPROPERTY(Config, EditAnywhere, Category = "Limits", meta = (ClampMin = "16"))
    int32 maxExternalIdLength = 64;

    /** Under Saved/. PROPOSED: Doc B05 3.5 leaves the location open. A sibling of the slot root (Saved/SaveGames/Awaken), never inside it:
     *  the Save framework treats every subfolder of its slot root as a slot. It must survive as long as the save slots do. */
    UPROPERTY(Config, EditAnywhere, Category = "Identity")
    FString identityFolder = TEXT("SaveGames/AwakenIdentity");

    UPROPERTY(Config, EditAnywhere, Category = "Identity")
    FString identityFileName = TEXT("identity.json");

    /** Marks a local id so it can never be confused with a platform id (Doc B05 3.5). No characters a file name cannot hold. */
    UPROPERTY(Config, EditAnywhere, Category = "Identity")
    FString localIdPrefix = TEXT("local-");

    /** Used when the platform name cannot be read. Followed by the last four characters of the id. */
    UPROPERTY(Config, EditAnywhere, Category = "Identity")
    FString placeholderNamePrefix = TEXT("Player");

    /** Relative to the project directory. Written by the build step and staged with the game. It sits under Content/ because the staging setting takes paths relative to Content (step 8, part 2). */
    UPROPERTY(Config, EditAnywhere, Category = "Build")
    FString buildInfoRelativePath = TEXT("Content/Awaken/BuildInfo/BuildInfo.json");

    /** Used when the file above is missing, in the editor only. */
    UPROPERTY(Config, EditAnywhere, Category = "Build", meta = (ClampMin = "1"))
    int32 editorBuildNumber = 1;

    UPROPERTY(Config, EditAnywhere, Category = "Build")
    FString editorContentHash = TEXT("editor");

    static const UAwakenHandshakeSettings* get();
};
```

```cpp
// Private/SessionHandshakeFramework/AwakenHandshakeSettings.cpp
#include "SessionHandshakeFramework/AwakenHandshakeSettings.h"

UAwakenHandshakeSettings::UAwakenHandshakeSettings(){
    CategoryName = TEXT("Awaken");
    SectionName = TEXT("Session Handshake");
}

const UAwakenHandshakeSettings* UAwakenHandshakeSettings::get(){
    return GetDefault<UAwakenHandshakeSettings>();
}
```

Compile. Open Project Settings and confirm an **Awaken > Session Handshake** page appears.

## Steps 5 to 7: the contracts, the platform seam and the identity carrier

### Step 5. Interfaces

Two small interfaces, both `BlueprintNativeEvent`, so a framework can implement them in C++ or Blueprint and the handshake always calls them the same way: `IBPI_JoinGateSource::Execute_evaluateJoin(object, identity)`, never `object->evaluateJoin(identity)`. Both are `Blueprintable`, because `BlueprintType` alone does not let a Blueprint class implement an interface.

`UBPI_JoinGateSource` is how Doc B20 adds the ban check without the handshake linking to B20 (Doc00 4.2). It runs after ownership, on the identity the platform verified (Doc B20 3.5: "compares that verified PlayerIdentity").

```cpp
// Public/SessionHandshakeFramework/03Interfaces/BPI_JoinGateSource.h
#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "SessionHandshakeFramework/01Structs/S_SessionHandshakeFramework.h"
#include "BPI_JoinGateSource.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_JoinGateSource : public UInterface{
    GENERATED_BODY()
};

class AWAKEN_API IBPI_JoinGateSource{
    GENERATED_BODY()

public:
    /** Host only. Runs after ownership has verified the id and before the build check (Doc B20 3.4 step 5).
     *  Return a refusal tag (Session.JoinFailReason.Banned and so on), or an invalid tag to let the peer through.
     *  It must answer at once and never wait: the handshake does not time this step. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Handshake")
    FGameplayTag evaluateJoin(const FS_PlayerIdentity& identity) const;
};
```

`UBPI_CharacterLookupSource` is the returning-player lookup of Doc B05's amendment (Index A26 to A45): after a peer is admitted, "does a Character save exist for this PlayerIdentity?". The handshake owns the question and the id list; **Save owns the files**, so Save answers it. The handshake never reads a save file. If nobody registered, the answer is `NotChecked` and Doc B06 asks Save directly, so the handshake works before Save exists.

```cpp
// Public/SessionHandshakeFramework/03Interfaces/BPI_CharacterLookupSource.h
#pragma once
#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "SessionHandshakeFramework/00Enums/E_SessionHandshakeFramework.h"
#include "BPI_CharacterLookupSource.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_CharacterLookupSource : public UInterface{
    GENERATED_BODY()
};

class AWAKEN_API IBPI_CharacterLookupSource{
    GENERATED_BODY()

public:
    /** Host only. Query: never changes anything. lookupIds is the primary id first, then the linked ids; a match on any one counts
     *  (Doc R13 3.10). A held state inside its 15 minutes counts as a character; a file or held state of a different WorldID counts
     *  as no character (Doc R13 3.10, Doc B20 3.4 step 8). Return NewPlayer when there is nothing to restore. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Handshake")
    E_ReturningLookup lookupCharacter(const TArray<FString>& lookupIds) const;
};
```

Compile.

### Step 6. The platform seam

Doc B05 1 says the platform SDK "is not part of this framework's own responsibility to design, only to call correctly". So every platform call goes through one abstract class. The subsystem never mentions Steam or Epic, the editor uses a stand-in, and a test can force any answer. Three rules for every provider:

- It calls back on the **game thread**. The subsystem checks this and refuses a callback from anywhere else.
- It calls back **exactly once** per request, or never. A request that never answers ends in `Timeout` (Doc B05 3.2).
- `verifyPeerOwnership` returns an account id the **provider verified**. It must never hand back an id copied from the guest's claim. The subsystem also checks that the id equals the peer id of the connection, and refuses the join if not.

The base class has working defaults (everything fails or answers empty), so a half-written provider fails closed instead of letting people in.

```cpp
// Public/SessionHandshakeFramework/PlatformAuthProvider.h
#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SessionHandshakeFramework/00Enums/E_SessionHandshakeFramework.h"
#include "SessionHandshakeFramework/01Structs/S_SessionHandshakeFramework.h"
#include "PlatformAuthProvider.generated.h"

UCLASS(Abstract)
class AWAKEN_API UPlatformAuthProvider : public UObject{
    GENERATED_BODY()

public:
    virtual E_StoreKind getStoreKind() const;

    /** The Epic Online Services id of the signed-in local user, or empty when signed out. Query, answers at once from what the SDK already knows. */
    virtual FString getLocalAccountId() const;

    /** Guest side. Produce the proof the host will check: a Steam auth ticket or an Epic id token, as text. Empty text means it could not. */
    virtual void requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone);

    /** Host side. Check one peer (Doc B05 3.2). The default fails at once.
     *  The claim holds the token, the store and the store id the guest says it has. The id returned must be the Epic Online Services id and must equal peerId. */
    virtual void verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone);

    /** Host side. The platform persona name of a peer or of the local user (Doc B05 3.4). Empty text means it could not. */
    virtual void queryDisplayName(const FString& peerId, TFunction<void(const FString& displayName)> onDone);

    /** Host side. The peer left or was refused: end the SDK session for it (Steam needs EndAuthSession). Safe to call twice. */
    virtual void releasePeer(const FString& peerId);
};
```

```cpp
// Private/SessionHandshakeFramework/PlatformAuthProvider.cpp
#include "SessionHandshakeFramework/PlatformAuthProvider.h"

E_StoreKind UPlatformAuthProvider::getStoreKind() const{
    return E_StoreKind::None;
}

FString UPlatformAuthProvider::getLocalAccountId() const{
    return FString();
}

void UPlatformAuthProvider::requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone){
    onDone(FString());
}

void UPlatformAuthProvider::verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone){
    onDone(FS_OwnershipResult());   // verified is false
}

void UPlatformAuthProvider::queryDisplayName(const FString& peerId, TFunction<void(const FString& displayName)> onDone){
    onDone(FString());
}

void UPlatformAuthProvider::releasePeer(const FString& peerId){
}
```

The Null provider is for the editor and for tests (step 14). Its fields are plain properties, so a test sets them in code. It is **never** used in a Shipping build: step 8 refuses to create it there, because a provider that verifies everyone would remove the hard gate of Doc B05 3.2.

```cpp
// Public/SessionHandshakeFramework/NullPlatformAuthProvider.h
#pragma once
#include "CoreMinimal.h"
#include "SessionHandshakeFramework/PlatformAuthProvider.h"
#include "NullPlatformAuthProvider.generated.h"

/** Editor and test stand-in. Counts its calls so a test can prove that offline play made none (Doc B05 3.1). */
UCLASS()
class AWAKEN_API UNullPlatformAuthProvider : public UPlatformAuthProvider{
    GENERATED_BODY()

public:
    UPROPERTY(Transient)
    bool verifiesOwnership = true;

    /** True: never answer, so a test can reach Timeout. */
    UPROPERTY(Transient)
    bool neverAnswers = false;

    /** When not empty, ownership returns this id instead of the peer id: a test of the rule that the two must be equal. */
    UPROPERTY(Transient)
    FString accountIdOverride;

    /** Empty means signed out. */
    UPROPERTY(Transient)
    FString localAccountId;

    UPROPERTY(Transient)
    int32 platformCallCount = 0;

    virtual FString getLocalAccountId() const override;
    virtual void requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone) override;
    virtual void verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone) override;
    virtual void queryDisplayName(const FString& peerId, TFunction<void(const FString& displayName)> onDone) override;
};
```

```cpp
// Private/SessionHandshakeFramework/NullPlatformAuthProvider.cpp
#include "SessionHandshakeFramework/NullPlatformAuthProvider.h"

FString UNullPlatformAuthProvider::getLocalAccountId() const{
    return localAccountId;
}

void UNullPlatformAuthProvider::requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone){
    platformCallCount++;
    if(neverAnswers){
        return;
    }
    onDone(TEXT("null-token"));
}

void UNullPlatformAuthProvider::verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone){
    platformCallCount++;
    if(neverAnswers){
        return;
    }
    FS_OwnershipResult ownership;
    ownership.verified = verifiesOwnership;
    ownership.accountId = !verifiesOwnership ? FString() : (accountIdOverride.IsEmpty() ? peerId : accountIdOverride);
    ownership.store = E_StoreKind::None;
    onDone(ownership);
}

void UNullPlatformAuthProvider::queryDisplayName(const FString& peerId, TFunction<void(const FString& displayName)> onDone){
    platformCallCount++;
    if(neverAnswers){
        return;
    }
    onDone(TEXT("TestPlayer-") + peerId.Right(4));
}
```

Compile.

### Step 7. The identity carrier on the PlayerState

Doc B19 3.2 puts PlayerIdentity on the PlayerState with Doc B05 as owner, and Doc00 §5 says per-player state that belongs to the player is a PlayerState component. The component carries the id to every machine, because Doc B20 6 raises `Session.PlayerJoined` with the identity on every machine, and the host widget tells two players with the same name apart by an id suffix (B20 3.7).

Doc02 19.1 asks each framework to say what carries its state and under which replication condition:

- **Carrier:** `UPlayerIdentityComponent` on the PlayerState. The PlayerState already replicates to everyone, so no new carrier on the GameState is needed.
- **`primaryId` and `kind`:** `COND_None`. They are written once, and a normal replicated property sends a value once when it changes. I did not use `COND_InitialOnly`: if the value is written after the PlayerState's first bunch has gone out, an initial-only property would never reach that client.
- **`linkedIds`:** not replicated. They are for the host's file lookup and nobody else needs them.

**A client can see the PlayerState before the id arrives.** `OnRep_primaryId` raises the **PROPOSED** local message `Session.PlayerIdentity.Replicated` (payload `FS_PlayerIdentityReplicatedMessage`: the PlayerState, the id and its kind) when the id reaches a client, and `setIdentityServer` raises the same message on the host. So the message is *local on every machine* (Doc02 19.2). Doc B20 should raise `Session.PlayerJoined` from it, or when `hasIdentity()` is already true, and never from the bare PlayerState arriving. Log the message in the Index and the Tag Registry.

```cpp
// Public/SessionHandshakeFramework/PlayerIdentityComponent.h
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SessionHandshakeFramework/00Enums/E_SessionHandshakeFramework.h"
#include "SessionHandshakeFramework/01Structs/S_SessionHandshakeFramework.h"
#include "PlayerIdentityComponent.generated.h"

UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class AWAKEN_API UPlayerIdentityComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UPlayerIdentityComponent();

    // The parameter must be called OutLifetimeProps: the DOREPLIFETIME macros use that exact name (Doc02 20.5).
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    /** COMMAND, server only. Written once (Doc B05 3.4). Writing the SAME primary id again is a quiet success, because a reconnect can reuse
     *  a PlayerState (Doc B20 3.8). A different id, an empty id, or a call on a client returns false. */
    bool setIdentityServer(const FS_PlayerIdentity& newIdentity);

    /** QUERY. On a client linkedIds is empty. */
    UFUNCTION(BlueprintPure, Category = "Handshake")
    FS_PlayerIdentity getIdentity() const;

    UFUNCTION(BlueprintPure, Category = "Handshake")
    bool hasIdentity() const;

private:
    UFUNCTION()
    void OnRep_primaryId();

    /** Raises Session.PlayerIdentity.Replicated on this machine (Doc02 19.2: local on every machine, raised from replicated state). */
    void raiseIdentityMessage() const;

    UPROPERTY(ReplicatedUsing = OnRep_primaryId)
    FString primaryId;

    UPROPERTY(Replicated)
    E_PlayerIdKind kind = E_PlayerIdKind::LocalFallback;

    /** Server only. */
    UPROPERTY()
    TArray<FString> linkedIds;
};
```

```cpp
// Private/SessionHandshakeFramework/PlayerIdentityComponent.cpp
#include "SessionHandshakeFramework/PlayerIdentityComponent.h"
#include "SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

UPlayerIdentityComponent::UPlayerIdentityComponent(){
    PrimaryComponentTick.bCanEverTick = false;   // Doc02 5: nothing here is polled
    SetIsReplicatedByDefault(true);
}

void UPlayerIdentityComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(UPlayerIdentityComponent, primaryId, COND_None);
    DOREPLIFETIME_CONDITION(UPlayerIdentityComponent, kind, COND_None);
}

bool UPlayerIdentityComponent::setIdentityServer(const FS_PlayerIdentity& newIdentity){
    const AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority() || !newIdentity.isValid()){
        return false;
    }
    if(!primaryId.IsEmpty()){
        // Written once. The same id again is a quiet success (a reconnect); a different id is refused.
        return primaryId.Equals(newIdentity.primaryId, ESearchCase::IgnoreCase);
    }
    primaryId = newIdentity.primaryId;
    kind = newIdentity.kind;
    linkedIds = newIdentity.linkedIds;
    raiseIdentityMessage();   // the host raises it here; a client raises it from OnRep_primaryId
    return true;
}

void UPlayerIdentityComponent::OnRep_primaryId(){
    // kind arrives in the same update, so both are set by now.
    raiseIdentityMessage();
}

void UPlayerIdentityComponent::raiseIdentityMessage() const{
    AActor* owner = GetOwner();
    const UWorld* world = owner != nullptr ? owner->GetWorld() : nullptr;
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    UGameplayMessageSubsystem* messages = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
    if(messages == nullptr){
        return;
    }
    FS_PlayerIdentityReplicatedMessage message;
    message.playerState = Cast<APlayerState>(owner);
    message.primaryId = primaryId;
    message.kind = kind;
    messages->BroadcastMessage(T_Session_PlayerIdentity_Replicated, message);
}

FS_PlayerIdentity UPlayerIdentityComponent::getIdentity() const{
    FS_PlayerIdentity identity;
    identity.primaryId = primaryId;
    identity.kind = kind;
    identity.linkedIds = linkedIds;
    return identity;
}

bool UPlayerIdentityComponent::hasIdentity() const{
    return !primaryId.IsEmpty();
}
```

Put the component on your PlayerState Blueprint or add it in the PlayerState constructor with `CreateDefaultSubobject`. Compile.

## Steps 8 to 10: the subsystem

The subsystem is a `UGameInstanceSubsystem` (Doc B05 2). It exists on every machine, lives for the whole run of the game and survives every level change. **The checks run only on the machine that is the host**: a guest never validates a peer. The subsystem declares everything first; steps 8 to 10 fill in the `.cpp` in three parts.

### Step 8. Declaration, mode, local identity and build info

```cpp
// Public/SessionHandshakeFramework/SessionHandshakeSubsystem.h
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "Containers/Ticker.h"
#include "SessionHandshakeFramework/00Enums/E_SessionHandshakeFramework.h"
#include "SessionHandshakeFramework/01Structs/S_SessionHandshakeFramework.h"
#include "SessionHandshakeSubsystem.generated.h"

class APlayerState;
class UAwakenHandshakeSettings;
class UGameplayMessageSubsystem;
class UPlatformAuthProvider;
struct FS_PendingJoin;
struct FUniqueNetIdRepl;

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenHandshake, Log, All);   // Doc B22 3.6 names the category LogAwakenHandshake

UCLASS()
class AWAKEN_API USessionHandshakeSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    // ---- Mode (Doc B05 3.1) ----
    /** COMMAND. B20 or B06 calls it when the player picks Play Offline or Host Co-op, and when a guest connects. The mode never changes while a world runs. */
    UFUNCTION(BlueprintCallable, Category = "Handshake")
    void setSessionMode(E_SessionMode newMode, bool isHost);

    UFUNCTION(BlueprintPure, Category = "Handshake")
    E_SessionMode getSessionMode() const;

    /** QUERY. True on the machine that decides joins: a co-op host or a future dedicated server. */
    UFUNCTION(BlueprintPure, Category = "Handshake")
    bool isCheckingPeers() const;

    // ---- Local identity (Doc B05 3.5) ----
    UFUNCTION(BlueprintPure, Category = "Handshake")
    FS_PlayerIdentity getLocalIdentity() const;

    /** COMMAND. Ask the platform who is signed in and update the identity and the cache. B20 calls it when it starts hosting or joining. */
    UFUNCTION(BlueprintCallable, Category = "Handshake")
    FS_PlayerIdentity refreshLocalIdentity();

    /** COMMAND, server only. The host's own player or the offline player: identity now, platform name later in co-op. */
    UFUNCTION(BlueprintCallable, Category = "Handshake")
    void applyLocalPlayer(APlayerState* playerState);

    // ---- Build info (Doc B05 3.3) ----
    UFUNCTION(BlueprintPure, Category = "Handshake")
    FS_PeerBuildInfo getLocalBuildInfo() const;

    /** QUERY. Invalid tag means compatible. Both the build number AND the content hash must match; there is no override (Doc B05 3.3).
     *  A guest calls it too, for the courtesy pre-check of Doc B20 3.3. */
    UFUNCTION(BlueprintPure, Category = "Handshake")
    FGameplayTag checkVersionCompatibility(const FS_PeerBuildInfo& peerBuildInfo) const;

    /** COMMAND. A mod or extra content adds a named piece that is folded into the content hash, so different mods never match. */
    UFUNCTION(BlueprintCallable, Category = "Handshake")
    void addContentHashContribution(FName contributorName, const FString& hash);

    // ---- Guest side ----
    /** Produce the proof of ownership to send to the host. C++ only: the callback is a TFunction. */
    void requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone) const;

    /** COMMAND. B20 calls it when the host's verdict arrives down its channel. A refusal raises Session.PeerJoinRejected locally. */
    UFUNCTION(BlueprintCallable, Category = "Handshake")
    void receiveRemoteVerdict(const FS_JoinValidationResult& verdict);

    // ---- Host side (Doc B05 4.1) ----
    /** COMMAND, host only. B20 calls it with what the guest's claim carried, before requestJoinSession. */
    UFUNCTION(BlueprintCallable, Category = "Handshake")
    void submitPeerAuthToken(const FString& peerId, const FString& authToken, E_StoreKind store, const FString& storeAccountId);

    /** COMMAND, host only, async. Runs ownership, the join gates, the version check and the name lookup, in that order, and ends in
     *  Session.PeerJoinAccepted or Session.PeerJoinRejected. B20 listens to them and calls it for each guest after its capacity check. */
    UFUNCTION(BlueprintCallable, Category = "Handshake")
    void requestJoinSession(const FString& peerId, const FS_PeerBuildInfo& buildInfo);

    /** QUERY (async), C++ only. One platform ownership check. requestJoinSession uses it. */
    void verifyPeerOwnership(const FString& peerId, TFunction<void(const FS_OwnershipResult& ownership)> onDone);

    /** QUERY (async), C++ only. The platform persona name of a peer. */
    void getPlatformDisplayName(const FString& peerId, TFunction<void(const FString& displayName)> onDone) const;

    UFUNCTION(BlueprintCallable, Category = "Handshake")
    void registerJoinGate(UObject* gateSource);

    UFUNCTION(BlueprintCallable, Category = "Handshake")
    void unregisterJoinGate(UObject* gateSource);

    UFUNCTION(BlueprintCallable, Category = "Handshake")
    void registerCharacterLookup(UObject* lookupSource);

    /** QUERY. Asks the registered lookup. NotChecked when none is registered. */
    UFUNCTION(BlueprintPure, Category = "Handshake")
    E_ReturningLookup lookupReturningPlayer(const FS_PlayerIdentity& identity) const;

    /** COMMAND. A peer left, was removed or was refused: forget its token and admission and end its platform session. B20 calls it. */
    UFUNCTION(BlueprintCallable, Category = "Handshake")
    void releasePeer(const FString& peerId);

    // ---- The engine door (step 10) ----
    /** QUERY. GameMode PreLogin: true when this peer passed the check and the admission has not expired. Does not consume it. */
    UFUNCTION(BlueprintPure, Category = "Handshake")
    bool hasLiveAdmission(const FString& peerId) const;

    /** COMMAND. GameMode PostLogin: take the admission. Single use. */
    bool tryConsumeAdmission(const FString& peerId, FS_JoinValidationResult& admitted);

    /** COMMAND, server only. Writes the platform name (once) and the identity onto the PlayerState (Doc B05 3.4, 10). */
    UFUNCTION(BlueprintCallable, Category = "Handshake")
    bool applyJoinResultToPlayerState(APlayerState* playerState, const FS_JoinValidationResult& result);

    /** THE definition of peerId (Doc02 19.3, stable ids): the Epic Online Services id of the connecting player, as trimmed lower-case text (normalizePeerId). B20's claim, requestJoinSession,
     *  PreLogin and PostLogin all use this one form, and the ownership check must return the same id (step 9). With the EOS online subsystem the
     *  engine's id can be a composite string, so it is cut down here, in one place. The text is read through GetUniqueNetId(), never through
     *  uniqueId.ToString(): FUniqueNetIdWrapper::ToString is not exported to game modules in 5.8 and fails to link (LNK2019). *Verify* */
    static FString peerIdFromUniqueNetId(const FUniqueNetIdRepl& uniqueId);

    /** Trimmed lower-case text. Every entry point that takes a peer id passes it through here, so " PEER-A " and "peer-a" are one peer. */
    static FString normalizePeerId(const FString& peerId);

    /** C++ only. For tests (step 14): the provider this subsystem uses. */
    UPlatformAuthProvider* getProvider() const;

private:
    // ---- set up ----
    void createProvider(const UAwakenHandshakeSettings* settings);
    void loadLocalBuildInfo();
    void rebuildLocalIdentity(bool askPlatform);
    UGameplayMessageSubsystem* getMessages() const;
    void resetHostState();

    // ---- identity cache ----
    FString getIdentityCachePath() const;
    bool readIdentityCache(FS_IdentityCache& cache) const;
    bool writeIdentityCache(const FS_IdentityCache& cache) const;
    FString makePlaceholderName(const FS_PlayerIdentity& identity) const;

    // ---- the join pipeline (step 9) ----
    void armTimeout(const TSharedPtr<FS_PendingJoin>& pending, float seconds);
    bool onAttemptTimeout(float deltaTime, FString peerId, FGuid attemptId);
    void onOwnershipDone(const FString& peerId, const FGuid& attemptId, const FS_OwnershipResult& ownership);
    void onNameDone(const FString& peerId, const FGuid& attemptId, const FString& displayName);
    void runGatesAndVersion(const TSharedPtr<FS_PendingJoin>& pending);
    void completeSuccess(const TSharedPtr<FS_PendingJoin>& pending, const FString& displayName);
    void completeFailure(const FString& peerId, const FGameplayTag& reason);
    void cleanupAttempt(const FString& peerId);
    void broadcastVerdict(const FS_JoinValidationResult& result);
    void pruneExpiredAdmissions();
    bool onAdmissionExpired(float deltaTime, FString peerId);

    UPROPERTY(Transient)
    TObjectPtr<UPlatformAuthProvider> provider;

    E_SessionMode sessionMode = E_SessionMode::Offline;
    bool hostingAuthority = false;

    FS_PlayerIdentity localIdentity;
    FS_PeerBuildInfo baseBuildInfo;
    TMap<FName, FString> contentContributions;

    TArray<TWeakObjectPtr<UObject>> joinGates;
    TWeakObjectPtr<UObject> characterLookup;

    TMap<FString, FS_PeerAuthToken> peerTokens;
    TMap<FString, FS_AdmissionRecord> admissions;
    TMap<FString, FTSTicker::FDelegateHandle> admissionTimers;
    TMap<FString, TSharedPtr<FS_PendingJoin>> pendingJoins;
};
```

The first half of the `.cpp`: log category, set up, mode, the identity cache and the build info.

```cpp
// Private/SessionHandshakeFramework/SessionHandshakeSubsystem.cpp (part 1)
#include "SessionHandshakeFramework/SessionHandshakeSubsystem.h"
#include "SessionHandshakeFramework/AwakenHandshakeSettings.h"
#include "SessionHandshakeFramework/NullPlatformAuthProvider.h"
#include "SessionHandshakeFramework/PlatformAuthProvider.h"
#include "SessionHandshakeFramework/PlayerIdentityComponent.h"
#include "SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.h"
#include "SessionHandshakeFramework/03Interfaces/BPI_JoinGateSource.h"
#include "SessionHandshakeFramework/03Interfaces/BPI_CharacterLookupSource.h"
#include "GameFramework/GameplayMessageSubsystem.h"   // GameplayMessageRouter plugin
#include "GameFramework/PlayerState.h"
#include "GameFramework/OnlineReplStructs.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"

DEFINE_LOG_CATEGORY(LogAwakenHandshake);

/** One join attempt in flight. Lives only on the host and only until the verdict. */
struct FS_PendingJoin{
    FGuid attemptId;
    FString peerId;
    FS_PeerBuildInfo buildInfo;
    FS_PlayerIdentity identity;
    E_StoreKind store = E_StoreKind::None;
    bool waitingForName = false;
    FTSTicker::FDelegateHandle timeoutHandle;
};

void USessionHandshakeSubsystem::Initialize(FSubsystemCollectionBase& collection){
    collection.InitializeDependency<UGameplayMessageSubsystem>();   // the message subsystem exists before this one, as in USaveSubsystem
    Super::Initialize(collection);
    createProvider(UAwakenHandshakeSettings::get());
    loadLocalBuildInfo();
    rebuildLocalIdentity(false);   // reads the local cache only. A cache read is not a platform call (Doc B05 3.1)
}

void USessionHandshakeSubsystem::Deinitialize(){
    resetHostState();
    provider = nullptr;
    Super::Deinitialize();
}

void USessionHandshakeSubsystem::createProvider(const UAwakenHandshakeSettings* settings){
    UClass* providerType = settings->providerClass.LoadSynchronous();
    if(providerType == nullptr){
#if UE_BUILD_SHIPPING
        UE_LOG(LogAwakenHandshake, Error, TEXT("No platform provider class is set. Every co-op join will be refused."));
        return;
#else
        if(!settings->allowNullProvider){
            UE_LOG(LogAwakenHandshake, Error, TEXT("No platform provider class is set and the Null provider is not allowed. Every co-op join will be refused."));
            return;
        }
        UE_LOG(LogAwakenHandshake, Warning, TEXT("Using the Null platform provider: every peer passes the ownership check."));
        providerType = UNullPlatformAuthProvider::StaticClass();
#endif
    }
    provider = NewObject<UPlatformAuthProvider>(this, providerType);
}

UGameplayMessageSubsystem* USessionHandshakeSubsystem::getMessages() const{
    // Not UGameplayMessageSubsystem::Get(this): that needs a world, and a verdict can arrive in the middle of a level travel.
    UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
}

void USessionHandshakeSubsystem::setSessionMode(E_SessionMode newMode, bool isHost){
    sessionMode = newMode;
    hostingAuthority = isHost && newMode != E_SessionMode::Offline;
    if(!hostingAuthority){
        resetHostState();
    }
}

E_SessionMode USessionHandshakeSubsystem::getSessionMode() const{
    return sessionMode;
}

bool USessionHandshakeSubsystem::isCheckingPeers() const{
    return hostingAuthority && sessionMode != E_SessionMode::Offline;
}

void USessionHandshakeSubsystem::resetHostState(){
    for(const TPair<FString, TSharedPtr<FS_PendingJoin>>& entry : pendingJoins){
        if(entry.Value.IsValid()){
            FTSTicker::GetCoreTicker().RemoveTicker(entry.Value->timeoutHandle);
        }
    }
    for(const TPair<FString, FTSTicker::FDelegateHandle>& timer : admissionTimers){
        FTSTicker::GetCoreTicker().RemoveTicker(timer.Value);
    }
    pendingJoins.Reset();
    admissions.Reset();
    admissionTimers.Reset();
    peerTokens.Reset();
}

// ---- Local identity (Doc B05 3.5, Doc R13 3.10) -----------------------------------------------------------

FString USessionHandshakeSubsystem::getIdentityCachePath() const{
    const UAwakenHandshakeSettings* settings = UAwakenHandshakeSettings::get();
    return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / settings->identityFolder / settings->identityFileName);
}

bool USessionHandshakeSubsystem::readIdentityCache(FS_IdentityCache& cache) const{
    const FString path = getIdentityCachePath();
    if(!IFileManager::Get().FileExists(*path)){
        return false;   // first run, or the file was lost: a new local id is made (Doc B05 3.5, known limit)
    }
    FString text;
    if(FFileHelper::LoadFileToString(text, *path) && FJsonObjectConverter::JsonObjectStringToUStruct(text, &cache, 0, 0)){
        return true;
    }
    // The file exists but cannot be read. Keep it for support, never overwrite it, and start again.
    UE_LOG(LogAwakenHandshake, Error, TEXT("The identity file %s is unreadable. It is kept as .corrupt and a new local id is made."), *path);
    IFileManager::Get().Move(*(path + TEXT(".corrupt")), *path, true, true);
    cache = FS_IdentityCache();
    return false;
}

bool USessionHandshakeSubsystem::writeIdentityCache(const FS_IdentityCache& cache) const{
    FString text;
    if(!FJsonObjectConverter::UStructToJsonObjectString(cache, text)){
        return false;
    }
    const FString finalPath = getIdentityCachePath();
    const FString tempPath = finalPath + TEXT(".tmp");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(finalPath), true);
    if(!FFileHelper::SaveStringToFile(text, *tempPath)){
        return false;
    }
    return IFileManager::Get().Move(*finalPath, *tempPath, true, true);   // write aside, then swap: a crash never leaves half a file
}

void USessionHandshakeSubsystem::rebuildLocalIdentity(bool askPlatform){
    const UAwakenHandshakeSettings* settings = UAwakenHandshakeSettings::get();

    FS_IdentityCache cache;
    bool cacheChanged = !readIdentityCache(cache);
    if(cache.localId.IsEmpty()){
        cache.localId = settings->localIdPrefix + FGuid::NewGuid().ToString(EGuidFormats::Digits);
        cacheChanged = true;
    }

    // Offline never asks the platform. Only B20 does, when it starts hosting or joining (refreshLocalIdentity).
    const FString livePlatformId = (askPlatform && provider != nullptr) ? provider->getLocalAccountId() : FString();

    FS_PlayerIdentity identity;
    if(!livePlatformId.IsEmpty()){
        identity.primaryId = livePlatformId;
        identity.kind = E_PlayerIdKind::PlatformAccount;
        if(cache.localIdLinkedTo.IsEmpty()){
            // The first time this person hosts or joins with a platform account: the local id is linked to it (Doc B05 3.5).
            cache.localIdLinkedTo = livePlatformId;
            cacheChanged = true;
        }
        if(!cache.cachedPlatformId.Equals(livePlatformId, ESearchCase::IgnoreCase)){
            cache.cachedPlatformId = livePlatformId;   // the last platform account id on this machine
            cacheChanged = true;
        }
    }else if(!cache.cachedPlatformId.IsEmpty()){
        identity.primaryId = cache.cachedPlatformId;
        identity.kind = E_PlayerIdKind::CachedPlatformAccount;
    }else{
        identity.primaryId = cache.localId;
        identity.kind = E_PlayerIdKind::LocalFallback;
    }

    // The local id is a linked id only for the account it was linked to, so a second account on the same PC
    // never finds the first account's character.
    if(identity.kind != E_PlayerIdKind::LocalFallback){
        const bool localIdBelongsHere = cache.localIdLinkedTo.IsEmpty() || cache.localIdLinkedTo.Equals(identity.primaryId, ESearchCase::IgnoreCase);
        if(localIdBelongsHere){
            identity.linkedIds.AddUnique(cache.localId);
        }
    }

    if(cacheChanged && !writeIdentityCache(cache)){
        UE_LOG(LogAwakenHandshake, Error, TEXT("The identity file could not be written. The identity works for this run only."));
    }

    localIdentity = identity;
}

FS_PlayerIdentity USessionHandshakeSubsystem::getLocalIdentity() const{
    return localIdentity;
}

FS_PlayerIdentity USessionHandshakeSubsystem::refreshLocalIdentity(){
    rebuildLocalIdentity(true);
    return localIdentity;
}

FString USessionHandshakeSubsystem::makePlaceholderName(const FS_PlayerIdentity& identity) const{
    return UAwakenHandshakeSettings::get()->placeholderNamePrefix + TEXT("-") + identity.primaryId.Right(4);
}

// ---- Build info (Doc B05 3.3) -----------------------------------------------------------------------------

void USessionHandshakeSubsystem::loadLocalBuildInfo(){
    const UAwakenHandshakeSettings* settings = UAwakenHandshakeSettings::get();
    const FString path = FPaths::ProjectDir() / settings->buildInfoRelativePath;

    FString text;
    if(FFileHelper::LoadFileToString(text, *path) && FJsonObjectConverter::JsonObjectStringToUStruct(text, &baseBuildInfo, 0, 0) && baseBuildInfo.isComplete()){
        return;
    }
#if WITH_EDITOR
    baseBuildInfo.buildNumber = settings->editorBuildNumber;
    baseBuildInfo.contentHash = settings->editorContentHash;
#else
    baseBuildInfo = FS_PeerBuildInfo();
    UE_LOG(LogAwakenHandshake, Error, TEXT("No usable build info file at %s. Every co-op join will be refused."), *path);
#endif
}

FS_PeerBuildInfo USessionHandshakeSubsystem::getLocalBuildInfo() const{
    FS_PeerBuildInfo info = baseBuildInfo;
    if(contentContributions.Num() == 0){
        return info;
    }
    // Fold every named contribution into the hash in a fixed order, so the same mods give the same hash on every machine.
    TArray<FName> names;
    contentContributions.GetKeys(names);
    names.Sort(FNameLexicalLess());
    FString combined = info.contentHash;
    for(const FName& name : names){
        combined += TEXT("|") + name.ToString() + TEXT(":") + contentContributions[name];
    }
    info.contentHash = FMD5::HashAnsiString(*combined);
    return info;
}

void USessionHandshakeSubsystem::addContentHashContribution(FName contributorName, const FString& hash){
    contentContributions.Add(contributorName, hash);
}

FGameplayTag USessionHandshakeSubsystem::checkVersionCompatibility(const FS_PeerBuildInfo& peerBuildInfo) const{
    const FS_PeerBuildInfo local = getLocalBuildInfo();
    if(!local.isComplete()){
        UE_LOG(LogAwakenHandshake, Error, TEXT("This build has no complete build info, so no peer can match it."));
        return T_Session_JoinFailReason_VersionMismatch.GetTag();
    }
    if(!peerBuildInfo.isComplete()){
        return T_Session_JoinFailReason_VersionMismatch.GetTag();   // both fields are required (Doc B05 6)
    }
    const bool sameBuild = peerBuildInfo.buildNumber == local.buildNumber;
    const bool sameContent = peerBuildInfo.contentHash.Equals(local.contentHash, ESearchCase::IgnoreCase);
    if(sameBuild && sameContent){
        return FGameplayTag();
    }
    return T_Session_JoinFailReason_VersionMismatch.GetTag();   // one rule for a different build and for different mods (Doc B05 3.3)
}
```

Compile once the three remaining parts of the `.cpp` exist (steps 9 and 10); until then the linker will report the missing functions. In the editor, `buildInfoRelativePath` need not exist: the settings values stand in. Make the build step write `{"buildNumber": 12, "contentHash": "<hash of the cooked data manifest>"}` to that path (Doc B05 3.5, PROPOSED).

#### Step 8, part 2. The build step that makes `BuildInfo.json`

The version rule of Doc B05 3.3 works only if every build has this file, and nothing above creates it. It is produced by the build pipeline, not by the game, in two parts.

**1. The script.** Run it before packaging, on the machine that builds the game, with the build number from your build system (start at 1). It hashes the source content (the same files on every platform, so a Steam build and an Epic build of one commit get the same hash) and writes the file the subsystem reads. *This is PROPOSED (review B05-03): Doc B05 3.5 says the hash covers the cooked data manifest. The source content is used here because a cook is not always byte-for-byte repeatable.* The build number covers code changes; the hash covers content.

```python
# Tools/MakeBuildInfo.py   (project root, outside Source/. Doc02 section 20 is about C++.)
# Usage: python Tools/MakeBuildInfo.py <ProjectDir> <BuildNumber>
import hashlib
import json
import os
import sys

projectDir = sys.argv[1]
buildNumber = int(sys.argv[2])
if buildNumber < 1:
    sys.exit("The build number must be 1 or more.")

contentRoots = [os.path.join(projectDir, "Content")]
pluginsDir = os.path.join(projectDir, "Plugins")
if os.path.isdir(pluginsDir):
    for pluginName in sorted(os.listdir(pluginsDir)):
        pluginContent = os.path.join(pluginsDir, pluginName, "Content")
        if os.path.isdir(pluginContent):
            contentRoots.append(pluginContent)

digest = hashlib.sha256()
for root in contentRoots:
    for folder, subfolders, files in os.walk(root):
        subfolders.sort()
        for name in sorted(files):
            if not name.lower().endswith((".uasset", ".umap", ".uexp", ".ubulk")):
                continue
            path = os.path.join(folder, name)
            relative = os.path.relpath(path, projectDir).replace(os.sep, "/")
            digest.update(relative.encode("utf-8"))
            fileDigest = hashlib.sha256()
            with open(path, "rb") as handle:
                for chunk in iter(lambda: handle.read(1 << 20), b""):
                    fileDigest.update(chunk)
            digest.update(fileDigest.digest())

# Inside Content/ because the staging setting takes paths relative to Content. A .json file is not one of the extensions hashed above,
# so the file never counts in its own hash.
outputPath = os.path.join(projectDir, "Content", "Awaken", "BuildInfo", "BuildInfo.json")
os.makedirs(os.path.dirname(outputPath), exist_ok=True)
with open(outputPath, "w", encoding="utf-8") as handle:
    json.dump({"buildNumber": buildNumber, "contentHash": digest.hexdigest()}, handle)
print("Wrote", outputPath)
```

**2. Staging.** The file is a loose file, not an asset, so tell the packager to copy it as it is. That setting takes paths **relative to `Content/`**, which is why the script writes into `Content/Awaken/BuildInfo/` and not into `Config/`:

```ini
; Config/DefaultGame.ini
[/Script/UnrealEd.ProjectPackagingSettings]
+DirectoriesToAlwaysStageAsNonUFS=(Path="Awaken/BuildInfo")
```

*Verify* the key name against your 5.8 packaging settings, then check a packaged build: the file must exist next to the game, and the log must not print "No usable build info file".

**What this check is worth.** The hash is *self-reported*: the guest sends it and the host compares. It stops accidents (a stale build, different mods) and not a modified client, which can send any hash. Doc B05 3.3 does not claim more, and neither should anyone reading this guide.

### Step 9. The join pipeline

One attempt per peer, kept in `pendingJoins` until the verdict. The rules, in the order they run (first failure wins, Doc02 §6):

| # | Check | Fails with | Notes |
| --- | --- | --- | --- |
| 0 | Mode and authority | nothing is run | Offline: no check, no platform call (Doc B05 3.1). A guest never validates a peer |
| 1 | Ownership, async | `OwnershipUnverified`, or `Timeout` when the platform does not answer | Yields the verified account id (Doc B05 3.2, 3.5) |
| 2 | Join gates | whatever the gate returns, `Banned` for B20 | After ownership, on the verified id (Doc B20 3.4 step 5) |
| 3 | Version | `VersionMismatch` | Build number AND content hash. No override (Doc B05 3.3) |
| 4 | Name, async | never refuses | Failure or timeout gives a placeholder name |

Nothing is applied until every check has passed: the admission record is created last, and a failed join writes nothing to any save (Doc B20 3.4). Two things protect the host from a hostile client. The auth token is length-limited (`maxAuthTokenLength`), and a request for a peer already being checked does not start a second check.

```cpp
// Private/SessionHandshakeFramework/SessionHandshakeSubsystem.cpp (part 2)

void USessionHandshakeSubsystem::submitPeerAuthToken(const FString& peerIdArgument, const FString& authToken, E_StoreKind store, const FString& storeAccountId){
    const FString peerId = normalizePeerId(peerIdArgument);
    if(!isCheckingPeers() || peerId.IsEmpty()){
        return;
    }
    const UAwakenHandshakeSettings* settings = UAwakenHandshakeSettings::get();
    if(authToken.Len() > settings->maxAuthTokenLength || storeAccountId.Len() > settings->maxExternalIdLength){
        UE_LOG(LogAwakenHandshake, Warning, TEXT("The claim of %s is too long and is ignored. Its ownership check will fail."), *peerId);
        return;
    }
    FS_PeerAuthToken entry;
    entry.token = authToken;
    entry.store = store;
    entry.storeAccountId = storeAccountId;
    peerTokens.Add(peerId, entry);
}

void USessionHandshakeSubsystem::requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone) const{
    if(provider == nullptr){
        onDone(FString());
        return;
    }
    provider->requestLocalAuthToken(onDone);
}

void USessionHandshakeSubsystem::verifyPeerOwnership(const FString& peerId, TFunction<void(const FS_OwnershipResult& ownership)> onDone){
    if(provider == nullptr){
        onDone(FS_OwnershipResult());   // no provider: fail closed
        return;
    }
    const FS_PeerAuthToken* tokenEntry = peerTokens.Find(peerId);
    provider->verifyPeerOwnership(peerId, tokenEntry != nullptr ? *tokenEntry : FS_PeerAuthToken(), onDone);
}

void USessionHandshakeSubsystem::getPlatformDisplayName(const FString& peerId, TFunction<void(const FString& displayName)> onDone) const{
    if(provider == nullptr){
        onDone(FString());
        return;
    }
    provider->queryDisplayName(peerId, onDone);
}

void USessionHandshakeSubsystem::requestJoinSession(const FString& peerIdArgument, const FS_PeerBuildInfo& buildInfo){
    const FString peerId = normalizePeerId(peerIdArgument);
    if(sessionMode == E_SessionMode::Offline){
        // Doc B05 3.1: offline runs no checks and makes no platform call.
        FS_JoinValidationResult offlineResult;
        offlineResult.peerId = peerId;
        offlineResult.allowed = true;
        offlineResult.identity = localIdentity;
        broadcastVerdict(offlineResult);   // offline there is no door; the message only tells a caller the answer
        return;
    }
    if(!isCheckingPeers()){
        UE_LOG(LogAwakenHandshake, Error, TEXT("requestJoinSession was called on a machine that is not the host. A guest never validates a peer."));
        return;
    }

    pruneExpiredAdmissions();
    if(pendingJoins.Contains(peerId)){
        UE_LOG(LogAwakenHandshake, Verbose, TEXT("%s is already being checked. This request joins that check."), *peerId);
        return;
    }
    if(peerId.IsEmpty() || provider == nullptr){
        completeFailure(peerId, T_Session_JoinFailReason_OwnershipUnverified.GetTag());
        return;
    }

    TSharedPtr<FS_PendingJoin> pending = MakeShared<FS_PendingJoin>();
    pending->attemptId = FGuid::NewGuid();
    pending->peerId = peerId;
    pending->buildInfo = buildInfo;
    const FS_PeerAuthToken* tokenEntry = peerTokens.Find(peerId);
    pending->store = tokenEntry != nullptr ? tokenEntry->store : E_StoreKind::None;
    pendingJoins.Add(peerId, pending);
    armTimeout(pending, UAwakenHandshakeSettings::get()->ownershipTimeoutSeconds);

    // 1. Ownership. A provider may answer before this function returns, so everything above is already in place.
    const FGuid attemptId = pending->attemptId;
    TWeakObjectPtr<USessionHandshakeSubsystem> weakThis(this);
    TFunction<void(const FS_OwnershipResult& ownership)> onOwnership = [weakThis, peerId, attemptId](const FS_OwnershipResult& ownership){
        if(weakThis.IsValid()){
            weakThis->onOwnershipDone(peerId, attemptId, ownership);
        }
    };
    verifyPeerOwnership(peerId, onOwnership);
}

void USessionHandshakeSubsystem::armTimeout(const TSharedPtr<FS_PendingJoin>& pending, float seconds){
    FTSTicker::GetCoreTicker().RemoveTicker(pending->timeoutHandle);
    // Real time, not the game clock (Doc02 19.4: short gameplay timers use real time). *Verify* FTickerDelegate against your 5.8 headers.
    pending->timeoutHandle = FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateUObject(this, &USessionHandshakeSubsystem::onAttemptTimeout, pending->peerId, pending->attemptId), seconds);
}

bool USessionHandshakeSubsystem::onAttemptTimeout(float deltaTime, FString peerId, FGuid attemptId){
    const TSharedPtr<FS_PendingJoin> pending = pendingJoins.FindRef(peerId);
    if(!pending.IsValid() || pending->attemptId != attemptId){
        return false;   // a stale timer of an attempt that already ended
    }
    pending->timeoutHandle.Reset();   // this one-shot ticker is finished
    if(pending->waitingForName){
        UE_LOG(LogAwakenHandshake, Warning, TEXT("The name lookup of %s timed out. A placeholder name is used."), *peerId);
        completeSuccess(pending, FString());
    }else{
        UE_LOG(LogAwakenHandshake, Log, TEXT("The ownership check of %s timed out."), *peerId);
        completeFailure(peerId, T_Session_JoinFailReason_Timeout.GetTag());
    }
    return false;
}

void USessionHandshakeSubsystem::onOwnershipDone(const FString& peerId, const FGuid& attemptId, const FS_OwnershipResult& ownership){
    if(!ensureMsgf(IsInGameThread(), TEXT("A platform provider called back off the game thread. The callback is ignored."))){
        return;
    }
    const TSharedPtr<FS_PendingJoin> pending = pendingJoins.FindRef(peerId);
    if(!pending.IsValid() || pending->attemptId != attemptId){
        return;   // too late: the attempt already ended
    }
    // The id the platform verified must be the id this connection uses. Otherwise a guest could connect as one account with a valid
    // token of another, and a ban or a save would hit the wrong id (Doc B05 3.5).
    if(!ownership.verified || ownership.accountId.IsEmpty() || !ownership.accountId.Equals(peerId, ESearchCase::IgnoreCase)){
        completeFailure(peerId, T_Session_JoinFailReason_OwnershipUnverified.GetTag());
        return;
    }
    // The identity is the id the platform verified, never an id the guest claimed (Doc B05 3.5).
    pending->identity.primaryId = normalizePeerId(ownership.accountId);   // the save key is trimmed lower-case text
    pending->identity.kind = E_PlayerIdKind::PlatformAccount;
    pending->identity.linkedIds.Reset();
    if(ownership.store != E_StoreKind::None){
        pending->store = ownership.store;
    }
    runGatesAndVersion(pending);
}

void USessionHandshakeSubsystem::runGatesAndVersion(const TSharedPtr<FS_PendingJoin>& pending){
    // 2. Join gates: B20's ban check on the verified id.
    for(const TWeakObjectPtr<UObject>& weakGate : joinGates){
        UObject* gate = weakGate.Get();
        if(gate == nullptr){
            continue;
        }
        const FGameplayTag refusal = IBPI_JoinGateSource::Execute_evaluateJoin(gate, pending->identity);
        if(refusal.IsValid()){
            completeFailure(pending->peerId, refusal);
            return;
        }
    }

    // 3. Build number and content hash.
    const FGameplayTag versionRefusal = checkVersionCompatibility(pending->buildInfo);
    if(versionRefusal.IsValid()){
        completeFailure(pending->peerId, versionRefusal);
        return;
    }

    // 4. The platform name. It never refuses the join.
    pending->waitingForName = true;
    armTimeout(pending, UAwakenHandshakeSettings::get()->displayNameTimeoutSeconds);
    const FString peerId = pending->peerId;
    const FGuid attemptId = pending->attemptId;
    TWeakObjectPtr<USessionHandshakeSubsystem> weakThis(this);
    TFunction<void(const FString& displayName)> onName = [weakThis, peerId, attemptId](const FString& displayName){
        if(weakThis.IsValid()){
            weakThis->onNameDone(peerId, attemptId, displayName);
        }
    };
    getPlatformDisplayName(peerId, onName);
}

void USessionHandshakeSubsystem::onNameDone(const FString& peerId, const FGuid& attemptId, const FString& displayName){
    if(!ensureMsgf(IsInGameThread(), TEXT("A platform provider called back off the game thread. The callback is ignored."))){
        return;
    }
    const TSharedPtr<FS_PendingJoin> pending = pendingJoins.FindRef(peerId);
    if(!pending.IsValid() || pending->attemptId != attemptId){
        return;
    }
    completeSuccess(pending, displayName);
}
```

Compile. Parts 1 and 2 still lack part 3, so the linker will complain about `completeSuccess` and the other functions until step 10.

### Step 10. Verdict, admission, PlayerState and the GameMode calls

Three jobs: end the attempt (success or failure) with one verdict, keep the single-use admission that the engine door checks, and write the name and identity onto the PlayerState once.

```cpp
// Private/SessionHandshakeFramework/SessionHandshakeSubsystem.cpp (part 3)

void USessionHandshakeSubsystem::completeSuccess(const TSharedPtr<FS_PendingJoin>& pending, const FString& displayName){
    FS_JoinValidationResult result;
    result.peerId = pending->peerId;
    result.allowed = true;
    result.identity = pending->identity;
    result.platformDisplayName = displayName.IsEmpty() ? makePlaceholderName(result.identity) : displayName;
    result.returningLookup = lookupReturningPlayer(result.identity);

    FS_AdmissionRecord admission;
    admission.result = result;
    admission.expiresAt = FPlatformTime::Seconds() + UAwakenHandshakeSettings::get()->admissionLifetimeSeconds;

    const FString peerId = pending->peerId;
    cleanupAttempt(peerId);
    admissions.Add(peerId, admission);   // state changes happen last (Doc02 6)
    // A timer ends the platform session of a peer that never connects, at the moment the admission runs out (not at the next join).
    FTSTicker::GetCoreTicker().RemoveTicker(admissionTimers.FindRef(peerId));
    admissionTimers.Add(peerId, FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateUObject(this, &USessionHandshakeSubsystem::onAdmissionExpired, peerId), UAwakenHandshakeSettings::get()->admissionLifetimeSeconds));
    broadcastVerdict(result);
}

void USessionHandshakeSubsystem::completeFailure(const FString& peerIdArgument, const FGameplayTag& reason){
    const FString peerId = peerIdArgument;   // a copy: cleanupAttempt removes the entry the argument may point into
    cleanupAttempt(peerId);
    if(provider != nullptr && !peerId.IsEmpty()){
        provider->releasePeer(peerId);
    }
    FS_JoinValidationResult result;
    result.peerId = peerId;
    result.allowed = false;
    result.failReasonTag = reason;
    UE_LOG(LogAwakenHandshake, Log, TEXT("The join of %s is refused: %s"), *peerId, *reason.ToString());
    broadcastVerdict(result);   // a failed join writes nothing to any save (Doc B20 3.4)
}

void USessionHandshakeSubsystem::cleanupAttempt(const FString& peerIdArgument){
    const FString peerId = peerIdArgument;
    const TSharedPtr<FS_PendingJoin>* found = pendingJoins.Find(peerId);
    if(found != nullptr && found->IsValid()){
        FTSTicker::GetCoreTicker().RemoveTicker((*found)->timeoutHandle);
    }
    pendingJoins.Remove(peerId);
    peerTokens.Remove(peerId);   // the token is needed only until the ownership check ends
}

void USessionHandshakeSubsystem::broadcastVerdict(const FS_JoinValidationResult& result){
    if(UGameplayMessageSubsystem* messages = getMessages()){
        if(result.allowed){
            FS_PeerJoinAcceptedMessage message;   // Server only (Doc B05 8)
            message.peerId = result.peerId;
            message.platformDisplayName = result.platformDisplayName;
            messages->BroadcastMessage(T_Session_PeerJoinAccepted, message);
        }else{
            FS_PeerJoinRejectedMessage message;   // Server: B20 listens to this and sends the verdict to the guest (step 13)
            message.localToRejectedPeer = false;   // the host's copy: no join-failed screen here
            message.peerId = result.peerId;
            message.failReasonTag = result.failReasonTag;
            messages->BroadcastMessage(T_Session_PeerJoinRejected, message);
        }
    }
}

void USessionHandshakeSubsystem::receiveRemoteVerdict(const FS_JoinValidationResult& verdict){
    if(verdict.allowed){
        return;   // Session.PeerJoinAccepted is server only (Doc B05 8). The guest goes on to the world state of B20 3.4
    }
    if(UGameplayMessageSubsystem* messages = getMessages()){
        FS_PeerJoinRejectedMessage message;   // local to the joining machine: the join-failed screen of Doc B17 listens
        message.localToRejectedPeer = true;   // local to the owning player (Doc B05 8)
        message.peerId = verdict.peerId;
        message.failReasonTag = verdict.failReasonTag;
        messages->BroadcastMessage(T_Session_PeerJoinRejected, message);
    }
}

void USessionHandshakeSubsystem::registerJoinGate(UObject* gateSource){
    if(gateSource == nullptr || !gateSource->GetClass()->ImplementsInterface(UBPI_JoinGateSource::StaticClass())){
        UE_LOG(LogAwakenHandshake, Warning, TEXT("registerJoinGate: %s does not implement BPI_JoinGateSource."), *GetNameSafe(gateSource));
        return;
    }
    joinGates.AddUnique(gateSource);
}

void USessionHandshakeSubsystem::unregisterJoinGate(UObject* gateSource){
    joinGates.Remove(gateSource);
}

void USessionHandshakeSubsystem::registerCharacterLookup(UObject* lookupSource){
    if(lookupSource == nullptr || !lookupSource->GetClass()->ImplementsInterface(UBPI_CharacterLookupSource::StaticClass())){
        UE_LOG(LogAwakenHandshake, Warning, TEXT("registerCharacterLookup: %s does not implement BPI_CharacterLookupSource."), *GetNameSafe(lookupSource));
        return;
    }
    characterLookup = lookupSource;
}

E_ReturningLookup USessionHandshakeSubsystem::lookupReturningPlayer(const FS_PlayerIdentity& identity) const{
    UObject* source = characterLookup.Get();
    if(source == nullptr){
        return E_ReturningLookup::NotChecked;   // Save is not registered (yet): B06 asks Save directly
    }
    TArray<FString> lookupIds;
    identity.getLookupIds(lookupIds);
    return IBPI_CharacterLookupSource::Execute_lookupCharacter(source, lookupIds);
}

void USessionHandshakeSubsystem::releasePeer(const FString& peerIdArgument){
    const FString peerId = normalizePeerId(peerIdArgument);
    cleanupAttempt(peerId);   // a check still in flight dies quietly: the peer is gone
    FTSTicker::GetCoreTicker().RemoveTicker(admissionTimers.FindRef(peerId));
    admissionTimers.Remove(peerId);
    admissions.Remove(peerId);
    if(provider != nullptr && !peerId.IsEmpty()){
        provider->releasePeer(peerId);
    }
}

// ---- The engine door -------------------------------------------------------------------------------------

bool USessionHandshakeSubsystem::onAdmissionExpired(float deltaTime, FString peerId){
    admissionTimers.Remove(peerId);
    if(admissions.Remove(peerId) > 0 && provider != nullptr){
        provider->releasePeer(peerId);   // the peer never connected: end its platform session now
    }
    return false;
}

void USessionHandshakeSubsystem::pruneExpiredAdmissions(){
    const double now = FPlatformTime::Seconds();
    for(auto iterator = admissions.CreateIterator(); iterator; ++iterator){
        if(iterator.Value().expiresAt < now){
            if(provider != nullptr){
                provider->releasePeer(iterator.Key());   // the peer never connected: end its platform session
            }
            iterator.RemoveCurrent();
        }
    }
}

bool USessionHandshakeSubsystem::hasLiveAdmission(const FString& peerIdArgument) const{
    const FS_AdmissionRecord* record = admissions.Find(normalizePeerId(peerIdArgument));
    return record != nullptr && FPlatformTime::Seconds() <= record->expiresAt;
}

bool USessionHandshakeSubsystem::tryConsumeAdmission(const FString& peerIdArgument, FS_JoinValidationResult& admitted){
    const FString peerId = normalizePeerId(peerIdArgument);
    const FS_AdmissionRecord* record = admissions.Find(peerId);
    if(record == nullptr){
        return false;
    }
    const bool alive = FPlatformTime::Seconds() <= record->expiresAt;
    if(alive){
        admitted = record->result;
        admitted.returningLookup = lookupReturningPlayer(admitted.identity);   // asked now, not at the verdict: B20 3.4 step 8 looks after the connection
    }
    admissions.Remove(peerId);   // single use; an expired record is dropped too
    FTSTicker::GetCoreTicker().RemoveTicker(admissionTimers.FindRef(peerId));
    admissionTimers.Remove(peerId);
    return alive;
}

FString USessionHandshakeSubsystem::normalizePeerId(const FString& peerId){
    return peerId.TrimStartAndEnd().ToLower();
}

UPlatformAuthProvider* USessionHandshakeSubsystem::getProvider() const{
    return provider;
}

FString USessionHandshakeSubsystem::peerIdFromUniqueNetId(const FUniqueNetIdRepl& uniqueId){
    if(!uniqueId.IsValid()){
        return FString();
    }
    // The peer id is the Epic Online Services id text. With the EOS online subsystem ToString() can give a composite
    // "<epic account>|<product user>" string: keep the product user part. *Verify* against your online subsystem.
    // Not uniqueId.ToString(): FUniqueNetIdWrapper::ToString is not exported to game modules, and linking fails with LNK2019 (seen in 5.8).
    // FUniqueNetId::ToString is virtual, so calling it through the pointer needs no extra module.
    const TSharedPtr<const FUniqueNetId> netId = uniqueId.GetUniqueNetId();
    if(!netId.IsValid()){
        return FString();
    }
    const FString text = netId->ToString();
    FString epicAccountPart;
    FString productUserPart;
    if(text.Split(TEXT("|"), &epicAccountPart, &productUserPart)){
        return normalizePeerId(productUserPart);
    }
    return normalizePeerId(text);
}

bool USessionHandshakeSubsystem::applyJoinResultToPlayerState(APlayerState* playerState, const FS_JoinValidationResult& result){
    if(playerState == nullptr || !playerState->HasAuthority() || !result.allowed){
        return false;
    }
    UPlayerIdentityComponent* component = playerState->FindComponentByClass<UPlayerIdentityComponent>();
    if(component == nullptr){
        UE_LOG(LogAwakenHandshake, Error, TEXT("The PlayerState %s has no UPlayerIdentityComponent. Add it (step 7)."), *GetNameSafe(playerState));
        return false;
    }
    // The identity is written once (Doc B05 3.4). The same id again is not an error: a reconnect can reuse a PlayerState (Doc B20 3.8).
    const bool hadIdentity = component->hasIdentity();
    if(!component->setIdentityServer(result.identity)){
        UE_LOG(LogAwakenHandshake, Error, TEXT("%s already has a different identity. Nothing is written."), *GetNameSafe(playerState));
        return false;
    }
    if(!hadIdentity){
        playerState->SetPlayerName(result.platformDisplayName);   // the name is written once
    }
    return true;
}

void USessionHandshakeSubsystem::applyLocalPlayer(APlayerState* playerState){
    if(playerState == nullptr || !playerState->HasAuthority()){
        return;
    }
    UPlayerIdentityComponent* component = playerState->FindComponentByClass<UPlayerIdentityComponent>();
    if(component == nullptr){
        UE_LOG(LogAwakenHandshake, Error, TEXT("The PlayerState %s has no UPlayerIdentityComponent. Add it (step 7)."), *GetNameSafe(playerState));
        return;
    }
    component->setIdentityServer(localIdentity);

    if(sessionMode != E_SessionMode::P2PCoop || provider == nullptr){
        return;   // offline runs no platform call, so the name stays what the engine gave (see Open items)
    }
    const FString localAccountId = provider->getLocalAccountId();
    if(localAccountId.IsEmpty()){
        return;
    }
    TWeakObjectPtr<APlayerState> weakPlayerState(playerState);
    TFunction<void(const FString& displayName)> onName = [weakPlayerState](const FString& displayName){
        if(weakPlayerState.IsValid() && !displayName.IsEmpty()){
            weakPlayerState->SetPlayerName(displayName);
        }
    };
    provider->queryDisplayName(localAccountId, onName);
}
```

Now the engine door. The GameMode is Doc B19's class, so this is the code it needs, not a new class. `PreLogin` refuses a peer with no live admission. `PostLogin` takes the admission, writes the name and identity, and only then calls Super::PostLogin, which starts the player, so Doc B06's restore (P1 to P6) finds the identity already there. Both fail closed: a remote peer with no live admission is refused in every mode. ChangeName is overridden so that no client can rename itself through the engine's own name path (Doc B05 3.4: no editable name path).

```cpp
// The calls this framework needs in your GameMode (Doc B19). Names of the class and of getHandshake() are yours.
void AAwakenGameMode::PreLogin(const FString& options, const FString& address, const FUniqueNetIdRepl& uniqueId, FString& errorMessage){
    Super::PreLogin(options, address, uniqueId, errorMessage);
    if(!errorMessage.IsEmpty()){
        return;
    }
    // PreLogin only ever sees a REMOTE connection, so it needs a live admission in every mode. Offline play has no remote peers, which
    // means refusing here costs nothing, and a missing subsystem fails closed (Doc B05 3.2: no partial-access mode).
    USessionHandshakeSubsystem* handshake = getHandshake();
    const FString peerId = USessionHandshakeSubsystem::peerIdFromUniqueNetId(uniqueId);
    if(handshake == nullptr || !handshake->hasLiveAdmission(peerId)){
        errorMessage = T_Session_JoinFailReason_OwnershipUnverified.GetTag().ToString();
    }
}

void AAwakenGameMode::PostLogin(APlayerController* newPlayer){
    if(newPlayer == nullptr || newPlayer->PlayerState == nullptr){
        Super::PostLogin(newPlayer);
        return;
    }

    // The identity is written BEFORE Super::PostLogin. The engine's PostLogin starts the player (HandleStartingNewPlayer), and Doc B06's
    // restore must find the identity already on the PlayerState. The PlayerState exists since Login. *Verify* the order in 5.8.
    USessionHandshakeSubsystem* handshake = getHandshake();
    if(newPlayer->IsLocalController()){
        if(handshake != nullptr){
            handshake->applyLocalPlayer(newPlayer->PlayerState);   // the host's own player, or the offline player
        }
    }else{
        // A remote controller with no valid admission is never let in, in any mode.
        const FString peerId = USessionHandshakeSubsystem::peerIdFromUniqueNetId(newPlayer->PlayerState->GetUniqueId());
        FS_JoinValidationResult admitted;
        const bool admittedOk = handshake != nullptr
            && handshake->tryConsumeAdmission(peerId, admitted)
            && handshake->applyJoinResultToPlayerState(newPlayer->PlayerState, admitted);
        if(!admittedOk){
            // The admission ran out between PreLogin and here, or the write was refused (a different id on a reused PlayerState).
            if(handshake != nullptr){
                handshake->releasePeer(peerId);
            }
            GameSession->KickPlayer(newPlayer, FText::FromString(T_Session_JoinFailReason_OwnershipUnverified.GetTag().ToString()));
            return;
        }
    }

    Super::PostLogin(newPlayer);
    // From here Doc B06 runs P1 to P6. P1 is done: the identity is on the PlayerState. admitted.returningLookup was asked just now.
}

void AAwakenGameMode::ChangeName(AController* controller, const FString& newName, bool nameChange){
    if(nameChange){
        return;   // a player asked for a new name (SetName, ServerChangeName): refused (Doc B05 3.4). The handshake writes the name with SetPlayerName, which does not pass here
    }
    Super::ChangeName(controller, newName, nameChange);   // the engine's automatic first name still goes through; the handshake overwrites it
}
```

*Verify:* the engine's signatures for `PreLogin`, `PostLogin` and `KickPlayer` in 5.8, and what `FUniqueNetId::ToString()` gives for your online subsystem (read through `GetUniqueNetId()`: `FUniqueNetIdRepl::ToString()` itself fails to link in 5.8, see the first note of this guide). The host's own player never passes through `PreLogin` (it is created locally), which is why `PostLogin` sends a local controller to `applyLocalPlayer`.

**The other place for this door, and seamless travel.** If you want the engine's `PostLogin` to run completely, the same admission and identity code can live in `HandleStartingNewPlayer_Implementation` instead, written before `Super`, with the kick done there so a refused player never gets a pawn. The cost is that the engine also calls it after a **seamless travel**, when the admission is already used, so that version would kick every guest. Doc B20 3.2 has guests join a running world, so no seamless travel is planned. If Doc B06 ever travels with guests, the identity must be copied to the new PlayerState in its `CopyProperties`; the component's data does not copy by itself, whichever door you pick. Choose one door and test it with two clients (step 14, cases 16 to 20).

## Steps 11 to 14: providers, Blueprint, wiring and tests

### Step 11. The Steam and Epic providers

> **K11 done (2026-12-11): real player authentication.** The two providers below are no longer skeletons. Where the table and the header listing below differ from `Source`, **the code in Source is the reference**. What changed:
>
> - **One identity on both stores: the EOS Product User Id.** Every player is signed in to EOS Connect by OnlineSubsystemEOS, with Steam or Epic as the login platform. The verified Product User Id is the `peerId` of the connection, the `PlayerIdentity.primaryId` and the per-player Character save key. Steam and Epic players can share a session.
> - **Guest (`requestLocalAuthToken`).** The claim's token is `eos:<Connect ID token>` (`EOS_Connect_CopyIdToken`). A Steam guest adds `|steam:<hex ticket>` (`ISteamUser::GetAuthSessionTicket`, sent after `GetAuthSessionTicketResponse_t` or after `steamTicketWaitSeconds`). `storeAccountId` is the Steam id (decimal) or the Epic account id.
> - **Host (`verifyPeerOwnership`).** `EOS_Connect_VerifyIdToken`, then `FPlatformAuthRules::checkVerifiedToken`: the token is valid, was issued to `peerId`, has a Steam or Epic account behind it (a Device ID login is refused), the store is in `allowedGuestStores`, the claimed store and store id equal the ones in the token, and the client id and deployment match (`allowedEosClientIds`, `eosDeploymentId`). When the host runs on Steam and the guest is a Steam player, `USteamAuthProvider` also runs `BeginAuthSession` on the ticket for that Steam id, waits for `ValidateAuthTicketResponse_t` and requires `UserHasLicenseForApp`; `releasePeer` calls `EndAuthSession`. A host on the Epic store relies on the EOS token for Steam guests (EOS issued it only after Steam vouched for the account).
> - **Display names** come from EOS (`EOS_Connect_QueryProductUserIdMappings`, then `EOS_Connect_CopyProductUserInfo`) on both stores.
> - **New files:** `Public/SessionHandshakeFramework/PlatformAuthRules.h` and `Private/.../PlatformAuthRules.cpp` (the pure rules and the token format), `Private/SessionHandshakeFramework/EosConnectAuth.h/.cpp` (the EOS calls; they answer on the game thread), `Private/SessionHandshakeFramework/Tests/SessionHandshakePlatformAuthTest.cpp` (`Awaken.SessionHandshake.PlatformAuth.*`). `USteamAuthProvider` now derives from `UEosAuthProvider`. New settings: `allowedGuestStores`, `allowedEosClientIds`, `eosDeploymentId`, `requireSteamTicketOnSteamHost`, `steamTicketWaitSeconds`.
> - **Build.** `TheAwaken.uproject` enables `EOSShared` and `SteamShared`. `TheAwaken.Build.cs` adds `EOSSDK` and `EOSShared`, and on Win64 `SteamShared` and `Steamworks`, only when those plugins are enabled. It also defines `AWAKEN_WITH_EOS` and `AWAKEN_WITH_STEAMWORKS`. Without them, or with no EOS platform signed in, every check fails closed.
> - **The dev door is unchanged.** `Awaken.Handshake.DevAdmitAll` still works only with the Null provider (editor and development builds, default 0).
>
> **To ship, per store build (needs your portal ids, which are not in the repo):** enable `OnlineSubsystemEOS` and `SocketSubsystemEOS` (and `OnlineSubsystemSteam` for the Steam build). Set `DefaultPlatformService=EOS` (the Steam build adds `NativePlatformService=Steam`), along with the EOS artifact settings (product, sandbox, deployment, client id and secret). Steam login goes through EOS Connect (no EAS); the Epic build uses Epic Account Services. Set **Awaken > Session Handshake > Provider Class** to `SteamAuthProvider` or `EosAuthProvider`, and fill `allowedEosClientIds`.
>
> **Still open:** an Epic-store entitlement check (`EOS_Ecom` ownership token) needs a trusted server (review B05-02). B20's `UEosSessionTransport` (B20 Step 22) is still a skeleton, so a live two-PC co-op test needs it first.

Doc B05 1 and B05 3.5 leave the platform calls to whoever integrates the SDKs, and the two mechanisms differ (review B05-02, **PROPOSED**). So this step is a map, not finished code. The class shape is real and the skeleton files below compile and fail closed; every SDK call in the table is a name to look up in the SDK version you ship. *Verify* each one.

Add the platform modules to the `Build.cs` that holds these two files (the modules of the Steam and EOS plugins you actually enable, plus `OnlineSubsystem` and `OnlineSubsystemUtils`). Only the provider files include platform headers; nothing else in the framework does.

| Provider function | Steam (`USteamAuthProvider`) | Epic (`UEosAuthProvider`) |
| --- | --- | --- |
| `getLocalAccountId` | The EOS id of the local user, obtained by signing the Steam user in to EOS Connect with a Steam ticket (Doc B05 3.5: EOS for every player) | The EOS Connect id of the signed-in local user |
| `requestLocalAuthToken` | `ISteamUser::GetAuthSessionTicket`, wait for its response callback, send the ticket as hex text | The local user's Connect ID token (`EOS_Connect_CopyIdToken`), as text |
| `verifyPeerOwnership` | `ISteamUser::BeginAuthSession` with the ticket, wait for `ValidateAuthTicketResponse_t`, then `UserHasLicenseForApp`. Then map the Steam id to the EOS id with the EOS Connect external account mapping (`EOS_Connect_QueryExternalAccountMappings`, Steam type). `accountId` is the mapped EOS id | Verify the ID token on the host (`EOS_Connect_VerifyIdToken`). Ownership of the game on the Epic store needs an entitlement proof from the guest, for example `EOS_Ecom_QueryOwnershipToken`, verified on the host. This part is the open one in review B05-02. `accountId` is the verified Connect id |
| `queryDisplayName` | `ISteamFriends::RequestUserInformation`, then `GetFriendPersonaName` (a non-friend's name is not there until the information arrives) | `EOS_UserInfo_QueryUserInfo`, then `EOS_UserInfo_CopyUserInfo` (display name); the Connect id first maps to an Epic account id |
| `releasePeer` | `ISteamUser::EndAuthSession` for that Steam id. Skipping it leaks the auth session | Nothing to end for a verified token; clear any cached state |

**The claim, and why the ids must agree.** `BeginAuthSession` and the EOS external-account mapping both need to know whose ticket this is, so the guest's claim carries the store id it says it has (`FS_PeerAuthToken.storeAccountId`, filled by `submitPeerAuthToken`). The provider verifies the ticket for that store id and maps that store id to the Epic Online Services id. The subsystem then requires that this verified id equals `peerId`, the id the engine connection uses (`peerIdFromUniqueNetId`). Without that rule a guest could connect as one account while presenting a valid ticket for another, and a ban or a save would hit the wrong id.

The header shape (the Epic provider has the same overrides):

```cpp
// Public/SessionHandshakeFramework/SteamAuthProvider.h
#pragma once
#include "CoreMinimal.h"
#include "SessionHandshakeFramework/PlatformAuthProvider.h"
#include "SteamAuthProvider.generated.h"

UCLASS()
class AWAKEN_API USteamAuthProvider : public UPlatformAuthProvider{
    GENERATED_BODY()

public:
    virtual E_StoreKind getStoreKind() const override;
    virtual FString getLocalAccountId() const override;
    virtual void requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone) override;
    virtual void verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone) override;
    virtual void queryDisplayName(const FString& peerId, TFunction<void(const FString& displayName)> onDone) override;
    virtual void releasePeer(const FString& peerId) override;
};
```

**Skeleton files.** These are the files the project ships today. They compile without any platform module, and every function fails closed, so a build that sets one of them as `providerClass` refuses every join until the TODO lines are filled in. The Steam header is the one shown above, so the Steam source file comes next, then both Epic files.

```cpp
// Private/SessionHandshakeFramework/SteamAuthProvider.cpp
#include "SessionHandshakeFramework/SteamAuthProvider.h"

// SKELETON (guide step 11). Every function fails closed. Replace each TODO with the SDK calls listed in the step 11 table.
// Rules for every body: call back on the game thread, call back exactly once (or never), and return an id the provider verified itself.
// Add the Steam / EOS plugin modules to Build.cs only when you start filling these in.

E_StoreKind USteamAuthProvider::getStoreKind() const{
    return E_StoreKind::Steam;
}

FString USteamAuthProvider::getLocalAccountId() const{
    // TODO: the EOS id of the local user, from signing the Steam user in to EOS Connect with a Steam ticket (Doc B05 3.5).
    return FString();
}

void USteamAuthProvider::requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone){
    // TODO: ISteamUser::GetAuthSessionTicket, wait for its response callback, send the ticket as hex text.
    onDone(FString());
}

void USteamAuthProvider::verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone){
    // TODO: ISteamUser::BeginAuthSession with the ticket, wait for ValidateAuthTicketResponse_t, then UserHasLicenseForApp.
    // Then map the Steam id to the EOS id (EOS_Connect_QueryExternalAccountMappings, Steam type). accountId is the mapped EOS id.
    onDone(FS_OwnershipResult());   // verified is false: fails closed
}

void USteamAuthProvider::queryDisplayName(const FString& peerId, TFunction<void(const FString& displayName)> onDone){
    // TODO: ISteamFriends::RequestUserInformation, then GetFriendPersonaName.
    onDone(FString());
}

void USteamAuthProvider::releasePeer(const FString& peerId){
    // TODO: ISteamUser::EndAuthSession for that Steam id. Skipping it leaks the auth session.
}
```

```cpp
// Public/SessionHandshakeFramework/EosAuthProvider.h
#pragma once
#include "CoreMinimal.h"
#include "SessionHandshakeFramework/PlatformAuthProvider.h"
#include "EosAuthProvider.generated.h"

/** SKELETON. Every body in the .cpp fails closed until you fill in the EOS SDK calls (guide step 11). */
UCLASS()
class AWAKEN_API UEosAuthProvider : public UPlatformAuthProvider{
    GENERATED_BODY()

public:
    virtual E_StoreKind getStoreKind() const override;
    virtual FString getLocalAccountId() const override;
    virtual void requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone) override;
    virtual void verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone) override;
    virtual void queryDisplayName(const FString& peerId, TFunction<void(const FString& displayName)> onDone) override;
    virtual void releasePeer(const FString& peerId) override;
};
```

```cpp
// Private/SessionHandshakeFramework/EosAuthProvider.cpp
#include "SessionHandshakeFramework/EosAuthProvider.h"

// SKELETON (guide step 11). Every function fails closed. Replace each TODO with the SDK calls listed in the step 11 table.
// Rules for every body: call back on the game thread, call back exactly once (or never), and return an id the provider verified itself.
// The Epic ownership proof is still open in review B05-02: decide it before shipping on the Epic store.

E_StoreKind UEosAuthProvider::getStoreKind() const{
    return E_StoreKind::Epic;
}

FString UEosAuthProvider::getLocalAccountId() const{
    // TODO: the EOS Connect id of the signed-in local user.
    return FString();
}

void UEosAuthProvider::requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone){
    // TODO: the local user's Connect ID token (EOS_Connect_CopyIdToken), as text.
    onDone(FString());
}

void UEosAuthProvider::verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone){
    // TODO: EOS_Connect_VerifyIdToken on the host, plus an entitlement proof from the guest (for example EOS_Ecom_QueryOwnershipToken).
    // accountId is the verified Connect id.
    onDone(FS_OwnershipResult());   // verified is false: fails closed
}

void UEosAuthProvider::queryDisplayName(const FString& peerId, TFunction<void(const FString& displayName)> onDone){
    // TODO: map the Connect id to an Epic account id, then EOS_UserInfo_QueryUserInfo and EOS_UserInfo_CopyUserInfo.
    onDone(FString());
}

void UEosAuthProvider::releasePeer(const FString& peerId){
    // Nothing to end for a verified token; clear any cached state here.
}
```

Every body must follow the three rules of step 6: game thread, one answer or none, and an id the provider verified itself. Then set `providerClass` in **Awaken > Session Handshake**. A build that ships on both stores can pick the class per store build with a config override. That also fits Doc B05 3.5: each player is verified through the store they own the game on.

### Step 12. Blueprint exposure

- **Callable from Blueprint:** every `UFUNCTION` of the subsystem (modes, identity, `checkVersionCompatibility`, `requestJoinSession`, `receiveRemoteVerdict`, the registration calls) and the two component getters.
- **C++ only:** the three functions that take a `TFunction` (`requestLocalAuthToken`, `verifyPeerOwnership`, `getPlatformDisplayName`), the provider classes, and `peerIdFromUniqueNetId`. A Blueprint caller uses `requestJoinSession` and the delegate instead.
- **Listening:** widgets listen to the Gameplay Messages, not to the subsystem (Doc00 4.3). The join-failed screen of Doc B17 listens to `Session.PeerJoinRejected` with `FS_PeerJoinRejectedMessage` and shows the screen only where localToRejectedPeer is true: the host raises the same message with it false. It turns the tag leaf into a Doc R10 text key. The handshake stores no sentences, only tags (Doc R10 3.3). A Blueprint graph listens through the GameplayMessageRouter's async listen node. There is no delegate mirror (Doc02 section 11).
- **Implementing:** a Blueprint class can implement `BPI_JoinGateSource` and `BPI_CharacterLookupSource`, because both are `Blueprintable`.

### Step 13. Wiring: B20, B06 and Save

None of this is new code in the handshake. It is the order in which the other frameworks call it. B20's own agent owns the calls on its side.

| Who | When | Calls |
| --- | --- | --- |
| B06 or B17 | Player picks Play Offline | `setSessionMode(Offline, false)`. Nothing else runs (Doc B05 3.1) |
| Save subsystem | At its own startup, after declaring a dependency on the handshake subsystem | `registerCharacterLookup(this)`. Until it does, the lookup answer is `NotChecked` |
| B20 host | Create Server | `setSessionMode(P2PCoop, true)`, `refreshLocalIdentity()`, `registerJoinGate(bans)`. It listens to `Session.PeerJoinAccepted` and `Session.PeerJoinRejected` |
| B20 host | A guest's claim arrives and capacity and password pass. The claim carries the guest's `peerId` (its EOS id text), token, store, store id and build info | `submitPeerAuthToken(peerId, token, store, storeAccountId)`, then `requestJoinSession(peerId, buildInfo)` |
| B20 host | The verdict message arrives (the host copy has `localToRejectedPeer` false) | Send the verdict down B20's channel. Accepted: let the guest connect, and the GameMode door (step 10) takes over. Refused: the attempt has ended |
| B20 host | B20's own admission window ends, a player leaves, is removed or banned, or a connection closes | `releasePeer(peerId)` |
| B20 host | `Session.PlayerJoined` | Raise it only after `Session.PlayerIdentity.Replicated` for that PlayerState, or when `hasIdentity()` is already true |
| B20 guest | Before connecting | `checkVersionCompatibility(roomInfo)` for the courtesy check (Doc B20 3.3), `setSessionMode(P2PCoop, false)`, `refreshLocalIdentity()`, `requestLocalAuthToken(...)` |
| B20 guest | The verdict arrives | `receiveRemoteVerdict(verdict)`. A refusal raises `Session.PeerJoinRejected` locally with `localToRejectedPeer` true |
| B20 | A reconnect | The same sequence again: the door checks run again (Doc B20 3.8). Newest connection wins is B20's rule |
| B06 | Player restore P1 | `getLocalIdentity()` for single player; for co-op the identity is already on the PlayerState (step 10). P2 then asks Save |

The opening bag scene and the starting kit are not decided here. The handshake only reports `returningLookup`. B06, R13 and R17 decide from the Character file and the `OpeningSceneDone` flag (Doc B20 3.4 step 8, Doc R17 section 6).

**Where the handshake touches Save, and what the Doc02 rewrite changes**

| Contact | Handshake side (this guide) | Save guide v3 today | Expected after the Doc02 rewrite (confirm with the Save agent) |
| --- | --- | --- | --- |
| Save reads the identity | `UPlayerIdentityComponent::getIdentity()` gives the primary id and `linkedIds` | `ISavePlayerSubject::GetPlayerIdentity` and `GetLinkedPlayerIds`, implemented on the PlayerState | `IBPI_SavePlayerSubject::getPlayerIdentity` and `getLinkedPlayerIds`. The PlayerState forwards both to the component in two lines |
| Returning-player lookup | `UBPI_CharacterLookupSource`, registered with `registerCharacterLookup` | Not there. `ResolveCharacterSource` does the work internally (held state first, then the file, any linked id, WorldID rule) | Add a small implementer on the Save subsystem that calls that same function and returns `NewPlayer` or `ReturningPlayer`. Until then the answer is `NotChecked` and nothing breaks |
| Re-key a file under the platform id | Supplies `linkedIds` (the local id, only for the account it was linked to) | `PendingRekeys` in `BeginCharacterRestore` | Unchanged |
| New character | Not created here | `PreviewCharacterRestore` makes the CharacterID, `SetCharacterId` puts it on the PlayerState | Unchanged apart from names |
| Empty identity | An admitted player always has a non-empty `primaryId` | `TAG_Save_FailReason_NoIdentity` when it is empty | `T_Save_FailReason_NoIdentity`. It should now only ever fire for a bug |
| Tags | Declares `Session.JoinFailReason.*` and the two `Session.PeerJoin*` messages once | Declares `Save.*` only | No clash. `Session.*` stays here, `Save.*` stays in Save |

### Step 13b. The instigator id for Doc B21 (PROPOSED, NOT DONE)

> **Status: NOT DONE.** The code below is not in the project. Add it when Doc B21 is built and needs it. The tests and "Done" claims elsewhere in this guide do not cover it.

Doc B21 sends a cosmetic event with an instigator that is an `FGuid` (Doc02 19.3, B21-IG-11). An NPC uses its NPCId. A player has no GUID: the primary id is a platform account id, so B21 needs one deterministic GUID built from it, and a way back from the GUID to the PlayerState. Both are small queries on the subsystem and hold no state. They work on every machine, because `primaryId` replicates to every client (step 7). `characterId` is not a good source: it is a save key and does not exist until the Character restore has run.

Declare them in `USessionHandshakeSubsystem` (public, static):

```cpp
/** QUERY. A deterministic id for a player, built from the primary id. The same primary id gives the same FGuid on every machine. An invalid identity gives an invalid FGuid. PROPOSED (Doc B21, B21-IG-11). */
static FGuid makeInstigatorId(const FS_PlayerIdentity& identity);

/** QUERY. The PlayerState whose identity gives this instigator id, or null. Scans the PlayerArray, at most a handful of entries. PROPOSED (Doc B21, B21-IG-11). */
static APlayerState* findPlayerByInstigatorId(const UObject* worldContext, const FGuid& instigatorId);
```

```cpp
// Includes: "Misc/SecureHash.h", "Engine/Engine.h", "GameFramework/GameStateBase.h", "GameFramework/PlayerState.h", "PlayerIdentityComponent.h"
FGuid USessionHandshakeSubsystem::makeInstigatorId(const FS_PlayerIdentity& identity){
    if(!identity.isValid()){
        return FGuid();
    }
    const FString text = TEXT("Awaken.Instigator:") + identity.primaryId;
    FTCHARToUTF8 utf8(*text);
    FMD5 md5;
    md5.Update(reinterpret_cast<const uint8*>(utf8.Get()), utf8.Length());
    uint8 digest[16];
    md5.Final(digest);
    uint32 parts[4];
    FMemory::Memcpy(parts, digest, 16);
    return FGuid(parts[0], parts[1], parts[2], parts[3]);
}

APlayerState* USessionHandshakeSubsystem::findPlayerByInstigatorId(const UObject* worldContext, const FGuid& instigatorId){
    if(!instigatorId.IsValid()){
        return nullptr;
    }
    const UWorld* world = GEngine != nullptr ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    if(gameState == nullptr){
        return nullptr;
    }
    for(APlayerState* playerState : gameState->PlayerArray){
        const UPlayerIdentityComponent* component = playerState != nullptr ? playerState->FindComponentByClass<UPlayerIdentityComponent>() : nullptr;
        if(component != nullptr && makeInstigatorId(component->getIdentity()) == instigatorId){
            return playerState;
        }
    }
    return nullptr;
}
```

*Verify* when you compile: `FMD5`, `FTCHARToUTF8` and `GetWorldFromContextObject` against the 5.8 headers. Doc B21 calls `makeInstigatorId` on the host when it raises an event, and `findPlayerByInstigatorId` on each machine when a listener needs the instigator's actor (Doc B21 A.4). It never stores the result.

**Check:** the same identity gives the same `FGuid` twice and on a second machine; two different primary ids give different ones; an empty identity gives an invalid `FGuid`; on a client, `findPlayerByInstigatorId` returns the PlayerState of the host's player once `Session.PlayerIdentity.Replicated` has been raised for it. The first three are pure and can join the automated tests of step 14.

### Step 14. Tests

Three kinds of test. **Automated, pure:** identity matching and build info need no game instance. **Automated, pipeline:** the Null provider answers at once, so a whole join runs inside `requestJoinSession` and the results are read from the Gameplay Messages; these run in a game instance the test creates. **Manual, in PIE:** anything that needs a clock (timeouts), a real second machine (the door, replication, reconnect) or a Blueprint gate. Doc B22 3.3 already lists "a wrong build or content hash is refused" for Doc B20; the cases below cover B05's side of it.

| # | Case | Expect | How |
| --- | --- | --- | --- |
| 1 | Offline, `requestJoinSession` | Accepted message at once. `platformCallCount` stays 0 | Automated |
| 2 | `verifiesOwnership = false` | `OwnershipUnverified`; no admission; the host copy has `localToRejectedPeer` false | Automated |
| 3 | `accountIdOverride` differs from the peer id | `OwnershipUnverified` (the verified id must equal `peerId`) | Automated |
| 4 | Only the build number differs; only the hash differs; the hash is empty; both equal | `VersionMismatch` three times; then accepted | Automated |
| 5 | Take an admission twice | The second take is false. The identity is the verified id | Automated |
| 6 | `receiveRemoteVerdict` with a refusal; with an acceptance | One local `Session.PeerJoinRejected` with `localToRejectedPeer` true; none | Automated |
| 7 | Identity matching and build info | See the first test code | Automated |
| 8 | `neverAnswers = true` | `Timeout` after `ownershipTimeoutSeconds`; a late answer is ignored | PIE |
| 9 | Two requests for one peer while the first runs (`neverAnswers = true`) | One ownership call (`platformCallCount` rises once) | PIE |
| 10 | A Blueprint gate returns `Banned`, and the build info also mismatches | `Banned`. The version check never ran (order of Doc B20 3.4) | PIE |
| 11 | The host adds a content contribution the guest does not have | `VersionMismatch` (Doc B05 3.3) | PIE |
| 12 | Ownership passes, the name never answers | Accepted after `displayNameTimeoutSeconds`, with the placeholder name | PIE |
| 13 | Wait past `admissionLifetimeSeconds` after an acceptance | `hasLiveAdmission` is false, and the provider's `releasePeer` ran once at that moment, with no other join in between | PIE |
| 14 | Identity file: first run, second run, file deleted, file corrupted | A `local-` id; the same id; a new id; a `.corrupt` file kept and a new id | PIE on a project copy |
| 15 | First platform sign-in, then another account on the same machine | The local id is linked to the first account; the second account's `linkedIds` is empty | PIE |
| 16 | Two clients, listen server: client B joins after the handshake | Both machines raise `Session.PlayerIdentity.Replicated` for B's PlayerState with the same id; B's name is the platform name | Manual, 2 clients |
| 17 | Client B connects without running the handshake | Refused in `PreLogin` | Manual, 2 clients |
| 18 | The host started offline (`?listen`) and a client connects | Refused. No remote peer gets in when the mode is not co-op host | Manual, 2 clients |
| 19 | Client B runs `SetName Foo` in the console | The name does not change. The automatic first name still works | Manual, 2 clients |
| 20 | Client B disconnects and joins again with the same identity (reconnect, Doc B20 3.8) | Joins, with no kick. Identity and name are unchanged | Manual, 2 clients |
| 21 | A refused join with a Blueprint lookup that counts its calls | No Save call and nothing written. After an acceptance, one lookup at the door | PIE |
| 22 | Package a Shipping build with no `providerClass` | No Null provider; every join refused; one error in the log | Packaged build |
| 23 | A token over `maxAuthTokenLength`; a store id over `maxExternalIdLength` | The claim is ignored and the check ends in `OwnershipUnverified` | PIE with a provider that reads the claim |
| 24 | `releasePeer` by B20 while an admission is live | The admission is gone at once; `hasLiveAdmission` is false | PIE |
| 25 | The saved lookup answer changes between the verdict and the door | `tryConsumeAdmission` returns the new answer | PIE |
| 26 | `unregisterJoinGate`, then a join | The gate is not asked | PIE |
| 27 | A packaged build with no usable `BuildInfo.json` | One error in the log; every join refused | Packaged build |
| 28 | A packaged build after the step 8 script and staging | The file sits beside the game; two builds of the same release match; a build with one changed content file gives `VersionMismatch` | Packaged build |
| 29 | A peer id with spaces or capitals, for example `  PEER-AAAA ` | The same peer as `peer-aaaa` in `hasLiveAdmission` and `tryConsumeAdmission` | Automated |

```cpp
// Private/SessionHandshakeFramework/Tests/SessionHandshakeStructsTest.cpp
#include "Misc/AutomationTest.h"
#include "SessionHandshakeFramework/01Structs/S_SessionHandshakeFramework.h"

// *Verify* the flag names against 5.8: newer versions renamed the context flags.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionHandshakeIdentityTest, "Awaken.SessionHandshake.Identity", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionHandshakeIdentityTest::RunTest(const FString& parameters){
    FS_PlayerIdentity identity;
    identity.primaryId = TEXT("abc123");
    identity.linkedIds.Add(TEXT("local-0001"));

    TestTrue(TEXT("the primary id matches, without case"), identity.matchesId(TEXT("ABC123")));
    TestTrue(TEXT("a linked id matches"), identity.matchesId(TEXT("local-0001")));
    TestFalse(TEXT("another id does not match"), identity.matchesId(TEXT("someone-else")));
    TestFalse(TEXT("an empty id never matches"), identity.matchesId(FString()));

    TArray<FString> lookupIds;
    identity.getLookupIds(lookupIds);
    TestEqual(TEXT("primary first, then the linked id"), lookupIds.Num(), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionHandshakeBuildInfoTest, "Awaken.SessionHandshake.BuildInfo", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionHandshakeBuildInfoTest::RunTest(const FString& parameters){
    FS_PeerBuildInfo info;
    TestFalse(TEXT("empty build info is incomplete"), info.isComplete());
    info.buildNumber = 12;
    TestFalse(TEXT("a missing hash is incomplete"), info.isComplete());
    info.contentHash = TEXT("abc");
    TestTrue(TEXT("both fields make it complete"), info.isComplete());
    return true;
}
```

The pipeline tests (cases 1 to 6, and the peer id check of case 29). The fixture builds a game instance with the Null provider and records what the two messages carry. *Verify* that `InitializeStandalone` creates the subsystems in 5.8; if it does not, create the game instance the way your other framework tests do.

```cpp
// Private/SessionHandshakeFramework/Tests/SessionHandshakePipelineTest.cpp
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "UObject/StrongObjectPtr.h"
#include "SessionHandshakeFramework/NullPlatformAuthProvider.h"
#include "SessionHandshakeFramework/SessionHandshakeSubsystem.h"
#include "SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.h"

namespace{

    /** A game instance with the handshake subsystem and the Null provider. The Null provider answers at once. */
    struct FS_PipelineFixture{
        TStrongObjectPtr<UGameInstance> gameInstance;
        USessionHandshakeSubsystem* handshake = nullptr;
        UNullPlatformAuthProvider* provider = nullptr;
        bool accepted = false;
        int32 rejectedCount = 0;
        FGameplayTag rejection;
        bool rejectionWasLocal = false;
        FGameplayMessageListenerHandle acceptedHandle;
        FGameplayMessageListenerHandle rejectedHandle;

        bool create(){
            gameInstance.Reset(NewObject<UGameInstance>(GEngine));
            gameInstance->InitializeStandalone();
            handshake = gameInstance->GetSubsystem<USessionHandshakeSubsystem>();
            UGameplayMessageSubsystem* messages = gameInstance->GetSubsystem<UGameplayMessageSubsystem>();
            if(handshake == nullptr || messages == nullptr){
                return false;
            }
            provider = Cast<UNullPlatformAuthProvider>(handshake->getProvider());
            handshake->setSessionMode(E_SessionMode::P2PCoop, true);

            TFunction<void(FGameplayTag, const FS_PeerJoinAcceptedMessage&)> onAccepted = [this](FGameplayTag channel, const FS_PeerJoinAcceptedMessage& message){
                accepted = true;
            };
            acceptedHandle = messages->RegisterListener<FS_PeerJoinAcceptedMessage>(T_Session_PeerJoinAccepted, MoveTemp(onAccepted));

            TFunction<void(FGameplayTag, const FS_PeerJoinRejectedMessage&)> onRejected = [this](FGameplayTag channel, const FS_PeerJoinRejectedMessage& message){
                rejectedCount++;
                rejection = message.failReasonTag;
                rejectionWasLocal = message.localToRejectedPeer;
            };
            rejectedHandle = messages->RegisterListener<FS_PeerJoinRejectedMessage>(T_Session_PeerJoinRejected, MoveTemp(onRejected));
            return provider != nullptr;
        }

        void join(const FString& peerId, const FS_PeerBuildInfo& build){
            accepted = false;
            rejectedCount = 0;
            rejection = FGameplayTag();
            handshake->requestJoinSession(peerId, build);
        }
    };

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionHandshakePipelineTest, "Awaken.SessionHandshake.Pipeline", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionHandshakePipelineTest::RunTest(const FString& parameters){
    FS_PipelineFixture fixture;
    if(!TestTrue(TEXT("the fixture is created"), fixture.create())){
        return false;
    }
    const FS_PeerBuildInfo goodBuild = fixture.handshake->getLocalBuildInfo();

    // 5. A matching peer passes, and its admission is single use.
    const FString peerId = TEXT("peer-aaaa");
    fixture.join(peerId, goodBuild);
    TestTrue(TEXT("a matching peer is accepted"), fixture.accepted);
    TestTrue(TEXT("it has a live admission"), fixture.handshake->hasLiveAdmission(peerId));
    TestTrue(TEXT("peer ids are trimmed and case-blind"), fixture.handshake->hasLiveAdmission(TEXT("  PEER-AAAA ")));
    FS_JoinValidationResult admitted;
    TestTrue(TEXT("the admission can be taken once"), fixture.handshake->tryConsumeAdmission(peerId, admitted));
    TestFalse(TEXT("and not twice"), fixture.handshake->tryConsumeAdmission(peerId, admitted));
    TestEqual(TEXT("the identity is the verified id"), admitted.identity.primaryId, peerId);

    // 2. Ownership refused.
    fixture.provider->verifiesOwnership = false;
    fixture.join(TEXT("peer-bbbb"), goodBuild);
    TestTrue(TEXT("ownership refused"), fixture.rejection == T_Session_JoinFailReason_OwnershipUnverified.GetTag());
    TestFalse(TEXT("no admission after a refusal"), fixture.handshake->hasLiveAdmission(TEXT("peer-bbbb")));
    TestFalse(TEXT("the host copy is not local to the rejected peer"), fixture.rejectionWasLocal);
    fixture.provider->verifiesOwnership = true;

    // 3. The verified id must equal the peer id.
    fixture.provider->accountIdOverride = TEXT("someone-else");
    fixture.join(TEXT("peer-cccc"), goodBuild);
    TestTrue(TEXT("a different verified id is refused"), fixture.rejection == T_Session_JoinFailReason_OwnershipUnverified.GetTag());
    fixture.provider->accountIdOverride = FString();

    // 4. Build number AND content hash.
    FS_PeerBuildInfo otherBuildNumber = goodBuild;
    otherBuildNumber.buildNumber += 1;
    fixture.join(TEXT("peer-dddd"), otherBuildNumber);
    TestTrue(TEXT("a different build number is refused"), fixture.rejection == T_Session_JoinFailReason_VersionMismatch.GetTag());

    FS_PeerBuildInfo otherHash = goodBuild;
    otherHash.contentHash += TEXT("-x");
    fixture.join(TEXT("peer-eeee"), otherHash);
    TestTrue(TEXT("a different content hash is refused"), fixture.rejection == T_Session_JoinFailReason_VersionMismatch.GetTag());

    FS_PeerBuildInfo noHash = goodBuild;
    noHash.contentHash = FString();
    fixture.join(TEXT("peer-ffff"), noHash);
    TestTrue(TEXT("an empty content hash is refused"), fixture.rejection == T_Session_JoinFailReason_VersionMismatch.GetTag());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionHandshakeModesTest, "Awaken.SessionHandshake.Modes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionHandshakeModesTest::RunTest(const FString& parameters){
    FS_PipelineFixture fixture;
    if(!TestTrue(TEXT("the fixture is created"), fixture.create())){
        return false;
    }

    // 1. Offline runs no check and makes no platform call.
    fixture.handshake->setSessionMode(E_SessionMode::Offline, false);
    fixture.provider->platformCallCount = 0;
    fixture.join(TEXT("peer-aaaa"), FS_PeerBuildInfo());
    TestTrue(TEXT("offline: accepted at once"), fixture.accepted);
    TestEqual(TEXT("offline: no platform call"), fixture.provider->platformCallCount, 0);

    // 6. A guest raises the rejection locally; an acceptance raises nothing on the guest.
    fixture.handshake->setSessionMode(E_SessionMode::P2PCoop, false);
    FS_JoinValidationResult refusal;
    refusal.peerId = TEXT("me");
    refusal.allowed = false;
    refusal.failReasonTag = T_Session_JoinFailReason_Banned.GetTag();
    fixture.rejectedCount = 0;
    fixture.handshake->receiveRemoteVerdict(refusal);
    TestEqual(TEXT("one local rejection"), fixture.rejectedCount, 1);
    TestTrue(TEXT("it is local to the rejected peer"), fixture.rejectionWasLocal);

    FS_JoinValidationResult acceptance;
    acceptance.allowed = true;
    fixture.rejectedCount = 0;
    fixture.handshake->receiveRemoteVerdict(acceptance);
    TestEqual(TEXT("an acceptance raises no rejection"), fixture.rejectedCount, 0);
    return true;
}
```

**Cases 16 to 20 by hand.** Run the editor with 2 players, net mode *Play As Listen Server*, `UNullPlatformAuthProvider` as the provider (the settings default in the editor). For 16, 19 and 20 call `submitPeerAuthToken` and `requestJoinSession` for client B from a test button or console command **before** B connects, using the id the engine gives B (`peerIdFromUniqueNetId`); for 17 and 18 do not. Read the results in the log category `LogAwakenHandshake` and with `Session.PlayerIdentity.Replicated` and `Session.PeerJoinRejected` listeners that print a line.

## Open items and what to log in the Index

Doc00 2.6 and 7.3 say a proposed default must be logged. These are the places where this guide chose or where the spec is open.

1. **The channel before admission (PROPOSED).** The handshake gives three seams and B20 carries the claim and the verdict. If B20's agent decides to use the engine connection itself as that channel, `PreLogin` cannot wait for an async answer. Then the host has to hold the connection in a pending state. Decide this with B20 before either side is built. **What the specs say:** B05 section 9 says these checks use the platform SDK's out-of-band session/auth API, not the project's own RPCs, and run before the peer is admitted. B20 3.4 lists "Connect" (a connection through the relay) at step 3, before capacity, password and the door checks, and B20 3.3 says the exact transport is an implementation choice (review M-05). Both can be true if "Connect" is the platform relay and not the engine connection. **Recommendation:** carry the claim and the verdict over B20's own channel, before the engine connection opens; the guest opens the engine connection only after an accepted verdict, and `PreLogin` then only checks `hasLiveAdmission`, which answers at once. Whatever B20 chooses, write it in the Index, because this guide's code assumes it.
2. **The ownership mechanism per store (PROPOSED, review B05-02) and the content hash (review B05-03).** Steam is clear. The Epic ownership proof is not. The hash here covers source content, not the cooked manifest, and it is self-reported, so it stops accidents and not a modified client. Nothing describes how mods load, so `addContentHashContribution` is only a hook.
3. **Where the local identity file lives (open in B05 3.5).** The default is `Saved/SaveGames/AwakenIdentity/`, next to the slot root `Saved/SaveGames/Awaken` of the Save framework. It must survive as long as the save slots do: a player who played only offline has the local id only in this file, so if the saves are copied or synced to a new PC and this file is not, that player is a new player there. **Recommendation:** keep this folder beside the slot root and treat the two as one unit in whatever backup or sync you adopt. Do not put it inside the slot root: the Save framework lists every subfolder of its slot root as a slot, so it would appear as a slot called Identity. No spec mentions cloud saves, so this is not decided yet. It is a settings change (`identityFolder`), not a code change. Decide it together with the slot folder of Doc B06.
4. **Fields added to the specs:** `peerId`, `identity` and `returningLookup` on `S_JoinValidationResult`; `localToRejectedPeer` on the rejected-message payload (Doc B05 6 and 8).
5. **A new field in the identity file:** `localIdLinkedTo`, so a second account on one PC never finds the first account's character.
6. **A new PROPOSED message, `Session.PlayerIdentity.Replicated`** (Doc02 19.2: local on every machine, raised from replicated state). Add it to Doc B05 8, the Index and the Tag Registry. Doc B20 should raise `Session.PlayerJoined` from it.
7. **Tag Registry owner column.** It lists B20 as owner of `SessionFull`, `WrongPassword`, `Banned` and `NotFriend` (Index A89). This guide declares all seven leaves once, in B05's file. **What the specs say:** the Registry's intro says a tag is listed under every doc that mentions it and the first code is only "normally" the owner, so the A89 refresh rows reflect a text scan of B20. B20's own tag section says "SessionFull, WrongPassword, Banned and NotFriend are added to the tags of Doc B05", so by its own text B20 does not declare them. **Recommendation:** change the Registry rows for those four tags to B05, so a reader of the Registry does not declare them again in B20's code; if both declare them, the game fails at startup.
8. **The definition of `peerId`** (the EOS id text, step 8) must be used by B20's claim, and B20's claim must carry the store id. `peerIdFromUniqueNetId` is the one place to adapt to your online subsystem (*Verify*); it reads the id through `GetUniqueNetId()`, see step 10.
9. **The placeholder name** when the platform name cannot be read (B05 3.4 is silent).
10. **The host's own name and the offline name.** B05 only names joiners. `applyLocalPlayer` sets the host's name in co-op through the same provider call; offline keeps the engine default. Say if single player should show the cached platform name.
11. **CharacterID ownership.** B19 3.2 lists R13 and B05. This guide leaves creation and storage with Save and the PlayerState, as the Save guide v3 does.
12. **Identity is visible to every client** (B20 6 sends it in `Session.PlayerJoined`). The Epic id is not a secret, but this is a privacy-visible choice. Confirm it.
13. **The admission lifetime.** B20's 30 s window starts at the password step. The handshake's admission starts after the verdict, so the guest can hold a seat for up to about 28 s (up to 10 s ownership, up to 3 s name, then 15 s). The two windows are different clocks and are not meant to be equal. B20 should call `releasePeer` when its own window ends; the handshake's timer ends the platform session when the admission runs out.
14. **`ChangeName` in the GameMode.** Doc B19 must keep the override of step 10, or a client can rename itself. Doc B19 does not mention `PreLogin`, `PostLogin` or `ChangeName` at all (its GameMode row says "join approval" only), so add a line to B19 that the GameMode keeps the three overrides of step 10.
15. **`DedicatedServer`** exists as a mode and takes the same code path (Doc B05 3.1). It is untested.
16. **The instigator id (PROPOSED, step 13b).** `makeInstigatorId` and `findPlayerByInstigatorId` are added for Doc B21, whose instigator is an `FGuid`. Add them to Doc B05 4.1 and log them in the Index. Doc02 19.2 should say that a player's instigator id is built from the PlayerIdentity.
17. **Who raises `GameFlow.WorldRestored` on a guest, and who opens `Loading.Gate.WorldStateReceived` (decision for you).** Doc B16 3.3 names Doc B05 as the opener of that gate, but this guide never raises it, and Doc B20 3.4 step 7 lists B16 as the owner of the step. Doc B21 needs the local message `GameFlow.WorldRestored` on a guest at that point (proposed owner: B20 join step 7). Nobody yet says who sends the world state on a join. Nothing in this guide changes until that is decided.

**Known limits, from the specs and not fixed here.** A reinstall that loses the local file gives a new identity and a new character (Doc B05 3.5). A person on both stores has two identities and two characters unless the accounts are linked, and linking is not proposed. In peer-to-peer play the host is trusted, and this check is the only protection against a modified client; nothing protects against a modified host (Doc02 19.6).

## Still to do

What is finished: the code compiles and links in UE 5.8, the four automated tests pass (cases 1 to 7), the settings page and the ten native tags show in the editor.

**Wiring that waits for other frameworks (step 13)**

- [ ] **Doc B19, PlayerState:** add `UPlayerIdentityComponent`; make `getPlayerIdentity` and `getLinkedPlayerIds` of `IBPI_SavePlayerSubject` return `getIdentity().primaryId` and `.linkedIds`.
- [ ] **Doc B19, GameMode:** the three overrides of step 10 (`PreLogin`, `PostLogin`, `ChangeName`), and a line in B19 that says so.
- [ ] **Doc B20:** call `setSessionMode`, `submitPeerAuthToken`, `requestJoinSession`, `releasePeer` and `receiveRemoteVerdict`; listen to `Session.PeerJoinAccepted` and `Session.PeerJoinRejected`; raise `Session.PlayerJoined` from `Session.PlayerIdentity.Replicated`.
- [ ] **Save (Doc R13):** implement `BPI_CharacterLookupSource` and call `registerCharacterLookup`. Until then the returning-player answer is `NotChecked`.
- [ ] **Doc B06:** use `getLocalIdentity` for single player and the PlayerState identity in co-op.
- [ ] **Doc B21 (step 13b):** add `makeInstigatorId` and `findPlayerByInstigatorId` to `USessionHandshakeSubsystem`, with the three pure checks. Not built; waits for B21.

**Decisions to settle (see Open items)**

- [ ] **#7** Registry rows of the four tags changed to B05.
- [ ] **#1** The channel before admission, decided with B20.
- [ ] **#3** Identity folder kept beside the slot root, and what backup or sync covers both.
- [ ] **#4 to #6** Fields and the new message logged in B05 6 and 8, the Index and the Tag Registry as PROPOSED.

**Platform work**

- [ ] Fill in `SteamAuthProvider` and `EosAuthProvider` (step 11), decide the Epic ownership proof (review B05-02), then set **Provider Class** in **Awaken > Session Handshake**. A Shipping build with no provider refuses every co-op join.

**Before the first packaged build**

- [ ] Run `Tools/MakeBuildInfo.py <ProjectDir> <BuildNumber>`; it writes `Content/Awaken/BuildInfo/BuildInfo.json`. Do not commit that file.
- [ ] Add the staging line `+DirectoriesToAlwaysStageAsNonUFS=(Path="Awaken/BuildInfo")` under `[/Script/UnrealEd.ProjectPackagingSettings]` in `Config/DefaultGame.ini`.
- [ ] Check that `BuildInfo.json` sits next to the packaged game and that the log does not say "No usable build info file".

**Tests still to run (step 14, cases 8 to 28)**

- [ ] Timeouts, replication, the identity file, join gates, and the GameMode door, in PIE with two players and in a packaged build.

## Files To Create

Full paths in the layout of Doc02 20.3. The same tree is used under `Public/` and `Private/`.

```text
Public/SessionHandshakeFramework/
  00Enums/E_SessionHandshakeFramework.h
  01Structs/S_SessionHandshakeFramework.h
  02Tags/T_SessionHandshakeFramework.h
  03Interfaces/BPI_JoinGateSource.h
  03Interfaces/BPI_CharacterLookupSource.h
  AwakenHandshakeSettings.h
  PlatformAuthProvider.h
  NullPlatformAuthProvider.h
  SteamAuthProvider.h
  EosAuthProvider.h
  PlayerIdentityComponent.h
  SessionHandshakeSubsystem.h
Private/SessionHandshakeFramework/
  02Tags/T_SessionHandshakeFramework.cpp
  AwakenHandshakeSettings.cpp
  PlatformAuthProvider.cpp
  NullPlatformAuthProvider.cpp
  SteamAuthProvider.cpp
  EosAuthProvider.cpp
  PlayerIdentityComponent.cpp
  SessionHandshakeSubsystem.cpp
  Tests/SessionHandshakeStructsTest.cpp
  Tests/SessionHandshakePipelineTest.cpp
Tools/MakeBuildInfo.py            (project root, outside Source/)
Config/DefaultGame.ini            (the staging line of step 8, part 2)
Content/Awaken/BuildInfo/BuildInfo.json   (written by the script before packaging; do not commit it)
```

## Doc02 section 20 check (20.7)

- No PascalCase variable or function declared by this guide, no `b` prefix on any boolean (`allowed`, `verified`, `waitingForName`, `hostingAuthority`), and no `in` or `out` prefix on a parameter (20.1). `outIds`, `outCache` and `outResult` were renamed `ids`, `cache` and `admitted` after review.
- Enums `E_`, structs `FS_` (also the two plain structs of the `.cpp` files), interfaces `UBPI_` and `IBPI_`, tag variables `T_`. Enum values are PascalCase and tag strings are unchanged. There are no delegates (Doc02 §11), so there is no `FD_` type and no `04Delegates` file.
- Files To Create shows the `00Enums` to `03Interfaces` layout with one file per category, and no category needs a second file.
- Every block follows 20.4: `){` on the same line, `}` alone on its line (`};` for a struct, class or lambda statement), `}else{` joined, braces always present, 4-space indent. The two calls that wrap over two lines hold no braces. Turn format-on-save off for these files (20.6).
- Names Unreal defines, used exactly as defined (20.5): `Initialize`, `Deinitialize`, `GetLifetimeReplicatedProps`, `OutLifetimeProps` (the `DOREPLIFETIME` macros need exactly this parameter name, so it keeps its capital and prefix), `DOREPLIFETIME_CONDITION`, `PrimaryComponentTick.bCanEverTick`, `SetIsReplicatedByDefault`, `HasAuthority`, `SetPlayerName`, `PreLogin`, `PostLogin`, `ChangeName`, `GameSession`, `KickPlayer`, `PlayerState`, `CategoryName`, `SectionName`, the `Execute_` wrappers of interface functions, `RunTest` and the `Test...` calls of the automation framework, and the `FTSTicker`, `FTickerDelegate` and `FDelegateHandle` types. `OnRep_primaryId` follows the `OnRep_` plus camelCase form.
- Additions to Doc02's samples are named at the top of this guide: `Blueprintable` and `MinimalAPI` on `UINTERFACE`, and the module API macro on classes. The Python script sits outside `Source/` and is not C++, so section 20 does not apply to it.

# The Awaken: Implementation Guide, Session & Lobby (Doc B20)

Unreal Engine 5.8 · written against Framework\_v13 (B20, B05, B06, B16, B17, B19, R13, Doc02) and the TheAwaken source in your zip · **the code in this guide is not compiled**. *Verify* marks every engine or SDK call I could not check against a 5.8 header.

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `USessionSubsystem::abandonGuestJoin` | Fails the JoinSession cover (`T_Session_EndReason_ConnectionLost`) when it is up and not already failed. | SIM-LOAD-002 |
| Step 13 `runLeave`, Step 10 return, new `USessionHeldLifeBook` | Before the leave's cleanups, B20 captures the life state (`UCheckpointSubsystem::captureHeldLifeState`). When Save stores the held character, the book keeps that life state for the same hold (`awayHoldSeconds`, real time). The book is B02's `IBPI_AwayDeathResolver`: the kept Downed pawn's outcome (bled out, or revived by a teammate) is stored next to it. After B06's player restore succeeds (P6), `AAwakenGameMode::beginPlayerRestore` calls `USessionSubsystem::applyHeldLifeState`: a stored outcome goes to `resolveReturnedPlayer` (bled out: the bag drops at the death spot and the respawn runs; revived: `DownedRevivePercent`), otherwise a non-Healthy state goes to `restoreHeldLifeState` (still Downed with the same absolute bleed-out end, still Restrained, the respawn under way). The entry is dropped when the hold ends (expiry, remove, ban, Start Again, a leave without a hold), but kept on a `RestoreFailed` leave, where Save keeps its held character too. The life state still replicates to everyone (`UPlayerLifeComponent`, unchanged). | K34 |
| `USessionHeldLifeBook::endHold`, pending deaths, `FS_SessionSaveRecord::pendingDeaths` | K34 gap closed (decision 2026-12-11). When a hold ends with no return (expiry, or an Away player removed or banned) after the kept pawn bled out, the death is kept as a pending death. It is saved in the Session record (a bleed-out still inside its hold is saved too) and restored at restore step 2b. On the player's next return, `applyOnReturn` hands it to `resolveReturnedPlayer`: the bag is detached from the inventory they came back with, at the death spot, once. A revive while away leaves nothing. Start Again clears the pending deaths. `detachHeldBag` stays `false` on purpose: a bag made at the bleed-out would exist twice once the hold runs out (the previous Character file still holds it). | K34 |
| `exportHandoverCopy`, `importHandoverCopy`, `FSaveSlotStore::writeHandoverExport` / `installHandoverSet` / `makeUniqueSlotName` | K7 done: the B20 3.10 handover copy is built. Every file of the copy is restamped with the new WorldID (conflict 6 settled). See the note at the end of Step 18.1. | K7 |
| Step 22: `UEosSessionTransport`, new `FSessionWire`, `USessionSubsystem::createTransport` / `refreshTransportChoice` / `joinByPlatformInvite` | Step 22 built (code; the live check needs two PCs). EOS lobby per server, B20's own P2P socket for claim, verdict, start and room-ended reason, friend set from Epic and Steam friends. The transport is chosen at run time: EOS when its platform runs and a player is signed in to EOS Connect, otherwise Null with a warning (chosen again while Idle). Locked lobbies are advertised and filtered by the friend set instead of `JOINVIAPRESENCE` (Steam friends have no EOS presence). JSON on the wire instead of `FMemoryWriter`. See the status note at the start of Step 22. | Step 22 |
| `EosSessionTransport.cpp` | Its two helpers are renamed `transportRunOnGameThread` and `transportUtf8OrEmpty`: `EosConnectAuth.cpp` has helpers of the same names and a unity build put both files in one unit. | build fix |
| Step 20b: `UEosSessionTransport::getOnlineFriends`, `pickFriendStatus` (new) | Built (2026-12-20). The friend fetch now remembers, for each Product User Id, the Epic account and/or SteamID it was found through. The list reads them at call time: a Steam friend from Steam (persona state, name, game played; another app id = InAnotherGame), an Epic friend from EOS presence (queried once per friend per login; another product id than our own presence's = InAnotherGame) with the EOS display name (`EOS_Connect_QueryProductUserIdMappings` / `CopyProductUserInfo`). Offline, or not known yet: not listed. Online first, then by name. Each call asks for a newer list (rate-limited). The live list needs two real accounts (Step 22 live checklist); the rule is tested in `ServerFriends`. | Step 20b |

---
> **AMENDED Dec 2026 for the field tablet (Doc B17 v5, Steps 10.10 to 10.19).** Changes to this guide, all PROPOSED until the designer confirms:
> 1. **Start Again is removed from the UI** (designer: "it is unneeded"). Step 19 is **DORMANT**: do not build it now. R13's existing `USaveSubsystem::startAgain()` stays as it is.
> 2. **`ServerInGame` is replaced by Server Friends** (`W_ServerFriends`, host only: Players with Kick and Ban, Invite, Banned with Unban), a pane of the tablet's Settings page, not a screen of its own. The Server Friends table row in Step 20 changes, and the host-only pause entry moves into the tablet.
> 3. **New Step 20b:** `resetInviteLink()` (answers open question 4 of this guide: the designer wants a Reset Link button), `getInvitableFriends()` and `inviteFriend()`. The transport already has `sendInvite`; what is new is a friend list (`getOnlineFriends`) and the two wrappers.
> 4. **Exit entry in single player (D-112, OPEN).** Spec 3.12 gives single player an exit entry that returns to the Main Menu with a label from data. The tablet preview hid that entry. This guide keeps 3.12 as written until the designer answers.
> 5. **Pause rule is unchanged in meaning:** single player pauses only while the Settings page of the tablet is open; co-op never pauses (Step 20, edit 1).

> **AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** The code is ahead of this guide in four places. What changed in this guide, and nothing else:
> 1. **Host handover is built (Step 18, decision K7).** The names in the code: `E_HandoverPhase`, `FS_HandoverRun` (host side) and `FS_HandoverReceive` (target side), the host calls `requestHostHandover`, `cancelHandover` and `respondToHandover`, the relay-side handlers are `handleHandoverRequested`, `handleHandoverResponse`, `handleHandoverReady`, `handleHandoverAck`, `handleHandoverDone` (host) and `handleHandoverOffer`, `handleHandoverChunk` (target), the timers are `onHandoverConfirmTimeout` and `onHandoverWatch`, and the new host's main menu reads `getPendingHandover` and `clearPendingHandover` (row 10). Step 18's rules and the settings (`handoverConfirmSeconds`, `handoverCopySeconds`, `handoverChunkBytes`) are unchanged; read Appendix X for the exact members.
> 2. **A held life is kept by `USessionHeldLifeBook` (K34, CD16).** B20 owns one and registers it as B02's `IBPI_AwayDeathResolver` (`storeAwayOutcome`, `detachHeldBag`). At a leave `noteLeave` stores the life state that `UCheckpointSubsystem::captureHeldLifeState` captured (B02 CP9.6); while the player is away the kept Downed pawn reports its outcome (bled out or revived); on the return, after Game Flow restored the player, `applyOnReturn` applies the outcome or the held state. Entries expire after the hold time (`awayHoldSeconds`, real time). Appendix X has the file.
> 3. **The wire is `SessionWire`.** Packets, the verdict, the claim, the room-ended message and the room attributes are split and joined by `FSessionWire` and `FSessionWireAssembler` (a magic number, a message id, a packet index; `maxPacketBytes`, `maxMessageBytes`, `maxPendingSenders`). `chooseTransport` picks EOS or the Null transport (`E_SessionTransportPick`).
> 4. **Friends and links.** `joinByPlatformInvite`, the pending invite link (`pendingLinkRoom`, `pendingLinkSecret`, `linkRoomId`, ticked by `onPendingLinkTick`), `notifyPlayerIdentityReplicated`, the friends list on the transport (`getOnlineFriends`, refreshed every `friendListRefreshSeconds`) and the Null transport's `addDevFriend` for tests (`Awaken.Session.DevFriend`, `Awaken.Session.DevAddress`).
> 5. **New settings in `UAwakenSessionSettings`:** `transportClass`, `eosBucketId`, `friendListRefreshSeconds`. `UEosSessionTransport` is the Step 22 transport (`isEosReady`, `getState`, `checkCommandLineLink`).
> 6. **Not changed:** the states, the door, the ban list and password, the leave pipeline, chat, Start Again (dormant), the tags.
> 7. New tests: `SessionServerFriendsTest`, `SessionHandoverTest`, `SessionWireTest`, `SessionTransportTest`. I did not verify the EOS transport against the real service.

## 0. Read this first

B20 is the framework that opens, finds, joins, leaves and ends a co-op game. In your zip its module, `SessionLobbyFramework`, is six empty files. Everything around it is built and already waits for it: the code has five `TODO_B20` markers and five "stands in until Doc B20" comments. This guide fills the module and retires those stand-ins.

- **Style.** Every code block follows Doc02 section 20: camelCase, no `b` prefix on booleans, `E_`, `FS_`, `FD_`, `T_` type names, `){` on the same line, a closing brace alone on its line, `}else{` joined, braces always. Names Unreal forces (`PreLogin`, `GetLifetimeReplicatedProps`, `_Implementation`, `ClientWasKicked_Implementation`) are used as defined (Doc02 20.5).
- **Markers.** **PROPOSED** means I made the choice because the spec leaves it open (Doc00 2.6). A change to a designer-approved rule is marked SPEC CHANGE instead and needs sign-off (G5). Section 2 lists all of them so you can approve or change them.
- **Every step ends with a Check.** Do not start the next step until the Check passes.
- **Rule of the module.** Validate first, change state last, refuse with a tag, never a bare false (Doc02 section 6).

## 1. Where the project stands

| Piece | State in your code | What B20 does with it |
| --- | --- | --- |
| SessionLobbyFramework | 6 files, all 0 bytes | Fill them (Step 1 to 9) |
| Handshake (B05) | Built. Pipeline, `registerJoinGate`, `registerCharacterLookup`, `releasePeer`, `hasLiveAdmission`, `tryConsumeAdmission`. The tags `SessionFull`, `WrongPassword`, `Banned`, `NotFriend` are already defined there | Call it. Do not define those four tags again |
| AwakenGameMode | `PreLogin`, `PostLogin`, `Logout` with a dev door and three Logout stand-ins | Add capacity, ban, roster; replace the stand-ins (Step 10, 13) |
| Game Flow (B06) | `OpenLevel` with no `listen`; `returnToMainMenu` host-only; restore step `2b` is an empty row; five `TODO_B20` | Four small edits (Step 8, 11, 12, 16) and a canReturnToMainMenu query (Step 16) |
| Save (R13) | `storeHeldCharacter`, `discardHeldCharacter`, `startAgain`, lookup by identity, `awayHoldSeconds = 900`. No handover export. storeHeldCharacter returns void, so B20 cannot tell whether a hold exists (Step 13) | Use them; one extension for handover (Step 18) |
| Loading (B16) | `JoinSession` rule with six gates. Nobody opens `WorldStateReceived`. `PawnReady` and `CharacterRestored` open only for the local controller, so a guest never opens them | B20 opens them on the guest (Step 12) |
| UI (B17) | Screen tags exist: `JoinAndHost`, `ServerLobby`, `ServerInGame`, `Reconnecting`, `HandoverConfirm`, `StartAgainConfirm`, `SavesPendingPrompt`, `ChatEntry`. Chat and name tracking are not wired. Pause uses `NM_Standalone`. **Dec 2026 (B17 v5):** `ServerInGame` and `StartAgainConfirm` are no longer used; the host tools are the Server Friends pane of the tablet's Settings page | Supply logic and messages (Step 20, 20b) |
| Leave cleanups | `UBFL_Carry`, `UBFL_Inventory`, `UBFL_Crafting::handlePlayerLeft`, `UInteractionComponent::onPlayerLeft`, `UTimeSubsystem::cancelSleepWait`, `UCinematicSubsystem::handlePlayerLeft` all exist | One listener on `Session.PlayerLeft` calls them (Step 13) |
| Checkpoint and Respawn (B02) | Stubs (`DownedComponent` is 214 bytes) | Hooks only; the Downed rules are marked (Step 13) |
| Platform | Steam and Epic providers are fail-closed skeletons. `Build.cs` has no online module | Null transport first, EOS last (Step 6, 22) |

## 2. Decisions this guide makes (all PROPOSED)

| # | Decision | Why |
| --- | --- | --- |
| G1 | The password hash and invite secret are not in the settings struct that guests receive. `FS_SessionSettings` (shared) and `FS_SessionSecrets` (host only) are two structs | B20 3.3: the password never travels. The spec lists the hash inside `S_SessionSettings` and also says settings are copied to guests at join |
| G2 | The invitation link carries a random secret, not just the room id | A room id is public for an Open server. Without a secret, any guest could claim "I came by link" and skip the password |
| G3 | The ban list and password live in `USessionSubsystem`. A World-scope participant on the GameState (key `Session`) saves and restores them | Same pattern as Difficulty. Restore step 2b |
| G4 | One leave pipeline runs once per leaving connection, at the first of: the host's own kick, `PawnLeavingGame`, `Logout`. It broadcasts `Session.PlayerLeft` (cleanups), captures the held state, then decides the pawn. The grace period only controls how long a frozen pawn stays | The cleanups and the capture both need the pawn: Carry and the Position participant find it through `PlayerState->GetPawn()`, and the engine detaches or destroys it on the way out. The PlayerState still exists until after `Logout` |
| G5 | **SPEC CHANGE, needs designer sign-off.** B20 3.8 (S1-F08, designer-approved) says the newest connection gets the existing pawn and no hold is created. This guide instead runs "hold, then restore": the old connection is dropped through the normal leave, its state is held, and the new connection restores from it | Inventory, meters and equipment live on the PlayerState (B19 3.2). The engine destroys it with the old controller, and `AGameModeBase` has no inactive-PlayerState reuse. A pawn handed over alone would have no state. The alternative that keeps the spec as written is to keep the old PlayerState alive and hand both over, which is real extra work |
| G6 | B20 opens `Loading.Gate.WorldStateReceived` and raises `GameFlow.WorldRestored` on the guest. A new client call tells the guest its restore finished, so B20 opens `PawnReady` and `CharacterRestored` | B20 3.4 step 7 and B06 leave "who sends the world state" unsettled |
| G7 | Each GameState carrier (Time, Weather, Difficulty) answers `hasInitialState()` through a small interface, backed by an explicit server-set "initialized" flag that replicates, not by "my first `OnRep_` fired" | A replicated value that equals its default is never sent, so no `OnRep_` fires. A Normal-difficulty world sends nothing for Difficulty and the guest's gate would wait out its 90 s timeout |
| G8 | A removal, a ban and a host quit all reach the guest as the kick text (`ClientWasKicked`), which the code already uses | A closed connection alone cannot say why. One path for every server-started end |
| G9 | New tags: `Session.JoinFailReason.NotAccepting`, and a `Session.FailReason.*` family | A join before `ReadyForGameplay` needs a reason (B20 3.2) |
| G10 | The away hold has one source: `UAwakenSaveSettings::awayHoldSeconds`. B20 adds no second 15-minute value | Doc02 19.8, one value in data |
| G11 | Handover files travel as chunked reliable calls on the existing connection, with an MD5 per file | The spec says "receives a copy" and names no transport |
| G12 | `endSession` validates everything before it tears anything down. It is refused with B06's `Busy` while the world loads, a lobby host never calls Game Flow, and "Leave anyway" is one use | Game Flow refuses unless it is `InGame`. The old order lost the room and then failed |
| G13 | New `E_LeaveCause::RestoreFailed`. A guest whose restore fails is a leave with no hold, and its guest shows the join-failed screen, not a session end. `storeHeldCharacter` returns whether it stored, and the slot is `Away` only when it did | The kick at `AwakenGameMode.cpp` line 247 was a fifth `TODO_B20`, and an `Away` row with no held state would make the roster and the "kept until" message untrue |
| G14 | One admission lifetime, B05's `admissionLifetimeSeconds`, raised above B16's 90 s JoinSession timeout. B20 keeps no window of its own | The engine's join message comes after the level load. With 15 s a slow load is refused as `OwnershipUnverified` after it was accepted, and a second 30 s window only disagreed with it |
| G15 | Wrong passwords are counted per source. After `maxWrongPasswords` the source is ignored for `passwordLockoutSeconds`. `createServer` can clear a saved password | B20 3.5 limits concurrent admissions, not guesses, so a short password could be brute-forced. The spec has no way to remove a saved password |
| G16 | The verdict goes to the connection that claimed (`sourceKey`), never to the id it claimed. Where the transport can vouch for the remote id (EOS), a claim for another id is dropped. The guest ignores a verdict it did not wait for | Anyone could claim a joining player's id and make that player's session reset |

## 3. Conflicts and gaps found in the documents

These are not mine to settle. Each one is handled in the guide in the way shown.

1. **WorldToMenu.** B20 3.8, 3.9 and 3.12 still say "WorldToMenu cover". B16 removed that reason (2026-11-20). B06 `returnToMainMenu` still asks for it. *Guide:* no cover on exit; delete that line in B06 (Step 16).
2. **Tag owner.** The registry says B20 owns the four `JoinFailReason` tags; the code defines them in the handshake files. *Guide:* leave them where they are.
3. **`Session.Removed`** is in B20 section 6 but is missing from the Tag Registry list. Add it.
4. **The claim channel.** B05 says B20 carries the guest's claim and the host's verdict ("step 13") and never says how. *Guide:* the transport of Step 6.
5. **The store account id.** `FS_PeerAuthToken` needs the Steam id the guest holds. `UPlatformAuthProvider` has no accessor. *Guide:* add `getLocalStoreAccountId()` (Step 12).
6. **Handover WorldID.** *Settled by Doc R13 3.10 ("every file in it is stamped with it"): carried files are restamped (K7, 2026-12-11).*
7. **Locked servers.** "Friends on Steam or Epic" means two friend lists mapped to EOS ids. *Guide:* the transport caches the set (Step 6, 22).
8. **Pause rule.** `LocalUIManager::updatePause` tests `NM_Standalone`. *Guide:* replace with `isCoopSession()` (Step 20).
9. **Tag Registry.** It still lists `Loading.Reason.WorldToMenu` and `BootToMenu`, and does not list `Session.PlayerIdentity.Replicated`. *Guide:* update the registry; nothing changes in code.
10. **G5 against S1-F08.** B20 3.8 says the newest connection gets the existing pawn and no hold is created. *Guide:* deviates, recorded as a SPEC CHANGE (G5) and question 3.
11. **Join timing.** B05's admission lasts 15 s and B16's JoinSession cover allows 90 s. *Guide:* G14, one value above 90 s.

## 4. Build order

| Phase | Steps | What you can test without a platform |
| --- | --- | --- |
| A, pure logic | 1 to 5 | Automation tests only |
| B, host logic | 6 to 9 | Two subsystems in one process over the Null transport |
| C, engine doors | 10 to 12 | PIE listen server with two clients |
| D, leaving | 13 to 17 | Drop, remove, ban, reconnect, host quit, chat |
| E, big features | 18, (19 dormant) | Handover. Start Again is dropped from the UI (Dec 2026); Step 19 is kept as reference only |
| F, UI and tools | 20, 21 | Screens and dev commands |
| G, platform | 22 | Two real PCs, Steam and Epic |

---

## Step 1. Create the files

The layout is Doc02 20.3. Fill the four empty files that exist and add the rest.

```text
Public/SessionLobbyFramework/
    00Enums/E_SessionLobbyFramework.h            (exists, empty)
    01Structs/S_SessionLobbyFramework.h          (exists, empty)
    02Tags/T_SessionLobbyFramework.h             (exists, empty)
    03Interfaces/BPI_WorldStateCarrier.h         (new)
    04Delegates/D_SessionLobbyFramework.h        (new)
    SessionSubsystem.h                           (exists, empty)
    AwakenSessionSettings.h  SessionRules.h  SessionTransport.h
    NullSessionTransport.h   EosSessionTransport.h
    SessionSaveParticipant.h SessionRelayComponent.h  AwakenGameInstance.h
Private/SessionLobbyFramework/
    02Tags/T_SessionLobbyFramework.cpp           (exists, empty)
    SessionSubsystem.cpp                         (exists, empty)
    one .cpp for each new header above
    Tests/SessionRulesTest.cpp  Tests/SessionDoorTest.cpp
```

Log category (Doc B22 3.9): `DECLARE_LOG_CATEGORY_EXTERN(LogAwakenSession, Log, All);` in `SessionSubsystem.h`, `DEFINE_LOG_CATEGORY(LogAwakenSession);` in `SessionSubsystem.cpp`.

**Check:** the project still compiles with the empty new files and the existing tests still pass.

## Step 2. Enums and structs

`00Enums/E_SessionLobbyFramework.h`:

```cpp
#pragma once
#include "CoreMinimal.h"
#include "E_SessionLobbyFramework.generated.h"

/** B20 3.2. Small and closed (Doc02 3). */
UENUM(BlueprintType)
enum class E_SessionVisibility : uint8{
    Open,
    Locked,
    Hidden
};

UENUM(BlueprintType)
enum class E_SessionPhase : uint8{
    Idle,
    Lobby,      // host: room open, world not started. Guest: connecting
    Starting,   // host: the world is loading
    Running,    // host: ReadyForGameplay has fired. Guest: in the world
    Ending
};

UENUM(BlueprintType)
enum class E_SessionRole : uint8{
    None,
    Host,
    Guest
};

UENUM(BlueprintType)
enum class E_JoinRoute : uint8{
    List,
    Link
};

UENUM(BlueprintType)
enum class E_LeaveCause : uint8{
    LeftByChoice,
    ConnectionLost,
    Removed,
    RestoreFailed,   // the host admitted the connection and its character could not be restored (Step 13)
    Banned
};

/** Host side, one per identity. Admitting and Connected and Dropped hold a seat. Away holds none (B20 3.5). */
UENUM(BlueprintType)
enum class E_SlotState : uint8{
    Admitting,
    Connected,
    Dropped,
    Away
};
```

`01Structs/S_SessionLobbyFramework.h`:

```cpp
#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "GameFramework/PlayerState.h"
#include "SessionHandshakeFramework/01Structs/S_SessionHandshakeFramework.h"
#include "SessionLobbyFramework/00Enums/E_SessionLobbyFramework.h"
#include "S_SessionLobbyFramework.generated.h"   // always the last include

/** The answer of every B20 command. Same shape as FS_GameFlowResult. */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool success = false;
    UPROPERTY(BlueprintReadOnly) FGameplayTag failReasonTag;

    static FS_SessionResult ok(){
        FS_SessionResult result;
        result.success = true;
        return result;
    }
    static FS_SessionResult fail(const FGameplayTag& reason){
        FS_SessionResult result;
        result.failReasonTag = reason;
        return result;
    }
};

/** G1. What a guest may know. Copied to the guest once, in the join verdict, and never replicated again (B20 5). */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionSettings{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) int32 maxPlayers = 8;   // data, never a constant in code (B20 3.5)
    UPROPERTY(BlueprintReadWrite) E_SessionVisibility visibility = E_SessionVisibility::Hidden;   // the screen chooses; Hidden is the safe default
    UPROPERTY(BlueprintReadWrite) bool hasPassword = false;
    UPROPERTY(BlueprintReadWrite) int32 buildNumber = 0;
    UPROPERTY(BlueprintReadWrite) FString contentHash;
    UPROPERTY(BlueprintReadWrite) FString hostIdentityId;
    UPROPERTY(BlueprintReadWrite) FString hostDisplayName;
};

/** G1. Host only. Never sent, never replicated, never logged. */
USTRUCT()
struct THEAWAKEN_API FS_SessionSecrets{
    GENERATED_BODY()

    UPROPERTY() int32 hashVersion = 1;
    UPROPERTY() FString passwordSalt;
    UPROPERTY() FString passwordHash;   // empty = no password
    UPROPERTY() FString inviteSecret;   // new for every session (G2)
};

/** The World-save record, key Session (G3). Doc R13 3.9: kept only when someone next saves. */
USTRUCT()
struct THEAWAKEN_API FS_SessionSaveRecord{
    GENERATED_BODY()

    UPROPERTY() int32 hashVersion = 1;
    UPROPERTY() FString passwordSalt;
    UPROPERTY() FString passwordHash;
    UPROPERTY() TArray<FString> bannedIds;   // PlayerIdentity.primaryId values, trimmed lower case
};

/** Host side, runtime only, never saved (B20 4). */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_PlayerSlot{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FString identityId;
    UPROPERTY(BlueprintReadOnly) FString displayName;
    UPROPERTY(BlueprintReadOnly) E_SlotState state = E_SlotState::Admitting;
    UPROPERTY() double stateUntilRealTime = 0.0;   // end of the admission window, the grace period or the away hold
    UPROPERTY() FString sourceKey;                // the connection source of the door (B20 3.5)
    TWeakObjectPtr<APlayerState> playerState;
};

/** One entry of the server list and the data of the room (B20 3.3). No save data, never the password. */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_RoomInfo{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) FString roomId;
    UPROPERTY(BlueprintReadWrite) FString hostDisplayName;
    UPROPERTY(BlueprintReadWrite) int32 playerCount = 0;
    UPROPERTY(BlueprintReadWrite) int32 maxPlayers = 8;
    UPROPERTY(BlueprintReadWrite) int32 buildNumber = 0;
    UPROPERTY(BlueprintReadWrite) FString contentHash;
    UPROPERTY(BlueprintReadWrite) E_SessionVisibility visibility = E_SessionVisibility::Hidden;
    UPROPERTY(BlueprintReadWrite) bool hasPassword = false;
};

/** What the guest sends to the host before any engine connection (B05 "claim"). */
USTRUCT()
struct THEAWAKEN_API FS_JoinClaim{
    GENERATED_BODY()

    UPROPERTY() FString peerId;
    UPROPERTY() FString authToken;
    UPROPERTY() E_StoreKind store = E_StoreKind::None;
    UPROPERTY() FString storeAccountId;
    UPROPERTY() FS_PeerBuildInfo buildInfo;
    UPROPERTY() E_JoinRoute route = E_JoinRoute::List;
    UPROPERTY() FString inviteSecret;
    UPROPERTY() FString password;
};

/** The host's answer. allowed true means: connect now to connectAddress. */
USTRUCT()
struct THEAWAKEN_API FS_JoinVerdictPacket{
    GENERATED_BODY()

    UPROPERTY() FString peerId;
    UPROPERTY() bool allowed = false;
    UPROPERTY() FGameplayTag failReasonTag;
    UPROPERTY() FString connectAddress;
    UPROPERTY() FS_SessionSettings settings;   // sent once (B20 5)
    UPROPERTY() FString keptUntilText;         // set with SessionFull for an away player: when the character is kept until (B20 3.5)
};

// ---- Message payloads (B20 6). Each channel has its own struct (B06 decision D10). ----
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionOpenedMessage{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FS_SessionSettings settings;
};

/** Session.PlayerJoined and Session.PlayerLeft. playerState is valid on the host for PlayerLeft; reason is host side only. */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionPlayerMessage{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString identityId;
    UPROPERTY(BlueprintReadOnly) FString displayName;
    UPROPERTY(BlueprintReadOnly) E_LeaveCause cause = E_LeaveCause::LeftByChoice;
    UPROPERTY(BlueprintReadOnly) FGameplayTag reasonTag;
    TWeakObjectPtr<APlayerState> playerState;   // not for Blueprint: the host-side cleanups need it (PROPOSED addition to B20 6)
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionEndedMessage{   // Session.Ended and Session.Removed
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FGameplayTag reasonTag;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionReconnectMessage{   // Session.Reconnecting and Session.ReconnectFailed
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 attempt = 0;
    UPROPERTY(BlueprintReadOnly) int32 maxAttempts = 0;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionHandoverMessage{   // Session.HandoverRequested
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString fromIdentityId;
    UPROPERTY(BlueprintReadOnly) FString fromDisplayName;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionChatMessage{   // Session.Chat.Message
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString senderName;
    UPROPERTY(BlueprintReadOnly) FString text;
};
```

**Check:** compile. In the editor, `FS_SessionSettings` shows as `S_SessionSettings` with no password field.

## Step 3. Tags

Only tags that do not exist yet. The four `JoinFailReason` tags are already defined in the handshake files (conflict 2).

`02Tags/T_SessionLobbyFramework.h`:

```cpp
#pragma once
#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Messages (B20 6)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_Opened);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_PlayerJoined);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_PlayerLeft);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_Ended);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_Removed);   // missing from the Tag Registry list: add it
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_Reconnecting);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_ReconnectFailed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_HandoverRequested);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_Chat_Message);

// End reasons (B20 3.9)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_EndReason_HostQuit);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_EndReason_ConnectionLost);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_EndReason_Removed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_EndReason_Banned);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_EndReason_HostHandover);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_EndReason_PlatformError);

// G9, PROPOSED
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_JoinFailReason_NotAccepting);   // the world is not ready for joins yet
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_FailReason_Offline);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_FailReason_NotHost);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_FailReason_WrongPhase);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_FailReason_UnknownPlayer);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_FailReason_SavesPending);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_FailReason_NoPlatformAccount);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_FailReason_PlatformError);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_FailReason_HandoverBusy);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_FailReason_HandoverNoRoom);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Session_FailReason_HandoverFailed);
```

`T_SessionLobbyFramework.cpp` defines each with `UE_DEFINE_GAMEPLAY_TAG(T_Session_Opened, "Session.Opened");` and so on. The string is the variable with `_` turned into `.`, for example `T_Session_EndReason_HostQuit` is `"Session.EndReason.HostQuit"`.

**Check:** open the tag picker: `Session.EndReason.*` and `Session.FailReason.*` appear. No duplicate-tag error (it appears if you also redefined a handshake tag).

## Step 4. Settings (data, not code)

`AwakenSessionSettings.h` follows `UAwakenHandshakeSettings`. All numbers are PROPOSED starting values and are tuning data (Doc00 2.7). The 15-minute hold is not here (G10).

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AwakenSessionSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Session and Lobby"))
class THEAWAKEN_API UAwakenSessionSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UAwakenSessionSettings();

    UPROPERTY(Config, EditAnywhere, Category = "Door", meta = (ClampMin = "2")) int32 maxPlayers = 8;
    /** B20 3.5: a guest counts against the limit from the password step. For how long is B05's admissionLifetimeSeconds (G14): this class holds no second value. */
    UPROPERTY(Config, EditAnywhere, Category = "Door", meta = (ClampMin = "1")) int32 maxWrongPasswords = 5;   // G15: wrong guesses from one source before it is ignored
    UPROPERTY(Config, EditAnywhere, Category = "Door", meta = (ClampMin = "1", Units = "s")) float passwordLockoutSeconds = 60.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Door", meta = (ClampMin = "1")) int32 maxAttemptsPerSource = 2;
    /** Guest side: how long to wait for the host's verdict. */
    UPROPERTY(Config, EditAnywhere, Category = "Door", meta = (ClampMin = "5", Units = "s")) float verdictTimeoutSeconds = 20.0f;

    /** B20 3.6: a flicker must not remove a pawn. The pawn stays, frozen, this long. */
    UPROPERTY(Config, EditAnywhere, Category = "Leaving", meta = (ClampMin = "0", Units = "s")) float dropGraceSeconds = 10.0f;

    UPROPERTY(Config, EditAnywhere, Category = "Reconnect", meta = (ClampMin = "1")) int32 reconnectTries = 3;
    UPROPERTY(Config, EditAnywhere, Category = "Reconnect", meta = (ClampMin = "1", Units = "s")) float reconnectWaitSeconds = 4.0f;

    UPROPERTY(Config, EditAnywhere, Category = "Handover", meta = (ClampMin = "5", Units = "s")) float handoverConfirmSeconds = 60.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Handover", meta = (ClampMin = "10", Units = "s")) float handoverCopySeconds = 300.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Handover", meta = (ClampMin = "4096", Units = "B")) int32 handoverChunkBytes = 32768;

    UPROPERTY(Config, EditAnywhere, Category = "Chat", meta = (ClampMin = "1")) int32 chatMaxLength = 200;
    UPROPERTY(Config, EditAnywhere, Category = "Chat", meta = (ClampMin = "0.1", Units = "s")) float chatMinIntervalSeconds = 0.5f;
    UPROPERTY(Config, EditAnywhere, Category = "Chat", meta = (ClampMin = "1")) int32 chatBurst = 4;

    UPROPERTY(Config, EditAnywhere, Category = "Room", meta = (ClampMin = "2", Units = "s")) float roomListRefreshSeconds = 5.0f;

    /** Data check (Doc02 19.8). Returns false and says why. Run it in the automation test of Step 5 and at startup in non-shipping builds. */
    bool isValid(FString& problem) const;

    static const UAwakenSessionSettings* get();
};
```

The constructor sets `CategoryName = TEXT("Awaken"); SectionName = TEXT("Session");` and `get()` returns `GetDefault<UAwakenSessionSettings>()`. `isValid` fails when `dropGraceSeconds` is not shorter than `UAwakenSaveSettings::get()->awayHoldSeconds`, when `reconnectTries < 1`, or when `chatBurst < 1`.

**Admission lifetime (G14).** The seat a guest holds while it joins and B05's admission are the same thing, so there is one value: `UAwakenHandshakeSettings::admissionLifetimeSeconds`. The engine's join message comes only after the guest has loaded the level (*Verify*), so the value has to cover a slow load. It is 15 s today and B16's JoinSession cover allows 90 s. Raise it to something above that, for example 100 s, and make `isValid` fail when it is not larger than B16's timeout. Without this, a guest with a long load is refused as `OwnershipUnverified` after it was accepted.

**Check:** Project Settings > Awaken > Session shows the values.

## Step 5. Pure rules, with tests

Everything that needs no engine state goes in one static class, so it can be tested alone: password hash, invite link, chat clean-up, display label, seat count.

`SessionRules.h`:

```cpp
#pragma once
#include "CoreMinimal.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"

class THEAWAKEN_API FSessionRules{
public:
    static FString makeSalt();
    static FString makeInviteSecret();
    /** hashVersion 1 is SHA-1 of salt|password, repeated 2000 times. Never change version 1: add version 2 (SHA-256, Verify that
     *  FSHA256Signature exists in Misc/SecureHash.h) and keep reading 1. */
    static FString hashPassword(int32 hashVersion, const FString& salt, const FString& password);
    static bool verifyPassword(const FS_SessionSecrets& secrets, const FString& attempt);
    /** False when either side is empty. Compares every character, so the time does not tell where they differ. */
    static bool secretsMatch(const FString& expected, const FString& offered);

    /** G2. awaken://join/ROOMID/SECRET. Both parts: letters, digits, minus, underscore, at most 128 characters. */
    static FString buildInviteLink(const FString& roomId, const FString& secret);
    static bool parseInviteLink(const FString& link, FString& roomId, FString& secret);

    /** B20 3.13. Tabs and line breaks become spaces, other control characters go, the ends are trimmed. False when empty or longer than maxLength. */
    static bool sanitizeChat(const FString& raw, int32 maxLength, FString& clean);

    /** B20 3.7: two players with the same name get a short identity suffix. */
    static FString makeDisplayLabel(const FString& name, const FString& identityId, bool isDuplicate);

    static bool hasFreeSeat(int32 seatsInUse, int32 maxPlayers);

    /** B20 3.6. Does a leaver's pawn stay in the world? A pure function: the cause, whether a held state now exists, whether the player is Downed. */
    static bool shouldKeepPawn(E_LeaveCause cause, bool holdStored, bool isDowned);
};
```

`SessionRules.cpp`:

```cpp
#include "SessionLobbyFramework/SessionRules.h"
#include "Misc/Guid.h"
#include "Misc/SecureHash.h"

namespace{
    bool isToken(const FString& text){
        if(text.IsEmpty() || text.Len() > 128){
            return false;
        }
        for(int32 index = 0; index < text.Len(); index++){
            const TCHAR letter = text[index];
            if(!FChar::IsAlnum(letter) && letter != TEXT('-') && letter != TEXT('_')){
                return false;
            }
        }
        return true;
    }
}

FString FSessionRules::makeSalt(){
    return FGuid::NewGuid().ToString(EGuidFormats::Digits);
}

FString FSessionRules::makeInviteSecret(){
    // Two GUIDs: 244 random bits on a platform whose CreateGuid is random (Windows). Verify on the platforms you ship.
    return FGuid::NewGuid().ToString(EGuidFormats::Digits) + FGuid::NewGuid().ToString(EGuidFormats::Digits);
}

FString FSessionRules::hashPassword(int32 hashVersion, const FString& salt, const FString& password){
    if(hashVersion != 1){
        return FString();
    }
    FTCHARToUTF8 converter(*(salt + TEXT("|") + password));
    uint8 digest[20];
    FSHA1::HashBuffer(converter.Get(), converter.Length(), digest);
    for(int32 round = 0; round < 2000; round++){
        uint8 next[20];
        FSHA1::HashBuffer(digest, 20, next);
        FMemory::Memcpy(digest, next, 20);
    }
    return BytesToHex(digest, 20);
}

bool FSessionRules::verifyPassword(const FS_SessionSecrets& secrets, const FString& attempt){
    if(secrets.passwordHash.IsEmpty()){
        return true;   // no password set
    }
    return secretsMatch(secrets.passwordHash, hashPassword(secrets.hashVersion, secrets.passwordSalt, attempt));
}

bool FSessionRules::secretsMatch(const FString& expected, const FString& offered){
    if(expected.IsEmpty() || expected.Len() != offered.Len()){
        return false;
    }
    int32 difference = 0;
    for(int32 index = 0; index < expected.Len(); index++){
        difference |= static_cast<int32>(expected[index]) ^ static_cast<int32>(offered[index]);
    }
    return difference == 0;
}

FString FSessionRules::buildInviteLink(const FString& roomId, const FString& secret){
    return TEXT("awaken://join/") + roomId + TEXT("/") + secret;
}

bool FSessionRules::parseInviteLink(const FString& link, FString& roomId, FString& secret){
    const FString prefix = TEXT("awaken://join/");
    FString rest = link.TrimStartAndEnd();
    if(!rest.StartsWith(prefix, ESearchCase::IgnoreCase)){
        return false;
    }
    rest = rest.Mid(prefix.Len());
    FString roomPart;
    FString secretPart;
    if(!rest.Split(TEXT("/"), &roomPart, &secretPart)){
        return false;
    }
    if(!isToken(roomPart) || !isToken(secretPart)){
        return false;
    }
    roomId = roomPart;
    secret = secretPart;
    return true;
}

bool FSessionRules::sanitizeChat(const FString& raw, int32 maxLength, FString& clean){
    clean.Reset();
    for(int32 index = 0; index < raw.Len(); index++){
        const TCHAR letter = raw[index];
        if(letter == 9 || letter == 10 || letter == 13){
            clean.AppendChar(TEXT(' '));
        }else if(letter >= 32 && letter != 127){
            clean.AppendChar(letter);
        }
    }
    clean.TrimStartAndEndInline();
    return !clean.IsEmpty() && clean.Len() <= maxLength;   // too long is refused, not cut (B20 3.13: the host checks the length)
}

FString FSessionRules::makeDisplayLabel(const FString& name, const FString& identityId, bool isDuplicate){
    return isDuplicate ? name + TEXT(" #") + identityId.Right(4) : name;
}

bool FSessionRules::hasFreeSeat(int32 seatsInUse, int32 maxPlayers){
    return seatsInUse < maxPlayers;
}

bool FSessionRules::shouldKeepPawn(E_LeaveCause cause, bool holdStored, bool isDowned){
    if(!holdStored){
        return false;   // nothing will come back to claim it
    }
    if(cause == E_LeaveCause::ConnectionLost){
        return true;
    }
    return cause == E_LeaveCause::LeftByChoice && isDowned;
}
```

`Tests/SessionRulesTest.cpp` (same style as `SessionHandshakePipelineTest`):

```cpp
#include "Misc/AutomationTest.h"
#include "SessionLobbyFramework/SessionRules.h"
#include "SessionLobbyFramework/AwakenSessionSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionRulesTest, "Awaken.SessionLobby.Rules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionRulesTest::RunTest(const FString& parameters){
    FS_SessionSecrets secrets;
    secrets.passwordSalt = FSessionRules::makeSalt();
    secrets.passwordHash = FSessionRules::hashPassword(secrets.hashVersion, secrets.passwordSalt, TEXT("blue fox"));
    TestTrue(TEXT("the right password passes"), FSessionRules::verifyPassword(secrets, TEXT("blue fox")));
    TestFalse(TEXT("a wrong password fails"), FSessionRules::verifyPassword(secrets, TEXT("blue fo")));
    TestFalse(TEXT("the hash is not the password"), secrets.passwordHash.Contains(TEXT("blue")));
    FS_SessionSecrets none;
    TestTrue(TEXT("no password means everyone passes"), FSessionRules::verifyPassword(none, TEXT("anything")));

    TestFalse(TEXT("an empty secret never matches"), FSessionRules::secretsMatch(FString(), FString()));
    TestTrue(TEXT("equal secrets match"), FSessionRules::secretsMatch(TEXT("abc"), TEXT("abc")));

    FString roomId;
    FString secret;
    const FString link = FSessionRules::buildInviteLink(TEXT("room-1"), TEXT("s_3"));
    TestTrue(TEXT("a built link parses"), FSessionRules::parseInviteLink(link, roomId, secret) && roomId == TEXT("room-1") && secret == TEXT("s_3"));
    TestFalse(TEXT("a link with no secret is refused"), FSessionRules::parseInviteLink(TEXT("awaken://join/room-1"), roomId, secret));
    TestFalse(TEXT("a link with a bad character is refused"), FSessionRules::parseInviteLink(TEXT("awaken://join/ro om/s"), roomId, secret));
    TestFalse(TEXT("another scheme is refused"), FSessionRules::parseInviteLink(TEXT("http://join/a/b"), roomId, secret));

    FString clean;
    TestTrue(TEXT("chat is trimmed"), FSessionRules::sanitizeChat(TEXT("  hi there "), 20, clean) && clean == TEXT("hi there"));
    TestFalse(TEXT("empty chat is refused"), FSessionRules::sanitizeChat(TEXT("   "), 20, clean));
    TestFalse(TEXT("too long chat is refused"), FSessionRules::sanitizeChat(TEXT("abcdef"), 5, clean));

    TestEqual(TEXT("a duplicate name gets a suffix"), FSessionRules::makeDisplayLabel(TEXT("Sam"), TEXT("abcdef12"), true), FString(TEXT("Sam #ef12")));
    TestEqual(TEXT("a unique name stays"), FSessionRules::makeDisplayLabel(TEXT("Sam"), TEXT("abcdef12"), false), FString(TEXT("Sam")));
    TestTrue(TEXT("seat 8 of 8 is full"), !FSessionRules::hasFreeSeat(8, 8) && FSessionRules::hasFreeSeat(7, 8));

    TestFalse(TEXT("a removed player's pawn goes, even Downed"), FSessionRules::shouldKeepPawn(E_LeaveCause::Removed, true, true));
    TestFalse(TEXT("a banned player's pawn goes"), FSessionRules::shouldKeepPawn(E_LeaveCause::Banned, true, false));
    TestFalse(TEXT("a failed restore leaves no pawn"), FSessionRules::shouldKeepPawn(E_LeaveCause::RestoreFailed, false, false));
    TestFalse(TEXT("no hold, no kept pawn"), FSessionRules::shouldKeepPawn(E_LeaveCause::ConnectionLost, false, false));
    TestTrue(TEXT("a Downed leaver by choice stays"), FSessionRules::shouldKeepPawn(E_LeaveCause::LeftByChoice, true, true));
    TestFalse(TEXT("a healthy leaver by choice goes"), FSessionRules::shouldKeepPawn(E_LeaveCause::LeftByChoice, true, false));
    TestTrue(TEXT("a lost connection stays"), FSessionRules::shouldKeepPawn(E_LeaveCause::ConnectionLost, true, false));

    FString problem;
    TestTrue(TEXT("the shipped settings pass the data check"), UAwakenSessionSettings::get()->isValid(problem));
    return true;
}
```

**Check:** run `Awaken.SessionLobby.Rules` in the Session Frontend. All lines pass. This is the end of Phase A.

## Step 6. The transport (how host and guest talk before the engine connects)

B05 runs its checks before any engine connection exists, so the claim and the verdict need a channel of their own (conflict 4). B20 puts a thin abstract class in front of the platform. Two implementations: a Null transport now (in-process, for tests) and an EOS transport in Step 22. Nothing else in B20 touches the SDK.

| Function | Side | Meaning |
| --- | --- | --- |
| `createRoom`, `updateRoom`, `closeRoom` | host | One small room per server (B20 3.3). It carries the data of `FS_RoomInfo` only |
| `kickFromRoom(peerId, reasonTag)` | host | Pre-start lobby removal |
| `isFriendOfHost(peerId)` | host | **Cached and instant.** The join gate may not wait (see `BPI_JoinGateSource`) |
| `signalStart(address)` | host | The world is ready: tell everyone waiting in the room to start the join |
| `sendVerdict`, `sendInvite` | host | Answer a claim; send a platform invitation |
| `findRooms`, `joinRoom`, `leaveRoom`, `sendClaim` | guest | Find, wait in the room, send the claim |
| `getHostConnectAddress()` | host | What the engine connects to (EOS: the host's product user id) |

`04Delegates/D_SessionLobbyFramework.h` (plain C++ delegates, so they can live here):

```cpp
#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FD_SessionClaimReceived, const FString& /*sourceKey*/, const FS_JoinClaim&);
DECLARE_MULTICAST_DELEGATE_OneParam(FD_SessionVerdictReceived, const FS_JoinVerdictPacket&);
DECLARE_MULTICAST_DELEGATE_OneParam(FD_SessionStartSignal, const FString& /*connectAddress*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FD_SessionRoomMember, const FString& /*peerId*/, const FString& /*displayName*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FD_SessionRoomEnded, const FGameplayTag& /*reason*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FD_SessionLinkOpened, const FString& /*roomId*/, const FString& /*secret*/);
```

`SessionTransport.h`. The base class fails closed, like `UPlatformAuthProvider`: every function answers failure at once.

```cpp
#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "SessionLobbyFramework/04Delegates/D_SessionLobbyFramework.h"
#include "SessionTransport.generated.h"

UCLASS(Abstract)
class THEAWAKEN_API USessionTransport : public UObject{
    GENERATED_BODY()

public:
    // ---- host ----
    virtual void createRoom(const FS_RoomInfo& info, TFunction<void(bool ok, const FString& roomId)> onDone);
    virtual void updateRoom(const FS_RoomInfo& info);
    virtual void closeRoom(const FGameplayTag& reason);   // members get onRoomEnded with this reason
    virtual void kickFromRoom(const FString& peerId, const FGameplayTag& reason);
    virtual bool isFriendOfHost(const FString& peerId) const;
    virtual void getRoomMembers(TArray<FS_PlayerSlot>& members) const;
    virtual void signalStart(const FString& connectAddress);
    virtual void sendVerdict(const FString& sourceKey, const FS_JoinVerdictPacket& verdict);   // to the connection that claimed, not to the id it claimed (G16)
    /** The id the platform itself vouches for on this connection. Empty when the transport cannot say (Null). EOS: the remote product user id. */
    virtual FString getVerifiedRemoteId(const FString& sourceKey) const;
    virtual void sendInvite(const FString& peerId);
    virtual void getOnlineFriends(TArray<FS_FriendEntry>& out) const;   // Step 20b (tablet): the friends online now; empty when the transport cannot say
    virtual FString getHostConnectAddress() const;

    // ---- guest ----
    virtual void findRooms(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone);
    virtual void joinRoom(const FString& roomId, TFunction<void(bool ok, const FGameplayTag& failReason)> onDone);
    virtual void leaveRoom();
    virtual void sendClaim(const FS_JoinClaim& claim);

    // Every callback below is raised on the game thread (check IsInGameThread in the EOS version).
    FD_SessionClaimReceived onClaimReceived;       // host
    FD_SessionRoomMember onRoomMemberJoined;       // host
    FD_SessionRoomMember onRoomMemberLeft;         // host
    FD_SessionVerdictReceived onVerdictReceived;   // guest
    FD_SessionStartSignal onStartSignal;           // guest
    FD_SessionRoomEnded onRoomEnded;               // guest: kicked from the room, or the room closed
    FD_SessionLinkOpened onLinkOpened;             // this machine: the game was started by an invitation link
};
```

`SessionTransport.cpp` gives every virtual a body that fails closed: `createRoom` calls `onDone(false, FString())`, `joinRoom` calls `onDone(false, T_Session_FailReason_PlatformError.GetTag())`, `isFriendOfHost` returns `false`, the rest do nothing.

`UNullSessionTransport` keeps a static map `roomId` to host transport and a map `peerId` (the source key, not the claimed id) to guest transport, so two game instances in one process can talk. The parts that matter:

```cpp
void UNullSessionTransport::createRoom(const FS_RoomInfo& info, TFunction<void(bool ok, const FString& roomId)> onDone){
    roomInfo = info;
    roomInfo.roomId = TEXT("null-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    hostsByRoom().Add(roomInfo.roomId, this);
    onDone(true, roomInfo.roomId);   // the Null transport answers at once
}

void UNullSessionTransport::sendClaim(const FS_JoinClaim& claim){
    UNullSessionTransport* host = hostsByRoom().FindRef(joinedRoomId);
    if(host != nullptr){
        guestsBySource().Add(GetName(), this);
        host->onClaimReceived.Broadcast(GetName(), claim);   // the source key is this transport's name
    }
}

void UNullSessionTransport::sendVerdict(const FString& sourceKey, const FS_JoinVerdictPacket& verdict){
    UNullSessionTransport* guest = guestsBySource().FindRef(sourceKey);
    if(guest != nullptr){
        guest->onVerdictReceived.Broadcast(verdict);
    }
}
```

`isFriendOfHost` returns true for ids in a `devFriendIds` set (a console command fills it). `getHostConnectAddress` returns the console variable `Awaken.Session.DevAddress` (default `127.0.0.1`). `BeginDestroy` removes the transport from both maps.

**Check:** an automation test creates two `UNullSessionTransport` objects, creates a room on one, joins and sends a claim from the other, and sees the host's `onClaimReceived` fire once with the same `peerId`, and the guest's `onVerdictReceived` fire after `sendVerdict`.

## Step 7. USessionSubsystem: state and the host's opening moves

One `UGameInstanceSubsystem` next to `USessionHandshakeSubsystem` (B20 2). It implements `IBPI_JoinGateSource` so the handshake can ask it about bans (Step 8). Header, in the order of the B20 section 4 function list:

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "SessionHandshakeFramework/03Interfaces/BPI_JoinGateSource.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "SessionSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenSession, Log, All);   // Doc B22 3.9

// Declared here, not in 04Delegates: UHT reads only headers with UCLASS or USTRUCT (same note as USaveSubsystem).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_SessionResultEvent, FS_SessionResult, result);

class USessionTransport;
class USessionHandshakeSubsystem;
class UGameFlowSubsystem;
class USaveSubsystem;
class ULoadingScreenSubsystem;

/** Chat rate limit, one per identity (Step 17). */
struct FS_ChatBucket{
    double tokens = 0.0;
    double lastSeconds = 0.0;
};

UCLASS()
class THEAWAKEN_API USessionSubsystem : public UGameInstanceSubsystem, public IBPI_JoinGateSource{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    static USessionSubsystem* get(const UObject* worldContext);

    /** Raised when createServer finishes, for the lobby screen. */
    UPROPERTY(BlueprintAssignable, Category = "Session") FD_SessionResultEvent onServerCreated;

    // ---- Host commands (B20 4). A refusal carries a Session.FailReason.* tag. ----
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult createServer(const FS_SessionSettings& requested, const FString& passwordText, bool clearSavedPassword);
    /** The spec says StartServer(). B06 needs to know new world or continue, so the two inputs are added. */
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult startServer(bool isNewWorld, const FS_NewGameSettings& newGameSettings);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult setVisibility(E_SessionVisibility visibility);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult removePlayer(const FString& identityId);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult banPlayer(const FString& identityId);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult unbanPlayer(const FString& identityId);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult requestHostHandover(const FString& identityId);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult endSession(FGameplayTag reason);

    // ---- Guest commands ----
    void findOpenSessions(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone);   // C++ only: the callback is a TFunction
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult joinSession(const FS_RoomInfo& room, const FString& password);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult joinByLink(const FString& link);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult respondToHandover(bool accept);

    // ---- Both ----
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult leaveSession();
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult leaveSessionAnyway();
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult sendChat(const FString& text);

    // ---- Queries ----
    UFUNCTION(BlueprintPure, Category = "Session") E_SessionPhase getPhase() const;
    UFUNCTION(BlueprintPure, Category = "Session") E_SessionRole getRole() const;
    UFUNCTION(BlueprintPure, Category = "Session") bool isHost() const;
    /** True in any co-op session on this machine. Replaces the NM_Standalone test of LocalUIManager::updatePause (Step 20). */
    UFUNCTION(BlueprintPure, Category = "Session") bool isCoopSession() const;
    UFUNCTION(BlueprintPure, Category = "Session") FS_SessionSettings getSettings() const;
    UFUNCTION(BlueprintPure, Category = "Session") FString getInviteLink() const;
    UFUNCTION(BlueprintPure, Category = "Session") TArray<FString> getBannedIds() const;
    /** Host: the lobby members before the start, the slots after. Guest: the connected PlayerStates. */
    UFUNCTION(BlueprintCallable, Category = "Session") TArray<FS_PlayerSlot> getConnectedPlayers() const;
    UFUNCTION(BlueprintPure, Category = "Session") FString getDisplayLabel(const APlayerState* playerState) const;

    // ---- IBPI_JoinGateSource (Step 8) ----
    virtual FGameplayTag evaluateJoin_Implementation(const FS_PlayerIdentity& identity) const override;

    // ---- Called by the GameMode, the relay and the save participant (Steps 8 to 18). Not Blueprint. ----
    FGameplayTag evaluateEngineDoor(const FString& peerId) const;
    void handlePlayerLoggedIn(APlayerController* controller);
    /** Step 13. Called by PawnLeavingGame and by Logout. True when the session owns this leave (it ran now or earlier), false when it is not ours. Safe to call twice. */
    bool handleLeaving(APlayerController* controller);
    /** The one way the host drops a connection (Step 13). Runs the leave, then closes the connection with the reason as the kick text (G8). */
    void kickPlayer(APlayerController* controller, E_LeaveCause cause, const FGameplayTag& reason);
    void noteLeaveAnnounced(const APlayerController* controller);
    void handleKickedByHost(const FGameplayTag& reason);
    void handleChatRequest(APlayerController* sender, const FString& text);   // Step 17, called by the relay
    void raiseChat(const FString& senderName, const FString& text);
    void notifyRestoreFinished();                                             // Step 12, called by the relay
    void notifyPlayerStateEnded(const APlayerState* playerState);             // Step 10, called by AAwakenPlayerState::EndPlay
    FS_SessionSaveRecord getSaveRecord() const;
    void applyRestoredRecord(const FS_SessionSaveRecord& record);

private:
    USessionHandshakeSubsystem* getHandshake() const;
    UGameFlowSubsystem* getGameFlow() const;
    ULoadingScreenSubsystem* getLoading() const;
    USaveSubsystem* getSave() const;
    UGameplayMessageSubsystem* getMessages() const;
    void createTransport();
    void bindTransport();
    FS_RoomInfo makeRoomInfo() const;
    void refreshRoom();
    void resetAll();
    void onReadyForGameplay(FGameplayTag channel, const struct FS_GameFlowEmptyMessage& message);

    // door (Step 9)
    void handleClaim(const FString& sourceKey, const FS_JoinClaim& claim);
    bool beginAdmission(const FString& sourceKey, const FString& peerId);
    void endAdmission(const FString& peerId);
    bool onAdmissionExpired(float deltaTime, FString peerId);
    int32 countSeats(const FString& exceptId) const;
    void refuse(const FString& sourceKey, const FString& peerId, const FGameplayTag& reason);
    void refuseFull(const FString& sourceKey, const FString& peerId);
    bool isLockedOut(const FString& sourceKey);
    void noteWrongPassword(const FString& sourceKey);
    void onHandshakeAccepted(FGameplayTag channel, const struct FS_PeerJoinAcceptedMessage& message);
    void onHandshakeRejected(FGameplayTag channel, const struct FS_PeerJoinRejectedMessage& message);

    UPROPERTY(Transient) TObjectPtr<USessionTransport> transport;

    E_SessionPhase phase = E_SessionPhase::Idle;
    E_SessionRole role = E_SessionRole::None;
    FS_SessionSettings settings;
    FS_SessionSecrets secrets;                  // host only (G1)
    FString roomId;
    bool lobbyPasswordWasSet = false;           // a password typed in the lobby beats the saved one (Step 8)

    TMap<FString, FS_PlayerSlot> slots;         // host only, by identity id
    TSet<FString> bannedIds;                    // host only: the runtime truth, saved by Step 8
    TSet<FString> lobbyBans;                    // bans made before the world exists, merged at restore step 2b
    TMap<FString, FString> admissionSources;    // peerId to source key, while the admission window runs
    TMap<FString, FTSTicker::FDelegateHandle> admissionTimers;
    TMap<FString, int32> attemptsBySource;

    // helpers named in later steps
    FS_PlayerIdentity getIdentityOf(const APlayerState* playerState) const;
    APlayerController* findControllerWithIdentity(const FString& id) const;
    APlayerController* findOtherControllerWithIdentity(const FString& id, const APlayerController* except) const;
    void raisePlayerMessage(const FGameplayTag& channel, const FS_PlayerSlot& slot, E_LeaveCause cause, APlayerState* playerState, const FGameplayTag& detail = FGameplayTag());
    void raiseLocalRefusal(const FGameplayTag& reason);
    void armVerdictTimeout();
    void cancelVerdictTimeout();
    void cancelReconnect();
    bool isReconnecting() const;
    bool takeChatToken(const FString& identityId);
    FS_SessionResult beginGuestJoin(const FString& targetRoomId);
    FS_SessionResult removeInternal(const FString& id, E_LeaveCause cause);
    void sendClaimNow();

    // leaving (Step 13)
    bool runLeave(APlayerController* controller, const E_LeaveCause* forcedCause, const FGameplayTag& detail);
    void noteKeptPawn(const FString& id, APawn* pawn, bool isDowned);
    void removeKeptPawn(const FString& id);
    void armHoldTimer(const FString& id);
    void disarmHoldTimer(const FString& id);
    bool onHoldExpired(float deltaTime, FString id);
    bool onPawnGraceExpired(float deltaTime, FString id);

    TSet<TWeakObjectPtr<const APlayerController>> announcedLeaves;   // a guest pressed Exit Server (noteLeaveAnnounced)
    TSet<TWeakObjectPtr<const APlayerController>> leavesDone;        // runLeave already ran for this controller
    TMap<FString, TWeakObjectPtr<APawn>> keptPawns;                  // identity to the frozen pawn
    TMap<FString, FTSTicker::FDelegateHandle> pawnTimers;            // dropGraceSeconds
    TMap<FString, FTSTicker::FDelegateHandle> holdTimers;            // awayHoldSeconds
    bool leaveAnywayConfirmed = false;                               // one use (Step 16)
    TMap<FString, FS_ChatBucket> chatBuckets;                        // Step 17
    TMap<FString, int32> wrongPasswordsBySource;                     // G15
    TMap<FString, double> lockedUntilBySource;                       // G15, real time
    bool awaitingVerdict = false;                                    // guest: a claim was sent and no verdict came yet (G16)

    FGameplayMessageListenerHandle readyHandle;
    FGameplayMessageListenerHandle acceptedHandle;
    FGameplayMessageListenerHandle rejectedHandle;
};
```

`Initialize` mirrors `USessionHandshakeSubsystem::Initialize`: `collection.InitializeDependency<UGameplayMessageSubsystem>();`, then the handshake, Save and Game Flow subsystems, then `createTransport()` (class chosen by a soft class setting like `providerClass`; the Null transport when empty and the build is not Shipping) and the three message listeners. `getMessages()` uses the game instance, not a world, for the same reason the handshake gives (a verdict can arrive in the middle of a level travel). The five getters declared without a body (getPhase, getRole, isHost, isCoopSession, getSettings) are defined in the .cpp: each returns its member; isHost tests role == Host and isCoopSession tests role != None. Every helper that a later step calls is declared in the header below; if one is missing when you compile, add it next to its siblings.

The host's opening moves. Validate first, change state last.

```cpp
FS_SessionResult USessionSubsystem::createServer(const FS_SessionSettings& requested, const FString& passwordText, bool clearSavedPassword){
    USessionHandshakeSubsystem* handshake = getHandshake();
    if(handshake == nullptr || transport == nullptr){
        return FS_SessionResult::fail(T_Session_FailReason_PlatformError);
    }
    if(phase != E_SessionPhase::Idle){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase);
    }

    // The first platform call of the co-op path (B05 3.1). Offline never reaches this function.
    const FS_PlayerIdentity identity = handshake->refreshLocalIdentity();
#if UE_BUILD_SHIPPING
    if(identity.kind != E_PlayerIdKind::PlatformAccount){
        return FS_SessionResult::fail(T_Session_FailReason_NoPlatformAccount);
    }
#endif

    FS_SessionSettings chosen = requested;
    chosen.maxPlayers = UAwakenSessionSettings::get()->maxPlayers;   // data, not what the screen sent
    chosen.buildNumber = handshake->getLocalBuildInfo().buildNumber;
    chosen.contentHash = handshake->getLocalBuildInfo().contentHash;
    chosen.hostIdentityId = identity.primaryId;
    chosen.hasPassword = !passwordText.IsEmpty();

    FS_SessionSecrets newSecrets;
    if(chosen.hasPassword){
        newSecrets.passwordSalt = FSessionRules::makeSalt();
        newSecrets.passwordHash = FSessionRules::hashPassword(newSecrets.hashVersion, newSecrets.passwordSalt, passwordText);
    }
    newSecrets.inviteSecret = FSessionRules::makeInviteSecret();   // G2: new for every session

    TWeakObjectPtr<USessionSubsystem> weakThis(this);
    const bool passwordWasSet = chosen.hasPassword || clearSavedPassword;   // a typed password, or an explicit Remove password, beats the saved one (Step 8)
    handshake->getPlatformDisplayName(identity.primaryId, [weakThis, chosen, newSecrets, passwordWasSet](const FString& name) mutable{
        USessionSubsystem* self = weakThis.Get();
        if(self == nullptr){
            return;
        }
        chosen.hostDisplayName = name;   // empty is fine: the room shows a placeholder
        FS_RoomInfo info;
        info.hostDisplayName = chosen.hostDisplayName;
        info.playerCount = 1;
        info.maxPlayers = chosen.maxPlayers;
        info.buildNumber = chosen.buildNumber;
        info.contentHash = chosen.contentHash;
        info.visibility = chosen.visibility;
        info.hasPassword = chosen.hasPassword;
        self->transport->createRoom(info, [weakThis, chosen, newSecrets, passwordWasSet](bool ok, const FString& newRoomId){
            USessionSubsystem* inner = weakThis.Get();
            if(inner == nullptr){
                return;
            }
            if(!ok){
                inner->onServerCreated.Broadcast(FS_SessionResult::fail(T_Session_FailReason_PlatformError));
                return;
            }
            // State changes happen last (Doc02 6).
            inner->settings = chosen;
            inner->secrets = newSecrets;
            inner->lobbyPasswordWasSet = passwordWasSet;
            inner->roomId = newRoomId;
            inner->role = E_SessionRole::Host;
            inner->phase = E_SessionPhase::Lobby;
            inner->getHandshake()->setSessionMode(E_SessionMode::P2PCoop, true);
            inner->getHandshake()->registerJoinGate(inner);
            inner->bindTransport();
            FS_SessionOpenedMessage message;
            message.settings = inner->settings;
            inner->getMessages()->BroadcastMessage(T_Session_Opened, message);
            inner->onServerCreated.Broadcast(FS_SessionResult::ok());
        });
    });
    return FS_SessionResult::ok();   // the answer arrives in onServerCreated
}

FS_SessionResult USessionSubsystem::startServer(bool isNewWorld, const FS_NewGameSettings& newGameSettings){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost);
    }
    if(phase != E_SessionPhase::Lobby){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase);
    }
    UGameFlowSubsystem* gameFlow = getGameFlow();
    const FString slotName = gameFlow->getSelectedSlotName();
    const FS_GameFlowResult started = isNewWorld ? gameFlow->startNewGame(slotName, newGameSettings) : gameFlow->continueGame(slotName);
    if(!started.success){
        return FS_SessionResult::fail(started.failReasonTag);   // B06 and R13 reasons are forwarded, never relabelled
    }
    phase = E_SessionPhase::Starting;
    return FS_SessionResult::ok();
}

// B20 3.2: joins are accepted once GameFlow.ReadyForGameplay has fired on the host, never before.
void USessionSubsystem::onReadyForGameplay(FGameplayTag channel, const FS_GameFlowEmptyMessage& message){
    if(role != E_SessionRole::Host || phase != E_SessionPhase::Starting){
        return;
    }
    phase = E_SessionPhase::Running;
    transport->signalStart(transport->getHostConnectAddress());   // the players waiting in the room start their join now
    refreshRoom();
}

FString USessionSubsystem::getInviteLink() const{
    return roomId.IsEmpty() ? FString() : FSessionRules::buildInviteLink(roomId, secrets.inviteSecret);
}
```

`setVisibility` (host, phase Lobby or Running) changes `settings.visibility` and calls `refreshRoom()`. `refreshRoom()` builds `makeRoomInfo()` with the current player count and calls `transport->updateRoom`. Visibility and the password are not saved (R13 3.9 saves only the hash and the ban list). clearSavedPassword (G15): true with an empty password text means the world is hosted with no password and the saved hash is not applied at restore. The lobby screen offers it as Remove password when Continue shows that the world has one. Without it a saved password could never be removed.

**Check (Null transport, one process):** `createServer` returns ok, `onServerCreated` fires once with success, `getPhase()` is `Lobby`, `Session.Opened` was raised once, `getInviteLink()` parses back to `roomId` and the secret. A second `createServer` returns `WrongPhase`. Start a single-player game and confirm `getPhase()` stays `Idle`: offline never calls any of this.

## Step 8. Ban list, password, and the join gate

**The gate.** The handshake already calls every registered `BPI_JoinGateSource` after ownership and before the build check. Ban and Locked go here, because only now the id is verified (B20 3.5).

```cpp
FGameplayTag USessionSubsystem::evaluateJoin_Implementation(const FS_PlayerIdentity& identity) const{
    if(bannedIds.Contains(USessionHandshakeSubsystem::normalizePeerId(identity.primaryId))){
        return T_Session_JoinFailReason_Banned.GetTag();
    }
    // A Locked server is for the host's friends. A link from anyone else is refused (B20 3.5, Index A87 item 95).
    if(settings.visibility == E_SessionVisibility::Locked && transport != nullptr && !transport->isFriendOfHost(identity.primaryId)){
        return T_Session_JoinFailReason_NotFriend.GetTag();
    }
    return FGameplayTag();   // invalid tag: let the peer through
}
```

**The ban commands.** `banPlayer(id)`: host only; normalize the id; refuse `UnknownPlayer` if it is neither in `slots` nor a lobby member; add it to `bannedIds`, and also to `lobbyBans` while the phase is Lobby; then run the removal of Step 14. `unbanPlayer(id)`: host only; normalize the id; remove it from **both** `bannedIds` and `lobbyBans`; then `refreshRoom()`. It succeeds when the id was in neither (the button is idempotent). A ban that is only in the saved list cannot be seen from the lobby (the world is not loaded), so it can be lifted only once the world runs. The host widget says that both changes are kept only when someone next saves (R13 3.9).

**The save record.** A World-scope participant on the GameState, same pattern as `UDifficultySaveParticipant`:

```cpp
USessionSaveParticipant::USessionSaveParticipant(){
    saveKey = TEXT("Session");   // never rename or reuse after release (Doc02 19.3)
    scope = E_SaveScope::World;
    snapshotVersion = 1;
}

bool USessionSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const USessionSubsystem* session = USessionSubsystem::get(this);
    if(session == nullptr || !session->isHost()){
        return false;   // single player, or a guest: Save keeps the record the file already has
    }
    snapshot = FInstancedStruct::Make(session->getSaveRecord());
    return true;
}

bool USessionSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_SessionSaveRecord* record = snapshot.GetPtr<FS_SessionSaveRecord>();
    USessionSubsystem* session = USessionSubsystem::get(this);
    if(record == nullptr || session == nullptr){
        return false;
    }
    session->applyRestoredRecord(*record);   // restore step 2b
    return true;
}
```

Wire it in three places.

1. `AwakenGameState.h/.cpp`: a `USessionSaveParticipant` member `sessionSave`, a getter, and `sessionSave = CreateDefaultSubobject<USessionSaveParticipant>(TEXT("SessionSave"));` in the constructor, next to `difficultySave`.
2. `GameFlowRestoreOrder.cpp`: change the row to `makeStep(TEXT("2b"), TEXT("Server password hash and ban list (B20)"), TEXT("Session"))` and delete the `TODO_B20`.
3. `USessionSubsystem`:

```cpp
FS_SessionSaveRecord USessionSubsystem::getSaveRecord() const{
    FS_SessionSaveRecord record;
    record.hashVersion = secrets.hashVersion;
    record.passwordSalt = secrets.passwordSalt;
    record.passwordHash = secrets.passwordHash;
    record.bannedIds = bannedIds.Array();
    return record;
}

void USessionSubsystem::applyRestoredRecord(const FS_SessionSaveRecord& record){
    if(role != E_SessionRole::Host){
        return;   // offline: nothing to apply; the file keeps its record
    }
    if(!lobbyPasswordWasSet){   // a password typed in the lobby wins over the saved one
        secrets.hashVersion = record.hashVersion;
        secrets.passwordSalt = record.passwordSalt;
        secrets.passwordHash = record.passwordHash;
        settings.hasPassword = !record.passwordHash.IsEmpty();
    }
    bannedIds = TSet<FString>(record.bannedIds).Union(lobbyBans);   // saved bans plus the ones made in the lobby
    lobbyBans.Reset();   // merged: bannedIds is the one truth from here, so no second merge can bring back an unbanned id
    refreshRoom();
}
```

**Check:** (1) the gate returns `Banned` for a banned id, `NotFriend` for a non-friend on a Locked server, and an invalid tag otherwise. (2) Ban an id, call `requestSaveSession`, reload the slot as host: the id is still banned. (3) Continue the same world in single player, save, then host it: the ban is still in the file (`getSnapshotForSave` returned false offline, so the record was carried). (4) `Awaken.GameFlow.CheckLoadOrder` still passes and the trace shows `W2b` as a real step.

**Check (added):** In the lobby ban an id, unban it, start the world: the id can join. Ban in the lobby, start, unban in the world: the id can join and is not in the next save's `bannedIds`. Host Continue on a world that has a saved password with Remove password chosen: nobody is asked for a password, and the next save holds no hash.

## Step 9. The door (host)

The order is B20 3.4 and 3.5: **capacity, then password, then the handshake** (ownership, ban and Locked, build and content, name). The claim arrives from the transport.

```cpp
void USessionSubsystem::handleClaim(const FString& sourceKey, const FS_JoinClaim& claim){
    if(role != E_SessionRole::Host){
        return;
    }
    const FString peerId = USessionHandshakeSubsystem::normalizePeerId(claim.peerId);
    const FString verifiedId = transport->getVerifiedRemoteId(sourceKey);   // empty when the transport cannot say (Null)
    if(peerId.IsEmpty() || (!verifiedId.IsEmpty() && USessionHandshakeSubsystem::normalizePeerId(verifiedId) != peerId)){   // G16: a claim for someone else's id is dropped
        return;
    }
    if(phase != E_SessionPhase::Running){
        refuse(sourceKey, peerId, T_Session_JoinFailReason_NotAccepting.GetTag());
        return;
    }
    // 1. Capacity, before the platform is asked anything. An identity that already holds a seat keeps it (S1-F08).
    if(!FSessionRules::hasFreeSeat(countSeats(peerId), settings.maxPlayers)){
        refuseFull(sourceKey, peerId);
        return;
    }
    // 2. Password: the list route and a first join only. A valid link secret skips it. A returning identity is not asked again (B20 3.8).
    //    The peerId is still only a claim here. The skip helps nobody who cannot pass the ownership check as that same id (step 3).
    const bool viaLink = claim.route == E_JoinRoute::Link && FSessionRules::secretsMatch(secrets.inviteSecret, claim.inviteSecret);
    const bool isReturning = slots.Contains(peerId);
    if(isLockedOut(sourceKey)){
        return;   // too many wrong guesses from this source: no answer and no hash work (G15)
    }
    if(settings.hasPassword && !viaLink && !isReturning && !FSessionRules::verifyPassword(secrets, claim.password)){
        noteWrongPassword(sourceKey);
        refuse(sourceKey, peerId, T_Session_JoinFailReason_WrongPassword.GetTag());
        return;
    }
    // 3. From now on the guest counts against the limit, for the admission window (S1-F18).
    if(!beginAdmission(sourceKey, peerId)){
        return;   // a third attempt from one source gets no answer, so a flood gets nothing back
    }
    USessionHandshakeSubsystem* handshake = getHandshake();
    handshake->submitPeerAuthToken(peerId, claim.authToken, claim.store, claim.storeAccountId);
    handshake->requestJoinSession(peerId, claim.buildInfo);   // ends in Session.PeerJoinAccepted or PeerJoinRejected
}

int32 USessionSubsystem::countSeats(const FString& exceptId) const{
    TSet<FString> seated;
    for(const TPair<FString, FS_PlayerSlot>& entry : slots){
        if(entry.Value.state != E_SlotState::Away){
            seated.Add(entry.Key);
        }
    }
    for(const TPair<FString, FString>& entry : admissionSources){
        seated.Add(entry.Key);
    }
    seated.Remove(exceptId);
    return seated.Num();
}

bool USessionSubsystem::beginAdmission(const FString& sourceKey, const FString& peerId){
    const UAwakenSessionSettings* data = UAwakenSessionSettings::get();
    int32& attempts = attemptsBySource.FindOrAdd(sourceKey);
    if(attempts >= data->maxAttemptsPerSource){
        UE_LOG(LogAwakenSession, Warning, TEXT("Too many attempts from %s. The claim of %s is dropped."), *sourceKey, *peerId);
        return false;
    }
    attempts++;
    admissionSources.Add(peerId, sourceKey);
    FTSTicker::GetCoreTicker().RemoveTicker(admissionTimers.FindRef(peerId));
    admissionTimers.Add(peerId, FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateUObject(this, &USessionSubsystem::onAdmissionExpired, peerId), UAwakenHandshakeSettings::get()->admissionLifetimeSeconds));   // G14: B05's value, the only one. Real time (Doc02 19.4)
    return true;
}

void USessionSubsystem::endAdmission(const FString& peerId){
    const FString* sourceKey = admissionSources.Find(peerId);
    if(sourceKey != nullptr){
        int32* attempts = attemptsBySource.Find(*sourceKey);
        if(attempts != nullptr && --(*attempts) <= 0){
            attemptsBySource.Remove(*sourceKey);
        }
    }
    admissionSources.Remove(peerId);
    FTSTicker::GetCoreTicker().RemoveTicker(admissionTimers.FindRef(peerId));
    admissionTimers.Remove(peerId);
}

bool USessionSubsystem::onAdmissionExpired(float deltaTime, FString peerId){
    admissionTimers.Remove(peerId);
    endAdmission(peerId);
    getHandshake()->releasePeer(peerId);   // the guest never connected: forget its token and end its platform session
    return false;
}
```

**The verdict.** B05 raises its messages on the host; B20 turns them into the packet that goes back to the guest:

```cpp
void USessionSubsystem::onHandshakeAccepted(FGameplayTag channel, const FS_PeerJoinAcceptedMessage& message){
    const FString peerId = USessionHandshakeSubsystem::normalizePeerId(message.peerId);
    if(role != E_SessionRole::Host || !admissionSources.Contains(peerId)){
        return;   // the window already ran out
    }
    FS_JoinVerdictPacket verdict;
    verdict.peerId = peerId;
    verdict.allowed = true;
    verdict.connectAddress = transport->getHostConnectAddress();
    verdict.settings = settings;   // the one copy a guest gets (B20 5)
    transport->sendVerdict(admissionSources.FindRef(peerId), verdict);   // to the connection that claimed, not to the id it claimed (G16)
}

void USessionSubsystem::onHandshakeRejected(FGameplayTag channel, const FS_PeerJoinRejectedMessage& message){
    if(role != E_SessionRole::Host || message.localToRejectedPeer){
        return;   // the guest's own copy of the message is raised by Step 12
    }
    const FString peerId = USessionHandshakeSubsystem::normalizePeerId(message.peerId);
    refuse(admissionSources.FindRef(peerId), peerId, message.failReasonTag);
}

void USessionSubsystem::refuse(const FString& sourceKey, const FString& peerId, const FGameplayTag& reason){
    FS_JoinVerdictPacket verdict;
    verdict.peerId = peerId;
    verdict.allowed = false;
    verdict.failReasonTag = reason;
    transport->sendVerdict(sourceKey, verdict);
    endAdmission(peerId);   // the handshake already released the peer when it refused
}
```

`refuseFull` does the same with `SessionFull`. When the identity has an `Away` slot it also fills `verdict.keptUntilText` with the end of the hold as `HH:MM` (`FDateTime::Now() + FTimespan::FromSeconds(remaining)`, formatted `%H:%M`) and it does **not** end the hold (B20 3.5, S1-F15). The screen turns the text into the R10 message.

**Password guesses (G15).** B20 3.5 limits concurrent admissions, not guesses, so a short password could be brute-forced. Count wrong passwords per source and ignore a source that guesses too often. A third wrong guess gets no answer and costs no hash work:

```cpp
bool USessionSubsystem::isLockedOut(const FString& sourceKey){
    const double* until = lockedUntilBySource.Find(sourceKey);
    if(until == nullptr){
        return false;
    }
    if(FPlatformTime::Seconds() >= *until){
        lockedUntilBySource.Remove(sourceKey);   // the lockout ended: a fresh count
        wrongPasswordsBySource.Remove(sourceKey);
        return false;
    }
    return true;
}

void USessionSubsystem::noteWrongPassword(const FString& sourceKey){
    const UAwakenSessionSettings* data = UAwakenSessionSettings::get();
    int32& wrong = wrongPasswordsBySource.FindOrAdd(sourceKey);
    wrong++;
    if(wrong >= data->maxWrongPasswords){
        lockedUntilBySource.Add(sourceKey, FPlatformTime::Seconds() + data->passwordLockoutSeconds);   // real time (Doc02 19.4)
        UE_LOG(LogAwakenSession, Warning, TEXT("Source %s is locked out after %d wrong passwords."), *sourceKey, wrong);
    }
}
```

**Who the verdict goes to (G16).** `sendVerdict` is keyed by the `sourceKey` of the connection that sent the claim, never by the `peerId` it claimed, because anyone can claim any id. When the transport can vouch for the remote id (`getVerifiedRemoteId`, EOS: the remote product user id), a claim whose `peerId` differs is dropped in `handleClaim` before anything else. The guest side ignores a verdict it did not wait for (Step 12).

> **Correction to Step 2.** Delete `Admitting` from `E_SlotState` and the `sourceKey` field from `FS_PlayerSlot`. Admissions live in their own map (`admissionSources`), so an identity that already has a slot is counted once.

**Door test (`SessionDoorTest.cpp`).** Two game instances in one process (host and guest, each with the handshake, the session subsystem and a Null transport), built like `FS_PipelineFixture`. Set `Awaken.Handshake.DevAdmitAll 0`. Cases:

| # | Setup | Expected result on the guest |
| --- | --- | --- |
| 1 | Eight seats used, one more claims | `SessionFull`, and the Null provider was never called |
| 2 | Password set, list route, wrong password | `WrongPassword` |
| 3 | Password set, link route with the right secret | accepted, no password asked |
| 4 | Password set, link route with a wrong secret and no password | `WrongPassword` |
| 5 | Banned id | `Banned` |
| 6 | Locked, id not in the friend set | `NotFriend` |
| 7 | Phase Starting | `NotAccepting` |
| 8 | Three claims from one source inside the window | the third gets no answer |
| 9 | Accepted, then the window runs out | `hasLiveAdmission` is false and `countSeats` drops by one |
| 10 | Build number differs | `VersionMismatch` (from B05, passed on unchanged) |

Three more cases: **11** five wrong passwords from one source, then the right one: no answer until the lockout ends. **12** a claim whose `peerId` differs from `getVerifiedRemoteId(sourceKey)`: dropped (use a stub transport that returns an id; the Null transport returns empty). **13** a verdict that names another player's id, or arrives when no claim was sent: ignored on the guest.

**Check:** all thirteen pass. This is the end of Phase B.

## Step 10. The engine doors and the relay component

The handshake admits a peer in the platform world. The engine connection is a second door, and B20 adds capacity and ban to it.

**`AwakenGameMode.cpp`, `PreLogin`.** Keep the dev bypass. After it, before the handshake check:

```cpp
    const FString peerId = USessionHandshakeSubsystem::peerIdFromUniqueNetId(uniqueId);
    if(USessionSubsystem* session = getSession()){
        const FGameplayTag refusal = session->evaluateEngineDoor(peerId);
        if(refusal.IsValid()){
            errorMessage = refusal.ToString();   // the tag travels as the refusal text
            return;
        }
    }
```

Add `USessionSubsystem* getSession() const;` to the class, written like `getHandshake()`. `evaluateEngineDoor` returns `NotAccepting` unless the role is Host and the phase is Running, `Banned` for a banned id, `SessionFull` when `countSeats(peerId)` is not below `maxPlayers`, otherwise an invalid tag. The peer's own admission is excluded from the count by `exceptId`.

**`PostLogin`.** After the identity is applied and before `Super::PostLogin(newPlayer)`:

```cpp
    if(USessionSubsystem* session = getSession()){
        session->handlePlayerLoggedIn(newPlayer);   // roster, newest connection wins, Session.PlayerJoined
    }
```

`handlePlayerLoggedIn` (host): drop any other connection of the same identity first (G5), end the admission, write the slot as `Connected`, raise `Session.PlayerJoined`.

```cpp
void USessionSubsystem::handlePlayerLoggedIn(APlayerController* controller){
    if(role != E_SessionRole::Host || controller == nullptr || controller->PlayerState == nullptr){
        return;
    }
    const FS_PlayerIdentity identity = getIdentityOf(controller->PlayerState);   // reads UPlayerIdentityComponent
    if(!identity.isValid()){
        return;
    }
    const FString id = USessionHandshakeSubsystem::normalizePeerId(identity.primaryId);
    // Newest connection wins. The old one goes FIRST: kickPlayer runs the whole leave (Step 13) before it closes the old connection, so the held state, with the old pawn's position, exists
    // before Super::PostLogin starts this player's restore, which then finds it as the HeldState source (Doc B06 P2).
    if(APlayerController* oldController = findOtherControllerWithIdentity(id, controller)){
        kickPlayer(oldController, E_LeaveCause::ConnectionLost, T_Session_EndReason_ConnectionLost.GetTag());   // Step 13: runs the whole leave, then closes the old connection
        
    }
    endAdmission(id);
    disarmHoldTimer(id);   // the hold is being used
    removeKeptPawn(id);    // never two pawns for one identity: the frozen one goes before the restored one spawns
    FS_PlayerSlot& slot = slots.FindOrAdd(id);
    slot.identityId = id;
    slot.displayName = controller->PlayerState->GetPlayerName();
    slot.state = E_SlotState::Connected;
    slot.stateUntilRealTime = 0.0;
    slot.playerState = controller->PlayerState;
    raisePlayerMessage(T_Session_PlayerJoined, slot, E_LeaveCause::LeftByChoice, nullptr);
    refreshRoom();
}
```

Add the members listed in the Step 7 header (`leavesDone`, `announcedLeaves`, `keptPawns` and the rest). `pendingCause` is gone. *Verify* that `AGameSession::KickPlayer` closes the old connection and runs `Logout`. It no longer matters when: `kickPlayer` has already captured the held state synchronously, so the new player's restore does not have to wait for the old `Logout`, and the later `Logout` finds `leavesDone` set and does nothing.

**The relay component.** One component on the PlayerController, like `UCinematicRelayComponent` (add a row to B19 3.4). It carries every call between the host and one player's machine.

```cpp
UCLASS(ClassGroup = (Awaken))
class THEAWAKEN_API USessionRelayComponent : public UActorComponent{
    GENERATED_BODY()

public:
    // guest to host
    UFUNCTION(Server, Reliable) void serverAnnounceLeave();                 // Exit Server: a leave by choice, not a lost connection
    UFUNCTION(Server, Reliable) void serverSendChat(const FString& text);    // Step 17
    UFUNCTION(Server, Reliable) void serverRespondHandover(bool accept);     // Step 18
    // host to guest
       
    UFUNCTION(Client, Reliable) void clientPlayerRestoreFinished();                // G6
    UFUNCTION(Client, Reliable) void clientReceiveChat(const FString& senderName, const FString& text);
    UFUNCTION(Client, Reliable) void clientHandoverRequested(const FString& fromIdentityId, const FString& fromDisplayName);
};
```

Each `_Implementation` is a two-line forward to `USessionSubsystem` (`noteLeaveAnnounced(owner)`, `handleChatRequest(owner, text)` and so on). On the host side the owner is `Cast<APlayerController>(GetOwner())`. Add `sessionRelay` as `CreateDefaultSubobject<USessionRelayComponent>(TEXT("SessionRelay"))` in the `AAwakenPlayerController` constructor, with a getter.

**The kick reason on the guest.** The code already kicks with the tag as the text. Catch it on the client, where `ClientWasKicked` lands:

```cpp
void AAwakenPlayerController::ClientWasKicked_Implementation(const FText& kickReason){
    if(USessionSubsystem* session = USessionSubsystem::get(this)){
        session->handleKickedByHost(FGameplayTag::RequestGameplayTag(FName(*kickReason.ToString()), false));
    }
    Super::ClientWasKicked_Implementation(kickReason);
}
```

Declare it as `virtual void ClientWasKicked_Implementation(const FText& kickReason) override;` (an engine name, Doc02 20.5; *Verify* the signature in 5.8). A text that is not a tag gives an invalid tag, which `handleKickedByHost` treats as `ConnectionLost`.

**Joined and left on every machine** (B20 section 6: local on every machine, raised from the player list). The host raises its own in `handlePlayerLoggedIn` and Step 13. A client raises them from replicated state:

- Joined: listen to `Session.PlayerIdentity.Replicated` (the handshake raises it when a PlayerState's identity arrives). Raise `Session.PlayerJoined` once per identity, using a `TSet<FString> announced`. Skip this on the host.
- Left: at the top of `AAwakenPlayerState::EndPlay`, when the machine has no authority and `endPlayReason == EEndPlayReason::Destroyed`, call `session->notifyPlayerStateEnded(this)`. It raises `Session.PlayerLeft` locally with an invalid reason (the reason is known on the host only).

**Check (PIE, one listen server and two clients, `Awaken.Handshake.DevAdmitAll 1` so no platform is needed yet):** a client joins, the host's `slots` has it as `Connected`, and every machine logged `Session.PlayerJoined` for it once. Close the client: every other machine logged `Session.PlayerLeft`. Set `DevAdmitAll 0` with the Null provider and confirm a client with no admission is still refused.

## Step 11. The host starts the world

`beginLevelTransition` in `GameFlowSubsystem.cpp` opens the level with no `listen`, so a co-op world would run as a single-player map. Ask the handshake (B05 is built and B06 already treats it as soft), not B20, so B06 gains no new dependency:

```cpp
    FString travelOptions;
    const USessionHandshakeSubsystem* handshake = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<USessionHandshakeSubsystem>() : nullptr;
    if(handshake != nullptr && handshake->getSessionMode() == E_SessionMode::P2PCoop && handshake->isCheckingPeers()){
        travelOptions = TEXT("listen");   // a co-op host listens. Offline never does
    }
    levelOpenStartSeconds = FPlatformTime::Seconds();
    UGameplayStatics::OpenLevelBySoftObjectPtr(world, settings->gameLevel, true, travelOptions);
```

In `onGameLevelReady`, replace the comment `TODO_B20: a host handover or a co-op travel opens the level from the lobby` with: *a co-op start and a handover both go through startNewGame or continueGame, so this branch stays an error*. Nothing else is needed there.

The sequence, end to end:

1. The host picks Host Co-op, difficulty and visibility on the New Game screen and presses Create Server: `createServer`. The lobby widget opens on `onServerCreated`.
2. Guests who open the link or pick the room wait in the room (Step 12). The widget lists them from `getConnectedPlayers()`, which in phase Lobby reads `transport->getRoomMembers`.
3. Start Server: `startServer(isNewWorld, settings)`. B06 shows its cover, applies difficulty and opens the level with `listen`.
4. The host's own player logs in (phase Starting). `handlePlayerLoggedIn` gives the host a slot.
5. B06 raises `ReadyForGameplay`. `onReadyForGameplay` sets phase Running and calls `signalStart`. The waiting guests now send their claims (Step 12) and go through the door of Step 9.

Lobby rules in the transport callbacks: a member in `bannedIds` is kicked with `Banned`. The room's member limit equals `maxPlayers`, so the platform answers a ninth member with a full-room failure, which the guest shows as `SessionFull` (B20 3.2, Q-S1-04). A ban in the saved list, which the lobby cannot see, is still enforced at the door of Step 9 once the world has loaded.

**Check (PIE with the Null transport):** start a new co-op world. The host's level opens as a listen server (`GetNetMode() == NM_ListenServer`). The phase goes Lobby, Starting, Running in that order, and a claim sent during Starting gets `NotAccepting`. Single-player New Game still opens with no `listen`. Continue a world that has a saved ban: the ban applies after the load. This is the end of the host half of Phase C.

## Step 12. The guest side: find, join, load

Three things have to exist before the guest code can work. Do them first.

**1. B05 gap (conflict 5).** The claim needs the store account id (the Steam id). Add a virtual to `UPlatformAuthProvider`: `virtual FString getLocalStoreAccountId() const{ return FString(); }`. `USteamAuthProvider` returns the Steam id as a decimal string, `UEosAuthProvider` the Epic account id. Both are filled when the real SDK calls are written (B05 step 11).

**2. Three small additions to `UGameFlowSubsystem` (B06).** A guest does not go through slot selection, so its state has to be driven from outside. `showCover` and `openCoverGate` in B06 are still log-only stubs (`TODO_B16`), so wire B16's finished event once, in one place, for both the host's `onCoverGone` and the guest's `completeGuestJoin`.

```cpp
FS_GameFlowResult UGameFlowSubsystem::beginGuestJoin(){
    if(state != E_GameFlowState::MainMenu){
        return FS_GameFlowResult::fail(/* the wrong-state tag B06 already uses */);
    }
    setState(E_GameFlowState::Loading);   // the same state a host has while its cover is up
    return FS_GameFlowResult::ok();
}

/** Bind this to B16's loading-finished event for JoinSession, exactly like onCoverGone. */
void UGameFlowSubsystem::completeGuestJoin(){
    if(state != E_GameFlowState::Loading){
        return;
    }
    setState(E_GameFlowState::InGame);
    raiseReadyForGameplay();   // on a guest this means: my cover is gone, my HUD may show
}

FS_GameFlowResult UGameFlowSubsystem::leaveAsGuest(){   // closes the TODO_B20 at returnToMainMenu
    if(isHostOrOffline()){
        return FS_GameFlowResult::fail(/* NotAuthority */);
    }
    setState(E_GameFlowState::Loading);
    /* open settings->mainMenuLevel with the call returnToMainMenu uses */
    return FS_GameFlowResult::ok();   // no cover: B16 3.7 hides the switch (conflict 1)
}
```

`onCoverGone` itself returns early unless `loadCompleteRaised` is set, which only a host path sets. That is why the guest needs its own `completeGuestJoin`.

**3. A way for a carrier to say "my first state arrived" (G7).** `03Interfaces/BPI_WorldStateCarrier.h`, same shape as `BPI_JoinGateSource`:

```cpp
UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_WorldStateCarrier : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_WorldStateCarrier{
    GENERATED_BODY()

public:
    /** True once this carrier has received its first replicated state. Always true on the host. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Session")
    bool hasInitialState() const;
};
```

The GameState carriers (Time, Weather, Difficulty) implement it. A flag set in the first `OnRep_` does not work: a replicated value that equals its default is never sent, so no `OnRep_` runs. Difficulty defaults to Normal, so a Normal-difficulty world sends nothing and the guest's gate would wait out its 90 s timeout (G7). Give each carrier a server-set replicated `initialized` flag instead: false by default, set to true on the server in `BeginPlay`, and `hasInitialState_Implementation` returns it (on the host it is true at once). It replicates as a changed value, so it reaches every guest. The review notes that the Difficulty carrier takes its first value in client `BeginPlay`, which is the same trap. I did not open the three carriers. A carrier that does not implement the interface counts as ready and is logged once, so the guide never blocks on a class nobody adapted.

**The guest commands.**

```cpp
FS_SessionResult USessionSubsystem::joinSession(const FS_RoomInfo& room, const FString& password){
    USessionHandshakeSubsystem* handshake = getHandshake();
    if(handshake == nullptr || transport == nullptr){
        return FS_SessionResult::fail(T_Session_FailReason_PlatformError);
    }
    if(phase != E_SessionPhase::Idle){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase);
    }
    // A courtesy check before anything is sent: a list entry already shows the host's build (B05 3.4 step 1).
    FS_PeerBuildInfo roomBuild;
    roomBuild.buildNumber = room.buildNumber;
    roomBuild.contentHash = room.contentHash;
    const FGameplayTag mismatch = handshake->checkVersionCompatibility(roomBuild);
    if(mismatch.IsValid()){
        raiseLocalRefusal(mismatch);
        return FS_SessionResult::fail(mismatch);
    }
    joinPassword = password;
    joinRoute = E_JoinRoute::List;
    joinInviteSecret.Reset();
    return beginGuestJoin(room.roomId);
}

FS_SessionResult USessionSubsystem::joinByLink(const FString& link){
    FString linkRoom;
    FString linkSecret;
    if(!FSessionRules::parseInviteLink(link, linkRoom, linkSecret)){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase);   // PROPOSED: add Session.FailReason.BadLink if the screen needs its own text
    }
    joinPassword.Reset();
    joinRoute = E_JoinRoute::Link;
    joinInviteSecret = linkSecret;
    return beginGuestJoin(linkRoom);   // no list entry, so no courtesy check: the host's door still checks the build
}

FS_SessionResult USessionSubsystem::beginGuestJoin(const FString& targetRoomId){
    getHandshake()->refreshLocalIdentity();   // the first platform call of the co-op path
    TWeakObjectPtr<USessionSubsystem> weakThis(this);
    transport->joinRoom(targetRoomId, [weakThis, targetRoomId](bool ok, const FGameplayTag& failReason){
        USessionSubsystem* self = weakThis.Get();
        if(self == nullptr){
            return;
        }
        if(!ok){
            self->raiseLocalRefusal(failReason.IsValid() ? failReason : T_Session_FailReason_PlatformError.GetTag());
            self->resetAll();
            return;
        }
        self->roomId = targetRoomId;
        self->getHandshake()->setSessionMode(E_SessionMode::P2PCoop, false);
        self->bindTransport();
        self->sendClaimNow();   // a host still in the lobby answers NotAccepting: the guest then waits in the room
    });
    role = E_SessionRole::Guest;
    phase = E_SessionPhase::Lobby;   // for a guest: waiting or connecting
    return FS_SessionResult::ok();
}
```

`raiseLocalRefusal(tag)` builds an `FS_JoinValidationResult` with `allowed = false` and calls `handshake->receiveRemoteVerdict(...)`. That raises `Session.PeerJoinRejected` with `localToRejectedPeer = true`, which is what the join-failed screen of B17 listens to; the host-side listener of Step 9 ignores it.

```cpp
void USessionSubsystem::sendClaimNow(){
    USessionHandshakeSubsystem* handshake = getHandshake();
    TWeakObjectPtr<USessionSubsystem> weakThis(this);
    handshake->requestLocalAuthToken([weakThis](const FString& token){
        USessionSubsystem* self = weakThis.Get();
        if(self == nullptr || self->role != E_SessionRole::Guest){
            return;
        }
        UPlatformAuthProvider* provider = self->getHandshake()->getProvider();
        FS_JoinClaim claim;
        claim.peerId = self->getHandshake()->getLocalIdentity().primaryId;
        claim.authToken = token;
        claim.store = provider != nullptr ? provider->getStoreKind() : E_StoreKind::None;
        claim.storeAccountId = provider != nullptr ? provider->getLocalStoreAccountId() : FString();
        claim.buildInfo = self->getHandshake()->getLocalBuildInfo();
        claim.route = self->joinRoute;
        claim.inviteSecret = self->joinInviteSecret;
        claim.password = self->joinPassword;
        self->transport->sendClaim(claim);
        self->awaitingVerdict = true;
        self->armVerdictTimeout();   // verdictTimeoutSeconds, real time. On expiry: raiseLocalRefusal(Timeout), resetAll()
    });
}

void USessionSubsystem::onVerdictReceived(const FS_JoinVerdictPacket& verdict){
    if(role != E_SessionRole::Guest || !awaitingVerdict || verdict.peerId != USessionHandshakeSubsystem::normalizePeerId(getHandshake()->getLocalIdentity().primaryId)){
        return;   // a verdict nobody waited for, or one that names someone else's id: ignored (G16)
    }
    awaitingVerdict = false;
    cancelVerdictTimeout();
    if(!verdict.allowed){
        if(verdict.failReasonTag == T_Session_JoinFailReason_NotAccepting.GetTag() && phase == E_SessionPhase::Lobby && !isReconnecting()){
            waitingForStart = true;   // the host has not started yet: stay in the room, wait for onStartSignal
            return;
        }
        lastKeptUntilText = verdict.keptUntilText;   // the join-failed screen reads it for SessionFull
        raiseLocalRefusal(verdict.failReasonTag);
        if(!isReconnecting()){
            resetAll();
        }else{
            onReconnectTryFailed(verdict.failReasonTag);   // Step 15
        }
        return;
    }
    settings = verdict.settings;   // the only copy a guest ever gets (B20 5)
    waitingForStart = false;
    phase = E_SessionPhase::Starting;
    if(!isReconnecting() && getGameFlow()->beginGuestJoin().success){
        getLoading()->showLoading(T_Loading_Reason_JoinSession.GetTag());   // the cover of B16 3.2, with its six gates
    }
    startWorldStateWatch();
    if(APlayerController* controller = GetGameInstance()->GetFirstLocalPlayerController()){
        controller->ClientTravel(verdict.connectAddress, TRAVEL_Absolute);   // the engine door of Step 10 is next
    }
}

void USessionSubsystem::onStartSignal(const FString& connectAddress){
    if(role == E_SessionRole::Guest && waitingForStart){
        sendClaimNow();   // the host is ready: ask again
    }
}
```

When `isReconnecting()` the cover is already up (Step 15), so `showLoading` is not called twice.

**The six gates of `JoinSession` (B16 3.2).** Who opens which:

| Gate | Opened by |
| --- | --- |
| `MapLoaded` | B16 itself, after the map loads |
| `GroundReady` | B16 itself, after the pawn is ready |
| `SleepSkipDone` | B16 itself (`checkSleepSkipDone`) |
| `WorldStateReceived` | **B20**, the watch below |
| `PawnReady`, `CharacterRestored` | **B20**, on the host's "your restore is finished" call |

```cpp
bool USessionSubsystem::tickWorldState(float deltaTime){
    if(role != E_SessionRole::Guest || phase != E_SessionPhase::Starting){
        return false;   // short-lived: it runs only while a join is loading (Doc02 5)
    }
    if(!isWorldStateReceived()){
        return true;
    }
    getGameFlow()->raiseWorldRestored();   // the guest side of GameFlow.WorldRestored: carriers snap now. PROPOSED (G6). Verify its state guard
    getLoading()->openGate(T_Loading_Gate_WorldStateReceived.GetTag());   // check the variable name in T_LoadingScreenFramework.h
    reconnecting = false;
    phase = E_SessionPhase::Running;
    return false;
}

bool USessionSubsystem::isWorldStateReceived() const{
    const AAwakenGameState* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState<AAwakenGameState>() : nullptr;
    if(gameState == nullptr){
        return false;
    }
    return isCarrierReady(gameState->getTime()) && isCarrierReady(gameState->getWeather()) && isCarrierReady(gameState->getDifficulty());
}
```

The loading screen's own 90-second gate timeout is the safety net if a carrier never reports.

The host half of `PawnReady` and `CharacterRestored`. In `AAwakenGameMode::beginPlayerRestore`, after `restorePlayer` returns success for a controller that is not local:

```cpp
        if(!newPlayer->IsLocalController() && newPlayer->getSessionRelay() != nullptr){
            newPlayer->getSessionRelay()->clientPlayerRestoreFinished();
        }
```

The relay's `clientPlayerRestoreFinished_Implementation` calls `USessionSubsystem::notifyRestoreFinished()`, which opens `T_Loading_Gate_PawnReady` and `T_Loading_Gate_CharacterRestored`. B06 opens those two itself only for the local controller (`restorePlayer`), which is why a guest never got them.

**Known limit (PROPOSED, flag to the designer).** A guest who waits in the lobby with a wrong password learns it only when the host starts, because the door answers `NotAccepting` before it looks at the password (B20 3.2). If that is too late, move the password check above the phase check for phases Lobby and Starting in `handleClaim`.

**Check:** (1) A guest on the Null transport joins a Running host and ends with phase Running, the cover gone and `ReadyForGameplay` raised once on the guest. (2) Join while the host is in Lobby: `isWaitingForStart()` is true, then the guest joins when the host starts. (3) A version mismatch raises `Session.PeerJoinRejected` with `localToRejectedPeer = true` on the guest and the host never sees the claim. (4) Remove the `WorldStateReceived` call: the cover times out with the B16 error, which proves that gate is the one holding it.

## Step 13. Leaving: one pipeline

This is the heart of B20 (3.6). Leaving by choice and losing the connection take the same path (G4). The path runs **once per leaving connection**, at the first of three events:

| Event | Who calls it |
| --- | --- |
| The host drops a connection | `kickPlayer` (remove, ban, a newer connection of the same identity, a failed restore). It runs the leave, then the engine kick |
| The engine takes the pawn from the controller | `AAwakenPlayerController::PawnLeavingGame` |
| The engine removes the controller | `AAwakenGameMode::Logout` |

All three call `runLeave`, which is idempotent. Whichever comes first does the work while the pawn is still the player's. The others find `leavesDone` and return. So the order of the events does not matter, and nothing here depends on it.

**Why it has to run early.** It is not only the cleanups that need the pawn. `UGameFlowPositionSaveParticipant::getSnapshotForSave_Implementation` reads `playerState->GetPawn()` and, when that is null, returns `false`, so Save carries the **previous file's position forward**. If the capture waited for `Logout` and `PawnLeavingGame` had already detached the pawn, a returning guest would respawn at the position of their last save, not where they left. That would break the point of the hold (B20 3.8). Carry's cleanup also finds the pawn through the PlayerState (`UCarryComponent::findFor` uses `player->GetPawn()`).

### 13.0 Two changes outside B20, first

**Save (R13): `storeHeldCharacter` says whether it stored.** It returned `void` and silently stored nothing for a player whose join restore had not finished (R13 3.3), so a slot could be marked `Away` with no hold behind it. In `SaveSubsystem.h` replace the declaration:

```cpp
    /** True when a held state now exists for this player. False when this is not the host, the player's join restore had not finished (R13 3.3), or the capture failed. */
    UFUNCTION(BlueprintCallable, Category = "Save") bool storeHeldCharacter(APlayerState* player);   // Step 9, B20 calls on drop
```

In `SaveSubsystem.cpp` only the return type and the four returns change:

```cpp
bool USaveSubsystem::storeHeldCharacter(APlayerState* player){
    if(!isHostOrOffline() || !player){
        return false;
    }
    pinnedRestores.Remove(TWeakObjectPtr<APlayerState>(player));   // a restore in progress ends with the player

    // A player who dropped before their join restore finished has no held state (Doc R13 3.3). B20 reads the false: no Away slot, no kept pawn.
    if(!restoredPlayers.Contains(TWeakObjectPtr<APlayerState>(player))){
        return false;
    }

    FS_HeldCharacter held;
    UAwakenCharacterSave* characterSave = nullptr;
    if(!captureCharacterFile(player, committedCounter, held.header, characterSave)){
        return false;
    }

    held.save.Reset(characterSave);
    held.expiresAtRealTime = nowSeconds() + UAwakenSaveSettings::get()->awayHoldSeconds;
    // The same exclusions apply to the state the player was in when they dropped. They still return to this live
    // state inside the hold, but it is never written over their previous file.
    held.keepPreviousFile = shouldKeepPreviousFile(player);
    const FString identity = held.header.playerIdentity;   // copied first: the next line moves Held
    heldStates.Add(identity, MoveTemp(held));
    clearPlayerRestored(player);   // the player is gone: their mark must not outlive their PlayerState
    return true;
}
```

There is no other caller in the project. Extend the existing held-state test with two cases: a player that was never marked restored returns `false` and `heldStates` is unchanged; a restored player returns `true`.

**`AwakenGameMode.cpp`, `beginPlayerRestore`: the fifth `TODO_B20`.** Replace the last two lines of the function (the comment and the `KickPlayer`):

```cpp
    // A remote guest who cannot be restored does not join. The host's world is fine.
    if(USessionSubsystem* session = getSession()){
        session->kickPlayer(player, E_LeaveCause::RestoreFailed, result.failReasonTag);   // no hold, no pawn, no Away row. The guest's join screen shows the reason (Step 16)
        return;
    }
    GameSession->KickPlayer(player, FText::FromString(result.failReasonTag.ToString()));   // no session subsystem: the dev door
```

### 13.1 The pipeline

**Order inside the leave, and why it matters.**

1. Find the cause: forced by the host (Removed, Banned, a newer connection, RestoreFailed), announced by the guest (LeftByChoice), otherwise ConnectionLost.
2. Broadcast `Session.PlayerLeft`. Every framework that holds something for this player cleans up now, synchronously.
3. Only then capture the held state, so it sees the bag after crafting returned its staged items and after the carried item was dropped. `storeHeldCharacter` says whether it stored one.
4. Update the slot from that answer: `Away` when a hold exists, otherwise **no slot at all**.
5. Decide the pawn, from the same answer.
6. Release the platform peer, refresh the room.

```cpp
bool USessionSubsystem::handleLeaving(APlayerController* controller){
    return runLeave(controller, nullptr, FGameplayTag());
}

bool USessionSubsystem::runLeave(APlayerController* controller, const E_LeaveCause* forcedCause, const FGameplayTag& detail){
    if(role != E_SessionRole::Host || phase == E_SessionPhase::Ending || controller == nullptr || controller->PlayerState == nullptr || controller->IsLocalController()){
        return false;   // not ours: the GameMode runs the plain cleanups and the engine its plain pawn handling. The host's own leave is Step 16
    }
    if(leavesDone.Contains(controller)){
        return true;    // the kick, PawnLeavingGame and Logout all call this: the first one did the work
    }
    APlayerState* playerState = controller->PlayerState;
    const FS_PlayerIdentity identity = getIdentityOf(playerState);
    if(!identity.isValid()){
        return false;   // never admitted: nothing was created for it, and the plain cleanups find nothing to undo
    }
    for(auto it = leavesDone.CreateIterator(); it; ++it){
        if(!it->IsValid()){
            it.RemoveCurrent();   // controllers that are gone
        }
    }
    leavesDone.Add(controller);
    const FString id = USessionHandshakeSubsystem::normalizePeerId(identity.primaryId);

    E_LeaveCause cause = E_LeaveCause::ConnectionLost;
    if(forcedCause != nullptr){
        cause = *forcedCause;
    }else if(announcedLeaves.Remove(controller) > 0){
        cause = E_LeaveCause::LeftByChoice;
    }

    FS_PlayerSlot& slot = slots.FindOrAdd(id);
    slot.identityId = id;
    slot.displayName = playerState->GetPlayerName();

    // 2. The cleanups. Synchronous, and the pawn is still the player's.
    raisePlayerMessage(T_Session_PlayerLeft, slot, cause, playerState, detail);

    // 3. The held state, with the pawn's position in it.
    bool holdStored = false;
    if(cause == E_LeaveCause::LeftByChoice || cause == E_LeaveCause::ConnectionLost){
        holdStored = getSave()->storeHeldCharacter(playerState);   // R13 3.3
    }else if(cause != E_LeaveCause::RestoreFailed){
        getSave()->discardHeldCharacter(id);   // a removed or banned player keeps no hold
    }                                          // RestoreFailed: Save owns whatever it holds, B20 does not touch it (question 7)

    // 4. The slot follows the answer. No hold, no Away row, and so no "kept until" message that is not true.
    if(holdStored){
        slot.state = E_SlotState::Away;
        slot.stateUntilRealTime = FPlatformTime::Seconds() + UAwakenSaveSettings::get()->awayHoldSeconds;   // G10: one value
        slot.playerState = nullptr;
        armHoldTimer(id);
    }else{
        slots.Remove(id);   // slot is dangling from here: do not use it again
        disarmHoldTimer(id);
        removeKeptPawn(id);
    }

    // 5. The pawn, while the controller still has it.
    if(APawn* pawn = controller->GetPawn()){
        const AAwakenPlayerState* awakenState = Cast<AAwakenPlayerState>(playerState);   // getLifeState is marked TEMPORARY until B02
        const bool isDowned = awakenState != nullptr && awakenState->getLifeState() == E_PlayerLifeState::Downed;
        if(FSessionRules::shouldKeepPawn(cause, holdStored, isDowned)){
            noteKeptPawn(id, pawn, isDowned);
            controller->UnPossess();   // the pawn stays in the world and takes no input
        }else{
            pawn->Destroy();
        }
    }

    // 6. Release the peer, unless a newer connection of the same identity is already admitted: releasePeer ends the platform session of this id, and that session is theirs now.
    if(findOtherControllerWithIdentity(id, controller) == nullptr){
        getHandshake()->releasePeer(id);
    }
    refreshRoom();
    return true;
}
```

`raisePlayerMessage` has an optional last parameter, `const FGameplayTag& detail`. A valid `detail` becomes the message's `reasonTag`; otherwise the cause maps as before (`LeftByChoice` gives an invalid tag, the others `Session.EndReason.ConnectionLost`, `Removed`, `Banned`). `RestoreFailed` always arrives with the failure tag as `detail`.

**The kick.** Every host-side drop goes through this one function. It runs the leave before the engine kick, because `KickPlayer` destroys the pawn (*Verify*), and the cleanups and the capture need it:

```cpp
void USessionSubsystem::kickPlayer(APlayerController* controller, E_LeaveCause cause, const FGameplayTag& reason){
    if(controller == nullptr){
        return;
    }
    runLeave(controller, &cause, reason);
    UWorld* world = controller->GetWorld();
    AGameModeBase* gameMode = world != nullptr ? world->GetAuthGameMode() : nullptr;
    if(gameMode != nullptr && gameMode->GameSession != nullptr){
        gameMode->GameSession->KickPlayer(controller, FText::FromString(reason.ToString()));   // the guest gets the reason as the kick text (G8)
    }
}
```

`noteLeaveAnnounced(controller)` is `announcedLeaves.Add(controller);`.

**The pawn helpers.**

```cpp
void USessionSubsystem::noteKeptPawn(const FString& id, APawn* pawn, bool isDowned){
    removeKeptPawn(id);   // never two
    keptPawns.Add(id, pawn);
    if(isDowned){
        return;           // a Downed pawn waits for the hold to end: teammates may still revive it (B02 3.5)
    }
    pawnTimers.Add(id, FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USessionSubsystem::onPawnGraceExpired, id), UAwakenSessionSettings::get()->dropGraceSeconds));
}

bool USessionSubsystem::onPawnGraceExpired(float deltaTime, FString id){
    pawnTimers.Remove(id);   // this ticker is finishing: drop its handle first, so removeKeptPawn does not remove it again
    removeKeptPawn(id);
    return false;            // one shot
}

void USessionSubsystem::removeKeptPawn(const FString& id){
    if(FTSTicker::FDelegateHandle* handle = pawnTimers.Find(id)){
        FTSTicker::GetCoreTicker().RemoveTicker(*handle);
        pawnTimers.Remove(id);
    }
    TWeakObjectPtr<APawn> pawn;
    if(keptPawns.RemoveAndCopyValue(id, pawn) && pawn.IsValid()){
        pawn->Destroy();
    }
}
```

**The hold timer.** Real time, `awayHoldSeconds`. Save enforces the same time itself (`expiresAt` in the held state), so the two cannot disagree.

```cpp
void USessionSubsystem::armHoldTimer(const FString& id){
    disarmHoldTimer(id);
    holdTimers.Add(id, FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USessionSubsystem::onHoldExpired, id), UAwakenSaveSettings::get()->awayHoldSeconds));
}

void USessionSubsystem::disarmHoldTimer(const FString& id){
    if(FTSTicker::FDelegateHandle* handle = holdTimers.Find(id)){
        FTSTicker::GetCoreTicker().RemoveTicker(*handle);
        holdTimers.Remove(id);
    }
}

bool USessionSubsystem::onHoldExpired(float deltaTime, FString id){
    holdTimers.Remove(id);
    const FS_PlayerSlot* slot = slots.Find(id);
    if(slot != nullptr && slot->state == E_SlotState::Away){
        slots.Remove(id);
        removeKeptPawn(id);
        refreshRoom();
    }
    return false;
}
```

**The listener that does the cleanups.** B20 does not call other frameworks. The project's GameMode is the one place that already knows all of them (B19), so it holds the listener. Register in `AAwakenGameMode::BeginPlay` with the same `RegisterListener` call the Cinematic wiring uses:

```cpp
void AAwakenGameMode::onSessionPlayerLeft(FGameplayTag channel, const FS_SessionPlayerMessage& message){
    if(APlayerState* player = message.playerState.Get()){
        runLeaveCleanups(player);
    }
}

void AAwakenGameMode::runLeaveCleanups(APlayerState* player){
    // Order matters. Interaction first (frees holds and locks), then crafting (returns staged items to the bag),
    // then carry (drops the carried item where the player stood), then the rest. Each call is idempotent.
    if(APawn* pawn = player->GetPawn()){
        if(UInteractionComponent* interaction = pawn->FindComponentByClass<UInteractionComponent>()){
            interaction->onPlayerLeft();
        }
    }
    UBFL_Crafting::handlePlayerLeft(player);
    UBFL_Carry::handlePlayerLeft(player);
    UBFL_Inventory::handlePlayerLeft(player);
    if(UTimeSubsystem* time = GetWorld()->GetSubsystem<UTimeSubsystem>()){
        time->cancelSleepWait(player);   // a group skip stops waiting for someone who is gone
    }
    if(UCinematicSubsystem* cinematic = GetWorld()->GetSubsystem<UCinematicSubsystem>()){
        cinematic->handlePlayerLeft(player);
    }
}
```

The cleanups take the PlayerState and find the pawn through it, so they work as long as they run before the pawn is detached. That is what `runLeave` guarantees. Their signatures do not change, because that would edit three other frameworks. If you would rather have them take the pawn, add overloads there and pass `controller->GetPawn()` into the message instead.

**`Logout`.** Delete the three stand-in blocks and write:

```cpp
void AAwakenGameMode::Logout(AController* exiting){
    USessionSubsystem* session = getSession();
    APlayerController* controller = Cast<APlayerController>(exiting);
    const bool handled = session != nullptr && controller != nullptr && session->handleLeaving(controller);
    if(!handled && exiting != nullptr && exiting->PlayerState != nullptr){
        runLeaveCleanups(exiting->PlayerState);   // dev door, offline, the host itself, or phase Ending: what the stand-ins did
    }
    Super::Logout(exiting);
}
```

Check the exact component and subsystem types against the stand-ins you are deleting. They are the source of truth for those lines. On the dev door (`DevAdmitAll 1`, no host role) the plain cleanups still run at `Logout`, after the pawn may be gone. That is what the stand-ins did before, and it is a developer path only.

**`PawnLeavingGame`.** Override it on the controller (*Verify* that 5.8 declares it `virtual` and that the default destroys the pawn):

```cpp
void AAwakenPlayerController::PawnLeavingGame(){
    USessionSubsystem* session = USessionSubsystem::get(this);
    // Only when this controller is going away. If 5.8 also calls PawnLeavingGame for a live controller (during a travel, say),
    // that must not count as a leave. Verify IsActorBeingDestroyed() is already true here.
    if(session != nullptr && IsActorBeingDestroyed() && session->handleLeaving(this)){
        return;   // the session ran the whole leave and dealt with the pawn: kept it frozen, or destroyed it
    }
    Super::PawnLeavingGame();
}
```

**What happens to the pawn.** `FSessionRules::shouldKeepPawn`, tested in Step 5:

| Cause | Hold stored | Life state | Keep the pawn? |
| --- | --- | --- | --- |
| Removed, Banned, RestoreFailed | any | any | No. Removed at once, a Downed one too (B20 3.7) |
| any | No | any | No. Nothing will come back for it |
| LeftByChoice | Yes | Downed | Yes (B02 3.5; teammates may still revive) |
| LeftByChoice | Yes | otherwise | No. Removed after the cleanups and the capture |
| ConnectionLost | Yes | Downed | Yes, until the hold ends |
| ConnectionLost | Yes | otherwise | Yes, frozen, for `dropGraceSeconds`; then removed |

`removeKeptPawn(id)` destroys the kept pawn at once. It is called when the same identity logs in again (Step 10), when the hold ends, and when an `Away` player is removed (Step 14). Everything about a Downed player's bleed-out, revival and the bag while away belongs to B02. Until B02 is built, a Downed pawn simply stays until the hold timer ends.

**Check (needs a host in role Host: use `Awaken.Session.DevHost` from Step 21):**

| # | Do | Expect |
| --- | --- | --- |
| 1 | Guest carries an item, leaves | The item is on the ground where the guest stood; the host log shows the order Interaction, Crafting, Carry, Inventory, Time, Cinematic |
| 2 | Guest has a crafting window open with staged items, leaves | The items are back in the bag in the held state |
| 3 | Two players, one in a group sleep skip, one leaves | The skip finishes without them |
| 4 | Guest presses Exit Server | Pawn removed at once; `lookupCharacter` gives `ReturningPlayer`; the slot is `Away` |
| 5 | **Position.** The guest walks far from its last save point and presses Exit Server, then returns inside the hold | The host log shows `Session.PlayerLeft`, then the capture, and only then the pawn going. The guest spawns **where it left**, not at the position of the last save |
| 6 | Kill the guest process | The pawn stays frozen `dropGraceSeconds`, then is gone; the slot is `Away`; on return the position is again where it dropped |
| 7 | Guest returns inside the hold | The restore trace shows the `HeldState` source; **one pawn only** (the frozen one is removed at login) |
| 8 | Set `awayHoldSeconds` to 20 for the test, wait | Slot gone; `lookupCharacter` falls back to the file |
| 9 | Eight connected plus one `Away`; the `Away` player returns | `SessionFull` with the keep-until time; the hold is not cancelled |
| 10 | Guest Downed leaves | Pawn stays (until B02 exists) |
| 11 | **No hold, no Away.** A guest joins and its process is killed while its cover is still up, before `CharacterRestored` opens | The host has **no slot** for it (no `Away` row, `getConnectedPlayers` has none) and no kept pawn; `Session.PlayerLeft` was raised once |
| 12 | **Failed restore.** Make the guest's restore fail (for example corrupt its Character file in the host's save folder) | Host: `Session.PlayerLeft` with `cause = RestoreFailed` and `reasonTag` = the failure tag, no slot, no pawn. Guest: the join-failed screen with that reason, not "session ended" (Step 16) |
| 13 | **Superseded connection.** The same identity joins twice | The old connection is kicked after its state was captured; the new one restores at the old position; one pawn only; the new connection's platform session is not ended (step 6 of the leave) |
| 14 | Host removes a guest who is carrying an item | The item is on the ground, the pawn and the slot are gone, no held state exists |
| 15 | **Order.** Put a log on the first line of `runLeave`. Kill a guest, press Exit Server, and remove a guest | Note which of kick, `PawnLeavingGame`, `Logout` reached it first each time. Checks 1, 4, 5 and 14 must pass in every order you see. This is the check that tells you which of the engine's call orders is real |
| 16 | Run the table again with `DevAdmitAll 1` and no `DevHost` | The old stand-in behaviour: cleanups run, no hold |

## Step 14. Remove and ban

`removePlayer(id)` and `banPlayer(id)` (B20 3.7). Both are host only; the id must be in `slots` or in the lobby member list, otherwise `UnknownPlayer`.

```cpp
FS_SessionResult USessionSubsystem::removePlayer(const FString& identityId){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost);
    }
    return removeInternal(USessionHandshakeSubsystem::normalizePeerId(identityId), E_LeaveCause::Removed);
}

FS_SessionResult USessionSubsystem::removeInternal(const FString& id, E_LeaveCause cause){
    const FGameplayTag reason = cause == E_LeaveCause::Banned ? T_Session_EndReason_Banned.GetTag() : T_Session_EndReason_Removed.GetTag();
    if(phase == E_SessionPhase::Lobby){
        transport->kickFromRoom(id, reason);   // the world does not exist yet: remove from the room only
        return FS_SessionResult::ok();
    }
    if(APlayerController* controller = findControllerWithIdentity(id)){
        kickPlayer(controller, cause, reason);   // Step 13: the leave first (cleanups, no hold, no kept pawn), then the connection closes. The guest gets the reason as the kick text (G8)
        
        return FS_SessionResult::ok();
    }
    if(slots.Contains(id)){   // an Away player: there is no connection, only a hold to end
        disarmHoldTimer(id);
        getSave()->discardHeldCharacter(id);
        slots.Remove(id);
        removeKeptPawn(id);
        refreshRoom();
        return FS_SessionResult::ok();
    }
    return FS_SessionResult::fail(T_Session_FailReason_UnknownPlayer);
}
```

`banPlayer(id)` adds the id to `bannedIds` (and to `lobbyBans` in the Lobby phase) **first**, then calls `removeInternal(id, Banned)`. Order matters: with the id banned before the kick, a rejoin attempt cannot slip in between.

> **Correction to Step 10.** Server-started ends all use the kick text (G8), so `clientSessionEnded` on the relay is not needed. Delete it.

**Check:** (1) Remove in the lobby: the guest gets `Session.Removed` with `EndReason.Removed` and can join again. (2) Remove in the world: the kick text carries the tag, the guest raises `Session.Removed` then `Session.Ended`, nothing is held, a Downed pawn is gone, and the player may rejoin at once. (3) Ban: the same, and the rejoin gets `Banned` at the door. (4) Ban an `Away` player: the slot and the held state are gone. (5) Unban, then the player can join.

**Check (6):** Remove a guest who carries an item and stands far from the last save: the item is on the ground, the pawn is gone, the slot is gone and `lookupCharacter` does not report a held state.

## Step 15. A dropped connection and the reconnect (guest)

The guest tries up to `reconnectTries` times, `reconnectWaitSeconds` apart, with the `Reconnecting` overlay up. After the last failure the overlay offers Leave Server (B20 3.8).

**Detect it.** Register in `Initialize`: `GEngine->OnNetworkFailure().AddUObject(this, &USessionSubsystem::onNetworkFailure);` (the signature is world, net driver, failure type, error string; *Verify*, and remove it in `Deinitialize`, the way the loading subsystem handles `OnTravelFailure`).

```cpp
void USessionSubsystem::onNetworkFailure(UWorld* world, UNetDriver* driver, ENetworkFailure::Type failureType, const FString& errorString){
    if(role != E_SessionRole::Guest || endHandled){
        return;   // an explicit end already arrived through the kick text
    }
    const FGameplayTag text = FGameplayTag::RequestGameplayTag(FName(*errorString), false);
    if(phase == E_SessionPhase::Starting && text.IsValid()){
        raiseLocalRefusal(text);   // the engine door of Step 10 refused: NotAccepting, Banned, SessionFull
        resetAll();
        return;
    }
    if(phase == E_SessionPhase::Starting){
        raiseLocalRefusal(T_Session_JoinFailReason_Timeout.GetTag());
        resetAll();
        return;
    }
    if(phase == E_SessionPhase::Running){
        beginReconnect();
    }
}
```

**Stop the engine's default.** After `OnNetworkFailure` the engine decides where to send the client. Its default is the default map, which would drop the overlay. The project has no custom GameInstance today (none is in the zip). Read `UEngine::HandleNetworkFailure` and `HandleNetworkFailure_NotifyGameInstance` in 5.8. If a `UGameInstance` virtual can report "handled", add `UAwakenGameInstance`, override it to return true while `isReconnecting()`, and set it in Project Settings > Maps & Modes. **If no such hook exists**, let the engine take the guest to the menu and run the same loop from there: the Reconnecting overlay lives on the Menu layer, and `joinSession` is called again with the stored room id. Both routes give the same result for the player, because the pawn is already in hold on the host (G5).

**The loop.**

```cpp
void USessionSubsystem::beginReconnect(){
    reconnecting = true;
    reconnectAttempt = 0;
    scheduleReconnectTry();
}

void USessionSubsystem::scheduleReconnectTry(){
    const UAwakenSessionSettings* data = UAwakenSessionSettings::get();
    FS_SessionReconnectMessage message;
    message.maxAttempts = data->reconnectTries;
    if(reconnectAttempt >= data->reconnectTries){
        message.attempt = reconnectAttempt;
        getMessages()->BroadcastMessage(T_Session_ReconnectFailed, message);   // the overlay now offers Leave Server
        return;
    }
    reconnectAttempt++;
    message.attempt = reconnectAttempt;
    getMessages()->BroadcastMessage(T_Session_Reconnecting, message);
    reconnectTimer = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USessionSubsystem::onReconnectTimer), data->reconnectWaitSeconds);
}

bool USessionSubsystem::onReconnectTimer(float deltaTime){
    reconnectTimer.Reset();
    // Same identity, the door runs again. The password is not asked again: the host has this identity in its roster (Step 9, isReturning).
    joinRoute = E_JoinRoute::List;
    joinPassword.Reset();
    transport->joinRoom(roomId, [weakThis = TWeakObjectPtr<USessionSubsystem>(this)](bool ok, const FGameplayTag& failReason){
        if(USessionSubsystem* self = weakThis.Get()){
            if(ok){
                self->sendClaimNow();
            }else{
                self->onReconnectTryFailed(failReason);
            }
        }
    });
    return false;
}

void USessionSubsystem::onReconnectTryFailed(const FGameplayTag& reason){
    // Final reasons end it at once. Anything else is one more failed try.
    if(reason == T_Session_JoinFailReason_Banned.GetTag() || reason == T_Session_JoinFailReason_VersionMismatch.GetTag()){
        reconnectAttempt = UAwakenSessionSettings::get()->reconnectTries;
    }
    scheduleReconnectTry();
}
```

If the verdict is `allowed`, `onVerdictReceived` of Step 12 calls `ClientTravel`, the world loads, the host's door admits the identity (its old connection is already in hold), the restore runs from the held state, and the cover shows `JoinSession` again. `reconnecting` is cleared in `tickWorldState`.

The overlay's Leave Server button calls `leaveSession()`. An explicit end that arrives while reconnecting (`handleKickedByHost`) cancels the loop (`reconnectTimer` removed, `reconnecting = false`).

**Check:** (1) Block the host's network for 2 seconds: the guest shows `Session.Reconnecting` 1/3, reconnects, the host has one pawn for it, and the held state was used. (2) Keep it blocked: 1/3, 2/3, 3/3, then `Session.ReconnectFailed`, and Leave Server returns to the menu with no cover. (3) The host presses Exit Server while a guest is mid-retry: the guest gets `Ended(HostQuit)` and stops retrying. (4) A refused engine join shows the right reason, not a timeout.

## Step 16. Host leaves, guest leaves, session ends

**Exit Server, host.** B20 3.9. The host may not leave with saves pending; it may choose to leave anyway.

The rule of the module applies (validate first, change state last), so `endSession` checks everything that can refuse **before** it touches anything. The first version of this step tore the session down (kicked everyone, closed the room, went offline) and only then asked Game Flow to leave. Game Flow refuses unless its state is `InGame`, so a host leaving from the lobby, or while the world loads, lost the room and then got a failure.

```cpp
FS_SessionResult USessionSubsystem::endSession(FGameplayTag reason){
    // 1. Validate. Nothing is torn down until every refusal has been checked.
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost);
    }
    if(phase == E_SessionPhase::Idle || phase == E_SessionPhase::Ending){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase);
    }
    if(phase == E_SessionPhase::Starting){
        return FS_SessionResult::fail(T_GameFlow_FailReason_Busy.GetTag());   // the world is loading and cannot be left half way (B06's reason, forwarded)
    }
    const bool leaveAnyway = leaveAnywayConfirmed;
    const bool inWorld = phase == E_SessionPhase::Running;
    if(inWorld){
        if(!leaveAnyway && getSave()->hasPendingSaves()){
            return FS_SessionResult::fail(T_Session_FailReason_SavesPending);   // the screen shows SavesPendingPrompt: Cancel or Leave anyway
        }
        const FGameplayTag blocked = getGameFlow()->canReturnToMainMenu(leaveAnyway);
        if(blocked.IsValid()){
            return FS_SessionResult::fail(blocked);   // not InGame (a handover or a Start Again is running), or not the authority
        }
    }

    // 2. Commit. From here the session is going, whatever happens next.
    phase = E_SessionPhase::Ending;   // runLeave returns false: everyone is going, nobody gets a hold
    if(inWorld){
        // Copy the list first: KickPlayer destroys controllers, and destroying while iterating can skip one.
        TArray<TWeakObjectPtr<APlayerController>> guests;
        for(FConstPlayerControllerIterator it = GetWorld()->GetPlayerControllerIterator(); it; ++it){
            APlayerController* controller = it->Get();
            if(controller != nullptr && !controller->IsLocalController()){
                guests.Add(controller);
            }
        }
        AGameModeBase* gameMode = GetWorld()->GetAuthGameMode();
        for(const TWeakObjectPtr<APlayerController>& guest : guests){
            if(guest.IsValid() && gameMode != nullptr && gameMode->GameSession != nullptr){
                gameMode->GameSession->KickPlayer(guest.Get(), FText::FromString(reason.ToString()));   // G8: the reason is the kick text
            }
        }
    }
    transport->closeRoom(reason);
    getHandshake()->setSessionMode(E_SessionMode::Offline, false);
    resetAll();   // also clears leaveAnywayConfirmed
    if(!inWorld){
        return FS_SessionResult::ok();   // the lobby: the host is in the menu already, there is no world to leave
    }
    const FS_GameFlowResult left = getGameFlow()->returnToMainMenu(leaveAnyway);
    return left.success ? FS_SessionResult::ok() : FS_SessionResult::fail(left.failReasonTag);
}
```

`leaveSession()` is the single button: for a host it calls `endSession(T_Session_EndReason_HostQuit)`. The "Leave anyway" answer is **one use**:

```cpp
FS_SessionResult USessionSubsystem::leaveSessionAnyway(){
    leaveAnywayConfirmed = true;
    const FS_SessionResult result = leaveSession();
    leaveAnywayConfirmed = false;   // a refusal such as Busy must not leave the prompt switched off for the next press
    return result;
}
```

Two things to know about the new order:

- **Step 18 (handover)** calls `endSession(T_Session_EndReason_HostHandover)` after a verified copy. It goes through the same `canReturnToMainMenu` test. Game Flow must still be `InGame` at that moment. If it is not, the handover fails with `Busy` and the session goes on, which is what the spec's "ends only after a verified copy" wants, instead of ending half way.
- **Leave anyway with a write in flight.** The guests are kicked at once. The host stays in its world, as an offline session with no guests, until the running write finishes and Game Flow opens the menu. Nothing can start a new join in that time: the door answers `NotAccepting` because the role is `None`.

**B06 change: `canReturnToMainMenu` and `returnToMainMenu(bool leaveAnyway)`.** The first lets B20 ask whether the leave can start without starting it. The second replaces the earlier version of this step: the project's `whenSaveIsIdle` already calls `cancelPendingRequests()` and waits for the write in flight, so an explicit cancel is redundant.

`GameFlowSubsystem.h`, replace the `returnToMainMenu` declaration and add the query:

```cpp
    UFUNCTION(BlueprintCallable, Category = "GameFlow") FS_GameFlowResult returnToMainMenu(bool leaveAnyway = false);   // the default keeps every existing caller compiling
    /** QUERY. An invalid tag means returnToMainMenu(leaveAnyway) would start now. B20 asks it BEFORE it tears a session down. leaveAnyway skips the pending-saves test. */
    FGameplayTag canReturnToMainMenu(bool leaveAnyway) const;
```

`GameFlowSubsystem.cpp`. The body is the existing one with the three guards moved into the query, the save wait added, and the `showCover(TEXT("Loading.Reason.WorldToMenu"))` line **deleted** (conflict 1):

```cpp
FGameplayTag UGameFlowSubsystem::canReturnToMainMenu(bool leaveAnyway) const{
    if(!isHostOrOffline()){
        return T_GameFlow_FailReason_NotAuthority.GetTag();   // a guest leaves through Doc B20
    }
    if(state != E_GameFlowState::InGame){
        return T_GameFlow_FailReason_Busy.GetTag();
    }
    if(!leaveAnyway && getSave()->hasPendingSaves()){
        return T_Save_FailReason_SaveInProgress.GetTag();   // quitting loses unsaved progress with no warning (3.9, Index A50)
    }
    return FGameplayTag();
}

FS_GameFlowResult UGameFlowSubsystem::returnToMainMenu(bool leaveAnyway){
    const FGameplayTag blocked = canReturnToMainMenu(leaveAnyway);
    if(blocked.IsValid()){
        return FS_GameFlowResult::fail(blocked);
    }
    USaveSubsystem* save = getSave();
    if(save->hasPendingSaves()){
        // Only reachable with leaveAnyway (B20 3.9). whenSaveIsIdle drops the requests that only wait, lets the running write finish (R13 3.4), then runs this.
        whenSaveIsIdle([this](){
            returnToMainMenu(false);
        });
        return FS_GameFlowResult::ok();
    }
    save->unloadSlot();
    save->clearAllRestoreMarks();
    activeSlot = FS_ActiveSlotInfo();
    setState(E_GameFlowState::Loading);
    openMainMenuLevel();
    return FS_GameFlowResult::ok();
}
```

The `TODO_B20` comment above the old pending-saves guard goes away with it. `getSave()` is already `const` in the header. Two things to check on the project's side:

- `whenSaveIsIdle` ends in `failLoad(T_Save_FailReason_SaveInProgress, true)` when `saveIdleWaitSeconds` runs out. That is written for a load. In the leave path the state is still `InGame` at that moment, so read `failLoad` and confirm it does something sensible there (it should end at the menu with the reason, not leave a stuck world).
- The deferred call's result is ignored. If the state changed during the wait, the second `returnToMainMenu(false)` returns a failure nobody sees. In practice the session is already gone, so the state cannot change except through `failLoad`.

**Exit Game, host.** Bind `FCoreDelegates::OnPreExit` in `Initialize` to a best-effort `transport->closeRoom(HostQuit)`. Guests that never get a reason fall into Step 15 and fail after their tries with `ConnectionLost`.

**Guest.** `leaveSession()` for a guest:

```cpp
    if(phase == E_SessionPhase::Lobby){        // still in the room: no world to leave
        transport->leaveRoom();
        resetAll();
        return FS_SessionResult::ok();
    }
    if(APlayerController* controller = GetGameInstance()->GetFirstLocalPlayerController()){
        if(controller->getSessionRelay() != nullptr){
            controller->getSessionRelay()->serverAnnounceLeave();   // best effort: if it is lost, the host just sees ConnectionLost
        }
    }
    finishAsGuest(FGameplayTag());
    return FS_SessionResult::ok();
```

**The kick text on the guest.** Two kinds of tag arrive as the kick text. An *end reason* (`Session.EndReason.*`: the host quit, you were removed or banned) is a session that ended. Anything else is the host admitting the connection and then refusing it, which today is a restore that failed (Step 13, check 12). To the player that is a join that failed, not a session that ended, and it needs the join-failed screen:

```cpp
static bool isEndReasonTag(const FGameplayTag& tag){
    static const FGameplayTag root = FGameplayTag::RequestGameplayTag(TEXT("Session.EndReason"), false);   // the implicit parent of the six EndReason tags. Verify
    return root.IsValid() && tag.MatchesTag(root);
}

void USessionSubsystem::handleKickedByHost(const FGameplayTag& reason){
    if(role != E_SessionRole::Guest){
        return;
    }
    endHandled = true;
    cancelReconnect();
    if(reason.IsValid() && !isEndReasonTag(reason)){
        raiseLocalRefusal(reason);       // Session.PeerJoinRejected: the join-failed screen, the same call Step 15 uses for a refusal while Starting
        finishAsGuest(FGameplayTag());   // no last end reason: it was not a session
        return;
    }
    const FGameplayTag finalReason = reason.IsValid() ? reason : T_Session_EndReason_ConnectionLost.GetTag();
    FS_SessionEndedMessage message;
    message.reasonTag = finalReason;
    if(finalReason == T_Session_EndReason_Removed.GetTag() || finalReason == T_Session_EndReason_Banned.GetTag()){
        getMessages()->BroadcastMessage(T_Session_Removed, message);
    }
    getMessages()->BroadcastMessage(T_Session_Ended, message);
    lastEndReason = finalReason;   // the main menu reads it after the level change (getLastEndReason)
    finishAsGuest(finalReason);
}

void USessionSubsystem::finishAsGuest(const FGameplayTag& reason){
    transport->leaveRoom();
    getHandshake()->setSessionMode(E_SessionMode::Offline, false);
    resetAll();
    getGameFlow()->leaveAsGuest();   // Step 12. No cover
}
```

The join-failed screen (B17) needs a text for any tag a restore can fail with (the `Save.FailReason.*` and `GameFlow.FailReason.*` families). Give it a generic fallback line for a tag it does not know, so the guest never sees a raw tag. Make sure nothing that listens to `Session.PeerJoinRejected` on the guest also calls `resetAll()` or `leaveAsGuest()` a second time.

Add `UFUNCTION(BlueprintPure) FGameplayTag getLastEndReason() const` and `clearLastEndReason()`. The main menu shows the message once and clears it. Without this, a message sent on the way out would be lost in the level change.

`resetAll()` is the one place that returns every field to its start value and cancels every ticker: phase `Idle`, role `None`, empty settings, secrets, `slots`, `admissionSources` and `attemptsBySource` with their timers, `wrongPasswordsBySource`, `lockedUntilBySource`, `lobbyBans`, `bannedIds`, `announcedLeaves`, `leavesDone`, `keptPawns` with `pawnTimers`, `holdTimers`, `chatBuckets`, the reconnect and verdict timers, `awaitingVerdict = false`, `leaveAnywayConfirmed = false`, `endHandled = false`. `bannedIds` is cleared too: the next session restores its own list from its own world (step 2b).

**Check:**

1. Host Exit Server with a save running: `SavesPending`, and **nothing was torn down** (guests still connected, the room still listed). Cancel does nothing. Leave anyway kicks the guests, waits for the running write and returns to the menu with no cover.
2. Press Leave anyway when Game Flow is not `InGame` (during a handover): `Busy`, the room and the guests are untouched, and the next Exit Server press shows the prompt again (the flag was one use).
3. **Lobby.** Host Exit Server from the lobby with two guests in the room: both get `Ended(HostQuit)`, the room is closed, Game Flow was never called, and the host is at the menu. A second `createServer` works.
4. **Starting.** Press Exit Server while the world loads: `Busy`, nothing torn down.
5. **Eight guests.** Host Exit Server with all seven guest slots taken: every one of them gets `Ended(HostQuit)` before it is back at the menu. A skipped guest is the sign that the controller list was not copied.
6. Guests get `Ended(HostQuit)` before they are back at the menu, and the menu shows the text once.
7. Guest Exit Server: the host's slot is `Away` (when the restore had finished) and the guest is at the menu with no cover.
8. A guest whose restore fails (Step 13, check 12) sees the join-failed screen and **no** "session ended" message; `getLastEndReason()` is empty.
9. The host starts a new session right after: a second `createServer` returns ok and `bannedIds` is empty.

## Step 17. Chat

B20 3.13. Not saved, no history, co-op only. The guest's text goes to the host, the host checks it and sends it to everyone.

```cpp
FS_SessionResult USessionSubsystem::sendChat(const FString& text){
    if(!isCoopSession() || phase != E_SessionPhase::Running){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase);   // offline has no chat
    }
    APlayerController* controller = GetGameInstance()->GetFirstLocalPlayerController();
    if(controller == nullptr || controller->getSessionRelay() == nullptr){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase);
    }
    controller->getSessionRelay()->serverSendChat(text);   // on the host this is a plain local call
    return FS_SessionResult::ok();
}

void USessionSubsystem::handleChatRequest(APlayerController* sender, const FString& text){
    if(role != E_SessionRole::Host || sender == nullptr || sender->PlayerState == nullptr){
        return;
    }
    const UAwakenSessionSettings* data = UAwakenSessionSettings::get();
    FString clean;
    if(!FSessionRules::sanitizeChat(text, data->chatMaxLength, clean)){
        return;   // empty or too long: dropped, no answer
    }
    if(!takeChatToken(getIdentityOf(sender->PlayerState).primaryId)){
        return;   // too fast: dropped
    }
    const FString label = getDisplayLabel(sender->PlayerState);
    for(FConstPlayerControllerIterator it = GetWorld()->GetPlayerControllerIterator(); it; ++it){
        if(AAwakenPlayerController* controller = Cast<AAwakenPlayerController>(it->Get())){
            if(controller->getSessionRelay() != nullptr){
                controller->getSessionRelay()->clientReceiveChat(label, clean);   // includes the host's own controller
            }
        }
    }
}

bool USessionSubsystem::takeChatToken(const FString& identityId){
    const UAwakenSessionSettings* data = UAwakenSessionSettings::get();
    const double now = FPlatformTime::Seconds();
    FS_ChatBucket& bucket = chatBuckets.FindOrAdd(identityId, FS_ChatBucket{static_cast<double>(data->chatBurst), now});
    bucket.tokens = FMath::Min(static_cast<double>(data->chatBurst), bucket.tokens + (now - bucket.lastSeconds) / data->chatMinIntervalSeconds);
    bucket.lastSeconds = now;
    if(bucket.tokens < 1.0){
        return false;
    }
    bucket.tokens -= 1.0;
    return true;
}
```

`FS_ChatBucket` is the plain two-double struct (`tokens`, `lastSeconds`) declared in the header of Step 7, above the class, because `chatBuckets` is a member. `clientReceiveChat_Implementation` calls `USessionSubsystem::raiseChat(senderName, text)`, which broadcasts `Session.Chat.Message` with an `FS_SessionChatMessage`. Chat text is typed by players, so it is the one string that is not an R10 key. `getDisplayLabel(playerState)` uses `FSessionRules::makeDisplayLabel`: the name is a duplicate when another PlayerState in the array has the same `GetPlayerName()`.

**Check:** (1) A message reaches every machine, including the sender and the host, once. (2) A 201-character message, an empty one and one of spaces are dropped. (3) Five messages in one second from one player: the first `chatBurst` go through, the rest are dropped, then it recovers. (4) Two players with the same name show `Name #abcd` and `Name #ef12`. (5) Single player: `sendChat` fails and the chat key does nothing. This is the end of Phase D.

## Step 18. Host handover

B20 3.10. The biggest feature, so it comes last in the logic. Do it only when Phases A to D pass. The spec's order is: ask, confirm, copy, end and restart. The old session ends **only after the copy is complete and verified**. The old host's own slot is never touched.

**Add one tag to Step 3:** `Session.FailReason.HandoverDeclined` (a decline changes nothing, but the host still gets a message).

### 18.1 What the Save framework must add (R13 extension)

Handover needs two things that `USaveSubsystem` does not have. I read `captureSet`, `startAgain` and the held-state code; the capture writes to `activeSlotName` and stamps `activeWorldID`. The contract:

```cpp
USTRUCT()
struct FS_HandoverFileInfo{
    GENERATED_BODY()
    UPROPERTY() FString relativePath;
    UPROPERTY() int64 bytes = 0;
    UPROPERTY() FString md5;
};

USTRUCT() struct FS_HandoverManifest{
    GENERATED_BODY()
    UPROPERTY() TArray<FS_HandoverFileInfo> files;
    UPROPERTY() int64 totalBytes = 0;
    UPROPERTY() FString suggestedSlotName;
    UPROPERTY() FString newWorldId;
    UPROPERTY() FS_SessionSettings settings;          // visibility etc. for the new host's createServer
    UPROPERTY() TArray<FString> previousPlayerIds;    // for the invitations after the restart
};

// USaveSubsystem, host only. Runs the normal capture (same rules, same both-or-neither write, no Save Point, no aware-hostile gate)
// into a temporary slot folder, with a NEW WorldID stamped on every Character file and held state it writes.
// The active slot, the active WorldID and the counter are not changed.
FS_SaveResult exportHandoverCopy(const FS_HandoverIdentitySet& playersToInclude, FString& outTempFolder, FS_HandoverManifest& outManifest);

// USaveSubsystem, on the new host's machine. Writes the files to a temp folder, checks every md5, then renames the folder to a NEW unique
// slot name and adds it to the slot list. It never overwrites a slot. Both or neither.
FS_SaveResult importHandoverCopy(const FS_HandoverManifest& manifest, const FString& receivedFolder, FString& outSlotName);
```

How to build `exportHandoverCopy` with the least change: add a small `FS_CaptureTarget { FString slotName; FGuid worldId; }` to the capture path. The existing call passes the active values; the export passes the temp slot name and the new GUID. The held states of away players are written as Character files the same way (spec: "the capture includes away players' held states as files"). Delete the temp folder after the transfer, successful or not.

> **Decision needed (conflict 6).** Character files of players who are neither connected nor held are carried over by file copy, so they keep the **old** WorldID and count as "no file" under the new one. B20 3.10 stamps only files "written into" the copy. Recommended: re-stamp them too, by loading each file header and rewriting it into the export. Ask the designer before you build the export.

> **Built (K7, 2026-12-11).** The two copy functions are no longer stubs. Session code did not change: `handleHandoverResponse` and `finishHandoverReceive` already call them.
>
> - **Conflict 6 is settled by Doc R13 3.10**, which says that every file of a handover copy is stamped with the new WorldID. So the Character files of players who are neither connected nor held are **restamped** too. Only the header's WorldID and counter change; the payload, schema, build and write time stay the same (`FSaveFileIO::restampFile`), so an older file still migrates when it is restored.
> - **`exportHandoverCopy`** (host): refuses with `NotAuthority`, `NoActiveSlot` or `SaveInProgress`. It runs `captureSet` with a new `stampWorldId` parameter (a save passes `activeWorldID`; the export passes a new GUID and counter 1). Then `FSaveSlotStore::writeHandoverExport` writes one flat, whole set to `<Saved>/SessionHandover/Export_<guid>`: the files the capture wrote, the carried Character files read from the active slot's `Current` and restamped, and `Manifest.json` last. It then reads the set back. A carried file that is damaged or missing is left out of the copy and logged; the old slot is only read. A file from another game version is copied as it is. The wire manifest lists every file, `Manifest.json` included, with its size and md5, plus `totalBytes`, `newWorldId` and `suggestedSlotName` (`<slot>_Handover`). The active slot, `activeWorldID` and the counter do not change.
> - **The copy holds the whole Character set**, as B20 3.10 says. `playersToInclude` is used only to log a session player who has no file in the copy (they start as a new character on the new host).
> - **`importHandoverCopy`** (new host): checks that the folder holds exactly the manifest's files (flat names only) and that every size and md5 matches. It picks a free slot name with `FSaveSlotStore::makeUniqueSlotName` (`<slot>_Handover`, then `_2`, `_3` and so on, never a listed slot or one with files). Then `FSaveSlotStore::installHandoverSet` moves the folder to that slot's `Staging_1`, checks the whole set and that its WorldID is `newWorldId`, writes the slot name into its manifest and commits it as `Current`. On any failure the new slot folder is deleted (both or neither). The slot is not loaded here: Game Flow loads it when the new host starts the session (Step 18.3).
> - **Tests:** `Awaken.Save.HandoverRestamp`, `Awaken.Save.HandoverExportSet`, `Awaken.Save.HandoverInstall`, `Awaken.Save.HandoverSlotName`, and `Awaken.SessionLobby.HandoverRoundTrip`. The round trip covers export, transfer, import, a second copy (`_2`), a tampered copy (refused, no slot), and loading the copy: both guests are returning players with the same CharacterID and the same bytes, the old slot is unchanged, and the old host's WorldID and counter are unchanged.
> - **Not covered by the automated tests:** connected players (captured from their PlayerState) and held states need a real co-op session. They go through the same `captureSet` lines, with `header.worldID = stampWorldId`. Run them by hand with Step 18's checks once the EOS transport (Step 22) works.

### 18.2 The wire

Add to `USessionRelayComponent`:

```cpp
    UFUNCTION(Server, Reliable) void serverRespondHandover(bool accept);                 // exists (Step 10)
    UFUNCTION(Client, Reliable) void clientHandoverRequested(const FString& fromIdentityId, const FString& fromDisplayName);   // exists
    UFUNCTION(Client, Reliable) void clientHandoverOffer(const FS_HandoverManifest& manifest);
    UFUNCTION(Server, Reliable) void serverHandoverReady(bool hasRoom);                  // disk space of the chosen player
    UFUNCTION(Client, Reliable) void clientHandoverChunk(int32 fileIndex, int32 offset, const TArray<uint8>& bytes);
    UFUNCTION(Server, Reliable) void serverHandoverAck(int32 fileIndex, int32 nextOffset);
    UFUNCTION(Server, Reliable) void serverHandoverDone(bool verified);
```

**One chunk in flight.** The host sends the next chunk only after the ack for the last one. A flood of reliable calls overflows the reliable buffer and the engine closes the connection, which would kill the session. `handoverChunkBytes` (default 32 KB) must stay below the engine's bunch limit; do not raise it above 60 KB.

### 18.3 The sequence

| # | Machine | What happens | If it fails |
| --- | --- | --- | --- |
| 1 | Host | `requestHostHandover(id)`. Refuse unless role Host, phase Running, target `Connected`, no other handover running (`HandoverBusy`), and no save pending (`SavesPending`, PROPOSED: the capture needs a quiet queue). Set `handover = Requested`. Call `clientHandoverRequested` on the target. Start the confirm timer (`handoverConfirmSeconds`) |  |
| 2 | Target | `Session.HandoverRequested` raised locally. The `HandoverConfirm` screen shows. `respondToHandover(accept)` calls `serverRespondHandover` |  |
| 3 | Host | Decline: reset, message `HandoverDeclined`. Timer ran out: reset, `HandoverFailed`. The host may cancel while waiting: `cancelHandover()`, same reset | Old session untouched |
| 4 | Host | Accept: run `exportHandoverCopy`. Send `clientHandoverOffer(manifest)` | `HandoverFailed`, temp folder deleted |
| 5 | Target | Check free disk for `totalBytes` plus 20 percent (`FPlatformMisc::GetDiskTotalAndFreeSpace`, *Verify*). Answer `serverHandoverReady(hasRoom)` | `HandoverNoRoom`: refused up front |
| 6 | Both | The ack-driven chunk loop: host sends chunk, target appends to `received/<index>.part`, acks. A stalled ack for `handoverCopySeconds` cancels everything | `HandoverFailed` |
| 7 | Target | When every file is in: md5 of each against the manifest, then `importHandoverCopy`. Answer `serverHandoverDone(ok)` | `HandoverFailed`, received folder deleted |
| 8 | Host | On `ok = true`: `endSession(T_Session_EndReason_HostHandover)`. The old slot is untouched and can be hosted again. endSession first checks that Game Flow is still InGame (Step 16): if it is not, the handover fails with Busy and the session goes on. On `false`: reset, the session goes on |  |
| 9 | Target | Raises `Session.Ended(HostHandover)` like every guest, and keeps `pendingHandover = { slotName, settings, previousPlayerIds }` |  |
| 10 | Target | The main menu shows "The server was handed to you" and a Host button. It calls `selectSaveSlot(slot)`, `createServer(settings, FString())`, then `startServer(false, {})`. The password and the bans come back at restore step 2b from the copied World file. After `Session.Opened`, call `transport->sendInvite(id)` for each id in `previousPlayerIds` |  |

```cpp
// host, step 6: one chunk at a time
void USessionSubsystem::sendNextHandoverChunk(){
    if(handover.fileIndex >= handover.files.Num()){
        return;   // every file sent: wait for serverHandoverDone
    }
    const FString path = handover.tempFolder / handover.manifest.files[handover.fileIndex].relativePath;
    TArray<uint8> bytes;
    const int32 chunk = UAwakenSessionSettings::get()->handoverChunkBytes;
    if(!readFileRange(path, handover.offset, chunk, bytes)){
        failHandover(T_Session_FailReason_HandoverFailed);
        return;
    }
    handover.relay->clientHandoverChunk(handover.fileIndex, handover.offset, bytes);
    handover.lastSentSeconds = FPlatformTime::Seconds();   // real time: the copy timeout watches this
}

void USessionSubsystem::handleHandoverAck(APlayerController* sender, int32 fileIndex, int32 nextOffset){
    if(role != E_SessionRole::Host || handover.relay == nullptr || sender != handover.target || fileIndex != handover.fileIndex){
        return;   // only the chosen player, only the file in flight
    }
    handover.offset = nextOffset;
    if(nextOffset >= handover.manifest.files[fileIndex].bytes){
        handover.fileIndex++;
        handover.offset = 0;
    }
    sendNextHandoverChunk();
}
```

The target's receiver writes each chunk at its offset, refuses an offset that is not the next expected one (acks the expected one again), and caps the path: `relativePath` from the manifest must be a plain file name inside the received folder. Reject any path with `..`, a drive letter or a leading slash. The host is trusted by design, but a malformed manifest must not write outside the folder.

**Clear client state on a host change.** B20 3.10 step 4 says dialogue and scene state of every client is cleared (R11 3.6, R17 3.4). Those frameworks listen to `Session.Ended`; B20's duty is only to raise it with `HostHandover` as the reason, which Step 16 already does.

**Check:** (1) Round trip on one machine: export, then import under another slot name. Every Character file and held state has the new WorldID, the slot name is new, the old slot's files are byte-identical to before. (2) Decline, timeout and host cancel each leave the session running and write nothing. (3) A target with no disk room is refused before any chunk is sent. (4) Cut the connection in the middle of the copy: the old session continues, the temp folders are gone, no slot was created. (5) After a successful handover the new host's slot is Continue-able, the old slot is still there, and an `Away` player's held state became a Character file in the copy. (6) A manifest with `..` in a path is rejected.

## Step 19. Start Again (the B20 part) — **DORMANT (Dec 2026)**

> **Do not build this step now.** The designer removed Start Again from the game's menus (Doc B17 v5: "it is unneeded"), and the B06 path this step hangs on is not built either. `USaveSubsystem::startAgain()` already exists in R13 and stays, unused. If a reset of this kind is ever wanted again, the text below is ready to use as it is. **Consequence to know about:** B06 3.x accepts that a player can end up sealed in a pocket because "Start Again is the way out". That way out no longer exists; see B06's amendment note and the open decision at the end of Appendix G in B17 v5.


The path itself is B06's (a new path, PROPOSED) with the screen in B17 3.15. `USaveSubsystem::startAgain()` already exists: it makes a new WorldID, empties the held states and the character index. B20 adds three small things:

1. **Pending saves.** B20 3.9 says Start Again asks the same Cancel or Leave anyway question as Exit Server. B06's new path calls `getSave()->hasPendingSaves()`, shows `SavesPendingPrompt`, and on Leave anyway calls `cancelPendingRequests()` and waits for the write in flight, exactly like Step 16. `startAgain()` itself refuses with `SaveInProgress` while a write runs, so it cannot be skipped.
2. **The away roster.** The held states are discarded by Save, but B20's roster still lists them. Add `USessionSubsystem::handleStartAgain()`, called by B06 right after `startAgain()` succeeds on the host: remove every `Away` slot, call `removeKeptPawn` for each, `refreshRoom()`. Connected players stay seated. Visibility, password and bans stay (B20 3.12). The ban list is not part of the reset.
3. **A returning away player.** Nothing to code: the new WorldID makes every old file and hold count as no file, so the door lets them in and the restore gives a new character.

**Check:** Host Start Again with one guest connected and one `Away`: the `Away` slot is gone, the guest is still connected and gets a new character, visibility, password and bans are unchanged, nothing was written to disk until the next save, and the `Away` player who returns gets a new character.

## Step 20. UI wiring (B17)

B17 already has the screen tags. B20 supplies what each screen calls and listens to. B17's classes do the drawing; none of this is B20 code, but each line needs a B20 name that now exists.

| Screen or widget | Calls | Listens to |
| --- | --- | --- |
| `JoinAndHost` (server list) | `findOpenSessions`, `joinSession(room, password)`, `joinByLink(text)`, `createServer` | `onServerCreated`, `Session.PeerJoinRejected` (the failure reason; for `SessionFull` also `getLastKeptUntilText()`) |
| Waiting for the host | `leaveSession()` | `isWaitingForStart()` |
| `ServerLobby` | `getConnectedPlayers()`, `removePlayer`, `banPlayer`, `getInviteLink()`, `setVisibility`, `startServer` | `Session.PlayerJoined`, `Session.PlayerLeft` |
| Server Friends (`W_ServerFriends`, a pane of the tablet's Settings page; Dec 2026, replaces `ServerInGame`) | Players tab: `getConnectedPlayers()`, `removePlayer` (Kick), `banPlayer`. Invite tab: `getInviteLink()`, `resetInviteLink()`, `getInvitableFriends()`, `inviteFriend()` (Step 20b). Banned tab: `getBannedIds()`, `unbanPlayer`. `requestHostHandover` is **not** in the new widget (open point D-116 in B17 v5) | `Session.PlayerJoined`, `Session.PlayerLeft` |
| `Reconnecting` overlay | `leaveSession()` (Leave Server) | `Session.Reconnecting`, `Session.ReconnectFailed` |
| `HandoverConfirm` | `respondToHandover(bool)` | `Session.HandoverRequested` |
| `SavesPendingPrompt` | `leaveSessionAnyway()` or cancel | the `SavesPending` failure |
| Join failed, removed, ended | none | `Session.PeerJoinRejected`, `Session.Removed`, `Session.Ended`. The main menu also reads `getLastEndReason()` once after the level change, then `clearLastEndReason()` |
| `ChatEntry` | `sendChat(text)` | none |
| `ChatBox` on the HUD | none | `Session.Chat.Message` |
| Name tracking | `getDisplayLabel(playerState)` | `Session.PlayerJoined`, `Session.PlayerLeft` |

Three concrete edits:

**1. The pause test.** `LocalUIManager::updatePause` (the comment `D-12`) tests `NM_Standalone`. Replace the test with the B20 query:

```cpp
    const USessionSubsystem* session = USessionSubsystem::get(this);
    const bool isSinglePlayer = session == nullptr || !session->isCoopSession();   // only single player pauses the world (B20 3.12)
```

A guest in the waiting room is `Guest` but has no world, so this stays true to the spec: the pause menu is only reachable in a world. **Dec 2026:** the "pause menu" is now the Settings page of the field tablet. B17 v5 keeps this one test but calls it only while that page is shown (single player), so the tablet's Blueprints and Map pages never pause the world.

**2. HUD wiring.** `HUDRootWidget` has `appendChatLine` and `updateNameTracking` waiting. Register two listeners in its construct, with the same `RegisterListener` call the other widgets use:

```cpp
    chatHandle = messages.RegisterListener(T_Session_Chat_Message.GetTag(), this, &UHUDRootWidget::onChatMessage);
    // onChatMessage(FGameplayTag, const FS_SessionChatMessage& message){ appendChatLine(message.senderName, message.text); }
    joinedHandle = messages.RegisterListener(T_Session_PlayerJoined.GetTag(), this, &UHUDRootWidget::onPlayerListChanged);
    leftHandle = messages.RegisterListener(T_Session_PlayerLeft.GetTag(), this, &UHUDRootWidget::onPlayerListChanged);
```

**3. Host-only entry.** Server Friends is reached from a Settings-page entry that exists only when `session->isHost()` and `session->isCoopSession()` (B20 3.12, PROPOSED). The exit entry on the Settings page calls `leaveSession()`; for single player it returns to the menu with the label from data (**D-112, OPEN:** the tablet preview currently hides this entry in single player; with the spec as written it must be shown, labeled "Exit to Main Menu" or similar).

**Check:** run through the table with the real widgets. Nothing in B17 calls a B20 function that does not exist, and no widget reads `FS_SessionSecrets` (it is not in any Blueprint-visible API).

## Step 20b. Server Friends: reset the link, invite a friend (tablet, PROPOSED)

Three things the Server Friends pane needs that B20 does not have. Everything else in the pane already exists (Step 14, Step 8).

**1. Reset the invite link.** The secret is checked only at the door (Step 9) and lives only in `FS_SessionSecrets` (host only), so a reset is one assignment. Players already inside are not touched. The old link fails with the normal wrong-secret result.

```cpp
// USessionSubsystem.h, public, next to getInviteLink()
/** Host. A new secret: every link given out before stops working. Players already in the server stay. Read the new link with getInviteLink(). */
UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult resetInviteLink();
```

```cpp
FS_SessionResult USessionSubsystem::resetInviteLink(){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost);
    }
    if(phase != E_SessionPhase::Lobby && phase != E_SessionPhase::Running){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase);
    }
    secrets.inviteSecret = FSessionRules::makeInviteSecret();
    return FS_SessionResult::ok();
}
```

Do not log the new secret (Step 21 rule). A handover (Step 18) already creates a fresh secret for the new session (G2), so nothing is needed there.

**2. A list of online friends.** The transport already has `isFriendOfHost` (a cached set) and `sendInvite`. It has no way to list friends. Add a type to the Step 2 header and one virtual to `USessionTransport`:

```cpp
// Step 2 header addition
UENUM(BlueprintType)
enum class E_FriendStatus : uint8{
    Online,           // can be invited
    InAnotherGame     // listed, but the Invite button is off
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_FriendEntry{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FString peerId;        // the id sendInvite takes (EOS product user id)
    UPROPERTY(BlueprintReadOnly) FString displayName;
    UPROPERTY(BlueprintReadOnly) FName platformTag;      // Steam or Epic, for the small tag in the row
    UPROPERTY(BlueprintReadOnly) E_FriendStatus status = E_FriendStatus::Online;
    UPROPERTY(BlueprintReadOnly) bool isInServer = false;   // filled by USessionSubsystem, not by the transport
};

// USessionTransport (Step 6), next to sendInvite
/** Host. The friends that are online now, from both platform lists. Fills out; an empty array when it cannot say. */
virtual void getOnlineFriends(TArray<FS_FriendEntry>& out) const;
```

`SessionTransport.cpp` gives it an empty body (fails closed, like the others). The Null transport returns the ids of its `devFriendIds` set as `Online` with the id as the name. The EOS transport (Step 22) builds it from the same two lists as `isFriendOfHost` plus presence (*Verify*: `EOS_Presence_QueryPresence`, or the lobby-invite readiness of each friend); a friend whose id cannot be mapped is not listed (fails closed). **Built 2026-12-20:** see the fix-pass row for `getOnlineFriends` at the top of this guide.

**3. The subsystem wrappers.**

```cpp
/** Host. The online friends, with isInServer set for those already seated. */
UFUNCTION(BlueprintCallable, Category = "Session") TArray<FS_FriendEntry> getInvitableFriends() const;
/** Host. Sends a platform invitation to a friend the transport listed. */
UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult inviteFriend(const FString& peerId);
```

```cpp
TArray<FS_FriendEntry> USessionSubsystem::getInvitableFriends() const{
    TArray<FS_FriendEntry> result;
    if(role != E_SessionRole::Host || transport == nullptr){
        return result;
    }
    transport->getOnlineFriends(result);
    for(FS_FriendEntry& entry : result){
        entry.isInServer = slots.Contains(USessionHandshakeSubsystem::normalizePeerId(entry.peerId));
    }
    return result;
}

FS_SessionResult USessionSubsystem::inviteFriend(const FString& peerId){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost);
    }
    if(phase != E_SessionPhase::Lobby && phase != E_SessionPhase::Running){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase);
    }
    if(transport == nullptr){
        return FS_SessionResult::fail(T_Session_FailReason_Offline);
    }
    // Only an id the transport itself listed may be invited: the UI cannot send an invite to a typed-in id.
    TArray<FS_FriendEntry> friends;
    transport->getOnlineFriends(friends);
    const FS_FriendEntry* match = friends.FindByPredicate([&peerId](const FS_FriendEntry& entry){
        return entry.peerId == peerId;
    });
    if(match == nullptr || match->status != E_FriendStatus::Online){
        return FS_SessionResult::fail(T_Session_FailReason_UnknownPlayer);
    }
    transport->sendInvite(peerId);
    return FS_SessionResult::ok();
}
```

**Open (designer): does a platform invitation skip the password like the link does?** B20 3.3 says only the link does. This guide's default: no. The guest accepts the invitation, the join runs the normal door, and a locked-with-password server asks for the password. Say if an invitation should skip it.

**Check (Null transport, one process):** (1) `Awaken.Session.DevHost`, then `Awaken.Session.DevFriend a` and `b`: `getInvitableFriends()` returns two `Online` entries. (2) `inviteFriend("a")` returns ok; `inviteFriend("zzz")` returns `UnknownPlayer`. (3) As a guest, both functions return `NotHost`. (4) Copy `getInviteLink()`, call `resetInviteLink()`, copy it again: the secrets differ, and `joinByLink` with the first link fails at the door while the second works (Step 9 cases 3 and 4). (5) A player who joined with the first link is still in the server after the reset. (6) The log has no secret.

## Step 21. Developer tools and tests (Doc B22)

All `Awaken.Session.*` commands are compiled out of Shipping (`#if !UE_BUILD_SHIPPING`), like the handshake ones.

| Command | Does |
| --- | --- |
| `Awaken.Session.DevHost` | Puts the subsystem in role Host, phase Running, with the Null transport and the host's own slot. Lets you test Steps 13 to 17 in a plain PIE listen server without a platform |
| `Awaken.Session.DevFriend <id>` | Adds an id to the Null transport's friend set (Locked tests, and the friend list of Step 20b) |
| `Awaken.Session.ResetLink` | Calls the real `resetInviteLink` (host); prints that it was reset, never the secret |
| `Awaken.Session.DevAddress <ip>` | Sets what `getHostConnectAddress` returns |
| `Awaken.Session.DevDrop <id>` | Kicks a connection without a leave announcement (a lost connection) |
| `Awaken.Session.DevRemove <id>`, `DevBan <id>` | Calls the real commands |
| `Awaken.Session.Dump` | Prints phase, role, settings (never the secrets), roster with states and time left, seats in use, admissions with their source, banned ids, kept pawns |

One command as the pattern, in `SessionSubsystem.cpp`:

```cpp
#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs sessionDumpCommand(
    TEXT("Awaken.Session.Dump"), TEXT("Prints the session state. Never prints secrets."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
        if(USessionSubsystem* session = USessionSubsystem::get(world)){
            session->dumpState();
        }
    }));
#endif
```

The log category `LogAwakenSession` carries one line per state change and per refusal, with the tag. Do not log tokens, passwords, hashes or the invite secret.

**Automated tests** (all under `Awaken.SessionLobby.*`, Doc B22 conventions):

| Test | Covers | Phase |
| --- | --- | --- |
| `Rules` | Step 5 | A |
| `NullTransport` | Step 6 | B |
| `Door` | the ten cases of Step 9 | B |
| `BanList` | Step 8, restore round trip | B |
| `HandoverRoundTrip` | Step 18, export and import | E |
| `ServerFriends` | Step 20b: link reset, friend list, invite refusals | B |
| `Settings` | `isValid` on shipped data | A |

The leave, reconnect and handover flows need two processes and are run by hand with the checks in their steps. The review added: shouldKeepPawn cases in Rules, door cases 11 to 13 in Door, the two storeHeldCharacter cases of Step 13 in the held-state test, and the lobby unban case of Step 8 in BanList. Step 13 check 15 (the order log) is run by hand once, and again after every engine upgrade.

## Step 22. The EOS transport (last, needs two real PCs)

> **Status (2026-12-11): code done, live check open.** `UEosSessionTransport` implements every function below over the EOS SDK, on K11's platform and signed-in player (no second login). Where the code differs from this step: Locked is `PUBLICADVERTISED` and filtered by the guest's friend set (EOS presence reaches only Epic friends); messages are split JSON packets (`FSessionWire`, EOS packets hold 1170 bytes and a claim with its ID token does not fit); an EOS invitation joins by room id on the list route (no secret); `TheAwaken.Build.cs` needed no change (K11 already links `EOSSDK` and `EOSShared`; the transport does not use the OnlineSubsystem interfaces). Editor setup: `FIXPASS_EDITOR_CHANGES.md` section 15. Report and two-PC checklist: `Implementation Guide/Reports/DocB20_Step22_EosTransport_Implementation_Report.md`.

`EosSessionTransport` implements `USessionTransport` with the EOS SDK. Nothing else in B20 changes. The skeleton fails closed like `EosAuthProvider`: every function reports failure until its SDK call is written. Fill them in this order, and test each with the transport's own log before moving to the next.

**Set up first.** Uncomment `OnlineSubsystem` and `OnlineSubsystemUtils` in `TheAwaken.Build.cs` (the line is already there, commented). Enable the EOS plugin set that your 5.8 install ships (*Verify* the exact plugin and module names in the plugin browser) and add its modules. In `DefaultEngine.ini` the EOS net driver replaces the IP driver for the game connection (*Verify* the class path in 5.8):

```ini
[/Script/Engine.Engine]
+NetDriverDefinitions=(DefName="GameNetDriver",DriverClassName="/Script/SocketSubsystemEOS.NetDriverEOS",DriverClassNameFallback="/Script/OnlineSubsystemUtils.IpNetDriver")
```

The connection timeout that decides how fast a host crash is noticed is a net-driver setting; set it in data and note the value next to `reconnectWaitSeconds`.

| `USessionTransport` function | EOS calls (from memory, *Verify* every name against the SDK headers) |
| --- | --- |
| `createRoom` | `EOS_Lobby_CreateLobby` (members = `maxPlayers`), permission from visibility: Open is `PUBLICADVERTISED`, Locked is `JOINVIAPRESENCE`, Hidden is `INVITEONLY`. Then the attributes of `FS_RoomInfo` through `EOS_Lobby_UpdateLobbyModification` and `EOS_LobbyModification_AddAttribute` |
| `updateRoom` | The same modification path, then `EOS_Lobby_UpdateLobby` |
| `closeRoom` | `EOS_Lobby_DestroyLobby` |
| `kickFromRoom` | `EOS_Lobby_KickMember` |
| `findRooms` | `EOS_Lobby_CreateLobbySearch`, `EOS_LobbySearch_SetParameter` (build number), `EOS_LobbySearch_Find`, then `CopySearchResultByIndex` and `EOS_LobbyDetails_CopyAttributeByIndex` for each hit. Hidden rooms never appear |
| `joinRoom` | `EOS_Lobby_JoinLobby` from a search result, or `EOS_Lobby_JoinLobbyById` for a link |
| `leaveRoom` | `EOS_Lobby_LeaveLobby` |
| Room member events | `EOS_Lobby_AddNotifyLobbyMemberStatusReceived` |
| `sendInvite` and incoming invites | `EOS_Lobby_SendInvite`, `EOS_Lobby_AddNotifyLobbyInviteReceived`, `EOS_Lobby_AddNotifyJoinLobbyAccepted` (raises `onLinkOpened`-style join) |
| `sendClaim`, `sendVerdict`, `signalStart` | EOS P2P packets on a socket id of your own (`EOS_P2P_SendPacket`, `EOS_P2P_ReceivePacket`, `EOS_P2P_AddNotifyPeerConnectionRequest` and `EOS_P2P_AcceptConnection`). Serialize the structs of Step 2 with `FMemoryWriter`. The `sourceKey` is the remote product user id plus the socket id |
| `isFriendOfHost` | At open time and on change: the host's Epic friends (`EOS_Friends_QueryFriends`) and its Steam friends (the Steam SDK), both mapped to product user ids with `EOS_Connect_QueryExternalAccountMappings`. Keep the result in a `TSet<FString>`. An id that cannot be mapped is not a friend (fails closed) |
| `getOnlineFriends` | (Step 20b) The same two friend lists as `isFriendOfHost`, mapped to product user ids, with each friend's presence; list a friend as `InAnotherGame` when presence says so. An id that cannot be mapped is not listed |
| `getHostConnectAddress` | The address string the EOS net driver expects, built from the host's product user id (*Verify* the address class in the 5.8 socket subsystem) |

**Two things to settle with the platform before you ship.**

- **The password on the wire.** The claim carries the typed password. If the EOS P2P channel is not encrypted end to end (*Verify*), add a challenge: the host answers the first claim with its salt, the guest returns the hash of the password. The host-side `verifyPassword` already takes a hash path, so only the packet changes.
- **The invitation link.** `awaken://join/ROOMID/SECRET` needs an operating-system handler (Windows registry protocol entry) and the launcher arguments for Steam and Epic. On start, parse the command line with `FSessionRules::parseInviteLink` and raise `transport->onLinkOpened`. `USessionSubsystem::Initialize` listens and calls `joinByLink` as soon as Game Flow is in `MainMenu` (queue it until then).

**Check (two PCs, three pairings: Steam and Steam, Epic and Epic, Steam and Epic):** the whole of Steps 7 to 17 over the real transport. Add: a Locked server shows only to a friend of the host on either store, a Hidden server only through the link, a link from a non-friend to a Locked server gives `NotFriend`, a router with a strict NAT still connects or fails with a clear reason, and closing the host's laptop lid gives the guest `Reconnecting` and then `ConnectionLost`.

## Step 23. Acceptance and what is left

### Every hook site this guide closes

| Where | What was there | Closed in |
| --- | --- | --- |
| `AwakenGameMode::PreLogin` | dev door only | Step 10 |
| `AwakenGameMode::PostLogin` | no roster | Step 10 |
| `AwakenGameMode::Logout` | three stand-in cleanups | Step 13 |
| `GameFlowRestoreOrder` row `2b` | empty, `TODO_B20` | Step 8 |
| `GameFlowSubsystem::beginLevelTransition` | no `listen` | Step 11 |
| `GameFlowSubsystem::onGameLevelReady` | `TODO_B20` | Step 11 |
| `GameFlowSubsystem::returnToMainMenu` | host only, `TODO_B20`, `WorldToMenu` cover | Step 16 |
| `AAwakenGameMode` kick with the tag as text | no guest side | Step 10 |
| `LocalUIManager::updatePause` | `NM_Standalone` (D-12) | Step 20 |
| `HUDRootWidget` chat and name tracking | unwired | Step 20 |
| `UPlatformAuthProvider` | no store account id | Step 12 |
| `Loading.Gate.WorldStateReceived`, `PawnReady`, `CharacterRestored` on a guest | opened by nobody | Step 12 |

The review added one site and changed one. The kick for a guest whose restore fails (`AwakenGameMode::beginPlayerRestore`, `TODO_B20: the join screen shows the reason`) is the fifth `TODO_B20`, closed in Step 13 and Step 16. The `returnToMainMenu` row also had no pre-check, now `canReturnToMainMenu` (Step 16).

### Files you edit in other frameworks

`AwakenGameMode.h/.cpp`, `AwakenGameState.h/.cpp` (one participant), `AwakenPlayerController.h/.cpp` (relay, `PawnLeavingGame`, `ClientWasKicked_Implementation`), `AwakenPlayerState.cpp` (`EndPlay` hook), `GameFlowSubsystem.h/.cpp` (four functions, canReturnToMainMenu and the `returnToMainMenu` change), `GameFlowRestoreOrder.cpp`, `SaveSubsystem.h/.cpp` (handover export and import, and the storeHeldCharacter return type), `PlatformAuthProvider.h` (one virtual), the three GameState carriers (one interface), `LocalUIManager.cpp`, `HUDRootWidget.cpp`, `TheAwaken.Build.cs` (Step 22 only). AwakenGameMode.cpp also gets the beginPlayerRestore kick (Step 13).

### Acceptance, in the order the spec's rules are written

| # | Rule | Passes when |
| --- | --- | --- |
| 1 | Offline runs nothing (B20 5) | A single-player game never leaves phase `Idle` and never calls the platform |
| 2 | Capacity before the platform (3.5) | The ninth claim gets `SessionFull` and the provider was not called |
| 3 | Password is hashed, never travels in the room or a replicated struct (3.3) | No password, hash or secret in `FS_RoomInfo`, `FS_SessionSettings` or any log |
| 4 | The link skips the password and works for every visibility (3.3) | Cases 3 and 4 of Step 9, plus a Locked server with a friend |
| 5 | Locked is friends only, Hidden is link only (3.2) | Step 22 check |
| 6 | A banned player may not join, a removed one may (3.7) | Step 14 checks 2 and 3 |
| 7 | A drop keeps the state for 15 minutes (`awayHoldSeconds`), unless the host quits (3.8) | Step 13 checks 4 to 8 (check 5 is the position), and Step 16 check 9 |
| 8 | An away player has no seat (3.5) | Step 13 checks 9 and 11 |
| 9 | A reconnect: three tries, then Leave Server (3.8) | Step 15 |
| 10 | The pawn of a leaver goes after the cleanups, except Downed (3.6) | Step 13 table and checks 10 and 14 |
| 11 | The host cannot leave with saves pending without confirming (3.9) | Step 16 check 1 |
| 12 | The old session ends only after a verified copy (3.10) | Step 18 checks 2 and 4 |
| 13 | Chat is checked by the host and is not saved (3.13) | Step 17 |
| 14 | Join waits for the sleep-skip gate (3.11) | A guest joining during a group skip stays under the cover until it ends |
| 15 | The host can reset the invite link; players inside are unaffected (Dec 2026, Step 20b) | Step 20b checks 4 and 5 |
| 15 | One value in data, no number in code (Doc00 2.7) | `grep` finds no `8`, `900`, `30`, `3` for these rules outside `UAwakenSessionSettings` and `UAwakenSaveSettings` |

### Questions for you

1. **Handover and unconnected characters** (conflict 6): *settled (K7, 2026-12-11): every Character file in the copy is restamped, per Doc R13 3.10.*
2. **Password and the lobby** (Step 12 known limit): is it acceptable that a wrong password shows only after the host starts?
3. **Reconnect model (G5, SPEC CHANGE).** B20 3.8 (S1-F08) is designer-approved: the newest connection gets the existing pawn and no hold is created. This guide runs hold-then-restore instead, because the state lives on the PlayerState, which the engine destroys with the old controller. Do you approve the change, or must the existing pawn be handed over? The second option needs the old PlayerState kept alive and handed over with it, which is real extra work.
4. **The invite secret** (G2): one secret for the whole session, so a leaked link stays valid until the host closes the server. **ANSWERED (designer, Dec 2026): yes, a Reset Link button.** Built as `resetInviteLink()` in Step 20b.
5. **Tags:** may I add `NotAccepting`, `HandoverDeclined` and the `Session.FailReason.*` family to the Tag Registry, and `Session.Removed` which is missing from it?
6. **Handover and the first save:** the copy is made at the moment of acceptance and no Save Point is needed. Should the host see a notice that progress since the last save is part of the copy?
7. **A returning guest whose restore from its held state fails:** keep the held state (the guest may try again inside the hold) or discard it (the next join falls back to the file)? The code leaves it with Save (Step 13, `RestoreFailed`).
8. **Admission lifetime and password lockout** (G14, G15): is raising B05's admission lifetime to about 100 s acceptable, and are 5 wrong passwords and a 60 s lockout the right starting values?

### What I could not check

I read your specs and source; I did not compile or run anything. These need a real 5.8 build: the exact signatures of `ClientWasKicked_Implementation`, `PawnLeavingGame`, `OnNetworkFailure`, `KickPlayer`'s timing, `FSHA1`, `GetDiskTotalAndFreeSpace`; whether a `UGameInstance` hook can stop the default network-failure travel; every EOS SDK name in Step 22; and the three GameState carriers, which I did not open. Also: the engine order of PawnLeavingGame and Logout (the design does not depend on it; Step 13 check 15 tells you), whether AGameSession::KickPlayer destroys the pawn before the controller, whether UnPossess() clears APlayerState::GetPawn(), whether IsActorBeingDestroyed() is already true inside PawnLeavingGame, and whether RequestGameplayTag for Session.EndReason finds the implicit parent tag.

# Appendix X — As built, Dec 18, 2026: the files the steps above describe in outline

### X.1 `E_HandoverPhase`

```cpp
UENUM(BlueprintType)
enum class E_HandoverPhase : uint8{
    None,
    Requested,
    Exporting,
    Offered,
    Copying
};
```

### X.2 `SessionSubsystem.h` (the whole file)

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "SessionHandshakeFramework/03Interfaces/BPI_JoinGateSource.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "SessionSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenSession, Log, All);   // Doc B22 3.9

// Declared here, not in 04Delegates: UHT reads only headers with UCLASS or USTRUCT (same note as USaveSubsystem).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_SessionResultEvent, FS_SessionResult, result);

class USessionTransport;
class USessionHandshakeSubsystem;
class UGameFlowSubsystem;
class USaveSubsystem;
class ULoadingScreenSubsystem;
class USessionRelayComponent;
class USessionHeldLifeBook;
class UNetDriver;
class APlayerController;
class APawn;
struct FS_GameFlowEmptyMessage;
struct FS_PeerJoinAcceptedMessage;
struct FS_PeerJoinRejectedMessage;
struct FS_PlayerIdentityReplicatedMessage;
struct FS_LoadingMessage;

/** Chat rate limit, one per identity (Step 17). */
struct FS_ChatBucket{
    double tokens = 0.0;
    double lastSeconds = 0.0;
};

/** Host side of a handover in progress (Step 18). Runtime only. */
struct FS_HandoverRun{
    E_HandoverPhase state = E_HandoverPhase::None;
    TWeakObjectPtr<APlayerController> target;
    FString targetId;
    FString tempFolder;
    FS_HandoverManifest manifest;
    int32 fileIndex = 0;
    int32 offset = 0;
    double lastSentSeconds = 0.0;
    FTSTicker::FDelegateHandle confirmTimer;
    FTSTicker::FDelegateHandle watchTimer;
};

/** Target side of a handover in progress (Step 18). Runtime only. */
struct FS_HandoverReceive{
    bool active = false;
    FS_HandoverManifest manifest;
    FString folder;
    int32 fileIndex = 0;
    int32 expectedOffset = 0;
};

UCLASS()
class THEAWAKEN_API USessionSubsystem : public UGameInstanceSubsystem, public IBPI_JoinGateSource{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    static USessionSubsystem* get(const UObject* worldContext);

    /** Raised when createServer finishes, for the lobby screen. */
    UPROPERTY(BlueprintAssignable, Category = "Session") FD_SessionResultEvent onServerCreated;
    /** Raised on the host when a handover ends without a result for the old session: HandoverDeclined, HandoverFailed, HandoverNoRoom (PROPOSED: the spec gives the host a message, not a channel). */
    UPROPERTY(BlueprintAssignable, Category = "Session") FD_SessionResultEvent onHandoverResult;

    // ---- Host commands (B20 4). A refusal carries a Session.FailReason.* tag. ----
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult createServer(const FS_SessionSettings& requested, const FString& passwordText, bool clearSavedPassword);
    /** The spec says StartServer(). B06 needs to know new world or continue, so the two inputs are added. */
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult startServer(bool isNewWorld, const FS_NewGameSettings& newGameSettings);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult setVisibility(E_SessionVisibility visibility);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult removePlayer(const FString& identityId);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult banPlayer(const FString& identityId);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult unbanPlayer(const FString& identityId);
    /** Step 20b (tablet, PROPOSED). Host. A new secret: every link given out before stops working. Players already in the server stay. Read the new link with getInviteLink(). */
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult resetInviteLink();
    /** Step 20b (tablet, PROPOSED). Host. The online friends, with isInServer set for those already seated. Empty for a guest. */
    UFUNCTION(BlueprintCallable, Category = "Session") TArray<FS_FriendEntry> getInvitableFriends() const;
    /** Step 20b (tablet, PROPOSED). Host. Sends a platform invitation to a friend the transport listed. */
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult inviteFriend(const FString& peerId);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult requestHostHandover(const FString& identityId);
    /** The host may cancel while it waits for the answer or during the copy. The old session is untouched. */
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult cancelHandover();
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult endSession(FGameplayTag reason);

    // ---- Guest commands ----
    void findOpenSessions(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone);   // C++ only: the callback is a TFunction
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult joinSession(const FS_RoomInfo& room, const FString& password);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult joinByLink(const FString& link);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult respondToHandover(bool accept);

    // ---- Both ----
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult leaveSession();
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult leaveSessionAnyway();
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult sendChat(const FString& text);

    // ---- Queries ----
    UFUNCTION(BlueprintPure, Category = "Session") E_SessionPhase getPhase() const;
    UFUNCTION(BlueprintPure, Category = "Session") E_SessionRole getRole() const;
    UFUNCTION(BlueprintPure, Category = "Session") bool isHost() const;
    /** True in any co-op session on this machine. Replaces the NM_Standalone test of LocalUIManager::updatePause (Step 20). */
    UFUNCTION(BlueprintPure, Category = "Session") bool isCoopSession() const;
    UFUNCTION(BlueprintPure, Category = "Session") FS_SessionSettings getSettings() const;
    UFUNCTION(BlueprintPure, Category = "Session") FString getInviteLink() const;
    UFUNCTION(BlueprintPure, Category = "Session") TArray<FString> getBannedIds() const;
    /** Host: the lobby members before the start, the slots after. Guest: the connected PlayerStates. */
    UFUNCTION(BlueprintCallable, Category = "Session") TArray<FS_PlayerSlot> getConnectedPlayers() const;
    UFUNCTION(BlueprintPure, Category = "Session") FString getDisplayLabel(const APlayerState* playerState) const;
    /** Guest: the host has not started yet and this machine waits in the room (Step 12). */
    UFUNCTION(BlueprintPure, Category = "Session") bool isWaitingForStart() const;
    /** The join-failed screen reads it for SessionFull when an away character is kept (B20 3.5). */
    UFUNCTION(BlueprintPure, Category = "Session") FString getLastKeptUntilText() const;
    /** The main menu reads the last end reason once after the level change, then clears it (Step 16). */
    UFUNCTION(BlueprintPure, Category = "Session") FGameplayTag getLastEndReason() const;
    UFUNCTION(BlueprintCallable, Category = "Session") void clearLastEndReason();
    /** The new host's main menu reads this after a handover (Step 18.3, row 10). */
    UFUNCTION(BlueprintPure, Category = "Session") FS_PendingHandover getPendingHandover() const;
    UFUNCTION(BlueprintCallable, Category = "Session") void clearPendingHandover();

    // ---- IBPI_JoinGateSource (Step 8) ----
    virtual FGameplayTag evaluateJoin_Implementation(const FS_PlayerIdentity& identity) const override;

    // ---- Called by the GameMode, the relay, the PlayerState and the save participant (Steps 8 to 19). Not Blueprint. ----
    FGameplayTag evaluateEngineDoor(const FString& peerId) const;
    void handlePlayerLoggedIn(APlayerController* controller);
    /** Step 13. Called by PawnLeavingGame and by Logout. True when the session owns this leave (it ran now or earlier), false when it is not ours. Safe to call twice. */
    bool handleLeaving(APlayerController* controller);
    /** The one way the host drops a connection (Step 13). Runs the leave, then closes the connection with the reason as the kick text (G8). */
    void kickPlayer(APlayerController* controller, E_LeaveCause cause, const FGameplayTag& reason);
    void noteLeaveAnnounced(const APlayerController* controller);
    void handleKickedByHost(const FGameplayTag& reason);
    void handleChatRequest(APlayerController* sender, const FString& text);   // Step 17, called by the relay
    void raiseChat(const FString& senderName, const FString& text);
    void notifyRestoreFinished();                                             // Step 12, called by the relay
    void notifyPlayerStateEnded(const APlayerState* playerState);             // Step 10, called by AAwakenPlayerState::EndPlay
    /** Step 10, client side. Raises Session.PlayerJoined once per identity. USessionSubsystem calls it itself from the Session.PlayerIdentity.Replicated listener. */
    void notifyPlayerIdentityReplicated(const APlayerState* playerState);
    FS_SessionSaveRecord getSaveRecord() const;
    void applyRestoredRecord(const FS_SessionSaveRecord& record);
    /** Step 19. B06 calls it right after startAgain() succeeds on the host: the Away slots go, connected players stay seated. */
    void handleStartAgain();
    /** K34 (B02 CP9.6). The GameMode calls it after B06's player restore succeeded (P6). A player who returns inside the hold gets the life
     *  state they left in (still Downed with the same bleed-out end, still Restrained, the respawn under way), or the outcome of their kept
     *  pawn while they were away (bled out: the bag drops at the death spot and the respawn runs; revived: DownedRevivePercent). */
    void applyHeldLifeState(APlayerController* controller);
    /** K34: B20's held life states, also B02's IBPI_AwayDeathResolver. Tests read it. */
    USessionHeldLifeBook* getHeldLifeBook() const { return heldLifeBook; }

    // ---- Handover, relay side (Step 18) ----
    void handleHandoverResponse(APlayerController* sender, bool accept);
    void handleHandoverReady(APlayerController* sender, bool hasRoom);
    void handleHandoverAck(APlayerController* sender, int32 fileIndex, int32 nextOffset);
    void handleHandoverDone(APlayerController* sender, bool verified);
    void handleHandoverRequested(const FString& fromIdentityId, const FString& fromDisplayName);
    void handleHandoverOffer(const FS_HandoverManifest& manifest);
    void handleHandoverChunk(int32 fileIndex, int32 offset, const TArray<uint8>& bytes);

    /** Reads the identity of a PlayerState (B05). Public because the dev console commands use it. */
    FS_PlayerIdentity getIdentityOf(const APlayerState* playerState) const;

    /** Awaken.Session.Dump. Never prints secrets. */
    void dumpState() const;

#if !UE_BUILD_SHIPPING
    /** Awaken.Session.DevHost: role Host, phase Running, the Null transport and the host's own slot (Step 21). */
    void devForceHost();
    void devAddFriend(const FString& peerId);
#endif

private:
    // accessors
    USessionHandshakeSubsystem* getHandshake() const;
    UGameFlowSubsystem* getGameFlow() const;
    ULoadingScreenSubsystem* getLoading() const;
    USaveSubsystem* getSave() const;
    UGameplayMessageSubsystem* getMessages() const;
    USessionRelayComponent* getRelayOf(const APlayerController* controller) const;
    USessionRelayComponent* getLocalRelay() const;
    APlayerController* getLocalController() const;

    void createTransport();
    void bindTransport();
    /** Step 22. While Idle: chooses the transport again (EOS may have started after Initialize) and swaps it when the choice changed. */
    void refreshTransportChoice();
    /** Step 22. A platform invitation (EOS overlay) carries no B20 secret: join by room id; the host's door still asks for a password. */
    FS_SessionResult joinByPlatformInvite(const FString& targetRoomId);
    FS_RoomInfo makeRoomInfo() const;
    void refreshRoom();
    void resetAll();
    void abandonGuestJoin();
    void onReadyForGameplay(FGameplayTag channel, const FS_GameFlowEmptyMessage& message);
    void onPreExit();

    // transport events
    void onRoomMemberJoined(const FString& peerId, const FString& displayName);
    void onRoomMemberLeft(const FString& peerId, const FString& displayName);
    void onRoomEnded(const FGameplayTag& reason);
    void onVerdictReceived(const FS_JoinVerdictPacket& verdict);
    void onStartSignal(const FString& connectAddress);
    void onLinkOpened(const FString& linkRoomId, const FString& linkSecret);
    bool onPendingLinkTick(float deltaTime);

    // door (Step 9)
    void handleClaim(const FString& sourceKey, const FS_JoinClaim& claim);
    bool beginAdmission(const FString& sourceKey, const FString& peerId);
    void endAdmission(const FString& peerId);
    bool onAdmissionExpired(float deltaTime, FString peerId);
    int32 countSeats(const FString& exceptId) const;
    void refuse(const FString& sourceKey, const FString& peerId, const FGameplayTag& reason);
    void refuseFull(const FString& sourceKey, const FString& peerId);
    bool isLockedOut(const FString& sourceKey);
    void noteWrongPassword(const FString& sourceKey);
    void onHandshakeAccepted(FGameplayTag channel, const FS_PeerJoinAcceptedMessage& message);
    void onHandshakeRejected(FGameplayTag channel, const FS_PeerJoinRejectedMessage& message);
    void onIdentityReplicated(FGameplayTag channel, const FS_PlayerIdentityReplicatedMessage& message);
    void onLoadingFinished(FGameplayTag channel, const FS_LoadingMessage& message);

    // identity helpers
    APlayerController* findControllerWithIdentity(const FString& id) const;
    APlayerController* findOtherControllerWithIdentity(const FString& id, const APlayerController* except) const;
    bool isKnownPlayer(const FString& id) const;
    void raisePlayerMessage(const FGameplayTag& channel, const FS_PlayerSlot& slot, E_LeaveCause cause, APlayerState* playerState, const FGameplayTag& detail = FGameplayTag());
    void raiseLocalRefusal(const FGameplayTag& reason);
    void raiseEndMessages(const FGameplayTag& reason);
    bool takeChatToken(const FString& identityId);
    FS_SessionResult removeInternal(const FString& id, E_LeaveCause cause);

    // guest (Step 12)
    FS_SessionResult beginGuestJoin(const FString& targetRoomId);
    void sendClaimNow();
    void armVerdictTimeout();
    void cancelVerdictTimeout();
    bool onVerdictTimeout(float deltaTime);
    void startWorldStateWatch();
    bool tickWorldState(float deltaTime);
    bool isWorldStateReceived() const;
    bool isCarrierReady(const UObject* carrier) const;

    // reconnect (Step 15)
    void onNetworkFailure(UWorld* world, UNetDriver* driver, ENetworkFailure::Type failureType, const FString& errorString);
    void beginReconnect();
    void scheduleReconnectTry();
    bool onReconnectTimer(float deltaTime);
    void onReconnectTryFailed(const FGameplayTag& reason);
    void cancelReconnect();
    bool isReconnecting() const;
    void finishAsGuest(const FGameplayTag& reason);

    // leaving (Step 13)
    bool runLeave(APlayerController* controller, const E_LeaveCause* forcedCause, const FGameplayTag& detail);
    void noteKeptPawn(const FString& id, APawn* pawn, bool isDowned);
    void removeKeptPawn(const FString& id);
    void armHoldTimer(const FString& id);
    void disarmHoldTimer(const FString& id);
    bool onHoldExpired(float deltaTime, FString id);
    bool onPawnGraceExpired(float deltaTime, FString id);

    // handover (Step 18)
    bool onHandoverConfirmTimeout(float deltaTime);
    bool onHandoverWatch(float deltaTime);
    void sendNextHandoverChunk();
    void failHandover(const FGameplayTag& reason);
    void resetHandover();
    void resetHandoverReceive();
    void finishHandoverReceive();

    UPROPERTY(Transient) TObjectPtr<USessionTransport> transport;
    UPROPERTY(Transient) TObjectPtr<USessionHeldLifeBook> heldLifeBook;   // K34: held life states and the away outcomes, by identity

    E_SessionPhase phase = E_SessionPhase::Idle;
    E_SessionRole role = E_SessionRole::None;
    FS_SessionSettings settings;
    FS_SessionSecrets secrets;                  // host only (G1)
    FString roomId;
    bool lobbyPasswordWasSet = false;           // a password typed in the lobby beats the saved one (Step 8)

    TMap<FString, FS_PlayerSlot> slots;         // host only, by identity id
    TSet<FString> bannedIds;                    // host only: the runtime truth, saved by Step 8
    TSet<FString> lobbyBans;                    // bans made before the world exists, merged at restore step 2b
    TMap<FString, FString> admissionSources;    // peerId to source key, while the admission window runs
    TMap<FString, FTSTicker::FDelegateHandle> admissionTimers;
    TMap<FString, int32> attemptsBySource;

    TSet<TWeakObjectPtr<const APlayerController>> announcedLeaves;   // a guest pressed Exit Server (noteLeaveAnnounced)
    TSet<TWeakObjectPtr<const APlayerController>> leavesDone;        // runLeave already ran for this controller
    TMap<FString, TWeakObjectPtr<APawn>> keptPawns;                  // identity to the frozen pawn
    TMap<FString, FTSTicker::FDelegateHandle> pawnTimers;            // dropGraceSeconds
    TMap<FString, FTSTicker::FDelegateHandle> holdTimers;            // awayHoldSeconds
    bool leaveAnywayConfirmed = false;                               // one use (Step 16)
    TMap<FString, FS_ChatBucket> chatBuckets;                        // Step 17
    TMap<FString, int32> wrongPasswordsBySource;                     // G15
    TMap<FString, double> lockedUntilBySource;                       // G15, real time

    // guest
    bool awaitingVerdict = false;                                    // a claim was sent and no verdict came yet (G16)
    bool waitingForStart = false;
    bool reconnecting = false;
    bool endHandled = false;                                         // an explicit end already arrived through the kick text
    int32 reconnectAttempt = 0;
    FString joinPassword;
    FString joinInviteSecret;
    E_JoinRoute joinRoute = E_JoinRoute::List;
    TSet<FString> announcedJoins;                                    // client side: identities already announced as joined
    FTSTicker::FDelegateHandle reconnectTimer;
    FTSTicker::FDelegateHandle verdictTimer;
    FTSTicker::FDelegateHandle worldStateTicker;

    // survive resetAll: the screens read them after the session is gone
    FString lastKeptUntilText;
    FGameplayTag lastEndReason;
    FS_PendingHandover pendingHandover;

    // invitation link that arrived before the main menu was ready (Step 22)
    FString pendingLinkRoom;
    FString pendingLinkSecret;
    FTSTicker::FDelegateHandle pendingLinkTimer;

    // handover
    FS_HandoverRun handover;
    FS_HandoverReceive handoverReceive;

    mutable TSet<FName> warnedCarriers;

    FGameplayMessageListenerHandle readyHandle;
    FGameplayMessageListenerHandle acceptedHandle;
    FGameplayMessageListenerHandle rejectedHandle;
    FGameplayMessageListenerHandle identityHandle;
    FGameplayMessageListenerHandle loadingFinishedHandle;
    FDelegateHandle networkFailureHandle;
    FDelegateHandle preExitHandle;
};
```

### X.3 `SessionWire.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"

/** B20 Step 22. What the EOS transport sends on its own P2P socket. B05's checks run before any engine connection exists, so the
 *  claim and the verdict need a channel of their own (conflict 4). Pure code, no SDK: the shapes are tested without EOS
 *  (Awaken.SessionLobby.Wire). */
enum class E_SessionWireKind : uint8{
    None = 0,
    Claim = 1,       // guest to host: FS_JoinClaim
    Verdict = 2,     // host to guest: FS_JoinVerdictPacket
    Start = 3,       // host to the room: the connect address (signalStart)
    RoomEnded = 4    // host to one member (kick, ban) or to all (closeRoom): the reason tag
};

/** Which class runs the session transport (Step 22). */
enum class E_SessionTransportPick : uint8{
    Configured,   // the class set in Project Settings > Awaken Session and Lobby, and it is not the EOS one
    Eos,          // UEosSessionTransport: EOS is compiled in, its platform runs and a player is signed in to EOS Connect
    Null          // UNullSessionTransport: the fallback, in-process only (no other PC can find or join)
};

class THEAWAKEN_API FSessionWire{
public:
    // ---- packets ----
    /** One P2P packet: 'A' 'W' version kind messageId(2, little endian) index count, then a piece of the UTF-8 JSON payload. */
    static constexpr uint8 magic0 = 'A';
    static constexpr uint8 magic1 = 'W';
    static constexpr uint8 version = 1;
    static constexpr int32 headerBytes = 8;
    /** A message larger than this is never sent and never put together (a claim with its ID token is about 2 KB). */
    static constexpr int32 maxMessageBytes = 32768;

    /** Splits one message into packets of at most maxPacketBytes (EOS: EOS_P2P_MAX_PACKET_SIZE). Empty when it does not fit. */
    static TArray<TArray<uint8>> splitMessage(E_SessionWireKind kind, uint16 messageId, const FString& payload, int32 maxPacketBytes);

    static FString claimToPayload(const FS_JoinClaim& claim);
    static bool payloadToClaim(const FString& payload, FS_JoinClaim& claim);
    static FString verdictToPayload(const FS_JoinVerdictPacket& verdict);
    static bool payloadToVerdict(const FString& payload, FS_JoinVerdictPacket& verdict);
    static FString startToPayload(const FString& connectAddress);
    static bool payloadToStart(const FString& payload, FString& connectAddress);
    static FString roomEndedToPayload(const FGameplayTag& reason);
    /** An unknown tag name gives an empty tag, never a made-up one. */
    static bool payloadToRoomEnded(const FString& payload, FGameplayTag& reason);

    // ---- source keys (G16) ----
    /** The source key of a P2P sender: its Product User Id (as EOS reports it, lower case) and the socket name. */
    static FString makeSourceKey(const FString& productUserId);
    /** The Product User Id inside a source key made by makeSourceKey. Empty for anything else. */
    static FString remoteIdFromSourceKey(const FString& sourceKey);
    static const TCHAR* socketName();   // the EOS P2P socket of B20, separate from the engine's net driver
    static constexpr uint8 channel = 97;   // B20's packets are read on this channel only

    // ---- the room (EOS lobby attributes) ----
    /** Everything in FS_RoomInfo but the room id, as text. No password, hash or secret is in FS_RoomInfo (acceptance 3). */
    static void roomToAttributes(const FS_RoomInfo& info, TMap<FString, FString>& attributes);
    /** False when a key is missing or a value does not parse: not an Awaken room of this layout. */
    static bool attributesToRoom(const TMap<FString, FString>& attributes, FS_RoomInfo& info);
    static TArray<FString> attributeKeys();
    /** B20 3.2. Open: everyone. Locked: only a friend of the host (on Steam or Epic). Hidden: never in a list, only by link. */
    static bool isListedFor(E_SessionVisibility visibility, const FString& hostId, const TSet<FString>& localFriendIds);
    /** The EOS lobby permission level as its number (EOS_ELobbyPermissionLevel): 0 PUBLICADVERTISED, 2 INVITEONLY.
     *  Locked is advertised too, and isListedFor hides it from non-friends: JOINVIAPRESENCE only reaches Epic friends, never Steam ones. */
    static int32 lobbyPermissionFor(E_SessionVisibility visibility);

    // ---- which transport (Step 22) ----
    /** Pure. why is the text the log prints. */
    static E_SessionTransportPick chooseTransport(bool hasConfiguredClass, bool configuredIsEos, bool eosCompiledIn, bool eosReady, FString& why);
};

/** Puts packets back together, one message in flight per sender. Packets of one sender arrive in order (EOS reliable ordered). */
class THEAWAKEN_API FSessionWireAssembler{
public:
    /** True when this packet completed a message: kind and payload are then set. A bad packet is dropped, and so is that sender's unfinished message. */
    bool addPacket(const FString& senderKey, const uint8* data, int32 size, E_SessionWireKind& kind, FString& payload);
    void forgetSender(const FString& senderKey);
    void reset();
    int32 getPendingCount() const{
        return partials.Num();
    }

    /** Senders with an unfinished message at the same time. A new sender past this is dropped. */
    static constexpr int32 maxPendingSenders = 64;

private:
    struct FPartial{
        E_SessionWireKind kind = E_SessionWireKind::None;
        uint16 messageId = 0;
        uint8 count = 0;
        uint8 nextIndex = 0;
        TArray<uint8> bytes;
    };
    TMap<FString, FPartial> partials;
};
```

### X.4 `SessionHeldLifeBook.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_AwayDeathResolver.h"
#include "SessionHeldLifeBook.generated.h"

class APlayerState;

// K34: one away player's life state, kept by Doc B20 next to Save's held character (R13 3.3) for the length of the hold.
USTRUCT()
struct THEAWAKEN_API FS_HeldLifeEntry{
    GENERATED_BODY()

    // UCheckpointSubsystem::captureHeldLifeState at the leave (B02 CP9.6).
    UPROPERTY() FS_HeldLifeState lifeState;
    // The kept pawn's outcome while the player was away (IBPI_AwayDeathResolver::storeAwayOutcome): bled out, or revived.
    UPROPERTY() bool hasOutcome = false;
    UPROPERTY() FS_PendingAwayDeath outcome;
    // Real time, the same rule as Save's held state (awayHoldSeconds). An expired entry is never applied.
    UPROPERTY() double expiresAtRealTime = 0.0;
};

// K34 / CD16: Doc B20's half of the held life state. B20 owns one of these and registers it as B02's IBPI_AwayDeathResolver.
// Leave: noteLeave stores the captured life state. Away: the kept Downed pawn reports its outcome here. Return (after B06's
// player restore): applyOnReturn hands the outcome to resolveReturnedPlayer, or the held state to restoreHeldLifeState.
// Keys are B20 slot ids (USessionHandshakeSubsystem::normalizePeerId); outcome identities are normalized on the way in.
UCLASS()
class THEAWAKEN_API USessionHeldLifeBook : public UObject, public IBPI_AwayDeathResolver{
    GENERATED_BODY()

public:
    /** Host. At the leave, once Save stored the held character. Replaces an older entry of the same id. */
    void noteLeave(const FString& id, const FS_HeldLifeState& lifeState, double holdSeconds);
    /** Host. After B06 restored the returning player (P6). True when a held life state or an away outcome was applied. The entry goes either way. */
    bool applyOnReturn(const FString& id, APlayerState* player);
    /** The hold ended without a return (expired, or an Away player removed or banned). A bled-out outcome is not lost: it becomes a pending
     *  death, saved with the world, and applied when the player next returns (K34 gap, decision 2026-12-11). Any other entry is dropped. */
    void endHold(const FString& id);
    /** Drops the entry only (Start Again, a leave without a hold). A pending death stays. */
    void forget(const FString& id);
    void reset();

    // ---- pending deaths (a bleed-out whose hold ran out). Saved in FS_SessionSaveRecord. ----
    TArray<FS_PendingAwayDeath> getPendingDeaths() const;
    /** Host, world restore (B20 restore step 2b): replaces the pending deaths with the file's. */
    void setPendingDeaths(const TArray<FS_PendingAwayDeath>& deaths);
    /** Start Again: the world and its bags start over, so no old death is applied. */
    void clearPendingDeaths();
    bool hasPendingDeath(const FString& id) const;

    bool isHeld(const FString& id) const;
    const FS_HeldLifeEntry* find(const FString& id) const;

    // IBPI_AwayDeathResolver (B02 CD16)
    virtual void storeAwayOutcome_Implementation(const FS_PendingAwayDeath& outcome) override;
    // The held inventory is a Character snapshot inside Save's held state, which B20 cannot edit: false, so B02 detaches the bag
    // on the return, from the restored inventory, at the stored death spot (the contract's documented fallback).
    // Not built on purpose (decision 2026-12-11): a bag made now would exist twice once the hold runs out, because the player then
    // returns from the previous Character file, which still holds it. endHold keeps the death pending instead.
    virtual bool detachHeldBag_Implementation(const FString& playerIdentity, FVector location) override;

private:
    void purgeExpired();
    // A held entry whose hold ended: keeps its bled-out outcome as a pending death.
    void promoteOutcome(const FString& id, const FS_HeldLifeEntry& entry);

    UPROPERTY() TMap<FString, FS_HeldLifeEntry> entries;
    // By B20 slot id (normalized). The outcome is never a revive (a revive after the hold changes nothing on the return).
    UPROPERTY() TMap<FString, FS_PendingAwayDeath> pendingDeaths;
};
```

### X.5 `EosSessionTransport.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "SessionLobbyFramework/SessionTransport.h"
#include "EosSessionTransport.generated.h"

struct FEosSessionTransportState;

/** Step 22. USessionTransport over EOS: one EOS lobby per server (create, find, join, leave, kick, invite) and B20's own P2P
 *  socket for the claim, the verdict, the start signal and the room-ended reason (conflict 4). It runs on the EOS platform and the
 *  EOS Connect player that OnlineSubsystemEOS created for K11 (AwakenEosAuth): no second platform, no second login.
 *
 *  Visibility (B20 3.2, acceptance 5): Open and Locked lobbies are advertised, Hidden ones are invite only and joined by id (the
 *  link). A Locked lobby is listed only to a friend of its host, and the host's door refuses a non-friend (NotFriend).
 *
 *  Without the EOS SDK (EOSShared off) or without a signed-in EOS player, every function fails closed like the base class.
 *  Callbacks are raised on the game thread. The log category is LogAwakenEosTransport. Needs two real PCs to test (Step 22 check). */
UCLASS()
class THEAWAKEN_API UEosSessionTransport : public USessionTransport{
    GENERATED_BODY()

public:
    // ---- host ----
    virtual void createRoom(const FS_RoomInfo& info, TFunction<void(bool ok, const FString& roomId)> onDone) override;
    virtual void updateRoom(const FS_RoomInfo& info) override;
    virtual void closeRoom(const FGameplayTag& reason) override;
    virtual void kickFromRoom(const FString& peerId, const FGameplayTag& reason) override;
    virtual bool isFriendOfHost(const FString& peerId) const override;
    virtual void getRoomMembers(TArray<FS_PlayerSlot>& members) const override;
    virtual void signalStart(const FString& connectAddress) override;
    virtual void sendVerdict(const FString& sourceKey, const FS_JoinVerdictPacket& verdict) override;
    virtual FString getVerifiedRemoteId(const FString& sourceKey) const override;
    virtual void sendInvite(const FString& peerId) override;
    virtual FString getHostConnectAddress() const override;

    // ---- guest ----
    virtual void findRooms(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone) override;
    virtual void joinRoom(const FString& roomId, TFunction<void(bool ok, const FGameplayTag& failReason)> onDone) override;
    virtual void leaveRoom() override;
    virtual void sendClaim(const FS_JoinClaim& claim) override;

    virtual void PostInitProperties() override;
    virtual void BeginDestroy() override;

    /** True when this build has the EOS SDK, OnlineSubsystemEOS's platform is running and a player is signed in to EOS Connect. The subsystem chooses this transport only then. */
    static bool isEosReady();

private:
    /** Starts the EOS side on first use (the player signs in after the game instance starts). Null when EOS is not usable. */
    FEosSessionTransportState* getState();

    /** Step 22: a game started by an invitation link (awaken://join/ROOMID/SECRET on the command line) raises onLinkOpened once. */
    bool checkCommandLineLink(float deltaTime);

    TSharedPtr<FEosSessionTransportState> state;
};
```

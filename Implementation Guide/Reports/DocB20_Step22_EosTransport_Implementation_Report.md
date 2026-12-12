# Doc B20 Step 22: EOS session transport, implementation report

Date: 2026-12-11. Branch `claude/b20-eos-transport-e0ad24`, cut from `yasir` (`6d79008`). Not pushed, not merged into `yasir`.

## What was built

| Piece | File | What it does |
|---|---|---|
| EOS transport | `Public/SessionLobbyFramework/EosSessionTransport.h`, `Private/SessionLobbyFramework/EosSessionTransport.cpp` | Every `USessionTransport` function over the EOS SDK (table below). Log category `LogAwakenEosTransport`. Without the SDK, or with no signed-in EOS player, every function fails closed like the base class. |
| Wire format and rules | `Public/SessionLobbyFramework/SessionWire.h`, `Private/SessionLobbyFramework/SessionWire.cpp` | Pure code, no SDK: the P2P packet layout and reassembly, the claim / verdict / start / room-ended payloads, the source key, the lobby attributes, the visibility rule, the lobby permission and the run-time choice of transport. |
| Run-time choice | `USessionSubsystem::createTransport`, new `refreshTransportChoice` | EOS when it is compiled in, its platform runs and a player is signed in to EOS Connect; otherwise the Null transport with a warning that names the reason (an error in Shipping). Chosen again at `createServer`, `findOpenSessions` and a join while Idle, because OnlineSubsystemEOS may come up after the game instance. |
| Platform invitations | `USessionSubsystem::joinByPlatformInvite`, `onPendingLinkTick` | An accepted EOS invitation (overlay) has a room id and no B20 secret. It joins by room id on the list route, so the host's door still asks for the password and still checks Locked friends. |
| Shared EOS handles | `Private/SessionHandshakeFramework/EosConnectAuth.h/.cpp` (K11) | Two accessors, `getPlatformHandle` and `getLocalUserHandle`. The transport uses K11's platform and K11's signed-in player: no second platform, no second login. |
| Settings | `UAwakenSessionSettings` | `eosBucketId` (only lobbies of this bucket are listed), `friendListRefreshSeconds` (how old the friend set may get). `isValid` refuses an empty bucket. |
| Tests | `Private/SessionLobbyFramework/Tests/SessionWireTest.cpp` | 5 tests, `Awaken.SessionLobby.Wire.*` (below). |
| Editor setup | `FIXPASS_EDITOR_CHANGES.md` section 15 | Portal, plugins, artifact, `DefaultEngine.ini` keys, B20 settings, link handler, a first check. |

`TheAwaken.Build.cs` is unchanged: K11 already links `EOSSDK` and `EOSShared` when the `EOSShared` plugin is on, and the transport needs nothing else. It calls the EOS SDK directly (the guide's table), not the OnlineSubsystem session interface, so `OnlineSubsystem` and `OnlineSubsystemUtils` stay out of the module. The `NetDriverEOS` and the `OnlineSubsystemEOS` platform are plugins the user turns on (section 15), not module dependencies.

### The table of Step 22, as built

Every SDK name was checked against the headers shipped with UE 5.8 (`Engine/Source/ThirdParty/EOSSDK/SDK/Include`) and the build compiles against them.

| `USessionTransport` | EOS calls |
|---|---|
| `createRoom` | `EOS_Lobby_CreateLobby` (members = `maxPlayers`, bucket = `eosBucketId`, host migration off, join by id on, invites on, presence off), then the attributes through `EOS_Lobby_UpdateLobbyModification`, `EOS_LobbyModification_SetPermissionLevel`, `EOS_LobbyModification_AddAttribute`, `EOS_Lobby_UpdateLobby` |
| `updateRoom` | the same modification path (visibility can change) |
| `closeRoom` | a `RoomEnded` packet with the reason to every member, then `EOS_Lobby_DestroyLobby` |
| `kickFromRoom` | a `RoomEnded` packet with the reason, then `EOS_Lobby_KickMember` |
| `findRooms` | friend set first (Locked), then `EOS_Lobby_CreateLobbySearch`, `EOS_LobbySearch_SetParameter` (bucket), `EOS_LobbySearch_Find`, `CopySearchResultByIndex`, `EOS_LobbyDetails_CopyInfo`, `EOS_LobbyDetails_CopyAttributeByKey`; filtered by `FSessionWire::isListedFor` |
| `joinRoom` | `EOS_Lobby_JoinLobby` with the search result, or `EOS_Lobby_JoinLobbyById` (link, invitation); the host is read with `EOS_Lobby_CopyLobbyDetailsHandle` + `EOS_LobbyDetails_GetLobbyOwner`. `EOS_Lobby_TooManyPlayers` gives `SessionFull`, anything else `PlatformError`. A reconnect while still a member answers ok at once. |
| `leaveRoom` | `EOS_Lobby_LeaveLobby` |
| room member events | `EOS_Lobby_AddNotifyLobbyMemberStatusReceived` (host: joined, left, disconnected, kicked; guest: kicked or closed ends the room) |
| invitations | `EOS_Lobby_SendInvite`; `EOS_Lobby_AddNotifyLobbyInviteAccepted` and `EOS_Lobby_AddNotifyJoinLobbyAccepted` raise `onLinkOpened(roomId, "")` |
| `sendClaim`, `sendVerdict`, `signalStart`, room-ended reason | EOS P2P on B20's own socket `AwakenSession`, channel 97: `EOS_P2P_SendPacket` (reliable ordered, delayed delivery on), `EOS_P2P_GetNextReceivedPacketSize` / `EOS_P2P_ReceivePacket` on channel 97 only, `EOS_P2P_AddNotifyPeerConnectionRequest` + `EOS_P2P_AcceptConnection` (a host accepts every peer, the door decides; a guest only its room's host) |
| `getVerifiedRemoteId` | the Product User Id in the source key `<puid>|AwakenSession`: the P2P sender EOS authenticated, whatever the claim says (G16) |
| `isFriendOfHost` | a cached `TSet`: Epic friends (`EOS_Friends_QueryFriends`) and Steam friends (`SteamFriends()`, immediate friends), both mapped with `EOS_Connect_QueryExternalAccountMappings` (128 per call) and `EOS_Connect_GetExternalAccountMapping`. An id that cannot be mapped is not a friend. Fetched at room creation, on a member join and before a search, at most every `friendListRefreshSeconds`. |
| `getHostConnectAddress` | `EOS:<ProductUserId>` (`EOS_CONNECTION_URL_PREFIX` + `EOS_URL_SEPARATOR` from EOSShared), what `NetDriverEOS` connects to |
| command-line link | `awaken://join/ROOMID/SECRET` on the command line raises `onLinkOpened` once, on the first tick; the subsystem queues it until the main menu |

### Packets

An EOS P2P packet holds at most 1170 bytes and a claim carries the EOS ID token (about 1 to 2 KB), so messages are split. Each packet: `'A' 'W'`, version 1, kind (1 claim, 2 verdict, 3 start, 4 room ended), message id (2 bytes), index, count, then a piece of the UTF-8 JSON of the struct (`FJsonObjectConverter`). A message over 32 KB is never sent or put together. The assembler keeps one unfinished message per sender (64 senders at most) and drops a bad or out-of-order piece together with that sender's unfinished message.

## Decisions (PROPOSED)

1. **Locked lobbies are advertised, not `JOINVIAPRESENCE`.** The guide's table maps Locked to `JOINVIAPRESENCE`, but EOS presence reaches only Epic friends: a Steam friend of the host could never see the server, and "friends on Steam or Epic" (conflict 7) would fail. Locked is `PUBLICADVERTISED` with its visibility in an attribute; a guest's list shows it only when the host is in the guest's own friend set, and the host's door refuses a non-friend with `NotFriend` (unchanged). The cost: a non-friend's raw EOS search can see that the lobby exists (host name, player count). They cannot get in.
2. **JSON on the wire, not `FMemoryWriter`.** The guide suggests `FMemoryWriter`. JSON is version-tolerant (a new field does not break an older build's parse) and the structs are small; the size is covered by the split.
3. **A platform invitation joins on the list route.** It carries no B20 secret, so it does not skip the password. Inviting a player to a password-protected server still needs the password; a Hidden server without a password works by invitation.
4. **Kick and close send the reason first.** EOS's kicked or closed status has no reason, so the host sends a `RoomEnded` packet with the tag before it kicks or destroys. If the packet is lost, the guest still leaves on the status and the subsystem says `ConnectionLost`.

## Tests

| Test | Checks |
|---|---|
| `Awaken.SessionLobby.Wire.ClaimAndVerdict` | A 3 KB claim (with a non-ASCII character) splits into several packets of at most 1170 bytes and comes back field by field; a verdict (tag, address, settings, kept-until text) fits one packet and comes back; non-JSON is refused. |
| `Awaken.SessionLobby.Wire.StartAndRoomEnded` | Start and room-ended payloads; an unknown tag name gives no tag. |
| `Awaken.SessionLobby.Wire.Assembler` | Two senders at once do not mix; out-of-order, wrong magic, wrong version, unknown kind and short packets are dropped with nothing kept; a message over the limit is never split; kind None is never sent. |
| `Awaken.SessionLobby.Wire.RoomAndVisibility` | Source keys (G16); room attributes both ways, a missing key, an unknown visibility and a non-number are refused; no attribute carries a secret; Open/Locked/Hidden listing rules; the lobby permission per visibility. |
| `Awaken.SessionLobby.Wire.TransportChoice` | Every branch of the choice and its log text; in the test process (no EOS platform) `isEosReady` is false and the EOS transport fails closed: `createRoom` false, `joinRoom` `PlatformError`, `findRooms` empty, no friends, no members, `sendClaim` and `leaveRoom` safe. |

## Build and test results

- Editor Development build: succeeds, no warnings. The first build stopped on one C4458 (a local named `owner` hid a member); fixed.
- `Awaken.SessionLobby.*`: 8/8 (the 3 from before plus the 5 new). The log shows the fallback: `Session transport: Null, because no EOS platform is running or no player is signed in to EOS Connect ...`.
- `Awaken.SessionHandshake.*`: 6 pass, 2 fail (`Modes`, `Pipeline`): the same baseline as `yasir`, missing-content error logs only, no failed check.
- `Awaken.Coop.*`: 9/9 (run again on the final build).

**Found by the tests:** the editor process runs an EOS platform with nobody signed in. The first version counted that as "EOS ready", so PIE would have picked the EOS transport and every co-op call would have failed closed. `isEosReady` now also needs a player signed in to EOS Connect; the subsystem chooses again at host, search and join while Idle, so a sign-in after start-up is picked up.

## Live two-PC checklist (cannot run here)

Needs section 15 of `FIXPASS_EDITOR_CHANGES.md` done, two PCs on different networks, and three pairings: Steam and Steam, Epic and Epic, Steam and Epic. On both PCs filter the log for `LogAwakenEosTransport`, `LogAwakenSession` and `LogAwakenHandshake`. Each line says what passes.

1. **Transport chosen.** Both PCs log `Session transport: EosSessionTransport`. Fails: `Null, because ...` names the missing setup.
2. **Create.** PC A hosts an Open server: `Room <id> created (visibility 0)`, no `UpdateLobby failed`.
3. **Find.** PC B opens the server list: A's room shows with the right host name, `1/8` players, build and password lock. The log says `Room search: N lobbies in the bucket, M listed`.
4. **Wait in the room.** B joins while A is still in the lobby: A logs `<B> joined room`, A's lobby screen lists B with its display name (a second later), B gets `NotAccepting` and waits.
5. **Start.** A starts the world: B receives the start signal, sends its claim again, gets the verdict and travels to `EOS:<A's id>`. B is in the world. (This checks the claim and verdict channel and that `NetDriverEOS` accepts the address; if B cannot connect, check the exact address format in the 5.8 `NetDriverEOS` first.)
6. **G16.** In A's log the claim's source key and the verified id are B's own Product User Id.
7. **Password.** A server with a password: a wrong one gives `WrongPassword` after the start; the right one joins. Five wrong ones lock B out for 60 s (G15).
8. **Locked.** A hosts Locked. A friend of A (on either store) sees it in the list and joins. A non-friend does not see it; with A's link the non-friend gets `NotFriend` after the start.
9. **Hidden.** A hosts Hidden: it never shows in B's list. A's invitation link (`awaken://join/...`) opened on B joins it (also from a cold start through the protocol handler), and skips the password.
10. **Platform invitation.** A invites B from the server screen (Epic overlay): B accepts and joins by room id; a password server still asks for the password.
11. **Kick and ban in the lobby.** A removes B from the room: B returns to the menu with `Removed`. A bans B: B gets `Banned`, and B's next join is refused.
12. **Full.** With `maxPlayers` reached, a further guest gets `SessionFull` (from the lobby or from the door).
13. **Leave.** B leaves on purpose: A logs `<B> left room`. B joins again: it works (a removed player may return, a banned one not).
14. **Host quits.** A quits to the menu: B gets `HostQuit` (the room-ended packet) and returns to the menu.
15. **Drop and reconnect.** Pull B's network cable for 10 s: B shows `Reconnecting`, then rejoins with the same character (the room join answers at once because B is still a member, or joins again).
16. **Host crash.** Close A's laptop lid: B shows `Reconnecting`, then `ConnectionLost` after the tries (`ConnectionTimeout` 15 s of section 15 plus 3 × 4 s).
17. **Strict NAT.** One PC behind a strict NAT (mobile hotspot): it still connects through the EOS relay, or fails with a clear `PlatformError` in the log, never a hang.
18. **Steps 7 to 17 of the guide** over the real transport: the leave pipeline, the away hold and its return, remove and ban in the world, chat, Start Again.
19. **K7 host handover (guide Step 18).** With A hosting and B and C connected and one player offline (held state): A starts a handover to B. Check, in order:
    1. B gets the confirm prompt; declining changes nothing and A gets `HandoverDeclined`.
    2. Accepting: the copy goes over in chunks (the progress shows), every file's MD5 matches, the old session ends only after the copy is verified (acceptance 12).
    3. B's new slot has a new WorldID, and every file of it, the offline player's Character file included, carries that WorldID (Step 18.1, conflict 6).
    4. B creates the new server with the same visibility and settings and invites everyone from the old session; A and C accept and join B.
    5. The connected players and the held player keep their characters, inventories and vitals (the `Vitals.Character` record) on B's world; the held player returning inside the hold gets their held state.
    6. Pull B's cable during the copy: the old session stays, A is still the host, nothing on B's disk is installed.

## What I could not check

- Anything that needs the EOS backend: the whole live checklist above.
- Whether `NetDriverEOS` reads B20's channel 97 packets. The EOS socket subsystem's own receive code is not in the 5.8 install (only its headers). B20 reads only its channel and socket, so it never takes the net driver's packets; if the net driver reads every channel, a claim sent to a host that is already listening could be lost. Live check 5 shows it; the fix would be to send the claim before the host listens, or to move B20's messages to the lobby's member attributes.
- Whether `EOS_Lobby_JoinLobbyById` lets a player into an invite-only lobby with join-by-id on (live check 9).
- Whether a guest gets the `EOS_LMS_KICKED` status about itself (the room-ended packet covers it either way).
- Whether EOS P2P is end-to-end encrypted. EOS documents P2P as DTLS-encrypted; if that is wrong, the password in the claim needs the salt challenge of Step 22's "Two things to settle".
- The exact `awaken://` launch argument syntax for Steam and the Epic launcher.

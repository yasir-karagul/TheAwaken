# Doc B20 Step 20b: the EOS friends list (Server Friends, Invite tab)

Branch `yasir`, 2026-12-20. Follow-up to Mohamed's delivery of 2026-12-19 (`Mohamed_Delivery_2026-12-19_Integration_Report.md`, section 6). There, `UEosSessionTransport` did not override `getOnlineFriends`, so with EOS the tablet's Invite tab was always empty.

## 1. What was built

`UEosSessionTransport::getOnlineFriends` lists the host's online friends: the same Epic and Steam friends that `isFriendOfHost` already used.

- **The friend fetch remembers where each friend came from.** The fetch already maps Epic account ids and SteamIDs to EOS Product User Ids (Step 22). For each Product User Id it now also keeps the Epic account id and/or the SteamID it was found through (`friendRecords`). `friendIds`, the set `isFriendOfHost` reads, is built from the same records, so the Locked-server rule is unchanged.
- **A Steam friend** is read from Steam when the list is asked for: the persona state (offline = not listed), the persona name, and the game being played. A game with another app id than ours means `InAnotherGame`.
- **An Epic friend** is read from EOS presence. After each fetch, `warmFriendDetails` asks the SDK once per friend per login for presence (`EOS_Presence_QueryPresence`, skipped when `EOS_Presence_HasPresence` is already true; the SDK keeps a friend's presence current after that). It also asks for our own presence, whose product id is "our game". A friend whose presence names another product is `InAnotherGame`. The name comes from EOS (`EOS_Connect_QueryProductUserIdMappings`, then `EOS_Connect_CopyProductUserInfo`: the account the player last signed in with).
- **One player in both lists:** an `Online` answer wins over `InAnotherGame`. The row's `platformTag` is `Steam` or `Epic`, whichever answered.
- **Fails closed:** a friend with no EOS id, an offline friend, or one whose state is not known yet is not listed. With no signed-in EOS player the list is empty. A name that is not known yet shows the first 8 characters of the id (never an empty row).
- **Order:** `Online` friends first, then by name.
- **Refresh:** each call also asks for a newer friend list, rate-limited by `friendListRefreshSeconds` (60 s), so a later call shows newer friends.

The status rule is a pure static function, `UEosSessionTransport::pickFriendStatus(online, friendProduct, ownProduct, out)`, so it is tested without the SDK. When our own product is unknown, nobody is marked `InAnotherGame`.

`USessionSubsystem::getInvitableFriends` and `inviteFriend` (Mohamed's) are unchanged: `inviteFriend` still accepts only an id the transport listed and only when it is `Online`. `sendInvite` (an EOS lobby invite to the Product User Id) already existed.

## 2. Files

| File | Change |
|---|---|
| `Public/SessionLobbyFramework/EosSessionTransport.h` | `getOnlineFriends` override and the static `pickFriendStatus`. |
| `Private/SessionLobbyFramework/EosSessionTransport.cpp` | `eos_presence.h`; presence handle; `FFriendRecord` / `friendRecords`; the mapping records the source account; `finishFriends` builds `friendIds` from the records and calls `warmFriendDetails`; new `eosDisplayName`, `readPresence`, `listOnlineFriends`; `pickFriendStatus` and `getOnlineFriends`. |
| `Private/SessionLobbyFramework/Tests/SessionServerFriendsTest.cpp` (Mohamed's) | The EOS check now reads "no EOS player: lists no friends" (still true in a test run). New checks of `pickFriendStatus` (offline, our game, no game, another game, own product unknown). |
| `Implementation Guide/SessionLobby_B20_StepByStepImplementationGuide_TheAwaken.md` | A fix-pass row for Step 20b and a "Built" note in Step 20b. |

**Build fixes, outside B20.** The edit changed how the unity build groups files, and two kinds of name clash appeared. Each is in file-local helpers that have the same name in two files, which collide only when both files land in one unity unit:

| File | Rename |
|---|---|
| `Private/UIHUDSettingsFramework/JoinAndHostWidget.cpp` (Mohamed's, new) | `getManager`, `getSession` to `joinHostManager`, `joinHostSession` |
| `Private/UIHUDSettingsFramework/ServerLobbyWidget.cpp` (Mohamed's, new) | `getManager`, `getSession` to `lobbyManager`, `lobbySession` |
| `Private/UIHUDSettingsFramework/NewGameSetupWidget.cpp` (Mohamed's) | `getManager` to `newGameManager` |
| `Private/CarryEncumbranceFramework/UCarryComponent.cpp` | `findMessageRouter` to `carryMessageRouter` (an older latent clash, found by a scan of the module) |
| `Private/CraftingFramework/UCraftingComponent.cpp` | `findMessageRouter` to `craftingMessageRouter` (same) |
| `Private/InteractionCoreFramework/InteractionComponent.cpp` | `raiseMessage` to `raiseInteractionMessage` (same) |
| `Private/InteractionFrameworkExtension/InteractionExtension.cpp` | `raiseMessage` to `raiseExtensionMessage` (same) |

No behaviour changed in those files. A scan of every top-level anonymous-namespace and `static` helper in `Source/TheAwaken/Private` finds no other name defined in two files.

## 3. Build and tests

- Editor Development build: passes, no warnings. The first try failed on the three UI widget clashes above (C2084); fixed by the renames.
- `Automation RunTests Awaken.SessionLobby+Awaken.UI+Awaken.Interaction+Awaken.Carry+Awaken.Crafting`, headless:
  - Session Lobby 10/10 (with the new `pickFriendStatus` checks in `ServerFriends`), UI 6/6, Interaction 7/7, Interaction Extension 2/2.
  - Carry 0/11 and Crafting 0/14: the same content-log failures as before (the difficulty-profile ensure in the test world). No check of their own failed, so the helper renames changed nothing there.
- **Not tested:** the live list. It needs two machines with real Epic and Steam accounts that are friends (Step 22 live checklist). To add to that checklist: the host sees an online friend in the Invite tab with the right name and tag; a friend in another game shows with Invite off; an offline friend is missing; Invite sends an EOS lobby invite that the friend receives.

## 4. Open

- `GetFriendGamePlayed` reports any Steam game. A friend playing our game outside Steam (Epic store build) shows as Online through EOS presence, not Steam.
- The Epic name is the name of the account the friend last signed in with, so a Steam player's Steam name can show on an Epic row. Good enough for a row; change it if the designer wants the Epic name always (`EOS_UserInfo_QueryUserInfo`, one query per friend).

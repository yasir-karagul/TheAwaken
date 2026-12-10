# B05 guide section: K11 player authentication (2026-12-11)

This text belongs in `Implementation Guide/SessionHandshake_B05_StepByStepImplementationGuide_TheAwaken.md`. That guide is not in git yet (it is untracked in the fix-pass working tree of `yasir`), so the section is kept here until it is merged. Two places:

1. **The "Fix pass 2026-12" table at the top**: add this row.

| Where (class / file) | What is different now | From |
|---|---|---|
| `SteamAuthProvider`, `EosAuthProvider`, new `PlatformAuthRules`, `EosConnectAuth` | K11 done: guests are verified with an EOS Connect ID token (plus a Steam ticket and licence check on a Steam host). The verified EOS Product User Id is the PlayerIdentity. See the note at the top of step 11. | K11 |

2. **Directly under the heading "### Step 11. The Steam and Epic providers"**: paste the block below.

---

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

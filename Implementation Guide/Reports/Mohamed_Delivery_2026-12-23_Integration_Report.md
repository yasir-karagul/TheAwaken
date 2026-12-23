# Mohamed's delivery of 2026-12-23: integration report

Branch: `yasir`. Integrated on 2026-12-23.

Mohamed sent one folder, `TheAwaken/` (also as `TheAwaken.zip`, same content): a full copy of the `Source/TheAwaken` module. It has no guides, Config, Content or `.uproject`.

## 1. How it was merged

- **Base:** his copy was scored against every commit in git. The closest is `d3309bc` (the integration of his 2026-12-19 delivery), so he started from there and does not have our later commits.
- **Merge:** three-way, file by file (base `d3309bc`, ours `6dba14c`, his copy).

| Result | Files |
|---|---|
| His change taken (our side untouched since the base) | 22 (19 changed, 3 new) |
| Our change kept (he still has the base version) | 13 |
| Changed on both sides | 1: `GameFlowSubsystem.cpp`, merged with no conflict |
| His version refused | 1: `CoopTests/PieceStorageMeasure.cpp`, which lacks our unity-build fix of 2026-12-20 |

His two empty folders (`Private/CheckpointRespawnFramework/00Enums`, `Public/ProcessingFramework/03Interfaces`) are not added: git does not keep empty folders.

## 2. What changed, by framework

### 2.1 Doc B14 Weather: a fog layer over the weather type (new)

Fog can now lie over any weather, with its own amount (0 to 1) and end time. It no longer has to be a weather period of its own.

| File | Change |
|---|---|
| `Private/WeatherFramework/WeatherSimulationFog.cpp` (new) | The fog rules: a morning roll (more likely on wet ground, or a whole foggy day), and rolls when rain or snow starts or stops. Storm and Blizzard clear it. |
| `WeatherSimulation.h/.cpp` | `fogRandom` (its own stream, so fog never changes which weather is drawn), `fogMemory`, `getNextEventGameTime`. `advanceTo` also stops at fog events. |
| `DA_WeatherTuning.h/.cpp` | New `FS_FogSeasonChances` and `fogChancesBySeason`, with defaults for the five season keys (Fall is the foggiest), and the fog hours. |
| `01Structs/S_WeatherFramework.h` | `fogAmount` and `fogEndGameTime` in the replicated `FS_WeatherState`; `FS_WeatherFogMemory`; the three fog fields in `FS_WeatherSaveRecord`. |
| `WeatherSubsystem.h/.cpp` | `getFogAmount` (Blueprint), one timer for the next period end or fog event, `devForceFog`. `registerIndoorZone` / `unregisterIndoorZone` are now Blueprint callable. |
| `WeatherSubsystemSave.cpp` | Fog is saved and restored. The record version stays 1: an older save has no fog fields and loads with no fog. |
| `WeatherCheatCommands.cpp` | New command `Awaken.Weather.Fog <amount 0 to 1> <in-game hours>`. |

### 2.2 Doc B21 Environment: draws the fog layer

`EnvironmentSources.h/.cpp`, `EnvironmentManager.h/.cpp`, `EnvironmentManagerEffects.cpp`: the manager follows the replicated fog amount over `blendSeconds` and thickens the height fog toward the density of the Fog presentation. It never thins the current look.

### 2.3 Doc B05 Session Handshake: commands for the manual test cases

| File | Change |
|---|---|
| `SessionHandshakeDevCommands.cpp` (new) | `Awaken.Handshake.` Status, Mode, Null, Join, Admission, Consume, Release, Mod, Gate, Lookup, Identity, Players, Listen. Not in Shipping. |
| `SessionHandshakeDevTools.h` (new) | `UDevJoinGate` and `UDevCharacterLookup`, used by those commands. |
| `NullPlatformAuthProvider.h/.cpp` | `nameNeverAnswers`, `releaseCount`, `releasePeer`. |
| `Tests/SessionHandshakePipelineTest.cpp`, `Tests/SessionHandshakePlatformAuthTest.cpp` | Known log errors are declared as expected. **Corrected here**, see section 3. |

### 2.4 Doc B06 Game Flow and Doc R13 Save

- `GameFlowSubsystem.cpp`: five includes used by game code sat inside `#if !UE_BUILD_SHIPPING`. They are now outside, so a Shipping build can see them. Our Progression seeding (`15e6d15`) is kept.
- `SaveSmokeTest.cpp`: the smoke test takes the real save gates (B02, B12) out for its run and puts them back in its clean-up, because they refuse its fake player.

## 3. Our correction to the delivery

His three new `AddExpectedError(..., 0)` lines now use `-1`. In UE, 0 means "must appear at least once"; -1 means "allowed".

- `no EOS SDK`: this project builds with the EOS SDK, so the message never comes. With 0, `PlatformAuth.FailsClosedWithoutPlatform` failed here (it passed before the merge).
- `Difficulty data check failed` (two lines): with 0, `Pipeline` and `Modes` would start to fail once the difficulty profiles exist.

## 4. Build and tests

Editor, Development: **passes, no warnings.**

Headless, `Awaken.Weather+Environment+Cosmetic+SessionHandshake+GameFlow+Save`, run on the DLL from before the merge and again on the merged build. **Same result for every test: 40 of 45 pass.**

| Group | Pass / run | Notes |
|---|---|---|
| Weather | 7/7 | |
| Environment, Cosmetic | 10/10 | |
| Save | 14/14 | |
| Session Handshake | 6/8 | `Pipeline` and `Modes` fail on missing content only (`DA_EnvironmentSettings_Default`, survival tuning) |
| Game Flow | 3/6 | The usual three, content logs only |

Not checked: the fog in a running game, the new console commands, the `Save` smoke test command, a Shipping build. No automated test checks the fog results themselves.

## 5. Open

1. **Fog can come twice.** `/Game/Time/DT_SeasonWeather` still has the rows `spring_fog` (weight 10), `fall_fog` (15) and `winter_fog` (10). The new code calls the Fog type "of the dev command", which suggests these rows should go. Until then those seasons get full Fog periods as well as the new layer. Ask Mohamed, then remove the rows in the editor.
2. **Guides:** B14, B21 and B05 do not describe these changes. Mohamed sent no guides this time.
3. **Send back to Mohamed:** he does not have our commits after `d3309bc`, nor section 3. If he continues from his copy, the next delivery needs the same three-way merge.

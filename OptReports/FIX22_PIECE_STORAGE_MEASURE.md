# FIX-22 / D11: placed-piece measurement (scene P1)

Date 2026-12-11. Branch `claude/jolly-chaum-e12e6e` (based on `yasir` d5f35aa, with the fix pass `1e0ac18`). Not pushed.

## Outcome

**By the D11 thresholds as written: (c), pieces stay one actor per piece.** Both measures stay under the threshold at 2,000 pieces:

| D11 threshold (2,000 pieces) | Measured | Verdict |
|---|---|---|
| Host time: more than a few ms | Steady: **+0.01 to +0.13 ms** per frame when the pieces are dormant near the guest. **+0.9 to +1.2 ms** when the pieces are far from a guest. Burst: +1.5 ms on average for about 5 s, with single frames up to 10 to 13 ms | Below |
| Join burst: about 250 KB | **234 to 238 KB** for one guest (117 B per piece) | Below, **but only just (about 94 %)** |

Caveats the user should weigh before calling (c) final ("to be confirmed at the test", D11):
- **The join burst is right at the line, and it grows in a straight line.** 4,000 pieces gave 447 KB and took 12.7 s at the 100 KB/s client rate. Pieces have no cap, so with the measured 112 to 119 B per piece, about 2,100 to 2,200 pieces cross 250 KB. A server with several bases will pass that.
- **Far pieces have a steady host cost that dormancy does not remove.** This is new: O4 assumed a dormant piece costs nothing. A piece that has never been relevant to a guest is never dormant for that guest's connection, so the host checks it every frame. The cost is about **0.5 ms per 1,000 pieces**, and it does not double with a second guest (2,000 pieces: 1 guest +1.0 ms, 2 guests +1.0 ms). In co-op, a base is usually far from at least one player, so this is the normal case, not a corner case. At 4,000 pieces it was +2.3 ms, near "a few ms".
- A cheap lever inside (c) was measured: a 1 Hz piece update rate (today 100 Hz) halves the far cost (+0.46 ms) and changes nothing else (same bytes, same burst). See "Follow-ups".

## What was measured

Test `Awaken.Coop.Measure.PieceStorage` (new: `Source/TheAwaken/Private/CoopTests/PieceStorageMeasure.cpp`, on the co-op harness `CoopTestHarness`). One editor process runs PIE as a listen server plus 1 guest (or 2). Each world has its own `IpNetDriver` over loopback, so replication, dormancy and relevancy run for real. Replication is the legacy net driver (Iris off). The client rate is 100,000 B/s.

1. **baseline**: no pieces, 4 s.
2. **placing**: N plain foundations (a ground piece with the engine cube as mesh, so each copy has a primitive and a physics body) are placed through `UBuildingSubsystem::requestPlacePiece`, the real host path (record, support graph, view actor), 100 per frame. They are placed in a grid on a tagged slab **1 km from the guest**, past the 200 m piece cull distance (D3).
3. **awake**: 3 s while the pieces are new and not yet dormant (`goDormant` after 2 s). The test checks that the guest receives no piece.
4. **far**: 4 s with every piece dormant and none relevant to the guest.
5. **burst**: the guest's pawn is moved (on both machines) to the middle of the grid. All N pieces become relevant, and the host opens one actor channel per piece. This sends the same initial data per piece as a late join (spawn header, class, transform, every replicated field), so it is the per-piece part of a joiner's burst without the rest of the join. It ends when the guest has all N piece actors.
6. **near**: 3 s to settle, then 4 s with the pieces dormant for the guest (the channels closed again).

Host time is the host's `UWorld::Tick` (from `FWorldDelegates::OnWorldTickStart` to `OnWorldTickEnd`). It includes the host net driver's flush and the physics scene. Bytes are `UNetConnection::InTotalBytes` on the guest and `OutTotalBytes` on the host's connection to it (they agree to the byte). The idle rate of the far window is subtracted.

## Results

Host world tick, mean ms per frame. Δ is the difference from the same run's baseline.

| Run | Pieces | Guests | Baseline | Far (Δ) | Burst mean (Δ), max | Near (Δ) |
|---|---|---|---|---|---|---|
| run1 | 2,000 | 1 | 0.71 | 1.87 (**+1.16**) | 2.18 (+1.47), 10.9 | 0.73 (+0.02) |
| run2_repeat | 2,000 | 1 | 0.69 | 1.61 (**+0.92**) | 2.31 (+1.62), 13.0 | 0.82 (+0.13) |
| run3_2guests | 2,000 | 2 | 0.87 | 1.92 (**+1.04**) | 2.42 (+1.55), 9.7 | 1.65 (+0.77)* |
| run4_rate1 (1 Hz pieces) | 2,000 | 1 | 0.70 | 1.17 (**+0.46**) | 1.74 (+1.03), 10.2 | 0.72 (+0.01) |
| run5_4000 | 4,000 | 1 | 0.76 | 3.04 (**+2.28**) | 5.32 (+4.56), 12.7 | 0.85 (+0.09) |

\* In run3 only guest 0 goes to the site. Guest 1 stays 1 km away, so "near" there is still "far" for guest 1. This is the same far cost again.

Burst for one guest:

| Run | Pieces | Bytes (minus idle) | Per piece | Duration | Peak open actor channels |
|---|---|---|---|---|---|
| run1 | 2,000 | **235,246** | 117.6 B | 5.1 s | 709 |
| run2_repeat | 2,000 | **234,140** | 117.1 B | 5.4 s | 674 |
| run3_2guests | 2,000 | **238,496** | 119.2 B | 5.5 s | 596 |
| run4_rate1 | 2,000 | **233,502** | 116.8 B | 5.0 s | 697 |
| run5_4000 | 4,000 | **447,319** | 111.8 B | 12.7 s | 730 |

Other figures:
- **Placement** on the host: 0.16 to 0.18 ms per piece inside `requestPlacePiece`. At 100 per frame, the host frame was about 3.3 to 4.1 ms.
- **The guest during the burst**: the guest world tick averaged +1.0 to +1.1 ms over about 5 s at 2,000 pieces, max 4.4 to 6.7 ms. At 4,000 pieces it averaged +2.7 ms, with one frame of 48.6 ms. The whole process frame averaged 19 ms during the 4,000 burst.
- **Dormancy works**: after the burst, the host's open actor channels to the guest fell from about 700 back to 7 (the player's own actors). The steady near cost is within noise.
- **Memory** (whole process, noisy, GC not controlled): about 4 to 5 KB per piece on the host at placement and 4.8 to 5.8 KB per piece copy on the guest. Run3's burst figure is negative because of a GC in that window, so it is not used.

## What this does not cover

- **Render cost** (`-nullrhi`): 2,000 draw calls and primitives per machine are not measured here. That is D11 option (b)'s editor check (Nanite or ISM merging) and needs a GPU run.
- **A real join**: the burst is measured by bringing the pieces into relevancy, not by a client connecting. The per-piece data is the same. A real join adds the level and player data on top. The harness cannot start a late PIE client yet (COOP follow-up).
- **Iris**: off in this project. Under Iris the far-piece cost and the bytes per piece would differ.
- **Packaged build and a lossy network**: editor PIE over loopback only. A packaged host is faster per frame, but the bytes do not change.
- Plain foundations only. Pieces with behaviour (lights, containers, stations) replicate more fields and components, so they cost more per piece.

## Follow-ups (not done here)

1. **Piece net update rate from data** (low cost, inside (c)): `ABuildingPieceActor` uses the 100 Hz default. 1 Hz halved the far cost and changed nothing a player sees, because every write already wakes the piece and `FlushNetDormancy` sends it. Pair it with D3 in `UBuildingSettings`.
2. **The far cost under the legacy net driver**: the host checks every piece that some guest has never seen, every net update. Ways to remove it: a replication graph with a spatial grid, or Iris. A per-area carrier (option (a)) would remove it too.
3. **Re-check (c) when bases grow**: the measured slope is 112 to 119 B per piece for the join and about 0.5 ms per 1,000 far pieces. The D11 thresholds are crossed at about 2,100 to 2,200 pieces (bytes) and about 5,000 to 6,000 pieces (host, far). Re-run `Awaken.Coop.Measure.PieceStorage` (`-Fix22Pieces=N`) at the test D11 names.

## Files

- Test: `Source/TheAwaken/Private/CoopTests/PieceStorageMeasure.cpp`. Switches: `-Fix22Pieces=N` (default 2000), `-Fix22Guests=1..3`, `-Fix22PieceRate=Hz` (lever test).
- Run script: `OptReports/runs/FIX22/scripts/fix22_measure.ps1 [-Root <project dir>] -Pass <name> [-Pieces N] [-Guests G] [-PieceRate Hz]` (same launch line as `runs/COOP/scripts/coop_tests.ps1`; the root defaults to the checkout the script sits in). Each run takes about 45 s once the editor is built.
- Raw results: `OptReports/runs/FIX22/<run>/` (`fix22.log` with the `FIX22:` lines, `pieces_*.json`, `_result.txt`, automation `report/`). Every run: Result={Success}, exit code 0. Run1 was made before the guest and rate switches existed, so its file is `pieces_2000.json`.
- `OptReports/` is in `.git/info/exclude`. Only this report and the run script are committed (forced). The logs stay local in this worktree.

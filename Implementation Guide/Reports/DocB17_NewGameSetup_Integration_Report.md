# B17 New Game Setup screen: integration of Mohamed's delivery (2026-12-17)

Source: three files from Mohamed (`GameFlowSubsystem.h`, `NewGameSetupWidget.h`, `NewGameSetupWidget.cpp`). Integrated on `yasir` as delivered, with no changes.

## 1. What the delivery adds

| File | Change |
|---|---|
| `Public/GameFlowSaveSlotFramework/GameFlowSubsystem.h` | Additions only: `setPendingNewGameSettings` / `getPendingNewGameSettings` (Blueprint) and the `pendingNewGameSettings` field. These hold the co-op choices until the lobby's Start Server. They are not saved and not replicated. Marked GUIDE CHOICE, PROPOSED. |
| `Public/UIHUDSettingsFramework/NewGameSetupWidget.h` (new) | `UNewGameSetupWidget : UScreenBaseWidget` (Abstract), the C++ base of `UI.Screen.NewGameSetup` (Step 12.2.4). Row labels, `applyChoices` (shows `VB_Coop` / `VB_Peaceful`), `startFromSetup`. Optional bindings: `VB_Coop`, `VB_Peaceful`, `Et_Password`. |
| `Private/UIHUDSettingsFramework/NewGameSetupWidget.cpp` (new) | Offline: `startNewGame` on the selected slot. Co-op: stores the settings, calls `createServer` (and clears the password box), then opens `UI.Screen.ServerLobby` on `onServerCreated`. A second press is ignored while the server is being created. Refusals are shown with `showRefusal`. |

## 2. Checked against the project

- The row indexes match the enums: `E_Difficulty` is Normal, Hard, Survival, Peaceful and `E_SessionVisibility` is Open, Locked, Hidden.
- The fields used exist: `FS_PeacefulOptions` has hunger, thirst, tiredness and illness.
- The calls match their current signatures: `getUIGameInstance`, `ULocalUIManager::openScreen` / `showRefusal` / `resolveText`, `USessionSubsystem::createServer` / `onServerCreated`, and the tags `T_UI_Screen_NewGameSetup` / `T_UI_Screen_ServerLobby`.
- Nothing in C++ calls `getPendingNewGameSettings` or `USessionSubsystem::startServer` yet. The lobby (a Blueprint) has to pass `getPendingNewGameSettings()` to `startServer`.

## 3. Build and tests

- Editor Development build: passes, no warnings (`-MaxParallelActions=2`).
- `Automation RunTests Awaken.GameFlow+Awaken.UI+Awaken.SessionLobby`, headless:
  - UI 3/3 and Session Lobby 8/8 pass.
  - GameFlow 3/5, the same as before. `PositionRoundTrip` and `SafeSpotWorld` fail only because content is missing (no difficulty profiles, no survival tuning asset). They have no failed check of their own.

## 4. Open (Mohamed's comments / editor)

- The text keys `UI.NewGame.Mode.*` and `UI.NewGame.Visibility.*` are not in `ST_UI` yet (Step 12.2.4).
- `createServer(..., clearSavedPassword = false)`: Mohamed marks this UNVERIFIED against Doc B20 Step 8.
- Still to make: the `W_NewGameSetup` Blueprint child (three `W_OptionCycle` rows passing `SelectedIndex`) and the lobby's Start Server call with the pending settings.

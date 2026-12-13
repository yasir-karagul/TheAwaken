# B17 HUD warning state: integration of Mohamed's delivery (2026-12-13)

Source: `HUD_warning_state_edited_files.zip` (from Mohamed, dated 2026-12-12). Four files, all in `UIHUDSettingsFramework`. Integrated on `yasir`.

## 1. What the delivery adds

A warning state for HUD elements (Mohamed's comments cite B17 Step 7.7 and decision D-74; neither is in this checkout's copy of the B17 guide yet).

| File | Change |
|---|---|
| `DA_HUDElement.h` | Two data fields: `warningFraction` (health, stamina, armor wear warn at or below it; 0 = never) and `warningTier` (hunger, thirst warn at this tier or worse; -1 = never). Values marked PROPOSED. |
| `HUDElementWidget.h` | New Blueprint event `onWarningChanged(bool warning)`. Only colour and opacity change in it. |
| `HUDRootWidget.h/.cpp` | `feedNumbers`, `feedTier` and `feedArmor` work out the warning; `updateWarning` calls the Blueprint only when the state changes (`warningState` map). Armor warns only while equipped. `feedTier` / `feedArmor` now return early when the element is missing (same result as before). |

The diff against the project's copy was only these additions: no other lines in the four files had changed, and the line endings matched.

## 2. Change made on integration

The three warning checks were inline in `HUDRootWidget.cpp`. The HUD root is `Abstract` and builds its elements from `DA_HUDElement` assets, and none exist in `Content` yet. So the rule could not be tested through the HUD. The checks now live on the data asset as two `const` helpers, and the root calls them. Behaviour is the same:

- `UDA_HUDElement::warnsAtFraction(current, maximum)`: `warningFraction > 0 && maximum > 0 && current / maximum <= warningFraction`
- `UDA_HUDElement::warnsAtTier(tier)`: `warningTier >= 0 && tier >= warningTier`
- Armor: `equipped && warnsAtFraction(wearFraction, 1.0f)`, the same as Mohamed's `wearFraction <= limit`. `wearFraction` is the remaining durability (see `refreshArmor`), so a low value is worn.

Defined in `DA_UIFramework.cpp` beside `GetPrimaryAssetId`.

## 3. Compatibility

- **Old assets and Blueprints:** the new fields default to "never warns", so element assets made before this change look the same. `onWarningChanged` is a `BlueprintImplementableEvent`: a widget Blueprint that does not implement it does nothing.
- **Callers:** no public signature changed. `Awaken.UI.Feed` (`UIDevCommands.cpp`) still drives all three feeds.
- **Lifecycle:** elements are built once (`NativeOnActivated` when `elements` is empty) and never rebuilt, so `warningState` cannot go stale for a replaced widget.

## 4. Build and tests

- Editor Development build: passes, no warnings. The first try ran out of paging file memory (C3859 / C1076, nothing to do with the code). It passed with `-MaxParallelActions=2`.
- New test `Awaken.UI.HUDWarningState` (`Tests/UITests.cpp`): defaults never warn; at, below and above the fraction limit; zero maximum; armor as a fraction over 1; tier below, at and above the limit; tier limit 0.
- `Automation RunTests Awaken.UI+Awaken.Settings`, headless (`-nullrhi`):

| Test | Result |
|---|---|
| Awaken.UI.HUDWarningState (new) | pass |
| Awaken.UI.InputModePriority | pass |
| Awaken.UI.NoticeQueue | pass |
| Awaken.Settings.UpscalerRules | pass |
| Awaken.Settings.PresetTable | fail: already known, `DA_SettingsConfig` not set (status file, Integration section) |
| Awaken.Settings.RangeClamp | fail: already known, same cause |

## 5. Open (editor / content)

- No `DA_HUDElement` assets exist yet, and no `UIHUDElement` primary asset type is in `DefaultGame.ini`. Once they exist, set `warningFraction` on Health / Stamina / ExternalArmor and `warningTier` on Hunger / Thirst (D-74 values once agreed).
- Implement `onWarningChanged` in each element widget Blueprint (colour / opacity only).
- In play, check with `Awaken.UI.ShowHud`, then e.g. `Awaken.UI.Feed health 20 100`, `Awaken.UI.Feed hunger 3`, `Awaken.UI.Feed armor 1 0.1`.

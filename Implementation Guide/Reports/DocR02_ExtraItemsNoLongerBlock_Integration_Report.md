# R02 Crafting: extra staged items no longer block a craft (Mohamed's delivery, 2026-12-17)

Source: `Downloads/TheAwaken_changed_files/TheAwaken` (10 files, all existing files in `CraftingFramework`). Integrated on `yasir` as delivered. Crafting is Yasir's framework (Doc R02). Mohamed's copies were based on the current code: the only differences are the change below.

## 1. The rule change

Before: a recipe with nothing missing but with an unused item type staged was **white** (`E_RecipeListState::ExtraItems`), and the server refused it with `Crafting.FailReason.ExtraIngredients`.
Now: only what is missing decides the state. A staged item type the recipe does not use is ignored. It stays staged and is not consumed. The button has two states, green (`Craftable`) and red (`Missing`).

| File | Change |
|---|---|
| `00Enums/E_CraftingFramework.h` | `ExtraItems` removed. `Missing` is now value 1 (was 2). |
| `01Structs/S_CraftingFramework.h` | `FS_AvailableRecipeOption::extraItems` removed. |
| `02Tags/T_CraftingFramework.h/.cpp` | `T_Crafting_FailReason_ExtraIngredients` removed. |
| `UBFL_Crafting.h/.cpp` | `evaluateRecipe` no longer collects extra items. `buildRecipeList` lists green then red (no white group). The cap rule is unchanged. |
| `UCraftingComponent.cpp` | `requestCraft` no longer refuses for extra items. |
| `DevTools/CraftingDebugView.cpp`, `CraftingDevCommands.cpp` | WHITE / "extra" output removed. |
| `Tests/CraftingSpec.cpp` | "Extra item refusal" becomes "Extra items do not block": hatchling and spear upgrade are green, the craft succeeds, and the spear stays staged. |

## 2. Compatibility checks

- No other code, config or content uses `ExtraItems`, `extraItems`, `ExtraIngredients` or `E_RecipeListState`. There are no crafting widget Blueprints yet, so the enum's renumbering affects nothing saved. The state is not saved or replicated as a number.
- Every other framework compiles unchanged.

## 3. Build and tests

- Editor Development build: passes, no warnings (`-MaxParallelActions=2`).
- `Automation RunTests Awaken.Crafting`, headless, logged content errors not counted: **14/14 pass**, including the rewritten test.

## 4. Open (documents)

These guides still describe the white state and the refusal. They are specs, so they were not edited here:
- `Crafting_R02_StepByStepImplementationGuide_TheAwaken.md` (3.4, §5, §6)
- `Localization_R10_...` line 1326: the `Reason.Crafting.ExtraIngredients` row. Its string-table entry should not be added.
- `UIHUDSettings_B17_...` lines 1955, 3035, 5871: the reason key is listed for the crafting screen, and the white button colour should be dropped from the screen design.
- The status file's R02 test log (2026-11) describes the old behaviour. It is kept as history.

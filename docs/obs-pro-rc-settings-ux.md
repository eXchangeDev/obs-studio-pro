# RC Readiness — Settings UX / Native Integration

**Branch:** `agent/native-multi-canvas-output`
**Status:** RC-blocker (product owner: settings do not feel native; platform selector diverges from upstream)
**Last updated:** 2026-08-20

## TL;DR

The feature (multi-destination streaming, multi-canvas output) is valuable and mostly wired into the
native settings pages. The blocker is **how the non-primary instances are built**: each is a
**parallel re-implementation of a native widget** instead of an **instance of the native widget**.
Consequences:

- The **platform selector** in added destinations is a hand-made `QComboBox` that ignores the native
  `show_all` / `ListOpt::{Custom, ShowAll, WHIP}` contract → shows a partial provider list and a
  "show all" **checkbox** instead of the native "Show all providers" list item.
- It is the class of bug behind the **Settings segfault** (NULL output id passed to
  `obs_get_output_supported_video_codecs`) and the **missing MP4 output** (`obs-outputs.so` failed to
  load because HEVC symbols were absent).

**RC rule (the one thing everything follows):**
> One native widget per concern. The primary/first destination, output, and canvas **is** the native
> OBS service/output/video. Additional instances are **instances of that same native widget class**
> bound to their own data — never new widgets. Everything loads/saves through the **existing native
> save/load paths**, keyed per instance.

---

## The 3 settings categories (current state)

| Category | Native functions that exist (reuse these) | What the branch does today | Native-preserving? |
|---|---|---|---|
| **Stream** (destinations) | `InitStreamPage`, `LoadStream1Settings`, `SaveStream1Settings`, `LoadServices(bool showAll)`, `on_service_currentIndexChanged`, `ResetEncoders`, `GetService/SetService` | Keeps native page as "Primary" tab; builds extra destination rows with hand-made `QComboBox` (`PopulateServiceCombo`) + own `OBSPropertiesView` + separate `Load/Save/Validate` | ❌ selector diverges; separate persistence |
| **Output** | `outputMode` combo, `easyOutputsPage`/`advOutputsPage`, `advOutTabs`, replay `formLayout_24/30`, `advOut*Encoder` | `BuildUnifiedOutputTabs` re-parents the **native** tabs into one `QTabWidget`; adds route awareness | ✅ mostly (most native-preserving part) |
| **Video** (canvases) | `LoadVideoSettings`, `SaveVideoSettings` (single `obs_video_info`), native base/output resolution, downscale, fps controls | Keeps native page as "main canvas" tab; `BuildCanvasEditor` builds extra canvases as **new widgets** + separate draft/config model | ❌ parallel widgets + parallel persistence |

### Key code locations
- Platform selector bug: `frontend/dialogs/OBSOutputRoutes.cpp:1135` (`PopulateServiceCombo`) vs
  `frontend/settings/OBSBasicSettings_Stream.cpp:463` (`LoadServices`).
- Parallel destination persistence: `frontend/dialogs/OBSOutputRoutes.cpp:845-903`
  (`LoadRoutes`, `LoadPrimaryDestination`, manual `service/server/key` copy).
- Parallel canvas widgets: `frontend/dialogs/OBSOutputRoutes.cpp:1990+` (`BuildCanvasEditor`).
- Native canvas API already added (good): `libobs/obs-canvas.c` — `obs_canvas_create`,
  `obs_save_canvas`, `obs_load_canvas`, `obs_create_main_canvas`, `obs_get_main_canvas`.
- Settings segfault site (fixed in this working tree): `frontend/settings/OBSBasicSettings_Stream.cpp:1654`
  (`ResetEncoders`) — NULL output id from `obs_enum_output_types_with_protocol`.
- MP4 load failure root cause: `obs-outputs.so` requires `obs_parse_hevc_packet` (HEVC). Build must
  enable HEVC.

---

## Compatibility guardrails (non-negotiable for RC)

1. **No new widgets for anything a native widget already is.** Every added destination/canvas must be
   an instance of the native widget class.
2. **Persist only through native paths.** `SaveStream1Settings` / `SaveVideoSettings` / `SaveSettings`
   remain the sole owners. Per-instance data is keyed, not a parallel model.
3. **Upstream master stays the base.** Every change must compile against native functions unchanged;
   no native function may be re-implemented or shadowed.
4. **HEVC is a hard build dependency** for the Linux build (so `obs-outputs` MP4/MOV load). Add a
   build-time assertion that `obs-outputs.so` loads and `mp4_output`/`mov_output` are registered.
5. **Regression gate:** a test asserting the settings UI exposes the same native control object-names
   as upstream master (`service`, encoder combos, fps fields, `outputMode`).

---

## Complete implementation plan (all phases, RC-ready)

### Phase 0 — Baseline & guardrails
- [ ] Write/freeze the compatibility contract (list of native symbols + UI behaviors the feature must
      keep): `LoadServices`/`show_all`/`ListOpt`, `GetService/SetService`, `SaveStream1Settings`,
      `LoadVideoSettings`/`SaveVideoSettings`, `outputMode`, hotkeys, `QueryAllowedToClose`.
- [ ] Add the **native-widget regression test** (object-name assertions above).
- [ ] Add **build-time check**: `obs-outputs` loads; `mp4_output` + `mov_output` registered (fail CI
      otherwise). This prevents the silent MP4 regression.
- [ ] Keep the 4 passing `obs-pro` tests green at every commit; track the headless-blocked
      `obs-pro-canvas-persistence-test` separately (needs a display; not an RC code blocker).
- [ ] Keep `OBSNativeSettingsPage` as the **only** shared layout/styling helper.

### Phase 1 — Stream: extract a reusable native "Service Destination" widget  *(biggest win; do first)*
- [ ] Extract the native `service` dropdown + `auth/server/key` + `ResetEncoders` behavior into a
      self-contained `ServiceDestinationWidget` that internally uses the **real** `LoadServices(showAll)`,
      `on_service_currentIndexChanged`, `ListOpt::{Custom,ShowAll,WHIP}`, and produces/consumes one
      `obs_service_t` via `GetService/SetService` + `SaveStream1Settings`.
- [ ] **Primary destination = existing native stream page** (unchanged from upstream).
- [ ] **Each added destination = one instance** of `ServiceDestinationWidget`, each owning its own
      `obs_service_t`. (This makes the platform selector *literally* the native one → fixes the
      divergence + checkbox-vs-list-item + partial-provider-list symptoms in one stroke.)
- [ ] Re-bind the per-destination `OBSPropertiesView` to the widget's service (already
      `OBSPropertiesView` + `obs_get_service_properties`; just point it at the widget's service object).
- [ ] Unify persistence: `LoadRoutes`/`SaveRoutes` delegate to the **same** native
      `Load/SaveStream1Settings` logic per instance instead of hand-copying `service/server/key`
      (replace `OBSOutputRoutes.cpp:899-903` manual field copy).

### Phase 2 — Output: keep native, make route-awareness additive  *(smallest change)*
- [ ] **Do not restructure** the tab layout further; keep `BuildUnifiedOutputTabs` re-parenting the
      native tabs (already the most native-preserving part).
- [ ] Verify `outputMode`, replay `formLayout_24/30`, and `advOut*Encoder` combos are **untouched
      native widgets**; route state attaches via signals/properties only (no parallel outputs).
- [ ] Encode route state as **additive metadata on native outputs**, not new output objects.
- [ ] Confirm the Phase 0 build-time check covers this path (MP4/MOV present).

### Phase 3 — Video: canvas = instance of the native video-settings widget
- [ ] **Primary canvas = the native video page** (unchanged).
- [ ] **Each added canvas = one instance of the native video-settings widget** (base/output resolution,
      downscale, fps, scale) bound to its own `obs_video_info`, **replacing** `BuildCanvasEditor`'s new
      widgets (`OBSOutputRoutes.cpp:1990+`).
- [ ] Unify persistence: each canvas saves via the **same** `SaveVideoSettings` path keyed by canvas id,
      using the branch's own `obs-canvas.c` save/load (`obs_save_canvas`/`obs_load_canvas`) — not a
      separate `mainCanvasDraftName`/draft model.
- [ ] Keep the native `mainCanvasName` injection (that extends, doesn't replace — fine).

### Phase 4 — One save/validate/changed pipeline
- [ ] Collapse the separate `OBSOutputRoutesSettings::Load/Save/Validate` triple into a **per-category**
      pass that composes native load/save across all instances.
- [ ] Keep `SaveSettings()`/`QueryAllowedToClose()` (`OBSBasicSettings.cpp`) as the **only owners**; the
      branch's path must delegate into them, not bypass them.
- [ ] `changed` flags: one per category (stream/output/video), set by the native widgets' own signals.
      Remove the parallel `outputRoutesChanged` shadow state.

### Phase 5 — Verification (RC gate)
- [ ] Rebuild (HEVC on); confirm `obs-outputs.so` loads, `mp4_output`/`mov_output` present, app starts
      clean (no segfault on opening Settings).
- [ ] Keep the 4 `obs-pro` tests green; **add** tests for:
      - each added destination exposes a **native** service list (assert `show_all`, `Custom`, `ShowAll`
        present);
      - each added canvas round-trips via native `obs_video_info` save/load;
      - adding N destinations does not change the primary/native path.
- [ ] Manual desktop pass: add 2 destinations → each platform dropdown behaves **exactly** like the
      primary native one; add 2 canvases → each video editor behaves like the native video page.
- [ ] Run full `ctest`; confirm no new memory leaks (target: 0 on clean shutdown).

---

## Architecture fork (product owner decision — RESOLVED)
- **Chosen:** each added destination/canvas is a **new instance of the native widget** bound to its own
  data object (own `obs_service_t` / own `obs_video_info`). Primary = native. This preserves UX 1:1 and
  keeps a single native save/load path per concern.
- Rejected: one shared service object differing only by output (loses the per-destination identity the
  feature needs and re-introduces parallel state).

## Definition of Done (RC)
1. All 3 categories drive added instances from **native widgets**; zero parallel re-implementations.
2. Platform selector in every destination is byte-for-byte the native selector (show-all, Custom, WHIP,
   full provider list).
3. Settings opens without crash; MP4/MOV record/stream works; no "undefined symbol" / "output not found".
4. Single native save/load pipeline; persistence is per-instance-keyed, no parallel model.
5. Regression gate + native-widget test + build-time MP4 check all green.
6. Upstream-master compat contract satisfied; PR is safe to merge.

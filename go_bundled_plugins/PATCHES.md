# Vendored plugin patches

GO. vendors MIT GDScript addons verbatim from the exact commits pinned in
[`plugins.json`](plugins.json). When an upstream source does not parse under the pinned Godot
4.7.2-stable binary, the smallest possible compatibility edit is recorded here **and** in the
plugin's `.origin.json` `patches` array. Re-running `misc/scripts/go_vendor_plugins.py` restores
the pristine upstream tree; reapply the patches below afterwards.

## ProtonScatter `4.0` (`ca624412c657d469147b4ce464cee290df738a40`)

- `addons/proton_scatter/src/scatter.gd` — `_get()` lacked an explicit return for unknown
  properties. Godot 4.7.2-stable reports “Not all code paths return a value.” Added
  `return null` at the end of the function. No plugin behavior changes for the two handled
  properties.

This was the initial source patch. Additional compatibility and offline-policy
patches are recorded below; patched files are not byte-identical to upstream.

## Dialogic 2 alpha-20

- `addons/dialogic/Editor/Common/update_manager.gd`: update check and download
  methods emit failure/unavailable without HTTP requests. This prevents automatic
  network access and mutable self-updates of the pinned offline bundle. Upstream
  licenses are unchanged. Reapply this patch after re-vendoring.

- `addons/dialogic/Modules/Clear/event_clear.gd`: use the event's supplied
  `dialogic` handler instance for the last-event check, consistent with every
  other operation in `_execute`, rather than referencing the autoload global.
  Official 4.7.2 `--check-only --script` does not initialize autoload globals;
  this was the sole parse/compile failure remaining after adding Dialogic. The
  instance-based check also respects non-global handlers. Reapply after vendoring.

## Offline updater policy (Dialogue Manager, Phantom Camera, GUT)

- Dialogue Manager `components/update_button.gd` and
  `components/download_update_panel.gd`: disable automatic checks and mutable
  download/install requests. The download button explains release-based updates.
- Phantom Camera `scripts/panel/updater/update_button.gd` and
  `scripts/panel/updater/download_update_panel.gd`: same policy.
- GUT `update_detector.gd`: `fetch_remote_file` emits completion deferred and
  returns unavailable without HTTP, preserving awaiters and shipped/cached
  version metadata. No error is pushed just because the editor is offline.

Together with the Dialogic patch, these remove all current `.request(...)`
HTTP call sites in the eight vendored GDScript addons. Addons remain unsandboxed;
this static policy check is not a guarantee against arbitrary third-party code.
Reapply these patches after re-vendoring pinned upstream sources.

## Startup ordering corrections

- Dialogic `Editor/Common/update_manager.gd`: initialize the version indicator
  before the synchronous offline completion signal. Previously the handler used
  a null button, as confirmed in compiled GO. startup on both platforms.
- Phantom Camera `scripts/panel/viewfinder/viewfinder.gd`: test manager existence
  with `Engine.has_singleton` before retrieving it. `get_singleton` is not an
  existence check and emits an engine error when initial startup has no manager.

Both changes preserve upstream licenses and must be reapplied after vendoring.
Fresh compiled-editor startup confirmation is still required.

## Terrain3D v1.0.2-stable release-source cleanup

`misc/scripts/go_bundle_extensions.py` applies one source edit **after verifying
its pinned release archive SHA-256**. In `src/asset_dock.gd`, `remove_dock()`
previously detached but did not free the `EditorDock` wrapper created by
`initialize()`. The owning editor plugin frees only the inner asset panel.
The wrapper (including its icon texture) was left alive at shutdown.

The GO. patch removes the panel from the detached wrapper, queues the wrapper
for deletion, and clears its reference; the existing caller still owns/frees
the panel. The patch requires the exact version and a unique original block,
refuses duplicate application, and records original/patched file hashes in
`go-release-patches.json` inside the addon. Archive provenance and binary bytes
remain unchanged. No warning/error filtering is introduced. Seven local archive/
patch tests pass; actual packaged-addon shutdown acceptance is still pending.

# Bundled plugins

`go_bundled_plugins/plugins.json` is the offline catalog. Each entry pins an upstream tag
**and** 40-character commit, license, Godot minimum, addon path, type, default activation and
category. `go_validate_plugins.py` checks the manifest, `plugin.cfg`, license files,
`.origin.json` provenance, checksums and symmetric mutual-exclusion rules. The quick PR
workflow parses vendored `.gd` files with the official Godot 4.7.2-stable headless binary.

## Current status

All twelve addons passed startup in the unpacked Windows/Linux packages
(`46245460292`). Dialogic, Phantom Camera and State Charts additionally passed
combined cold startup (`46245817273`). Their pinned manifest entries are now
`default_enabled=true` for newly copied Git Suite projects; compiled project-setup
integration and the actual project-dialog UI remain pending. All other addons
stay opt-in. Historical checkpoints below do not override this summary.

| Plugin | Pin | Type | Status |
| --- | --- | --- | --- |
| Godot Git Plugin | `v3.3.0` / `542d9e0…` | GDExtension | packaged, startup verified; opt-in |
| Dialogic 2 | `2.0-alpha-20` / `e301e1b…` | GDScript | vendored; core default (alpha) |
| Dialogue Manager | `v4.1.0` / `a719088…` | GDScript | **vendored**, opt-in |
| Phantom Camera | `v0.11.0.3` / `cb6e096…` | GDScript | **vendored**, core default |
| LimboAI | `v1.8.1` / `e45e60e…` | GDExtension | packaged, startup verified; opt-in |
| Beehave | `v2.9.3` / `773a5f6…` | GDScript | **vendored**, opt-in |
| Godot State Charts | `v0.22.5` / `76d226a…` | GDScript | **vendored**, core default |
| Terrain3D | `v1.0.2-stable` / `0077405…` | GDExtension | packaged, startup verified; opt-in |
| ProtonScatter | `4.0` / `ca62441…` | GDScript | **vendored**, opt-in (demos excluded) |
| GUT | `v9.6.1` / `c80954f…` | GDScript | **vendored**, opt-in |
| Aseprite Wizard | `v9.8.0-4` / `dd7d4e2…` | GDScript | **vendored**, opt-in |
| Debug Draw 3D | `1.7.3` / `c6d9112…` | GDExtension | optional packaged, startup verified; opt-in |

All twelve upstream repositories were checked via the GitHub API. GitHub reports MIT for ten
of them. GUT's license was manually verified from `addons/gut/LICENSE.md`, and Debug Draw 3D's
from its root `LICENSE`; both are MIT. The vendored tarballs are SHA-256 pinned in the manifest,
and `misc/scripts/go_vendor_plugins.py` can reproduce the source-vendored directories from
those exact commits without adding tarballs or `node_modules` to Git.

Dialogic 2 and Dialogue Manager are mutually exclusive. No two conflicting dialogue systems
are activated together. Aseprite Wizard requires an external Aseprite installation; GO. does
not ship Aseprite.

## Runtime lookup and copying

The editor locates the offline bundle beside the executable (or in the development
source tree). New Git Suite projects copy the eight source addons into `res://addons/`;
only newly copied, manifest-selected defaults are activated. Existing addon folders,
explicit plugin selections and disabled plugins are preserved. Dialogic's autoload
is configured before the first scan. Linked source trees are refused.

The Git Suite's `Bundled Plugins` dialog supports offline installation and explicit
activation/deactivation for existing projects. Conflicting dialogue addons cannot
be enabled together through it. Native-only addons are installed but not unloaded
in-process; restart the editor when required. Native libraries are checksum-verified
upstream release bundles, not compiled into the engine or committed as large blobs.
The packaged status/license manifests describe the shipped files.

## Maintainer commands

```sh
python3 misc/scripts/go_validate_plugins.py
python3 misc/scripts/go_vendor_plugins.py --check
python3 misc/scripts/go_vendor_plugins.py --update-checksums   # only when intentionally bumping a pin
python3 misc/scripts/go_check_gdscript.py --godot /path/to/Godot_v4.7.2-stable_linux.x86_64
```

The local sandbox could not download the official release binary because its CDN host is not
allow-listed, so `go_check_gdscript.py` was exercised locally with a stub executable that
returns success. The real parse check runs in GitHub Actions, where the release binary and
`SHA512-SUMS.txt` are available and checksum-verified. It parses all 397 vendored `.gd` files
after a headless `--import` warm-up. The CI run uncovered one upstream ProtonScatter 4.0
function that Godot 4.7.2 rejects; the minimal compatibility fix is recorded in
[`go_bundled_plugins/PATCHES.md`](../go_bundled_plugins/PATCHES.md).

### Historical offline plugin management implementation checkpoint

The earlier disabled-plugin-manager blocker is now replaced by an offline catalog
in the Git Suite. Install copies to a staging folder, refuses existing addon
folders and linked paths, and never downloads, overwrites or deletes user files.
Enable/disable requires explicit confirmation; enabling refuses a currently
enabled conflicting dialogue addon. Disabling retains files. Failures retain
staging data for inspection. The manager refuses operations during Git/editor
locks, project execution or filesystem scanning. Import and plugin activation
execute third-party code and are not sandboxed or scene-undoable.

Dialogic 2 alpha-20 is now source-vendored at the existing pinned commit with
SHA-256 provenance and unchanged MIT license; eight GDScript addons are bundled.
New-project copying includes Dialogic, but activation remains opt-in pending
actual startup/compatibility checks. Native path-safety regression coverage is
added. The dialog itself and Dialogic startup still require runtime/visual
acceptance. Four GDExtension binary bundles remain outstanding.

### Checksum-pinned extension packaging gate

All four GDExtension release assets now have fixed upstream URLs and SHA-256
values recorded from GitHub release metadata. A maintainer-only CI bundler
verifies the digest before safe extraction, rejects traversal/links/ambiguous
addon roots and requires a target-platform library. Upstream licenses fetched
from the pinned source commits are included. Packaging merges only bundles with
matching provenance and reports them separately from source-vendored addons.
A short dedicated workflow validates Windows/Linux archive layout without an
engine rebuild; the full release job runs the same bundler before packaging.

Five offline archive tests cover checksum rejection, traversal, ambiguous roots,
missing target binaries and no-overwrite behavior. Local real downloads are
blocked by the sandbox's GitHub release-CDN restriction, so actual archive
layout/download and native startup acceptance are pending CI. LimboAI uses its
published GDExtension 4.6 artifact, not a replacement upstream editor; compatibility
with GO. 4.7.2 must still be checked. GDExtensions without plugin.cfg are not
currently installable through the GDScript plugin dialog. No binary is committed.

Dialogic's upstream automatic updater was also disabled: its check/download
methods return unavailable/failure without HTTP requests. This additive source
patch is recorded in PATCHES.md and its provenance; pinned bundles must not
self-update when opened offline.

### Native-only addon installation

The offline manager now also recognizes root `.gdextension` descriptors without
`plugin.cfg`, allowing verified release addons such as Godot Git Plugin to be
copied. Consent explicitly warns that import loads native machine code. Native
extensions without an EditorPlugin switch cannot be disabled/unloaded from this
dialog; no unsafe file deletion or unload is attempted. For addons with both,
disabling the editor plugin does not unload the native library. Native startup
acceptance and the actual UI interaction remain pending.

### Archive CI result and plugin startup gate

The corrected pinned-extension workflow for 76dd5a12 has passed Linux and Windows
archive verification and artifact upload (run 46042242506). The Git addon uses
upstream's `addons/godot-git-plugin` directory, not the earlier underscored guess.
This proves checksum/layout/library presence, not ABI or editor compatibility.

The full build now starts every bundled addon separately in a disposable project
using the compiled GO. editor, first importing, then enabling its EditorPlugin
where present. Native-only extensions load during import. Errors, timeout and
nonzero exits block release packaging; per-plugin logs are preserved. This new
startup gate has not completed yet. Defaults remain disabled until startup and
visual/interaction checks pass. An editor starting successfully does not by
itself prove every plugin feature or exported-project behavior.

### Offline policy audit follow-up

The source audit found additional updater HTTP calls in Dialogue Manager,
Phantom Camera and GUT. They are now disabled, including manual mutable addon
downloads. Dialogue Manager/Phantom Camera explain that GO. releases supply
updates; GUT preserves deferred completion notification and local/cached version
metadata. All upstream licenses remain untouched and the changes are registered
in PATCHES.md and each origin record. Manifest validation now rejects direct
request/request_raw/connect_to_host call sites in vendored GDScript as a
regression tripwire, not as a sandbox or a complete network-security proof.

Separately, the live anonymous synthetic Kilo planning workflow **46045515518**
passed using production C++ response/argument validation. It did not execute an
editor action. Queue maintenance **46045792111** completed successfully. Current
full runtime, UI and plugin acceptance still require completed build results.

### Full runtime checkpoint and isolated plugin fixtures

Full run **46048025646** (551a0fa2) passed Windows/Linux editor and both template
builds, native Git/Undo/Redo/Automatic Commit/history/read-tool tests, actual-editor
player creation, movement and source-independent debug/release exports. Linux
editor/player capture also passed. The run failed at independent plugin startup,
so it is NOT a successful release build and screenshots still require review.

The fixture projects were incorrectly located inside the engine Git checkout.
GO. then discovered its ancestor repository and attempted file-size reads against
repo-relative paths in the nested fixture. Fixtures now live in a system temporary
directory outside the checkout, with isolated HOME/config paths. Production Git
snapshot sizing also skips nonexistent files (including legitimate deletions).
A native deletion regression and fixture-location/ANSI-diagnostic tests are added.
Plugin error annotations now retain actual errors rather than only import progress.

Successful compiled candidates and the SCons cache are now preserved before the
late acceptance gates, enabling targeted follow-up tests without losing an hour
of compilation on a plugin failure. The fixes require a new runtime result.

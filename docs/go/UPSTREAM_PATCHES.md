# Upstream patches

All intentional changes to files inherited from `godotengine/godot`. This list must be updated
with every new upstream-file patch so a later rebase/merge can be audited.

| File | GO. change | Merge hint |
| --- | --- | --- |
| `editor/doc/editor_help.cpp/.h` | GO.-marked null-owner guard and worker join in deferred extension-doc generation; test-only friend for late-callback regression. | Preserve until upstream fixes cache callbacks flushed after `cleanup_doc()`; never recreate the documentation owner during shutdown. |
| `version.py` | `name = "GO. Game Engine"`, `short_name = "go"`, GO. repository website; version stays `4.7.2`. | Keep the Godot version fields in sync with the selected stable tag; keep branding fields. |
| `main/splash.png` | Replace game boot splash (800×600) with generated GO. art. | Generated asset; regenerate with `go_assets/make_splash.py`, do not hand-edit. |
| `main/splash_editor.png` | **Added** editor splash (1152×648). | New file, absent upstream; build with `no_editor_splash=no`. |
| `main/app_icon.png` | Generated GO. app icon (256×256). | Regenerate with `go_assets/make_splash.py`. |
| `main/main.cpp` | `--version` prints `GODOT_VERSION_NAME` in addition to the numeric build string. | Keep the GO. line; upstream currently prints only `get_full_version_string()`. |
| `methods.py` | `is_engine()` recognises both Godot's and GO.'s `short_name` for custom module discovery. | Keep both checks when upstream changes engine detection. |
| `editor/gui/editor_about.cpp` | GO. logo, GO. release label and exact fork notice; all Godot credits preserved. | Reapply the three small GO. blocks; do not remove upstream credit generation. |
| `editor/project_manager/project_manager.cpp` | GO. title-bar logo and About tooltip. | Two one-line GO. patches around `title_bar_logo`. |
| `editor/icons/GoLogo.svg` | **Added** original GO. mark used by About/Project Manager. | New file; no upstream counterpart. |
| `README.md` / `README.godot-upstream.md` | New German GO. README; upstream README preserved under its own name. | Preserve both files during merges. |
| `editor/project_manager/project_dialog.h/.cpp` | GO. Git Suite and Git LFS checkboxes (new projects only); call `GoProjectSetup` after upstream VCS metadata creation. | Reapply the small `// GO.` blocks after upstream refactors of `ProjectDialog`. |
| `editor/editor_node.cpp` | Under `MODULE_GO_SUITE_ENABLED`, includes `GoSuiteRegistry` and blocks `WM_CLOSE_REQUEST` plus `SCENE_QUIT`/project-restart paths while the Automatic Commit overlay holds the editor-wide input lock. | Two small `// GO.`-marked guards; preserve upstream save-confirmation logic unchanged. |
| `editor/gui/editor_about.cpp` | Add fork notice and GO. release label while preserving Godot credits. | Keep all upstream credits untouched. |
| `editor/project_manager/project_manager.cpp` | Product title/footer adjustments. | `GODOT_VERSION_NAME` already supplies the product name in most places. |
| `.github/workflows/go-build.yml` | New GO.-specific build/release workflow. | Independent new file; compare with upstream workflow changes at merge time. |
| `.github/workflows/go-quick-checks.yml` | New fast PR workflow with no engine compile. | Independent new file; no upstream conflicts expected. |
| `.github/workflows/runner.yml` | Six GO.-marked branch conditions skip the inherited Android/iOS/macOS/Web/Mono build matrix on the GO. branch; static checks still run. | Preserve the conditions when upstream changes the reusable-workflow caller. |
| `.gitignore` | GO.-marked ignores for local references, `.scons_cache/` and `dist/`; exceptions for vendored plugin `debug/` source folders and the checked-in `go_suite_icons.gen.h`. | Keep the GO. block at the end. |
| `.gitattributes` | GO.-marked whitespace exception for verbatim vendored plugin sources. | Keep the GO. line; upstream EOL rules remain unchanged. |
| `.pre-commit-config.yaml` | Exclude verbatim vendored plugin sources from upstream formatting hooks and exclude the German `README.md`/`Features.md` from the English codespell hook. | Keep both GO. exclude rules when upstream changes the regexes. |

`LICENSE.txt`, `COPYRIGHT.txt`, `AUTHORS.md` and upstream `README.godot-upstream.md` remain
intact. GO.'s own MIT-notice files are additive.

## Editor adapter link order (2026-10-28)

- `editor/SCsub`: compile `modules/go_suite/go_project_setup.cpp` into `libeditor`
  only when the GO. module is enabled. Its caller is ProjectDialog; Linux places
  module archives before libeditor, so an otherwise unreferenced adapter was not
  extracted. The module SCsub excludes this one source to avoid duplicate symbols.
  Preserve this placement when merging upstream build changes. Full CI must verify it.

## Git lifecycle quit continuation

- `editor/editor_node.cpp`, start of `_discard_changes`: an additional
  `MODULE_GO_SUITE_ENABLED` / `// GO.` block delegates final Quit/Project Manager/
  Reload to the module's `request_quit` handler. It supplies a callable continuing
  the same `_discard_changes(p_str)` after the user's Git decision. The module uses
  a modal status check and a scoped bypass, preserving upstream save/discard choices
  rather than reopening an endless unsaved-scene prompt. No editor header changes.
  Preserve placement after upstream save/discard handling when merging upstream.

## Bounded diagnostic sharing

- `editor/editor_log.h` and `editor/editor_log.cpp`: add the C++-only const
  `get_bounded_messages(String &)` adapter. It returns the current plain-text
  message buffer only when it fits 48000 UTF-8 bytes; otherwise it clears the
  output and refuses. It changes no filters/settings, exposes no GDScript binding,
  and avoids partial tails. The GO. bridge separately screens possible secrets
  and requires explicit approval of the exact snapshot before sharing it.
  Preserve the getter across upstream log-storage refactors. The adapter is
  included in the production/test syntax check and actual-editor acceptance path.

# ASMBolt Multi-Workspace Upgrade — Implementation Notes

## Included in this revision

### Independent workspace windows

- Explorer folders now offer **Open folder in new workspace**.
- Explorer file selections offer **Open selection in new workspace**.
- A new ASMBolt process is launched with an explicit workspace path and a unique session ID.
- The original window and its open editor tabs are not repurposed or cleared.
- The new window opens the requested files without creating an extra untitled tab.
- Session files/current-tab state are stored under the window's session key, so a spawned workspace window does not overwrite the original window's editor-session record.

### Explorer selection behavior

- Right-clicking an already-selected row preserves the full multi-selection.
- Right-clicking an unselected row replaces the selection with that row before showing its context menu.
- This prevents context-menu operations from accidentally acting on a stale selection.

### Windows GUI build detection

- C/C++ source scanning detects `WinMain` and `wWinMain` entry points.
- MSVC linking selects `/subsystem:windows` for detected GUI applications.
- MinGW linking selects `-mwindows`; `wWinMain` additionally selects `-municode`.
- Common Windows API calls trigger automatic system-library additions, including GDI, User32, Shell, common-dialog, registry, Winsock and OLE libraries.
- The build output explains the detected subsystem and automatically selected libraries.
- Existing explicit project libraries remain supported.

## Important behavior and limitations

- “Open selection in new workspace” opens the selected files in a new ASMBolt window; it does not physically move or copy files on disk. The common parent of the clicked item is used as the workspace root. Files remain at their original paths.
- API/library inference is a convenience layer, not a complete Windows SDK dependency analyzer. Unusual APIs, indirect calls, dynamically loaded functions and third-party libraries may still require an explicit library entry.
- The build planner still produces executable/object outputs. DLL and static-library output targets, full dependency-graph scheduling, Rust/NASM ABI matrix testing and Zig support remain follow-up work; this revision does not pretend those are implemented.
- Existing project manifests (`name`, `files`, `ignored`, `cflags`, `libs`) remain unchanged and compatible.

## Validation

- Source changes were reviewed against the existing Qt 6/C++17 application structure.
- Build configuration should be tested on Windows with the same Qt kit and compiler toolchains used to build the original ASMBolt release.
- Test at minimum: folder-to-new-window, multi-file selection-to-new-window, preserving the first window's tabs, right-clicking a selected versus unselected row, MinGW WinMain, MSVC WinMain, wWinMain, and a GDI-using GUI source.

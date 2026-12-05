# TODO

## For Matthew

- [x] **Try the installer and the uninstaller by hand** (phase 5b, built 2026-11-27). From an elevated PowerShell in
      the repo folder, with CopyMaster's window closed:
      1. `.\setup\check.ps1`: what's there now (the old dev deploy in `%LOCALAPPDATA%\Programs\CopyMaster`, the
         package, the registry keys).
      2. `.\setup\uninstall.ps1`: takes all of that out. It asks whether to delete your settings, and whether to
         restart Explorer if Explorer has the DLL loaded (that closes every Explorer window; say no and the DLL
         goes at the next Windows restart instead).
      3. `.\setup\check.ps1 -Deep`: should end "Nothing of CopyMaster's is left on this machine" (Windows' own
         records, and deletes waiting for a restart, aside). Its output tells Claude what Windows leaves behind.
      4. `.\setup\install.ps1`: builds Release and installs into `C:\Program Files\CopyMaster`, with the package.
      5. A right-drag and a right-click Paste, to see it work from there. For the Paste: CopyMaster closed first,
         then leave its window open afterwards and tell Claude (it checks Explorer started it, outside the package).
      6. `.\setup\uninstall.ps1`, then `.\setup\check.ps1 -Deep` again: nothing left.
      7. `.\setup\install.ps1` once more, to keep it installed.

      **Done so far (2026-12-06):** 1, 2, 4 and 5. The uninstall removed the package, the menus, the old dev deploy and
      the settings, and its own check said "Nothing of CopyMaster's is left" (Windows' own package records aside); step
      3's `-Deep` check was skipped. The install went into `C:\Program Files\CopyMaster` with the package, and a Paste and
      a right-drag worked from there (Explorer started CopyMaster, outside the package). Step 6 too: after the second
      uninstall, `check.ps1 -Deep` ended "Nothing of CopyMaster's is left on this machine", listing only Windows'
      records (WORKLOG, 2026-12-06). And 7: installed again, where it stays.
- [x] **Right-drag on the Desktop once more** (the same-folder fix, deployed 2026-11-26 23:18):
      Matthew confirmed the CopyMaster items are gone for a Desktop-onto-Desktop drop. His screenshot
      (2026-11-27) of a drop onto a folder on the Desktop shows them **once**, between 7-Zip and
      Windows' own Copy here. To take the extension out: `.\dev\reload.ps1 -Unregister`.
- [ ] Two leftovers on the Desktop from the first right-drag test, yours to delete or keep:
      `New folder (5) (2)` (a cancelled copy: 233 of 281 files) and
      `Gotye Somebody I used to know - ID-Error (2).mp3` (a complete duplicate).
- [x] **Right-drag files in Explorer** (phase 3's last step): it worked (2026-11-26), with no
      Explorer restart.
- [x] **Run real copies and moves through the window** (phase 2's last step). Build with
      `.\build.ps1`, then from the repo folder:
      `& ".\src\CopyMaster\bin\Debug\net10.0-windows\CopyMaster.exe" copy --dest <folder> <source>...`
      (or `move`). Run it again while the first is going to see the hand-over and the queue;
      copy the same files twice to get the conflict dialog. Jobs on Z: (or any share) now
      start at 8 MB/s on their own (Settings → "Speed limit on network shares"); **don't drag
      a Z: card's slider past 8**, or the laptop falls off the internet.
- [ ] Decide: **verify is on by default** for new jobs (it reads every copy back, so jobs take
      about twice as long). Settings turns it off.
- [x] **`git init` this folder**: Matthew ran it 2026-11-26; the first commit holds phases 0–3.
      Pushed to https://github.com/MatthewCarven/CopyMaster (`origin`, branch `master`). MIT licence
      (Matthew: "i dont care if other people use it freely").
- [ ] **Delete the empty folder `Z:\_CopyMasterTest`** (phase 1b's scratch folder on the
      desktop share). Claude's tool shell refuses to delete a folder at the top of a drive.

## Phase 0: skeleton, done 2026-11-26

- [x] `CopyMaster.slnx` with `src/CopyMaster.Engine` (classlib, net10.0), `src/CopyMaster`
      (WinForms, net10.0-windows), `src/CopyMasterShell` (C++ DLL, x64, v145, static CRT),
      `tests/CopyMaster.Engine.Tests` (xunit 2.9).
- [x] `.gitignore` (bin, obj, .vs, x64, *.user).
- [x] `build.ps1` builds everything, Debug and Release; `dotnet test` runs (1 smoke test).

## Phase 1a: engine core and command line, done 2026-11-26

- [x] Enumerate sources (files and folders, recursively, hidden and system too), plan
      destination paths. Links to folders inside a tree are skipped (noted).
- [x] `CopyFile2` measured and chosen: 512 KiB–1 MiB chunks on C:, a 1 MB/s limit lands a
      chunk every 0.50 s.
- [x] Rename-move within a volume (merging into an existing folder); copy + delete across
      volumes, falling back to it on ERROR_NOT_SAME_DEVICE; emptied source folders removed.
- [x] Keep dates (created and modified), attributes, alternate data streams (`Zone.Identifier`);
      folder dates and attributes too.
- [x] Copy through a temporary name, verified, then renamed into place.
- [x] Conflict policies: overwrite, skip, rename (`name (2).ext`), keep newer; Ask through
      `IJobPrompts` with "do this for all". (Same-folder copies kept both until 2026-11-26; now they
      do nothing, as same-folder moves always did: see phase 3.)
- [x] Errors: skip and record with the reason; `RetryFailed`. A folder that can't be made
      holds its contents for the retry. A failed source delete retries as a delete only.
- [x] Disk full: ask (retry / skip file / stop); no prompts → stop with a reason.
- [x] Speed limit, live-adjustable, covering verify reads.
- [x] Pause, resume, cancel (mid-file; cancel leaves nothing behind).
- [x] Verify: byte-for-byte against an unbuffered read; one re-copy on a mismatch.
- [x] Long paths (> 260 characters).
- [x] `cmcopy.exe` (src/CopyMaster.Cli): `copy|move --dest ... [--verify] [--limit] [--conflict]`,
      `--job <file>`, Ctrl+C cancels, exit codes 0/1/2/3. Job file format (`JobFile`).
- [x] 59 tests on C:.

## Phase 1b: the same, for real, done 2026-11-26

- [x] `dev\test-volumes.ps1`: two VHDXs (256 MB and 32 MB) via `diskpart`, mounted on folders
      (no drive letters, so nothing pops up in Explorer); `-Remove` detaches and deletes them.
- [x] Opt-in integration tests (skipped unless `CM_TEST_VOLUME`, `CM_TEST_SMALL_VOLUME`,
      `CM_TEST_SHARE`, `CM_TEST_SHARE_UNC` are set): real cross-volume moves both ways (dates,
      `Zone.Identifier` kept), a genuinely full disk three ways, verified copies and moves on
      the share. 10 tests, all passing.
- [x] SMB: 1 MiB chunks; 2 MB/s lands a chunk every 0.50 s. ~11 MB/s unlimited over Wi-Fi.
- [x] An unbuffered read over SMB reaches the desktop's disk (measured with its disk counters
      over SSH; matches [MS-SMB2]/[MS-FSA]). PLAN.md has the numbers.
- [x] Z: and `\\server\share` now count as one volume (`WNetGetConnection`), so a move between
      the two names is a rename (8 MB: 0.03 s, nothing copied), not a copy.
- [x] `Volumes.FreeSpace` (works on mount folders and shares; for phase 2's "won't fit" check).

## Phase 2: engine UI, done 2026-11-26

- [x] Matthew's run through the window: a copy (Windows' wallpapers, twice) and a move onto an
      identical copy, both right; the Details window showed a missing source correctly.

- [x] Queue window; per job: current file, bytes, speed, time left, items; overall % in the title.
- [x] Speed slider on each card, live (1 to 128 MB/s, then Unlimited); default in settings.
- [x] Pause / resume / cancel buttons.
- [x] Conflict dialog (both files' size and date, "newer" marked; Overwrite / Skip / Keep both /
      Keep newer / Cancel job; "do this for every conflict in this job"). Modeless: only that
      job waits. Disk-full dialog (try again / skip file / stop).
- [x] Details window (failures and notes, Copy list) with Retry failed; summary on each card.
- [x] Single instance: named mutex + named pipe; a second launch hands over its job and exits.
      `CopyMaster.exe copy|move --dest <folder> <source>...` and `--job <file>`.
- [x] Scheduler: queue per physical disk (disk extents), per server for shares, no starvation;
      reorder (▲▼), start now, pause (holds a waiting job), remove.
- [x] Settings: default speed limit (and one for network shares, 8 MB/s), verify on/off,
      default conflict policy.
- [x] Before starting, warn if the job won't fit (`IJobPrompts.StartWithoutRoom`).
- [x] Follow Windows' dark mode.
- [x] Tests: scheduler (12), queue with real copies (8), disks (6), hand-over (9), settings and
      units (24), room check (4), plus an opt-in VHDX disk-key test. 122 pass, 11 opt-in skipped; 129 with the VHDXs.
      With the identical-files and network-limit tests since: 140 pass, 11 opt-in skipped.
- [x] `dev\window-shots.cs` (renders every window state to PNGs, off-screen) and
      `dev\window-e2e.ps1` (drives the real exe with UI Automation: hand-over, a conflict, quitting).

## Identical files aren't conflicts (Matthew's idea), done 2026-11-26

- [x] Same size at the destination → compare byte for byte (destination read unbuffered).
      Identical: nothing copied, nothing asked, whatever the policy; counted as "already there".
- [x] A move with an identical destination deletes only the source, after `Volumes.DifferentFiles`
      proves they're two files (hard links and one share by two names are the same file).
- [x] "Comparing" phase in the window and cmcopy; "N already there" in both summaries.
- [x] 10 tests; switching off both same-file guards made the hard-link tests fail (either alone holds).
- [x] Matthew tried it in the window (2026-11-26): `C:\Windows\Web` copied to Temp a second time
      read "Nothing copied, 8 already there in 0 s".
- [x] Matthew: a move onto an identical copy: "Nothing moved, 8 already there", no question; the
      sources were deleted and `Temp\Web` still hash-matched `C:\Windows\Web`.
- [ ] Matthew: a real copy to Z:, to see the network-share limit (8 MB/s) start on its own.

## Ideas surfaced in phase 2 (not decided)

- [ ] **"Trust size and date" for identical files**, as a setting: much faster when re-running a
      big copy (no reading both sides), but only safe for copies. A move would still compare
      before deleting a source.

- [x] **A default speed limit for network shares** (8 MB/s), separate from the local one, so
      copies to Z: respect the household cap without touching the slider. Done 2026-11-26: a job
      whose resources include a `server:` key starts at the lower of the two limits; 8 tests.
- [ ] After a disk-full **Stop**, what the job never reached can't be retried (it isn't a failure);
      the job has to be run again (what's done now shows as "already there"). A "carry on" could re-plan.
- [ ] Taskbar progress (ITaskbarList3) as well as the % in the title.
- [ ] Phase 5, with UAC on: the pipe is `CurrentUserOnly`, which compares token owners, so an
      elevated and a non-elevated launch can't hand over to each other. Not an issue while UAC is off.

## Phase 3: shell DLL, right-drag, done 2026-11-26

- [x] WRL COM server: `DllGetClassObject`, `DllCanUnloadNow`, `DllRegisterServer`, `DllUnregisterServer`.
- [x] Drag-drop handler: "CopyMaster Copy here" / "CopyMaster Move here", only for `CF_HDROP`
      sources and file-system targets (not This PC, the Recycle Bin, Control Panel, libraries, zips).
- [x] Write the job file, start `CopyMaster.exe` from the DLL's own folder. Deployed layout:
      `%LOCALAPPDATA%\Programs\CopyMaster`, the exe's build output plus the DLL.
- [x] Register in HKLM + `Shell Extensions\Approved`. **HKCU turned out not to be ignored**: with UAC
      off the token has no split, and COM created an HKCU-only class (WORKLOG). HKLM kept anyway.
- [x] `dev\reload.ps1` (restarts Explorer only when it has the DLL loaded); `tools\ShellHost`.
- [x] The Desktop: its drop target is the namespace root, which the handler takes (C:\Users\Admin\Desktop);
      registered under `Folder` as well as Directory and Drive to be sure Explorer asks us.
- [x] Tests: 15 in `ShellExtensionTests` through ShellHost (round trip through `JobFile.Read`, `=` and
      spaces, long paths, every way of invoking, the places that get no items). 155 pass.
- [x] Matthew: right-drag files in Explorer (copy and move, to a folder and to the Desktop): it worked,
      and a first registration needed no Explorer restart. The items show once (three keys, one CLSID).
- [x] Matthew's note: a file and a folder copied from the Desktop onto the Desktop became `X (2)` beside
      the original, and the card ("Copy X to C:\Users\Admin\Desktop") read like a copy over itself. His
      call: **a drop into the items' own folder does nothing.** The DLL offers no items when every
      dragged item is already in the target folder; the engine makes a same-folder copy a note, as a
      same-folder move always was. 2 engine tests, 5 ShellHost tests; 161 pass. Deployed 23:18 (Explorer restarted).

## Ideas surfaced in phase 3 (not decided)

- [ ] `reload.ps1` could leave the DLL alone when the built one is byte-identical to the deployed one,
      so a change to the exe alone doesn't restart Explorer.
- [ ] An item on the Public Desktop (`C:\Users\Public\Desktop`) dragged onto the Desktop still gets the
      items (its folder isn't the user's Desktop folder), and a copy would show a second icon there.
- [x] Icons on the two menu items: done in phase 5a.
- [ ] A right-drag out of the Recycle Bin: check what CF_HDROP holds there (probably the `$R...` files
      inside `$Recycle.Bin`, which would copy under those names). Not tried.
- [ ] 7-Zip's right-drag items are registered under Directory and Drive only, so they may not show on
      the Desktop. Nothing to do with CopyMaster; just a thing seen in the registry.

## Phase 4: right-click Paste, done 2026-11-27

- [x] Paste handler (`PasteHandler`, its own CLSID) on `Directory\Background` (the Desktop's background
      too), `Directory`, `Drive`; hidden when the clipboard has no files (only the list of formats is
      read to show it); a right-click with two folders selected gets none, as Explorer's own Paste.
- [x] The click reads the clipboard on a thread of its own, for at most 3 s, answering only sent
      messages meanwhile: a hung clipboard owner can't hang Explorer (tested: the click gives up at 3.0 s).
- [x] Cut (`Preferred DropEffect` = move, without copy) becomes a move whose job carries `clipseq`; the
      engine empties the clipboard after the move if that number hasn't changed and something moved
      (`CutPaste`, at the end of `CopyJob.Run` and `RetryFailed`, so CopyMaster.exe and cmcopy both do).
- [x] Shared pieces split out of the drag-drop handler: `ContextMenu.*` (menu items), `Folders.*`
      (where to copy to); `JobLauncher` takes the clipboard number.
- [x] `ShellHost isolated` (a window station of its own: no test touches the real clipboard), `--paste`,
      `--clip copy|cut|text|empty|hung`, and an end-to-end mode through the real cmcopy.
- [x] **Matthew: copy and cut some files in Explorer, then right-click a folder, a folder's background
      and the Desktop, and choose CopyMaster Paste** ("Show more options" on Windows 11, or
      Shift+right-click). After a cut, Explorer's own Paste should be greyed once CopyMaster has moved
      the files. Deployed 2026-11-27 01:44 (Explorer restarted).
      **First paste worked (01:46):** Matthew copied the Desktop's Music folder, right-clicked
      `-=Programming=-`'s background (CopyMaster Paste sat between "Open Git Bash here" and "Give access
      to"), and got a CopyMaster job: 24.5 GB, 3,093 items, 863 MB/s. **Still to try: a cut, a
      right-click on a folder itself, and the Desktop's background.** Then those too: **"Done, all
      worked"** (01:52).

## Ideas surfaced in phase 4 (not decided)

- [ ] **Paste a copy into its own folder** does nothing (as a right-drag there does). Explorer makes
      "X - Copy"; that's the usual way to duplicate a file, so maybe a copy into its own folder should
      make "X - Copy" after all, at least from Paste. Matthew's call.
- [ ] The item could say "CopyMaster Paste (move)" after a cut, but knowing that means reading the
      clipboard while the menu is built, which could hang on a hung owner. Left as one label.

## Phase 5a: Windows 11 compact menu, icons (built 2026-11-27)

- [x] `PasteCommand` (`IExplorerCommand` + `IObjectWithSite`, its own CLSID) in the same DLL; `Paste.*` shared
      with the classic handler. Selection first, else the site's folder view (IShellItem, else IPersistFolder2).
- [x] `package\AppxManifest.xml`: an unsigned sparse package (OID publisher, `-AllowUnsigned`: no certificate),
      `Directory`, `Directory\Background`, `Drive` (desktop10), `com:SurrogateServer`; `dev\package.ps1` builds
      it (makeappx, schema-checked) and registers it with the deploy folder as its external location.
- [x] Icons: `dev\make-icons.cs` → `assets\CopyMaster.ico` and the package's logos. The exe, cmcopy and the
      windows use it; the DLL has it as resource 101 for the compact menu (`GetIcon`) and as a bitmap beside
      the classic items (drag-drop and paste).
- [x] ShellHost: `--command` (site with a fake folder view, `--background`, `--empty-items`, `--site`,
      `--site-shellfolder`), a message-box watcher that reads and closes them, `bitmap` lines, `cocreate local`.
- [x] Tests: 29 new (227 pass, 11 opt-in skipped): the command as item and background, the desktop, a drive,
      the places that get none, the hung owner, the message boxes, end to end through cmcopy; the manifest
      against Clsids.h and makeappx's schema check; the icons in the DLL, the exes and the classic items.
- [x] **Registered and deployed** (2026-11-27 03:18, at Matthew's yes): `package.ps1` installed the unsigned
      package with its external location (no certificate needed); `reload.ps1` deployed and restarted Explorer.
- [x] Where it runs: a **dllhost surrogate** inside the package, and the CopyMaster.exe it starts runs inside the
      package too (so removing or replacing the package would end it). Its window comes to the front; it hands
      its job to a CopyMaster.exe started from Explorer.
- [x] Matthew's screenshots: the package's Paste shows in his menus (folder, background, drive) with its icon,
      and the right-drag items have the icon too. "Show more options" showed **two** Pastes, so with the package in
      the classic Paste's keys now come out (`CopyMasterSetup.psm1`); his next screenshot shows **one**, and a
      paste from it worked (the window has the icon).
- [ ] **Matthew: the real compact menu.** His Explorer shows the classic menu first because StartAllBack replaces
      Windows 11's compact menu; switching that off needs a sign-out ("i have other things working for now").
      When convenient: StartAllBack's classic context menu off, sign out and in, copy a file, right-click a
      folder's background and see CopyMaster Paste at the top level; then switch it back. (Optional: the
      mechanism is the one Terminal, VS Code and TreeSize use, and those show in his classic menu the same way.)
- [ ] Matthew: a **cut** pasted with the package's Paste (a move, then Explorer's Paste greyed).
- [x] Decide: **start CopyMaster.exe outside the package?** Matthew, 2026-12-05: "yes please". Built: inside a package
      the DLL has Explorer start it (IShellDispatch2::ShellExecute through IShellWindows), else CreateProcess as before;
      2 tests with a windowless probe (Explorer's road: parent explorer.exe, no package; the DLL's own: its host).
- [x] **Deployed with the installer test** (Matthew's choice; 2026-12-06 00:00): `install.ps1` built Release and
      installed it in `C:\Program Files\CopyMaster`; no Explorer restart was needed (no Explorer had the DLL loaded).
- [x] **Matthew pasted with CopyMaster Paste** (00:05, CopyMaster closed): "window popped up and all". The watcher saw
      the package's surrogate start, then **CopyMaster.exe from `C:\Program Files\CopyMaster` with explorer.exe as its
      parent and no package**: Explorer started it, outside the package. A right-drag worked too.

## Phase 5b: installer and uninstaller (built 2026-11-27)

- [x] `setup\install.ps1`: builds Release, installs into `%ProgramFiles%\CopyMaster` (moved from
      `%LOCALAPPDATA%\Programs`: PLAN.md says why), regsvr32, the package on Windows 11 (kept if it's registered
      already from the same folder) and the classic Paste's keys out; refuses while CopyMaster runs from there, or
      while it's registered from another folder; `-NoBuild`, `-Path`, `-NoPackage`, `-RestartExplorer`, `-WhatIf`,
      `-FilesOnly`. Warns without the .NET 10 Desktop Runtime.
- [x] `setup\uninstall.ps1`: the package for all users (and its data folder if Windows leaves it), regsvr32 /u and
      anything it left (HKLM and HKCU), Explorer's cached notes on the CLSIDs, the `CopyMaster*` files of every
      install folder (a DLL in use renamed aside and deleted at the next restart, its folder too), and the settings
      folder if asked (`-RemoveSettings` / `-KeepSettings`); asks first whether to restart Explorer when it has the
      DLL (`-RestartExplorer` / `-NoRestart`). Refuses while CopyMaster runs. No certificate to remove.
- [x] `setup\check.ps1` (`-Deep` searches the registry too): every trace, CopyMaster's own apart from Windows'.
- [x] `setup\CopyMasterSetup.psm1` (moved from `dev\`) holds it all; `dev\reload.ps1` (deploys over the install,
      wherever it's registered from) and `dev\package.ps1` use it.
- [x] Found and fixed: the msix held the previous build's msix (`bin\` packed along); built from a mapping file now.
- [x] 12 tests (`SetupScriptTests`), files-only and dry runs only, in Windows PowerShell 5.1 and 7: 239 pass.
- [x] **Matthew's run by hand** (top of this file): all seven steps, 2026-12-06.
- [x] Matthew: decide whether the uninstaller should delete what Windows keeps of the removed package. **Decided
      (2026-12-06): leave them.** `check.ps1 -Deep`
      after an uninstall (2026-12-06) found, all Windows': the package's PolicyCache, BackgroundAccessApplications and
      HostActivityManager keys (HKCU); its uninstall time (`UserData\UninstallTimes`); Windows Search's
      `UninstalledStoreApps` entry (both registry views); the State Repository's cache (`AppModel\StateRepository\Cache`:
      the family, the app and an activation record); BAM's last-run time for `Program Files\CopyMaster\CopyMaster.exe`;
      the taskbar's AppSwitched counts. Claude's view: leave them. The State Repository's cache belongs to its service
      (the database it caches stays either way), the rest are histories Windows keeps of any removed app, and none of
      them does anything without the package.
- [x] `check.ps1 -Deep` listed a key and then each value found in it, so a key showed twice; a key is listed by its
      values alone now. And with CopyMaster installed, it listed CopyMaster's own `Shell Extensions\Approved` values
      a second time, under Windows' records (the search writes a value as `<key>  [<value>]`); not any more.

## Ideas surfaced in phase 5b (not decided)

- [ ] A real installer, if CopyMaster goes to other people: a signed package (a code-signing certificate), the
      .NET runtime checked or bundled, an entry in Settings' Installed apps. A full MSIX could carry the classic
      handlers too (`desktop9` extensions, as NanaZip does) and Windows would add and remove everything. Not tried.
- [ ] The uninstaller leaves other users' `%LOCALAPPDATA%\CopyMaster` alone (it only knows the current user's).
      One user here.

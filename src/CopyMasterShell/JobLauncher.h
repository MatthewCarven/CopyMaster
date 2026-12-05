#pragma once

#include <windows.h>

#include <optional>
#include <string>
#include <vector>

enum class Operation
{
    Copy,
    Move,
};

// Hands a job to CopyMaster.exe: writes it to %LOCALAPPDATA%\CopyMaster\jobs\<guid>.cmjob in
// JobFile's format (src/CopyMaster.Engine/Jobs/JobFile.cs), then starts the CopyMaster.exe in this
// DLL's own folder with --job <file>, and doesn't wait for it. CopyMaster.exe deletes the file once
// the job is queued. Nothing here reads or writes the files being copied.
//
// Started by this process (CreateProcess), except inside a package: the compact menu's Paste runs in a
// COM surrogate inside CopyMaster's package, and asks Explorer to start it (IShellDispatch2::ShellExecute)
// so that CopyMaster.exe runs outside the package and a package update can't end a copy.
//
// `clipboardSequence`, for a cut pasted with CopyMaster Paste: the clipboard's sequence number when
// its files were read (the job file's clipseq). Once the move has gone through, CopyMaster.exe
// empties the clipboard if it still has that number, as Explorer empties it after pasting a cut.
//
// On failure: no job file is left behind, and unless `quiet`, a message box owned by `owner` says
// what went wrong.
HRESULT StartJob(Operation operation, const std::wstring& destination, const std::vector<std::wstring>& sources,
                 std::optional<DWORD> clipboardSequence, HWND owner, bool quiet) noexcept;

// ProbeEngine: stands in for CopyMaster.exe in the tests of how the DLL starts it. Copied beside the DLL as
// CopyMaster.exe and started with --job <file>, it notes who started it and whether it runs inside a package,
// then keeps the job, and exits:
//
//   .\received\<job name>.process   "parent <pid> <exe name>" and "package <full name, or none>"
//   .\received\<job name>.cmdline   its command line
//   .\received\<job name>           the job file, moved out of the real jobs folder
//
// A Windows-subsystem program that makes no window: one test has Explorer start it, on the real desktop, and
// nothing should show there. (ShellHost, which stands in for CopyMaster.exe everywhere else, is a console
// program, and Explorer would give it a console window.)

#include <windows.h>
#include <appmodel.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include <string>

namespace
{

std::wstring ExeFolder()
{
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    size_t slash = path.find_last_of(L'\\');
    return slash == std::wstring::npos ? std::wstring(L".") : path.substr(0, slash);
}

bool WriteUtf8File(const std::wstring& path, const std::wstring& text)
{
    int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<size_t>(size > 0 ? size : 0), '\0');
    if (size > 0) WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), utf8.data(), size, nullptr, nullptr);
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(file, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
    CloseHandle(file);
    return ok && written == utf8.size();
}

// "<pid> <exe name>" of the process that started this one ("<pid> ?" if it has gone already).
std::wstring Parent()
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return L"0 ?";
    DWORD parent = 0;
    std::wstring name = L"?";
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry))
    {
        if (entry.th32ProcessID == GetCurrentProcessId()) parent = entry.th32ParentProcessID;
    }
    entry.dwSize = sizeof(entry);
    for (BOOL more = Process32FirstW(snapshot, &entry); more && parent != 0; more = Process32NextW(snapshot, &entry))
    {
        if (entry.th32ProcessID == parent) name = entry.szExeFile;
    }
    CloseHandle(snapshot);
    return std::to_wstring(parent) + L" " + name;
}

// This process's package full name, or "none".
std::wstring Package()
{
    UINT32 length = 0;
    LONG result = GetCurrentPackageFullName(&length, nullptr);
    if (result == APPMODEL_ERROR_NO_PACKAGE) return L"none";
    std::wstring name(length, L'\0');
    if (GetCurrentPackageFullName(&length, name.data()) != ERROR_SUCCESS) return L"error " + std::to_wstring(result);
    if (!name.empty() && name.back() == L'\0') name.pop_back();
    return name;
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv == nullptr) return 2;
    bool usage = argc == 3 && wcscmp(argv[1], L"--job") == 0;
    std::wstring job = usage ? argv[2] : L"";
    LocalFree(argv);
    if (!usage) return 2;

    std::wstring received = ExeFolder() + L"\\received";
    CreateDirectoryW(received.c_str(), nullptr);
    std::wstring target = received + L"\\" + job.substr(job.find_last_of(L'\\') + 1);
    // The notes first: once the job file shows up, the test reads them.
    if (!WriteUtf8File(target + L".process", L"parent " + Parent() + L"\npackage " + Package() + L"\n")) return 1;
    if (!WriteUtf8File(target + L".cmdline", GetCommandLineW())) return 1;
    return MoveFileExW(job.c_str(), target.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING) ? 0 : 1;
}

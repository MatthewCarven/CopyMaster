#include <windows.h>
#include <objbase.h>
#include <ole2.h>
#include <oleauto.h>
// After the OLE headers, which these need.
#include <appmodel.h>
#include <exdisp.h>
#include <shldisp.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include <algorithm>
#include <memory>
#include <new>
#include <optional>
#include <string>
#include <vector>

#include "JobLauncher.h"
#include "Module.h"

namespace
{

using CoTaskString = std::unique_ptr<wchar_t, CoTaskMemDeleter>;
using UniqueHandle = std::unique_ptr<void, HandleCloser>;

constexpr char kHeader[] = "CopyMaster job 1\n"; // JobFile.Header

// Why something failed, for the message box.
struct Failure
{
    HRESULT result = S_OK;
    std::wstring message;
};

// Appends `text` as UTF-8. False if it isn't valid UTF-16 (a lone surrogate, which NTFS allows in a
// name): UTF-8 can't carry that, so the engine would look for a different name.
bool AppendUtf8(std::string& out, const std::wstring& text)
{
    if (text.empty()) return true;
    int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr,
                                   0, nullptr, nullptr);
    if (size <= 0) return false;
    size_t start = out.size();
    out.resize(start + static_cast<size_t>(size));
    return WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()),
                               out.data() + start, size, nullptr, nullptr) == size;
}

bool AppendLine(std::string& out, const char* key, const std::wstring& value)
{
    out += key;
    out += '=';
    if (!AppendUtf8(out, value)) return false;
    out += '\n';
    return true;
}

// The job in JobFile's format: a header, then key=value lines. Names can't hold line breaks, so
// nothing needs escaping, and a value may contain '=' (only the first one splits).
Failure FormatJob(Operation operation, const std::wstring& destination, const std::vector<std::wstring>& sources,
                  std::optional<DWORD> clipboardSequence, std::string& text)
{
    text = kHeader;
    text += operation == Operation::Move ? "op=move\n" : "op=copy\n";
    const std::wstring* bad = nullptr;
    if (!AppendLine(text, "dest", destination)) bad = &destination;
    if (clipboardSequence) text += "clipseq=" + std::to_string(*clipboardSequence) + "\n";
    for (const std::wstring& source : sources)
    {
        if (bad == nullptr && !AppendLine(text, "src", source)) bad = &source;
    }
    if (bad != nullptr)
    {
        return {HRESULT_FROM_WIN32(ERROR_NO_UNICODE_TRANSLATION),
                L"CopyMaster can't take this, because its name isn't valid Unicode:\n" + *bad};
    }
    return {};
}

HRESULT MakeFolder(const std::wstring& folder)
{
    if (CreateDirectoryW(folder.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS) return S_OK;
    return HRESULT_FROM_WIN32(GetLastError());
}

// %LOCALAPPDATA%\CopyMaster\jobs, made if need be. The same folder CopyMaster.exe deletes job files
// from (Environment.SpecialFolder.LocalApplicationData asks for the same known folder).
Failure JobsFolder(std::wstring& folder)
{
    PWSTR local = nullptr;
    HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &local);
    CoTaskString owned(local);
    if (FAILED(result)) return {result, L"CopyMaster couldn't find your AppData\\Local folder.\n\n" + SystemMessage(result)};

    folder = std::wstring(local) + L"\\CopyMaster";
    result = MakeFolder(folder);
    if (SUCCEEDED(result))
    {
        folder += L"\\jobs";
        result = MakeFolder(folder);
    }
    if (FAILED(result)) return {result, L"CopyMaster couldn't make the folder\n" + folder + L"\n\n" + SystemMessage(result)};
    return {};
}

Failure WriteJobFile(const std::wstring& folder, const std::string& text, std::wstring& path)
{
    GUID id{};
    HRESULT result = CoCreateGuid(&id);
    if (FAILED(result)) return {result, L"CopyMaster couldn't name its job file.\n\n" + SystemMessage(result)};
    wchar_t name[40]{};
    StringFromGUID2(id, name, ARRAYSIZE(name)); // {xxxxxxxx-...}
    path = folder + L"\\" + std::wstring(name + 1, 36) + L".cmjob";

    UniqueHandle file(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (file.get() == INVALID_HANDLE_VALUE)
    {
        result = HRESULT_FROM_WIN32(GetLastError());
        return {result, L"CopyMaster couldn't write its job file\n" + path + L"\n\n" + SystemMessage(result)};
    }

    size_t done = 0;
    while (done < text.size())
    {
        DWORD chunk = static_cast<DWORD>(std::min(text.size() - done, static_cast<size_t>(1) << 30));
        DWORD written = 0;
        if (!WriteFile(file.get(), text.data() + done, chunk, &written, nullptr) || written == 0)
        {
            result = HRESULT_FROM_WIN32(GetLastError());
            file.reset();
            DeleteFileW(path.c_str());
            return {result, L"CopyMaster couldn't write its job file\n" + path + L"\n\n" + SystemMessage(result)};
        }
        done += written;
    }
    return {};
}

// The CopyMaster.exe beside this DLL (the deployed layout keeps them in one folder).
Failure FindEngine(std::wstring& folder, std::wstring& exe)
{
    folder = ModuleFolder();
    exe = folder + L"\\CopyMaster.exe";
    DWORD attributes = GetFileAttributesW(exe.c_str());
    if (folder.empty() || attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        return {HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND),
                L"CopyMaster.exe isn't where it should be:\n" + exe +
                    L"\n\nCopyMaster's Explorer extension starts the CopyMaster.exe in its own folder."};
    }
    return {};
}

// Whether this process runs inside a package. The compact menu's Paste does: Windows runs it in a COM
// surrogate (DllHost.exe) inside CopyMaster's package, and a process it starts runs inside the package too.
bool InPackage()
{
    UINT32 length = 0;
    return GetCurrentPackageFullName(&length, nullptr) != APPMODEL_ERROR_NO_PACKAGE;
}

// The tests' way onto Explorer's road: ShellHost can't put the DLL in a package.
bool ForcedThroughExplorer()
{
    return GetEnvironmentVariableW(L"CM_TEST_LAUNCH_THROUGH_EXPLORER", nullptr, 0) > 0;
}

// SID_STopLevelBrowser (shlguid.h), here so nothing more needs linking.
constexpr GUID kTopLevelBrowser = {0x4C96BE40, 0x915C, 0x11CF, {0x99, 0xD3, 0x00, 0xAA, 0x00, 0x4A, 0xE8, 0x37}};

class Bstr
{
public:
    explicit Bstr(const std::wstring& text) : m_text(SysAllocStringLen(text.data(), static_cast<UINT>(text.size()))) {}
    Bstr(const Bstr&) = delete;
    Bstr& operator=(const Bstr&) = delete;
    ~Bstr() { SysFreeString(m_text); }
    BSTR Get() const { return m_text; }

private:
    BSTR m_text;
};

VARIANT VariantOf(BSTR text) // borrows `text`
{
    VARIANT value{};
    value.vt = VT_BSTR;
    value.bstrVal = text;
    return value;
}

VARIANT VariantOf(LONG number)
{
    VARIANT value{};
    value.vt = VT_I4;
    value.lVal = number;
    return value;
}

// Has Explorer start `exe`, as a double-click on it would: the desktop's shell view (through the shell's
// window list), its automation object, then IShellDispatch2::ShellExecute. Explorer is in no package, so
// neither is what it starts, and it may bring the new window to the front. Each call goes to Explorer and
// back; the calling thread must have COM.
HRESULT ShellExecuteThroughExplorer(const std::wstring& exe, const std::wstring& arguments, const std::wstring& folder)
{
    using Microsoft::WRL::ComPtr;
    ComPtr<IShellWindows> windows;
    HRESULT result = CoCreateInstance(__uuidof(ShellWindows), nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&windows));
    if (FAILED(result)) return result;

    VARIANT desktopLocation = VariantOf(static_cast<LONG>(CSIDL_DESKTOP));
    VARIANT none{};
    long window = 0;
    ComPtr<IDispatch> desktop;
    result = windows->FindWindowSW(&desktopLocation, &none, SWC_DESKTOP, &window, SWFO_NEEDDISPATCH, &desktop);
    if (result != S_OK || !desktop) return FAILED(result) ? result : E_FAIL; // S_FALSE: no desktop window

    ComPtr<IServiceProvider> services;
    ComPtr<IShellBrowser> browser;
    ComPtr<IShellView> view;
    ComPtr<IDispatch> background;
    ComPtr<IShellFolderViewDual> folderView;
    ComPtr<IDispatch> application;
    ComPtr<IShellDispatch2> shell;
    result = desktop.As(&services);
    if (SUCCEEDED(result)) result = services->QueryService(kTopLevelBrowser, IID_PPV_ARGS(&browser));
    if (SUCCEEDED(result)) result = browser->QueryActiveShellView(&view);
    if (SUCCEEDED(result)) result = view->GetItemObject(SVGIO_BACKGROUND, IID_PPV_ARGS(&background));
    if (SUCCEEDED(result)) result = background.As(&folderView);
    if (SUCCEEDED(result)) result = folderView->get_Application(&application);
    if (SUCCEEDED(result)) result = application.As(&shell);
    if (FAILED(result)) return result;

    Bstr file(exe), parameters(arguments), directory(folder), operation(L"open");
    if (!file.Get() || !parameters.Get() || !directory.Get() || !operation.Get()) return E_OUTOFMEMORY;
    return shell->ShellExecute(file.Get(), VariantOf(parameters.Get()), VariantOf(directory.Get()),
                               VariantOf(operation.Get()), VariantOf(static_cast<LONG>(SW_SHOWNORMAL)));
}

Failure StartEngine(const std::wstring& folder, const std::wstring& exe, const std::wstring& jobPath)
{
    // Paths can't contain '"', so quoting each is enough. The working folder is CopyMaster's own,
    // so it doesn't hold on to whatever folder Explorer has as current.
    std::wstring arguments = L"--job \"" + jobPath + L"\"";

    // Inside the package, CopyMaster.exe started from here would run inside it too, and end whenever the
    // package is removed or replaced, mid-copy or not. So Explorer starts it. If Explorer can't be reached
    // (no desktop window, say), it starts here after all: inside the package, but started.
    if ((InPackage() || ForcedThroughExplorer()) && SUCCEEDED(ShellExecuteThroughExplorer(exe, arguments, folder)))
    {
        return {};
    }

    std::wstring commandLine = L"\"" + exe + L"\" " + arguments;
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe.c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(),
                        &startup, &process))
    {
        HRESULT result = HRESULT_FROM_WIN32(GetLastError());
        return {result, L"CopyMaster.exe didn't start:\n" + exe + L"\n\n" + SystemMessage(result)};
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return {};
}

Failure Start(Operation operation, const std::wstring& destination, const std::vector<std::wstring>& sources,
              std::optional<DWORD> clipboardSequence)
{
    std::string text;
    Failure failure = FormatJob(operation, destination, sources, clipboardSequence, text);
    if (FAILED(failure.result)) return failure;

    // Find the exe before writing anything, so a broken install leaves no job file.
    std::wstring engineFolder, exe;
    failure = FindEngine(engineFolder, exe);
    if (FAILED(failure.result)) return failure;

    std::wstring jobsFolder;
    failure = JobsFolder(jobsFolder);
    if (FAILED(failure.result)) return failure;

    std::wstring path;
    failure = WriteJobFile(jobsFolder, text, path);
    if (FAILED(failure.result)) return failure;

    failure = StartEngine(engineFolder, exe, path);
    if (FAILED(failure.result)) DeleteFileW(path.c_str());
    return failure;
}

} // namespace

HRESULT StartJob(Operation operation, const std::wstring& destination, const std::vector<std::wstring>& sources,
                 std::optional<DWORD> clipboardSequence, HWND owner, bool quiet) noexcept
{
    try
    {
        Failure failure = Start(operation, destination, sources, clipboardSequence);
        if (FAILED(failure.result) && !quiet)
        {
            MessageBoxW(owner, failure.message.c_str(), L"CopyMaster", MB_OK | MB_ICONERROR);
        }
        return failure.result;
    }
    catch (const std::bad_alloc&)
    {
        return E_OUTOFMEMORY;
    }
    catch (...)
    {
        return E_UNEXPECTED;
    }
}

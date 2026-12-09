#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00

#include <windows.h>
#include <shellapi.h>
#include <strsafe.h>
#include <unknwn.h>

#include <winrt/Windows.ApplicationModel.Background.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/base.h>

#include <cstring>
#include <cwchar>

#include "session_bootstrap_contract.h"
#include "session_brightness_runner.h"

using namespace winrt;
using namespace winrt::Windows::ApplicationModel::Background;

namespace {

HANDLE g_taskCompleteEvent = NULL;


struct __declspec(uuid("10692D22-0705-460D-8168-6AA96E947C8D"))
SessionBrightnessTask : implements<SessionBrightnessTask, IBackgroundTask> {
    void __stdcall Run(IBackgroundTaskInstance) {
        session_brightness_runner::Run();
        if (g_taskCompleteEvent) SetEvent(g_taskCompleteEvent);
    }
};

struct TaskFactory : implements<TaskFactory, IClassFactory> {
    HRESULT __stdcall CreateInstance(IUnknown* aggregate, REFIID interfaceId,
                                     void** object) noexcept final {
        if (aggregate) return CLASS_E_NOAGGREGATION;
        try {
            IBackgroundTask task = make<SessionBrightnessTask>();
            return winrt::get_unknown(task)->QueryInterface(interfaceId, object);
        } catch (...) {
            return to_hresult();
        }
    }

    HRESULT __stdcall LockServer(BOOL) noexcept final {
        return S_OK;
    }
};

unsigned long CurrentWindowsBuild() {
    typedef LONG(WINAPI* RtlGetVersionFn)(OSVERSIONINFOW*);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return 0;
    RtlGetVersionFn rtlGetVersion =
        reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"));
    if (!rtlGetVersion) return 0;
    OSVERSIONINFOW version = {};
    version.dwOSVersionInfoSize = sizeof(version);
    return rtlGetVersion(&version) == 0 ? version.dwBuildNumber : 0;
}

bool HasPackageIdentity() {
    typedef LONG(WINAPI* GetCurrentPackageFullNameFn)(UINT32*, PWSTR);
    HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    if (!kernel) return false;
    GetCurrentPackageFullNameFn getCurrentPackageFullName =
        reinterpret_cast<GetCurrentPackageFullNameFn>(
            GetProcAddress(kernel, "GetCurrentPackageFullName"));
    if (!getCurrentPackageFullName) return false;
    UINT32 length = 0;
    LONG result = getCurrentPackageFullName(&length, NULL);
    return result == ERROR_INSUFFICIENT_BUFFER && length > 0;
}

bool FindRegistration(IBackgroundTaskRegistration* found) {
    for (const auto& pair : BackgroundTaskRegistration::AllTasks()) {
        IBackgroundTaskRegistration registration = pair.Value();
        if (registration.Name() == session_bootstrap_contract::kTaskName) {
            if (found) *found = registration;
            return true;
        }
    }
    return false;
}

int RegisterTask() {
    IBackgroundTaskRegistration existing = nullptr;
    if (FindRegistration(&existing)) return 0;

    BackgroundTaskBuilder builder;
    builder.Name(session_bootstrap_contract::kTaskName);
    builder.SetTaskEntryPointClsid(__uuidof(SessionBrightnessTask));
    builder.SetTrigger(SystemTrigger(SystemTriggerType::SessionConnected, false));
    builder.Register();
    return 0;
}

int UnregisterTask() {
    IBackgroundTaskRegistration existing = nullptr;
    if (FindRegistration(&existing)) existing.Unregister(true);
    return 0;
}

int RegistrationStatus() {
    return FindRegistration(nullptr) ? 0 : 2;
}

int RunTaskServer() {
    g_taskCompleteEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!g_taskCompleteEvent) return 20;

    DWORD registrationToken = 0;
    com_ptr<IClassFactory> factory = make<TaskFactory>();
    HRESULT hr = CoRegisterClassObject(__uuidof(SessionBrightnessTask), factory.get(),
                                       CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE,
                                       &registrationToken);
    if (FAILED(hr)) {
        CloseHandle(g_taskCompleteEvent);
        g_taskCompleteEvent = NULL;
        return 21;
    }

    DWORD wait = WaitForSingleObject(g_taskCompleteEvent, 30000);
    CoRevokeClassObject(registrationToken);
    CloseHandle(g_taskCompleteEvent);
    g_taskCompleteEvent = NULL;
    return wait == WAIT_OBJECT_0 ? 0 : 22;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv || argc != 2) {
        if (argv) LocalFree(argv);
        return 64;
    }
    session_bootstrap_contract::Command command =
        session_bootstrap_contract::ClassifyArgument(argv[1]);
    LocalFree(argv);
    if (command == session_bootstrap_contract::CommandInvalid) return 64;

    unsigned long build = CurrentWindowsBuild();
    if (!session_bootstrap_contract::IsSupportedWindowsBuild(build)) return 10;
    if (!HasPackageIdentity()) {
        return 11;
    }

    try {
        init_apartment(apartment_type::multi_threaded);
        switch (command) {
        case session_bootstrap_contract::CommandRegister:
            return RegisterTask();
        case session_bootstrap_contract::CommandUnregister:
            return UnregisterTask();
        case session_bootstrap_contract::CommandStatus:
            return RegistrationStatus();
        case session_bootstrap_contract::CommandBackgroundTaskServer:
            return RunTaskServer();
        default:
            return 64;
        }
    } catch (...) {
        return 12;
    }
}

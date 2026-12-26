#include "antidebug.hpp"
#include <tlhelp32.h>
#include <psapi.h>
#include <iphlpapi.h>
#include <wininet.h>
#include <cpuid.h>
#include <cstdio>
#include <cstring>

namespace AntiDebug {

namespace {

typedef LONG (NTAPI *NtQueryInformationProcess_t)(HANDLE, ULONG, PVOID, ULONG, PULONG);
typedef LONG (NTAPI *NtQuerySystemInformation_t)(ULONG, PVOID, ULONG, PULONG);
typedef LONG (NTAPI *NtSetInformationThread_t)(HANDLE, ULONG, PVOID, ULONG);

template <typename T>
T ntdll_proc(const char* name) {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return nullptr;
    return (T)GetProcAddress(ntdll, name);
}

bool read_reg_string(HKEY root, const wchar_t* subkey, const wchar_t* value,
                     std::wstring& out) {
    HKEY key = NULL;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ, &key) != ERROR_SUCCESS) return false;
    wchar_t buf[512];
    DWORD size = sizeof(buf);
    DWORD type = 0;
    bool ok = RegQueryValueExW(key, value, NULL, &type, (LPBYTE)buf, &size) == ERROR_SUCCESS &&
              (type == REG_SZ || type == REG_EXPAND_SZ);
    RegCloseKey(key);
    if (!ok) return false;
    buf[sizeof(buf) / sizeof(buf[0]) - 1] = 0;
    out = buf;
    return true;
}

bool contains_any_ci(const std::string& haystack, std::initializer_list<const char*> needles) {
    std::string lower = haystack;
    for (auto& c : lower) c = (char)tolower((unsigned char)c);
    for (const char* n : needles) {
        std::string needle = n;
        for (auto& c : needle) c = (char)tolower((unsigned char)c);
        if (lower.find(needle) != std::string::npos) return true;
    }
    return false;
}

bool has_vm_string(const std::string& text) {
    return contains_any_ci(text, {
        "vmware", "virtualbox", "vbox", "qemu", "kvm", "xen", "parallels",
        "virtual machine", "hyper-v", "innotek", "bochs", "bhyve", "nutanix",
        "sandbox", "cuckoo"
    });
}

bool cpuid_hypervisor(std::string* vendor_out = nullptr) {
    unsigned int eax = 0, ebx = 0, ecx = 0, edx = 0;
    if (!__get_cpuid(1, &eax, &ebx, &ecx, &edx)) return false;
    bool present = (ecx & (1u << 31)) != 0;
    if (vendor_out) {
        vendor_out->clear();
        unsigned int max_leaf = 0;
        unsigned int a = 0, b = 0, c = 0, d = 0;
        __get_cpuid(0, &max_leaf, &b, &c, &d);
        if (max_leaf >= 0x40000000) {
            __get_cpuid(0x40000000, &a, &b, &c, &d);
            char v[13] = {0};
            memcpy(v + 0, &b, 4);
            memcpy(v + 4, &c, 4);
            memcpy(v + 8, &d, 4);
            *vendor_out = v;
        }
    }
    return present;
}

bool detect_cpuid_vm() {
    std::string vendor;
    bool hv = cpuid_hypervisor(&vendor);
    if (!hv) return false;
    if (vendor.empty()) return true;
    return has_vm_string(vendor);
}

bool detect_firmware() {
    const DWORD smbios_signature = 0x52534D42; // 'RSMB'
    DWORD size = GetSystemFirmwareTable(smbios_signature, 0, NULL, 0);
    if (size == 0 || size > 8 * 1024 * 1024) return false;
    std::vector<char> buffer(size);
    if (GetSystemFirmwareTable(smbios_signature, 0, buffer.data(), size) == 0) return false;
    std::string raw(buffer.begin(), buffer.end());
    // Only printable ASCII is useful for vendor strings.
    std::string text;
    text.reserve(raw.size());
    for (unsigned char c : raw) {
        if (c >= 0x20 && c < 0x7F) text += (char)c;
        else text += ' ';
    }
    return has_vm_string(text);
}

bool detect_vm_registry() {
    const wchar_t* bios_key = L"HARDWARE\\DESCRIPTION\\System\\BIOS";
    std::wstring value;
    if (read_reg_string(HKEY_LOCAL_MACHINE, bios_key, L"SystemManufacturer", value) &&
        has_vm_string(ws2s(value))) return true;
    if (read_reg_string(HKEY_LOCAL_MACHINE, bios_key, L"SystemProductName", value) &&
        has_vm_string(ws2s(value))) return true;
    if (read_reg_string(HKEY_LOCAL_MACHINE, bios_key, L"BIOSVendor", value) &&
        has_vm_string(ws2s(value))) return true;
    if (read_reg_string(HKEY_LOCAL_MACHINE, bios_key, L"BaseBoardManufacturer", value) &&
        has_vm_string(ws2s(value))) return true;
    if (read_reg_string(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\Disk\\Enum",
                        L"0", value) && has_vm_string(ws2s(value))) return true;
    return false;
}

bool detect_vm_mac() {
    IP_ADAPTER_INFO adapters[32];
    DWORD size = sizeof(adapters);
    if (GetAdaptersInfo(adapters, &size) != ERROR_SUCCESS) return false;
    const char* prefixes[] = {
        "00:05:69", "00:0c:29", "00:1c:14", "00:50:56", // VMware
        "08:00:27", "0a:00:27",                          // VirtualBox
        "00:15:5d",                                      // Hyper-V
        "52:54:00",                                      // QEMU/KVM
        "00:1c:42",                                      // Parallels
        "00:16:3e",                                      // Xen
        "00:03:ff", "00:0f:4b",                          // Virtual PC / Virtual Iron
        "00:21:f6",                                      // Oracle VM
        "00:24:81",                                      // Sun/Solaris VM
    };
    for (IP_ADAPTER_INFO* info = adapters; info; info = info->Next) {
        char mac[18];
        snprintf(mac, sizeof(mac), "%02x:%02x:%02x:%02x:%02x:%02x",
                 info->Address[0], info->Address[1], info->Address[2],
                 info->Address[3], info->Address[4], info->Address[5]);
        for (const char* prefix : prefixes) {
            if (strncmp(mac, prefix, 8) == 0) return true;
        }
    }
    return false;
}

bool detect_sandbox_dll() {
    const wchar_t* dlls[] = {
        L"sbiedll.dll", L"cmdvrt32.dll", L"cmdvrt64.dll", L"cuckoomon.dll",
        L"dir_watch.dll", L"pstorec.dll", L"snxhk.dll", L"avghooka.dll",
        L"avghookx.dll", L"SxIn.dll", L"wpespy.dll", L"VBoxHook.dll",
        L"VBoxSF.dll", L"VBoxDisp.dll", L"vmcheck.dll", L"vmguestlib.dll",
    };
    for (const wchar_t* dll : dlls) {
        if (GetModuleHandleW(dll)) return true;
    }
    return false;
}

bool detect_vm_services() {
    SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!scm) return false;
    const wchar_t* services[] = {
        L"VMTools", L"VBoxGuest", L"VBoxService", L"vboxdrv", L"qemu-ga",
        L"vmci", L"vmhgfs", L"VMwareHostd", L"prl_tools", L"xenservice",
        L"xenbus", L"xenvbd", L"vmusbmouse",
    };
    bool found = false;
    for (const wchar_t* name : services) {
        SC_HANDLE svc = OpenServiceW(scm, name, SERVICE_QUERY_STATUS);
        if (svc) {
            found = true;
            CloseServiceHandle(svc);
            break;
        }
    }
    CloseServiceHandle(scm);
    return found;
}

bool detect_vm_files() {
    const wchar_t* files[] = {
        L"\\System32\\drivers\\vmmouse.sys",
        L"\\System32\\drivers\\vboxguest.sys",
        L"\\System32\\drivers\\vboxsf.sys",
        L"\\System32\\drivers\\vboxvideo.sys",
        L"\\System32\\drivers\\vmhgfs.sys",
        L"\\System32\\drivers\\vmci.sys",
        L"\\System32\\drivers\\qxl.sys",
        L"\\System32\\drivers\\xenbus.sys",
        L"\\System32\\drivers\\xenvbd.sys",
        L"\\System32\\drivers\\prl_fs.sys",
    };
    for (const wchar_t* rel : files) {
        wchar_t buf[MAX_PATH];
        GetWindowsDirectoryW(buf, MAX_PATH);
        std::wstring p = std::wstring(buf) + rel;
        if (file_exists(p)) return true;
    }
    return false;
}

bool detect_wine_registry() {
    HKEY key = NULL;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"Software\\Wine", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        RegCloseKey(key);
        return true;
    }
    return false;
}

bool detect_weak_hardware() {
    MEMORYSTATUSEX mem = {sizeof(mem)};
    GlobalMemoryStatusEx(&mem);
    SYSTEM_INFO sys;
    GetSystemInfo(&sys);
    double ram_gb = (double)mem.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
    return ram_gb < 2.0 || sys.dwNumberOfProcessors <= 1;
}

bool detect_recent_boot() {
    return GetTickCount64() < 5ULL * 60ULL * 1000ULL;
}

bool detect_small_screen() {
    int w = GetSystemMetrics(SM_CXSCREEN);
    int h = GetSystemMetrics(SM_CYSCREEN);
    return w < 1024 || h < 768;
}

bool detect_sandbox_user() {
    wchar_t name[256];
    DWORD size = sizeof(name) / sizeof(name[0]);
    if (!GetUserNameW(name, &size)) return false;
    return contains_any_ci(ws2s(name), {"sandbox", "malware", "virus", "stealer",
                                        "analysis", "analyst", "cuckoo"});
}

bool detect_idle() {
    LASTINPUTINFO lii = {sizeof(lii), 0};
    if (!GetLastInputInfo(&lii)) return false;
    DWORD idle = GetTickCount() - lii.dwTime;
    return GetTickCount64() > 5ULL * 60ULL * 1000ULL &&
           idle > 30ULL * 60ULL * 1000ULL;
}

bool detect_analysis_processes() {
    const wchar_t* blacklist[] = {
        L"cheatengine", L"x32dbg", L"x64dbg", L"ollydbg", L"windbg",
        L"ida.exe", L"ida64.exe", L"ghidra", L"radare2", L"wireshark",
        L"procmon.exe", L"procexp.exe", L"processhacker", L"frida",
        L"vboxservice", L"vboxtray", L"vmtoolsd", L"vmwaretray",
        L"dnspy", L"de4dot", L"pestudio", L"pe-bear", L"dumpcap",
        L"tcpdump", L"fiddler", L"mitmproxy", L"httpdebugger", L"apimonitor",
        L"x64net", L"sandboxie", L"sbiectrl", L"sbie", L"qemu-ga",
        L"prl_tools", L"xenservice", L"autoruns", L"regmon", L"filemon",
    };
    DWORD processes[4096];
    DWORD needed = 0;
    if (!EnumProcesses(processes, sizeof(processes), &needed)) return false;
    DWORD count = needed / sizeof(DWORD);
    if (count > 4096) count = 4096;
    for (DWORD i = 0; i < count; i++) {
        if (processes[i] == 0) continue;
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processes[i]);
        if (!h) continue;
        wchar_t name[MAX_PATH];
        DWORD size = MAX_PATH;
        bool found = false;
        if (QueryFullProcessImageNameW(h, 0, name, &size)) {
            wchar_t* base = PathFindFileNameW(name);
            std::wstring lower = to_lower_w(base);
            for (const wchar_t* bl : blacklist) {
                if (wcsstr(lower.c_str(), bl)) { found = true; break; }
            }
        }
        CloseHandle(h);
        if (found) return true;
    }
    return false;
}

bool debugger_signals() {
    if (IsDebuggerPresent()) return true;
    BOOL remote = FALSE;
    if (CheckRemoteDebuggerPresent(GetCurrentProcess(), &remote) && remote) return true;

    // PEB BeingDebugged / NtGlobalFlag (x64).
    unsigned char* peb = NULL;
    __asm__ volatile("movq %%gs:0x60, %0" : "=r"(peb));
    if (peb) {
        if (peb[0x02] != 0) return true;
        DWORD global_flag = *(DWORD*)(peb + 0xBC);
        if (global_flag & 0x70) return true;
    }

    auto nt_query_info = ntdll_proc<NtQueryInformationProcess_t>("NtQueryInformationProcess");
    if (nt_query_info) {
        HANDLE debug_port = NULL;
        ULONG ret_len = 0;
        if (nt_query_info(GetCurrentProcess(), 7, &debug_port, sizeof(debug_port), &ret_len) == 0 &&
            debug_port != NULL) return true;
        HANDLE debug_obj = NULL;
        if (nt_query_info(GetCurrentProcess(), 0x1E, &debug_obj, sizeof(debug_obj), &ret_len) == 0 &&
            debug_obj != NULL) return true;
        ULONG debug_flags = 0;
        if (nt_query_info(GetCurrentProcess(), 0x1F, &debug_flags, sizeof(debug_flags), &ret_len) == 0 &&
            debug_flags == 0) return true;
    }

    auto nt_query_sys = ntdll_proc<NtQuerySystemInformation_t>("NtQuerySystemInformation");
    if (nt_query_sys) {
        struct { BOOLEAN enabled; BOOLEAN not_present; } kd = {FALSE, FALSE};
        ULONG ret_len = 0;
        if (nt_query_sys(0x23, &kd, sizeof(kd), &ret_len) == 0 &&
            kd.enabled && !kd.not_present) return true;
    }

    CONTEXT ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    if (GetThreadContext(GetCurrentThread(), &ctx)) {
        if (ctx.Dr0 || ctx.Dr1 || ctx.Dr2 || ctx.Dr3) return true;
    }
    return false;
}

} // namespace

bool detect_dlls() { return detect_sandbox_dll(); }
bool detect_mac() { return detect_vm_mac(); }
bool detect_hardware() { return detect_weak_hardware(); }
bool detect_boot_time() { return detect_recent_boot(); }
bool detect_wine() {
    return file_exists(L"C:\\windows\\system32\\wineboot.exe") || detect_wine_registry();
}

bool is_sandboxed() {
    if (detect_wine()) return true;
    int score = 0;
    if (detect_cpuid_vm()) score += 3;
    if (detect_firmware()) score += 3;
    if (detect_vm_registry()) score += 3;
    if (detect_vm_mac()) score += 2;
    if (detect_sandbox_dll()) score += 3;
    if (detect_vm_services()) score += 2;
    if (detect_vm_files()) score += 2;
    if (detect_weak_hardware()) score += 1;
    if (detect_recent_boot()) score += 1;
    if (detect_small_screen()) score += 1;
    if (detect_sandbox_user()) score += 2;
    if (detect_idle()) score += 1;
    return score >= 4;
}

bool is_debugged() {
    return debugger_signals() || detect_analysis_processes();
}

bool passes_environment_check() {
    // Hides the current thread from user-mode debuggers when possible.
    auto hide_thread = ntdll_proc<NtSetInformationThread_t>("NtSetInformationThread");
    if (hide_thread) hide_thread(GetCurrentThread(), 0x11, NULL, 0);

    if (is_debugged()) return false;
    if (is_sandboxed()) return false;
    return true;
}

bool is_admin() {
    BOOL admin = FALSE;
    PSID group = NULL;
    SID_IDENTIFIER_AUTHORITY nt_auth = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&nt_auth, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &group)) {
        CheckTokenMembership(NULL, group, &admin);
        FreeSid(group);
    }
    return admin != FALSE;
}

bool enable_debug_privilege() {
    HANDLE token = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token))
        return false;
    TOKEN_PRIVILEGES tp = {0};
    LUID luid = {0};
    bool ok = false;
    if (LookupPrivilegeValueW(NULL, L"SeDebugPrivilege", &luid)) {
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Luid = luid;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        ok = AdjustTokenPrivileges(token, FALSE, &tp, sizeof(tp), NULL, NULL) != 0 &&
             GetLastError() == ERROR_SUCCESS;
    }
    CloseHandle(token);
    return ok;
}

bool is_connected() {
    return InternetCheckConnectionW(L"https://www.google.com", FLAG_ICC_FORCE_CONNECTION, 0) ||
           InternetCheckConnectionW(L"https://www.cloudflare.com", FLAG_ICC_FORCE_CONNECTION, 0);
}

bool is_windows() {
    return true;
}

} // namespace AntiDebug

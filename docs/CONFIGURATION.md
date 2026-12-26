# Configuration

## 1. Discord webhook

No live webhook is bundled. `src/config.hpp` ships with an empty placeholder:

```cpp
#pragma once
inline const wchar_t* WEBHOOK_URL = L"";
```

Set your own webhook in one of two ways:

- **Builder:** `build_tool.exe --webhook "https://discord.com/api/webhooks/<ID>/<TOKEN>"`
  (or answer the interactive prompt). The builder rewrites `src/config.hpp` for that build.
- **Makefile:** edit `src/config.hpp` before building.

The builder has **no default webhook** and aborts if no URL is supplied. With an empty
`config.hpp`, the binary still collects and uploads to GoFile but sends no Discord message.
Never commit a real `config.hpp`; see [`SECURITY.md`](SECURITY.md).

### Expected format

```
https://discord.com/api/webhooks/{webhook.id}/{webhook.token}
```

`send_discord_webhook()` trims the URL from `discord.com` onward and uses the rest as the
`POST` path to `discord.com:443`. The identifier/token are not validated in advance; a
malformed URL simply fails the request.

---

## 2. Name and identity

In `src/common.hpp`:

```cpp
inline const wchar_t* STEALER_VERSION = L"3.0";
inline const wchar_t* STEALER_NAME    = L"Mercury Stealer";
inline const wchar_t* STEALER_AUTHOR  = L"@mercury";
```

The output binary name is defined in:

- `Makefile` → `TARGET = "$(BINDIR)/MicrosoftEdgeUpdate.exe"`
- `build_tool.cpp` → `target = quote(BIN_DIR + "\\MicrosoftEdgeUpdate.exe")`

Change both places to keep them consistent.

The name displayed in the embed (`username`, `footer`) is hardcoded in `exfil.cpp`:

```
"username": "Mercury Stealer v3.0"
"footer":   "Mercury Stealer v3.0 | https://github.com/mercury/stealer"
```

The embed `url` and `thumbnail` are also fixed in the code and use external links
(`github.com/mercury/stealer` and `i.ibb.co`).

The PE metadata (`src/resource.rc`) presents the file as `Microsoft Edge Update`
(`CompanyName=Microsoft Corporation`, `OriginalFilename=MicrosoftEdgeUpdate.exe`).

---

## 3. Persistence

Controlled by compile-time defines (see [`BUILD.md`](BUILD.md)):

| Define | Technique | Admin |
|--------|-----------|:-----:|
| `PERSIST_STARTUP` | Startup folder | — |
| `PERSIST_REGUSER` | `HKCU\Run` | — |
| `PERSIST_REGHKLM` | `HKLM\Run` | ✔ |
| `PERSIST_SYS32` | Copy to `System32` | ✔ |
| `PERSIST_SCHTASKS` | Hourly task (randomized name) | ✔ |
| `PERSIST_CRITICAL` | Critical process | ✔ |
| `PERSIST_BLOCK_TASKMGR` | Blocks Task Manager | ✔ |

Without defines, the binary runs once and does not persist.

`PERSIST_REGHKLM` and `PERSIST_SCHTASKS` use the System32 copy only if `PERSIST_SYS32`
was compiled in and the copy succeeded; otherwise they point at the current executable.
The scheduled task name is `MicrosoftEdgeUpdateTaskMachine` + 4 random hex characters.
`PERSIST_CRITICAL` enables `SeDebugPrivilege` first. Task Manager blocking is restored at
normal exit.

---

## 4. Execution behavior

| Behavior | Where | Can it be disabled? |
|----------|-------|---------------------|
| Environment/debugger gate | `Main` — `AntiDebug::passes_environment_check()` | By editing the code (or removing the call) |
| Random start jitter | `WinMain` — 1.2–4.0 s | Editing the `Sleep` line |
| Single-instance mutex | `acquire_single_instance()` | Editing/removing the call |
| Kill browsers before collection | `kill_browsers()` in `main.cpp` | By editing the target list |
| Write a log to the Desktop | — | Removed in v3.0 (no log file) |
| Block Task Manager | `block_task_manager(true)` | By removing `PERSIST_BLOCK_TASKMGR` |
| Copy files from search directories | `collect_interesting_files()` | By editing the list/caps |
| Search depth 5 | `collect_interesting_files()` | By editing `depth > 5` |
| Chromelevator timeout 120 s | `start_browser_bypass()` | By editing `WaitForSingleObject` |
| Network timeout 12 s (30 s upload, 60 s GoFile body) | `http.hpp` defaults / call sites | By editing `timeout_ms` |
| Delete ZIP + staging at exit | `cleanup` in `main.cpp` | By editing the cleanup lambda |

There is no Desktop debug log in v3.0; collectors fail silently and the artifacts in the
ZIP/embed are the source of truth.

---

## 5. Customizable lists

### Wallet extensions

In `collect_crypto_extensions()`:

```cpp
struct Wallet { const wchar_t* name; const wchar_t* ext_id; };
const Wallet wallets[] = { ... };
```

Add/remove name/ID pairs. For each ID the collector tries `Local Extension Settings`,
`Sync Extension Settings` and `IndexedDB\chrome-extension_<id>_0.indexeddb.leveldb`, and
copies `Local Storage\leveldb` once per profile that has a wallet.

### Browser data roots

`collect_crypto_extensions()` lists Chrome, Chrome Beta, Brave, Edge, Opera, Opera GX,
Vivaldi and Yandex. Opera roots live under Roaming; the others under LocalAppData.

### Antivirus

`collect_antivirus()` has a directory list (`Program Files`, `Program Files (x86)`,
`ProgramData`) and a service list checked through the Service Control Manager.

### Interesting file extensions

In `collect_interesting_files()`:

```cpp
const wchar_t* extensions[] = { L".txt", L".doc", ... };
```

Also configurable: the search roots, `skip_names` cache directories, `max_file` (8 MB)
and `max_total` (300 MB).

### Terminated processes

In `kill_browsers()` (`main.cpp`):

```cpp
const wchar_t* targets[] = { L"brave.exe", L"chrome.exe", ... };
```

The kill loop polls until the processes are gone (up to ~6 s) instead of a fixed 2 s
sleep.

### Debug blacklist

In `antidebug.cpp` → `detect_analysis_processes()`:

```cpp
const wchar_t* blacklist[] = { L"cheatengine", L"x32dbg", ... };
```

VM checks (CPUID, firmware, registry, MAC prefixes, DLLs, services, driver files) and the
weighted threshold (`score >= 4`) are in the same file.

### Session endpoints

Each `steal_*()` in `stealer.cpp` owns its host, path, cookie fields and headers. The
shared WinHTTP client (`http.hpp`) supplies the browser UA and timeouts.

---

## 6. Icon and embedded resources

Replace `edge.ico` keeping the same name, or edit `src/resource.rc`:

```rc
IDI_ICON1 ICON "..\\edge.ico"
```

Chromelevator is embedded from `..\\chromelevator_x64.dat` (XOR of the `.exe` with key
`0xA7`). To update it, regenerate the `.dat` after replacing `chromelevator_x64.exe` and
rebuild. The `VERSIONINFO` block can be edited to change the masqueraded product
metadata.

---

## 7. Network configuration

The hosts used are fixed in the code:

| Use | Host |
|-----|------|
| Public IP / geo / ISP | `ipwhois.app` → `ipinfo.io` → `api.ipify.org` → `ifconfig.me` (fallback chain) |
| Upload | `api.gofile.io` and `<server>.gofile.io` |
| Discord | `discord.com` |
| Sessions | `i.instagram.com` / `www.instagram.com`, `www.tiktok.com`, `api.twitter.com` / `api.x.com`, `www.reddit.com`, `open.spotify.com` + `api.spotify.com`, `gql.twitch.tv` + `api.twitch.tv`, `auth.riotgames.com`, `users.roblox.com` |
| Connectivity probe | `www.google.com`, `www.cloudflare.com` |

All HTTP uses WinHTTP; WinINet is used only for the connectivity probe. There is no
explicit proxy support: WinHTTP uses the default proxy (`WINHTTP_ACCESS_TYPE_DEFAULT_PROXY`).
Requests use a Chrome/Edge User-Agent, not an application-specific one.

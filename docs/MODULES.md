# Modules and functions

Technical reference for each collector implemented in `src/stealer.cpp`, the parsers, and
the supporting headers.

> Convention: all paths are resolved in `Paths` (`common.hpp`) from environment variables
> (`TEMP`, `WINDIR`, `SystemRoot`, `USERPROFILE`, `LOCALAPPDATA`, `APPDATA`, `ProgramFiles`,
> `ProgramFiles(x86)`, `ProgramData`).

---

## `Stealer::collect_all()`

Runs the collectors that do not depend on Chromelevator or the cookie jar. Order:

`collect_system_info` → `collect_discord` → `collect_antivirus` → `collect_firefox` →
`collect_session_files` → `collect_interesting_files` → `collect_clipboard` →
`collect_growtopia` → `collect_sys_commands` → `collect_crypto_extensions` →
`collect_wifi` → `take_screenshot` → `take_webcam`.

---

## `collect_system_info()`

Collects and writes `system_info.txt`:
- `GetComputerNameW` / `GetUserNameW`
- CPU count and architecture (`GetSystemInfo`)
- Total RAM (`GlobalMemoryStatusEx`)
- OS version/build via `RtlGetVersion` (dynamic, `ntdll.dll`)
- Uptime (`GetTickCount64`)
- Public IP, country, city and ISP via a provider fallback chain (WinHTTP, 8 s each,
  only when `AntiDebug::is_connected()`): `ipwhois.app/json/` → `ipinfo.io/json` →
  `api.ipify.org/?format=json` → `ifconfig.me/all.json`, parsed with `json.hpp`.
  The first provider that returns an IP wins; missing geo fields are simply omitted.

## `collect_discord()`

Scans `Discord`, `DiscordPTB`, `DiscordCanary` `Local Storage\leveldb` and `IndexedDB`
under `%APPDATA%` and `%LOCALAPPDATA%`. Reads `.ldb`/`.log`/`.sst` files up to 8 MB,
normalizes printable ASCII (handles UTF-16LE), then extracts tokens matching
`<17-40 chars>.<6 chars>.<25-120 chars>` (with optional `mfa.` prefix). Tokens are
deduplicated in a `std::set`.

Output: `discord_tokens.txt` + `data.discord_accounts` (`Discord Accounts (N):`).

> Files without an extension (`CURRENT`, `LOG`, `LOCK`, `MANIFEST-*`) are skipped safely;
> the v2 crash on those files is fixed.

## `collect_antivirus()`

- Directory checks under `Program Files`, `Program Files (x86)` and `ProgramData` for
  Avast, AVG, Avira, Bitdefender, Kaspersky, McAfee, Norton, ESET, Trend Micro,
  Malwarebytes, Sophos, Panda, F-Secure, Webroot, Comodo and 360.
- Service checks via `OpenSCManager`/`OpenService`: `WinDefend`, `AvastSvc`,
  `AVG Antivirus`, `Avira Service Host`, `bdservicehost`, `ekrn`, `McAfeeFramework`,
  `NortonSecurity`, `TmListen`, `MBAMService`, `Sophos`, `PSANHost`, `F-Secure`,
  `Webroot`, `cmdAgent`, `QHSafeTray`.

Output: `antivirus.txt`.

## `collect_firefox()`

Enumerates `%APPDATA%\Mozilla\Firefox\Profiles\*`, copies `profiles.ini` and the
following files per profile into `<staging>\Firefox\<profile>\`:

`logins.json`, `logins.json.bak`, `key4.db`, `key3.db`, `cookies.sqlite` (+`-wal`/`-shm`),
`places.sqlite` (+`-wal`/`-shm`), `prefs.js`, `formhistory.sqlite`,
`webappsstore.sqlite`, `cert9.db`, `permissions.sqlite`, `storage.sqlite`,
`extensions.json`, `sessionStore.jsonlz4`, `sessionstore.jsonlz4`.

No decryption is attempted; the raw data is available for offline NSS/DPAPI tooling.

## `collect_session_files()`

Copies recursively (native `copy_dir_recursive`, no PowerShell) into staging:

| Name | Candidate paths | Type |
|------|-----------------|------|
| Steam | `%ProgramFiles%\Steam\config`, `%ProgramFiles(x86)%\Steam\config` | Game |
| Epic_Saved | `%APPDATA%\Epic\EpicGamesLauncher\Saved` | Game |
| Epic_Local | `%LOCALAPPDATA%\Epic Games Launcher\Saved`, `%LOCALAPPDATA%\EpicGamesLauncher\Saved` | Game |
| Ubisoft_Launcher | `%APPDATA%\Ubisoft\Ubisoft Game Launcher` | Game |
| Ubisoft_Local | `%LOCALAPPDATA%\Ubisoft Game Launcher` | Game |
| tdata | `%APPDATA%\Telegram Desktop\tdata` | App |
| Exodus | `%APPDATA%\Exodus\exodus.wallet` (single file) | Wallet |
| Electrum | `%APPDATA%\Electrum\wallets` | Wallet |

## `collect_wifi()`

Runs `netsh.exe wlan export profile key=clear folder=<temp>` through `run_process`
(direct exe, no `cmd.exe`). Reads the exported `*.xml` files with BOM/UTF-16 detection,
extracts `<name>`/`<keyMaterial>` and writes `<staging>\wifi.txt`:

```
--- <SSID> ---
Key: <plaintext key>
```

Exported XMLs are copied to `<staging>\WiFi\`. If no XML is produced, falls back to
`netsh wlan show profiles` (profile names only) and notes the limitation.

## `collect_clipboard()`

Captures `CF_UNICODETEXT` (or `CF_TEXT` with OEM decoding) and `CF_HDROP` (up to 50
paths). Sets `data.has_clipboard` and writes `clipboard.txt`. The previous
always-"Yes" heuristic is gone; `exfil.cpp` reads the explicit flag.

## `collect_growtopia()`

Copies the first existing `save.dat` from `%USERPROFILE%\Growtopia`, `%LOCALAPPDATA%\Growtopia`,
`%APPDATA%\Growtopia` or `Documents\Growtopia` into `Growtopia\save.dat`.

## `collect_sys_commands()`

Runs `systeminfo.exe`, `netstat.exe -ano` and `arp.exe -a` via `run_capture()` (direct
exe with stdout redirected to a temp file; `CREATE_NO_WINDOW`), decodes OEM output to
UTF-8 and writes `systeminfo.txt`, `netstat.txt`, `arp.txt`. No `cmd /c`.

## `collect_crypto_extensions()`

Browser roots:

| Browser | Root | Profile state |
|---------|------|---------------|
| Chrome | `%LOCALAPPDATA%\Google\Chrome\User Data` | Local |
| Chrome Beta | `%LOCALAPPDATA%\Google\Chrome Beta\User Data` | Local |
| Brave | `%LOCALAPPDATA%\BraveSoftware\Brave-Browser\User Data` | Local |
| Edge | `%LOCALAPPDATA%\Microsoft\Edge\User Data` | Local |
| Opera | `%APPDATA%\Opera Software\Opera Stable` | Roaming |
| Opera GX | `%APPDATA%\Opera Software\Opera GX Stable` | Roaming |
| Vivaldi | `%LOCALAPPDATA%\Vivaldi\User Data` | Local |
| Yandex | `%LOCALAPPDATA%\Yandex\YandexBrowser\User Data` | Local |

Profiles discovered by directory scan (`Default`, `Profile *`). For each wallet ID the
collector copies any existing of:

- `Local Extension Settings\<id>`
- `Sync Extension Settings\<id>`
- `IndexedDB\chrome-extension_<id>_0.indexeddb.leveldb`
- `Local Storage\leveldb` (once per profile that has at least one wallet)

Wallet IDs: MetaMask `nkbihfbeogaeaoehlefnkodbefgpgknn`, Binance
`fhbohimaelbohpjbbldcngcnapndodjp`, Phantom `bfnaelmomeimhlpmgjnjophhpkkoljpa`, Coinbase
`hnfanknocfeofbddgcijnmhnfnkdnaad`, Tonkeeper `omaabbefbmiijedngplfjmnoeflhjbfl`,
Ronin `fnjhmkhhmkbjkkabndcnnogagogbneoc`, TrustWallet
`egjidjbpglichdkonbcrdjdkffgifihi`, BitKeep `bibjbkepemmdggobfgahbbafmleacbbc`,
OKX `mcohilncbfahbmgdjkbpemcciiolgojg`, Coin98 `aeachknmefphepccionboohckhbdclcl`,
Solflare `bhhhlbepdkbapkdnllmofhnjiahkdikf`, XDefi
`hmeobnfnfcmdkdcmlblgagmfpfboieaf`, Slope `pocmplpaccnhmdokibpbliikokdjbfjn`.

## `collect_interesting_files()`

Searches Desktop, Documents, Downloads, `.ssh`, `.aws`, `.config`, `.kube`, `.docker`,
`.gnupg`, `.azure`, OneDrive, AppData Roaming/Local, `source`, `Projects`, `dev`, `repos`
(depth ≤ 5). Skips Windows/Program Files/ProgramData/temp/staging, hidden/reparse dirs
and cache trees (`Cache`, `Code Cache`, `GPUCache`, `node_modules`, `.git`, `Temp`,
`Microsoft`, `Google`, `Mozilla`, `Discord`, `Slack`, `Steam`, `EpicGamesLauncher`, …).

Copies files matching: `.txt .doc .docx .xls .xlsx .ppt .pptx .pdf .kdbx .ovpn .rdp .pem
.ppk .ssh .log .cfg .conf .ini .env .csv .json .xml .ps1 .bat .cmd .vbs .py .js .php
.sql .db .sqlite .key .asc .gpg .token .wallet .dat .auth .cred .p12 .pfx .crt .cer`.

Limits: 8 MB per file, 300 MB total; name collisions get a numeric prefix. Output:
`Interesting_Files\`.

## `take_screenshot()`

Captures `SM_XVIRTUALSCREEN`/`SM_CYVIRTUALSCREEN` (all monitors) at process DPI
awareness, writes `screenshot.jpg` via GDI+ (`Bitmap` + JPEG encoder, quality 80); falls
back to a manual 32-bit BMP if GDI+ fails. `data.has_screenshot` is set from either file.

## `take_webcam()`

Best-effort Video for Windows capture via dynamically loaded `avicap32.dll`
(`capCreateCaptureWindowW`, `capDriverConnect`, `capGrabFrame`, `capFileSaveDIB`).
Writes `webcam.bmp` when a camera/driver is available; otherwise leaves
`has_webcam = false` and continues.

---

## Session collectors (`collect_sessions`)

`collect_sessions()` loads `cookies.txt` once into `std::vector<CookieEntry>` and then
runs every `steal_*()`; HTTP uses the shared `http.hpp` WinHTTP client with browser UA.

| Service | Request | Auth | Output |
|---------|---------|------|--------|
| Instagram | `i.instagram.com/api/v1/accounts/current_user/?edit=true` (fallback `www.instagram.com`) | `Cookie: sessionid`, `X-IG-App-ID: 936619743392459` | `instagram.txt` |
| TikTok | `www.tiktok.com/passport/auth/user/info/` (fallback `/passport/web/account/info/`) | `Cookie: sessionid` | `tiktok.txt` |
| X/Twitter | `api.twitter.com/1.1/account/settings.json` + `verify_credentials.json` | `auth_token`, `ct0`, web bearer, CSRF headers | `twitter.txt` |
| Reddit | `www.reddit.com/api/me.json` | `reddit_session` | `reddit.txt` |
| Spotify | `open.spotify.com/get_access_token` → `api.spotify.com/v1/me` | `sp_dc` cookie → Bearer token | `spotify.txt` |
| Twitch | `gql.twitch.tv/gql` (`CurrentUser`) → fallback `api.twitch.tv/helix/users` | `auth-token` cookie (`Authorization: OAuth`) + Client-ID | `twitch.txt` |
| Riot | `auth.riotgames.com/userinfo` | `ssid` (fallback `asid`) as Bearer and cookie | `riot.txt` |
| Roblox | `users.roblox.com/v1/users/authenticated` | `.ROBLOSECURITY` | `roblox.txt` |

Responses are parsed through `json.hpp` (`json_deep_string` for nested fields) and
summarized in `data.session_apps` (Roblox in `data.roblox_accounts`). Headers include a
Chrome/Edge UA.

---

## `parse_profile_dir(profile_dir)`

Maps Chromelevator JSONs to text files:

| JSON | Text | Type |
|------|------|------|
| `passwords.json` | `creds.txt` | 0 |
| `cookies.json` | `cookies.txt` | 1 |
| `payments.json`, `cards.json`, `credit_cards.json` | `cards.txt` | 2 |
| `history.json` | `history.txt` | 3 |
| `addresses.json` | `addresses.txt` | 4 |

Handles both top-level arrays/objects and JSON-lines files; `json_parse_documents()`
tries the whole buffer first, then parses per line. `json_collect_records()` recurses
through objects/arrays and collects objects carrying at least one candidate field.

Headers: `[Passwords - N found]`, `[Cookies - N found]`, `[Credit Cards - N found]`,
`[History - N found]`, `[Addresses - N found]`.

## `parse_json_to_file(json_path, out_path, type)`

Field extraction per type:

| Type | Fields (candidate aliases) |
|------|----------------------------|
| 0 | `url`/`origin_url`/`originUrl`, `username`/`username_value`/`user`/`login`/`email`, `password`/`password_value`/`decrypted_password`/`decrypted`/`deciphered_password`/`plain_password`/`plaintext_password`/`clear_password`/`pass`/`passwd`/`pw`/`pwd`/`secret`/`credential`/`key`/`value` |
| 1 | `host`/`domain`/`host_key`, `name`, `value`/`encrypted_value` |
| 2 | `number`/`card_number`/`cardNumber`/`card`, `exp_month`/`expirationMonth`/`expMonth`, `exp_year`/`expirationYear`/`expYear`, `cardholder_name`/`cardholderName`/`name` |
| 3 | `url`/`uri`, `title`, `visit_count`/`visitCount` |
| 4 | `name`/`full_name`, `company`/`organization`, `address1`/`address`/`street`/`line1`, `address2`/`line2`, `city`/`town`, `state`/`province`/`region`, `zip`/`postal_code`/`postcode`/`zip_code`, `country`, `email`, `phone`/`telephone`/`phone_number` |

`pick()` tries direct fields first, then a depth-first scalar search for the same keys.
Whitespace inside values is preserved (the old whitespace-stripping pass was removed).

## Cookie jar (`load_cookies`, `find_cookie`)

Parses `Host:` / `Name:` / `Value:` blocks written by `parse_json_to_file`; fields may
appear in any order and CRLF/LF line endings are both tolerated. `find_cookie(domain,
name)` lowercases host/name, matches the cookie name, and substring-matches the domain.
Loaded once per run (the old per-lookup file reads are gone).

## Anti-analysis (`antidebug.cpp`)

| Function | Checks |
|----------|--------|
| `cpuid_hypervisor` / `detect_cpuid_vm` | Hypervisor bit (leaf 1 ECX31) and vendor leaf 0x40000000 (`KVMKVMKVM`, `Microsoft Hv`, `VMwareVMware`, `VBoxVBoxVBox`, `TCGTCGTCGTCG`, …) |
| `detect_firmware` | `GetSystemFirmwareTable('RSMB')` strings for VM vendors |
| `detect_vm_registry` | `HKLM\HARDWARE\DESCRIPTION\System\BIOS` values and `Disk\Enum` |
| `detect_vm_mac` | VMware, VirtualBox, Hyper-V, QEMU/KVM, Parallels, Xen, Virtual PC, Oracle VM prefixes |
| `detect_sandbox_dll` | SbieDll, cmdvrt32/64, cuckoomon, dir_watch, pstorec, snxhk, avghook*, SxIn, wpespy, VBox*, vmcheck, vmguestlib |
| `detect_vm_services` | VMTools, VBoxGuest/VBoxService/vboxdrv, qemu-ga, vmci, vmhgfs, VMwareHostd, prl_tools, xenservice/xenbus/xenvbd, vmusbmouse |
| `detect_vm_files` | `vmmouse.sys`, `vboxguest.sys`, `vboxsf.sys`, `vboxvideo.sys`, `vmhgfs.sys`, `vmci.sys`, `qxl.sys`, `xenbus.sys`, `xenvbd.sys`, `prl_fs.sys` |
| `detect_wine` | `wineboot.exe` and `HKLM\Software\Wine` |
| `detect_weak_hardware` | RAM < 2 GB or ≤ 1 CPU |
| `detect_recent_boot` | Uptime < 5 min |
| `detect_small_screen` | Resolution < 1024×768 |
| `detect_sandbox_user` | Username containing sandbox/malware/virus/analysis/analyst/cuckoo |
| `detect_idle` | > 30 min idle after 5 min uptime |
| `detect_analysis_processes` | x64dbg, IDA, Ghidra, radare2, Wireshark, ProcMon, Frida, dnSpy, dumpcap, Fiddler, mitmproxy, sandbox tools, VM helpers, … |
| `debugger_signals` | `IsDebuggerPresent`, `CheckRemoteDebuggerPresent`, PEB `BeingDebugged`/`NtGlobalFlag`, `NtQueryInformationProcess` (DebugPort/DebugObjectHandle/DebugFlags), `NtQuerySystemInformation(KernelDebugger)`, DR0–DR3 |
| `is_debugged` | Debugger signals OR analysis-tool process scan |
| `is_sandboxed` | Weighted score ≥ 4, or Wine |
| `passes_environment_check` | Hides thread from debugger, then debugger + sandbox gates |
| `is_admin` | `CheckTokenMembership` on Administrators |
| `enable_debug_privilege` | Enables `SeDebugPrivilege` (`AdjustTokenPrivileges`) |
| `is_connected` | `InternetCheckConnectionW` to Google/Cloudflare |

## Utilities (`common.hpp`)

- `s2ws` / `ws2s` — UTF-8 ↔ UTF-16.
- `join_path` — concatenation with `\`; `to_lower_w`, `file_exists`, `dir_exists`,
  `hide_path`, `ensure_directory` (recursive).
- `next_rand64` / `rand_hex` / `temp_subdir` — splitmix64 RNG seeded from tick/PID/QPC;
  random temp names.
- `read_file_bytes` (share-aware, capped), `write_utf8_file`, `write_bytes_file`,
  `append_utf8_file`, `copy_file_to`, `copy_dir_recursive` (skips reparse points),
  `delete_path`.
- `oem_to_utf8`, `decode_text_bytes` (UTF-8/UTF-16LE/UTF-16BE BOM and NUL heuristic).
- `run_process` (hidden, timeout + terminate), `run_capture` (stdout/stderr redirect to a
  file, timeout + terminate).

## HTTP (`http.hpp`)

`http_request(method, host, path, headers, body, https, timeout_ms, max_body)` opens a
WinHTTP session with a Chrome/Edge UA, 12 s default timeouts, sends optional body, reads
the response in a loop up to `max_body`, and returns `{status, body, ok}`. `http_get_body`
and `http_post_body` wrap it. All responses are bounded and handles are closed on every
path.

## Exfiltration (`exfil.cpp`)

- `write_zip` — local headers + central directory + EOCD; per file: read (≤ 256 MB),
  CRC32, `deflate::raw_deflate` (method 8) when it saves ≥ 8 bytes, otherwise store;
  UTF-8 flag (`0x0800`); empty files included; 65 535-entry and 4 GB offset guards.
- `enumerate_dir` — recursive, skips reparse points.
- `upload_gofile` — server selection (3 retries, flat or nested JSON), multipart upload
  (2 retries, 60 s), `downloadPage` extraction (substring + JSON).
- `send_discord_webhook` — JSON-escaped embed; fields: Hostname, Username, Screenshot,
  Passwords, Cookies, Cards, Addresses, History, Discord Tokens, WiFi, Wallets, Games,
  Sessions, Clipboard, Growtopia, Webcam, Sysinfo, Files, optional Download; if GoFile
  URL is empty and ZIP ≤ 8 MB, sends `multipart/form-data` with `payload_json` +
  `files[0]`; otherwise sends the embed alone. Two attempts per path.
- `count_from_file` — sums `[Type - N found]` headers without exceptions (`strtol`).

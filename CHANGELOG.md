# Changelog

## [3.0] — 2026-12-26

### Fixed
- `collect_discord()` no longer crashes on extensionless LevelDB files (`CURRENT`, `LOG`, `LOCK`, `MANIFEST-*`).
- Discord token extraction now accepts `.` in tokens and scans UTF-16LE values; deduplicates results.
- Replaced the naive JSON extractor with a real parser: nested objects/arrays, JSON-lines input, `\uXXXX`/surrogate escapes, and preserved whitespace in string values.
- `addresses.json` is parsed into `addresses.txt` (previous versions dropped addresses).
- Clipboard empty-state no longer reports "Yes"; text and file lists are both captured.
- `PERSIST_REGHKLM` / `PERSIST_SCHTASKS` no longer point at a missing System32 copy when `PERSIST_SYS32` is absent.
- `schtasks` argument quoting corrected; task name randomized per run.
- `PERSIST_CRITICAL` now enables `SeDebugPrivilege` before `RtlSetProcessIsCritical`.
- ZIP: empty files included, no 10 MB per-file drop, files up to 256 MB, deflate compression, UTF-8 name flag, streamed per file.
- GoFile upload: status/response checks, full response reads, retries, both server/downloadPage JSON shapes; Discord fallback now actually attaches the ZIP when it fits.
- Chromelevator: random temp paths, hidden files, timeout terminates the child, raw output copied under `Chromelevator_Output`.
- Screenshot: DPI-aware, full virtual screen, JPEG via GDI+ (BMP fallback), no handle/selection leaks.
- Wi-Fi: XML export (`netsh wlan export profile key=clear`) instead of parsing localized text; OEM/UTF-16 decoding.
- `has_content`/`has_clipboard` logic replaced with explicit state.
- Removed Desktop `stealer_log.txt` logging and progress markers.
- Staging directory and ZIP are deleted at cleanup; temp names randomized and hidden.
- Public IP lookup now falls back through `ipinfo.io`, `api.ipify.org` and `ifconfig.me` when `ipwhois.app` is rate-limited.
- Fixed single-quote/space fragility by replacing PowerShell copies with a native recursive copy.
- Removed `cmd /c` wrappers; direct exe capture for `systeminfo`/`netstat`/`arp`.

### Added
- Anti-analysis gate at the start of `WinMain`, weighted VM/sandbox scoring, CPUID/SMBIOS/registry/driver/service/MAC checks, expanded debugger checks, analysis-tool scan, single-instance mutex, random jitter.
- Firefox raw profile capture (`logins.json`, `key4.db`, `cookies.sqlite`, `places.sqlite`, …).
- Wallet data now includes `Sync Extension Settings`, `IndexedDB`, and `Local Storage`; Chrome Beta / Opera GX support; Opera path corrected (Roaming).
- Session flow updates: Spotify access-token exchange, Twitch GQL/Helix, Riot `ssid` + Bearer, Instagram app header, Roblox `.ROBLOSECURITY` validation.
- AV detection covers Windows Defender via `WinDefend` and common service names.
- Interesting-file search covers `.ssh`, `.aws`, `.config`, `.kube`, `.docker`, `.gnupg`, `.azure`, OneDrive, AppData and project dirs with size/total caps.
- Webcam capture (best-effort VfW).
- Shared WinHTTP client with browser-like UA; session requests moved off WinINet.
- XOR-obfuscated `chromelevator_x64.dat` resource and plausible `VERSIONINFO` metadata.
- New source headers: `json.hpp`, `deflate.hpp`, `http.hpp`.
- Binary renamed to `MicrosoftEdgeUpdate.exe`.
- New embed fields: Addresses, Webcam, Files.

### Changed
- Rebranded to **Mercury Stealer** across code, embed, docs, LICENSE and banner.
- Removed all bundled webhooks; `src/config.hpp` ships empty and the builder requires `--webhook`.
- Re-initialized the repository with a single clean Mercury commit (old history removed).
- Replaced the README banner with the animated Mercury artwork.

### Known
- GoFile v1 endpoint may require a token; attachment fallback is capped at 8 MB.
- Firefox password decryption is not implemented (raw files only).
- Session validation depends on third-party endpoints and may degrade.
- Brand and host strings remain plaintext IOCs.

## [2.0] — 2026-05-23

### Added
- Collection of passwords, cookies, cards, addresses and history via the embedded Chromelevator.
- Support for Chrome, Brave, Edge, Chrome Beta, Opera, Vivaldi and Yandex.
- Discord token collection (Stable/PTB/Canary).
- Session validation: Instagram, TikTok, X/Twitter, Reddit, Spotify, Twitch and Riot.
- Wallet extension collection (MetaMask, Phantom, Coinbase, OKX, Trust, etc.).
- Desktop wallet collection (Exodus, Electrum) and launchers (Steam, Epic, Ubisoft, Telegram).
- Wi-Fi collection (`netsh wlan`), clipboard, screenshot, `systeminfo`, `netstat`, `arp`.
- Search for "interesting" files in Desktop, Documents and Downloads.
- Configurable persistence: Startup, HKCU/HKLM Run, System32, scheduled task,
  critical process and Task Manager blocking.
- Anti-analysis: DLL/MAC/hardware/boot/Wine checks and debug tool detection.
- Own ZIP packaging (CRC32) and upload to GoFile.
- Discord summary embed with counters and a download link.
- Interactive builder (`build_tool.exe`) with CLI support (`--webhook`, `--persist`).
- Complete documentation in `docs/`.

### Known
- Webcam is a stub.
- Discord attachment fallback is not implemented.
- The GoFile API may require a token (legacy v1 flow).
- Staging is not removed at the end.

## [1.0] — previous version

- Initial version of the project (not preserved in this repository).

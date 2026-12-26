# Security and limitations

## 1. Secrets and webhooks

The working tree ships **no live webhook or token**:

| Location | Contents |
|----------|----------|
| `src/config.hpp` | Empty `WEBHOOK_URL` placeholder |
| `build_tool.cpp` | No default webhook; `--webhook` or the prompt is required |
| `TEMPLATE/Exela.py` | Third-party reference template with a `%WEBHOOK%` placeholder only |

A webhook URL is a bearer secret: anyone who has it can post to the channel. Keep it out
of public repos:

1. Do not commit a real `config.hpp`; treat it as a local build artifact.
2. Pass the webhook to `build_tool.exe --webhook ...` at build time, or inject it from a
   CI secret.
3. Rotate the webhook if a build log, archive or repository leaks it.

> **Git history:** the repository's existing commits (`089c61b`, `7d4a76f`) predate the
> Mercury rename. They still contain the original owner's webhook URLs and the old
> project name. Do not publish this history as-is; create a fresh repository/history (or
> scrub the old commits) before pushing to GitHub.

## 2. Surface and detection

| Characteristic | Impact |
|----------------|--------|
| Plaintext strings (`Mercury Stealer`, `discord.com`, `gofile.io`, `ipwhois.app`) | Still trivially detectable with `strings`/YARA |
| Network endpoints (`discord.com`, `gofile.io`, `ipwhois.app`, `ipinfo.io`, …) | Static IOC |
| No full-binary obfuscation/packing | Direct static analysis |
| Chromelevator resource XOR-obfuscated (`chromelevator_x64.dat`, key `0xA7`) | Breaks the raw third-party signature in the resource; trivially reversible in memory |
| `VERSIONINFO` masquerades as Microsoft Edge Update; output named `MicrosoftEdgeUpdate.exe` | Suspicious to users who inspect signatures/authenticode (binary is unsigned) |
| Chromelevator executed from a random hidden `%TEMP%\cl_<hex>.exe` | Random path, still a dropped temp binary; file deleted after use |
| Browser-like User-Agent, no `Stealer/2.0` strings | Removes an obvious network fingerprint |
| No `cmd.exe`/PowerShell wrapper for copies; direct `systeminfo`/`netstat`/`arp`/`netsh` spawns | Fewer command-line/AMSI signals, but process creation telemetry remains |
| No Desktop log; staging and ZIP deleted on clean exit | Leaves much less on-disk residue; crash can leave `%TEMP%\sd_*` |
| Random temp names, hidden attributes, single-instance mutex | Less predictable than `cl_temp.exe` / `sd_<tick>` / fixed mutex; mutex name is still fixed |
| Persistence: Startup, HKCU/HKLM `Run`, `System32\<rand>.exe`, hourly task `MicrosoftEdgeUpdateTaskMachine<rand>`, `RtlSetProcessIsCritical`, `DisableTaskMgr` | Classic persistence IOCs; randomized names help only against static signatures |
| `-s -static` | Obscures symbols, does not protect strings |
| GoFile + Discord HTTPS to well-known hosts | Network egress is visible to proxied/EDR environments |

## 3. Code weaknesses and limits

1. **GoFile v1** — `/servers` + `/uploadFile` without a token; the current API may require
   authentication (`error-token`, `error-notPremium`, `error-rateLimit`). Retries and the
   8 MB Discord attachment fallback cover some failures only.
2. **JSON parsing** — replaced with a real recursive parser (`json.hpp`); it handles
   nested objects/arrays, JSON-lines, `\uXXXX` and surrogate pairs, and preserves spaces.
   It is still a best-effort parser for unknown Chromelevator schemas; unexpected field
   names are not auto-discovered.
3. **Webcam is best-effort** — Video for Windows capture via `avicap32.dll`; on machines
   without a camera/driver it silently sets `has_webcam = false`.
4. **Discord attachment fallback capped at 8 MB** — larger ZIPs are only summarized.
5. **`collect_roblox()`** — validates `.ROBLOSECURITY` via the authenticated endpoint; if
   Roblox changes its API or the cookie is stale, the file records the failure.
6. **Firefox passwords are not decrypted** — raw profile files (`logins.json`, `key4.db`,
   `cookies.sqlite`, …) are captured for offline decryption.
7. **ZIP without ZIP64** — files > 256 MB are skipped, > 65 535 entries or > 4 GB offsets
   abort the archive; no archive encryption.
8. **Staging cleanup on normal exit only** — a crash or TerminateProcess leaves
   `%TEMP%\sd_*` behind.
9. **Session endpoints are third-party** — Instagram/TikTok/Twitter/Twitch/Riot change
   without notice; validation is best-effort and failures are silent (no output file).
10. **`json_extract` replaced** — old substring extraction is gone; `pick()` still uses a
    depth-first fallback that could match a same-named field in a nested object on
    ambiguous schemas.
11. **System proxy** — WinHTTP uses `WINHTTP_ACCESS_TYPE_DEFAULT_PROXY`; authenticated or
    inspecting proxies may block uploads/sessions.
12. **Fixed timeouts** — 12 s HTTP default, 60 s GoFile upload, 15–25 s for system/AV/Wi-Fi
    helpers, 120 s Chromelevator.
13. **Not all strings are encrypted** — brand, hosts, webhook, mutex name and API paths
    remain plaintext.
14. **Binary is unsigned** — with masqueraded metadata it may draw attention from
    signature-aware tooling.
15. **`PERSIST_CRITICAL`** — causes a BSOD when the process is killed; use deliberately.
16. **`PERSIST_BLOCK_TASKMGR`** — writes `DisableTaskMgr`; loud and restored only on normal
    exit.
17. **Persistence runs before collection** — a crash after persistence leaves the machine
    modified even though nothing was exfiltrated.

## 4. Operational best practices

- Always test in an isolated VM with a snapshot.
- Do not run on a personal work machine.
- Monitor `%TEMP%`, `Run`, `System32`, scheduled tasks and service state after testing.
- Use a dedicated webhook and a private channel.
- Rotate credentials after every test campaign.
- Verify the Chromelevator version against the target browsers.
- Expect the environment gate to abort on VMs/analysis hosts; test with a clean snapshot
  or disable the gate for controlled collection tests.

## 5. Legal notice

Use **exclusively for educational, research and authorized environments**. Use against
third-party systems without consent is illegal. The authors take no responsibility for
misuse.

## 6. Checklist before publishing/using

- [ ] Webhook rotated
- [ ] `config.hpp` reviewed
- [ ] Chromelevator (`chromelevator_x64.exe` → `chromelevator_x64.dat`) updated
- [ ] Tested in a clean VM
- [ ] Logs and staging cleaned
- [ ] Persistence chosen deliberately
- [ ] Target authorized

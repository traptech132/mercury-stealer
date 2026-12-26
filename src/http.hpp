#pragma once
// Shared WinHTTP client: browser-like UA, bounded reads, timeouts, no exceptions.
#include <windows.h>
#include <winhttp.h>
#include <string>
#include "common.hpp"

struct HttpResponse {
    DWORD status = 0;
    std::string body;
    bool ok = false;
};

inline const wchar_t* http_user_agent() {
    return L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
           L"(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36 Edg/131.0.0.0";
}

inline std::string http_status_text(DWORD status) {
    if (status == 0) return "no-response";
    return std::to_string((unsigned long)status);
}

inline HttpResponse http_request(const wchar_t* method,
                                 const std::wstring& host,
                                 const std::wstring& path,
                                 const std::wstring& extra_headers,
                                 const std::string& body,
                                 bool https,
                                 int timeout_ms = 12000,
                                 size_t max_body = 8 * 1024 * 1024) {
    HttpResponse result;
    HINTERNET session = WinHttpOpen(http_user_agent(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return result;

    int resolve_ms = timeout_ms;
    int connect_ms = timeout_ms;
    int send_ms = timeout_ms;
    int receive_ms = timeout_ms;
    WinHttpSetTimeouts(session, resolve_ms, connect_ms, send_ms, receive_ms);

    INTERNET_PORT port = https ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;
    HINTERNET connect = WinHttpConnect(session, host.c_str(), port, 0);
    if (!connect) {
        WinHttpCloseHandle(session);
        return result;
    }

    DWORD flags = WINHTTP_FLAG_REFRESH | (https ? WINHTTP_FLAG_SECURE : 0);
    HINTERNET request = WinHttpOpenRequest(connect, method, path.c_str(), NULL,
                                           WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!request) {
        WinHttpCloseHandle(connect);
        WinHttpCloseHandle(session);
        return result;
    }

    std::wstring headers = extra_headers;
    if (!headers.empty() && headers.compare(headers.size() >= 2 ? headers.size() - 2 : 0,
                                            std::wstring::npos, L"\r\n") != 0) {
        headers += L"\r\n";
    }

    BOOL sent = WinHttpSendRequest(
        request,
        headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(),
        headers.empty() ? 0 : (DWORD)-1,
        body.empty() ? NULL : (LPVOID)body.data(),
        (DWORD)body.size(),
        (DWORD)body.size(),
        0);
    if (!sent) {
        WinHttpCloseHandle(request);
        WinHttpCloseHandle(connect);
        WinHttpCloseHandle(session);
        return result;
    }

    if (!WinHttpReceiveResponse(request, NULL)) {
        WinHttpCloseHandle(request);
        WinHttpCloseHandle(connect);
        WinHttpCloseHandle(session);
        return result;
    }

    DWORD status = 0;
    DWORD status_size = sizeof(status);
    if (WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
                            WINHTTP_NO_HEADER_INDEX)) {
        result.status = status;
    }

    char buffer[8192];
    for (;;) {
        DWORD read = 0;
        if (!WinHttpReadData(request, buffer, sizeof(buffer), &read)) break;
        if (read == 0) break;
        if (result.body.size() + read > max_body) {
            result.body.append(buffer, max_body - result.body.size());
            break;
        }
        result.body.append(buffer, read);
    }

    result.ok = result.status >= 200 && result.status < 400;
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return result;
}

inline std::string http_get_body(const std::wstring& host, const std::wstring& path,
                                 const std::wstring& headers, bool https,
                                 int timeout_ms = 12000) {
    HttpResponse r = http_request(L"GET", host, path, headers, std::string(), https,
                                  timeout_ms);
    return r.ok ? r.body : std::string();
}

inline std::string http_post_body(const std::wstring& host, const std::wstring& path,
                                  const std::wstring& headers, const std::string& body,
                                  bool https, int timeout_ms = 20000,
                                  size_t max_body = 8 * 1024 * 1024) {
    HttpResponse r = http_request(L"POST", host, path, headers, body, https, timeout_ms,
                                  max_body);
    return r.ok ? r.body : std::string();
}

// Copyright (C) 2026-present, Celestia Development Team
// SPDX-License-Identifier: GPL-2.0-or-later

#include "ScriptHttpRequest.h"
#include "script_http_test_api.h"

#include <celscript/common/httpdownload.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <thread>

using namespace celestia::scripts;
using namespace std::chrono_literals;
using winrt::CelestiaComponent::implementation::CreateScriptHttpRequestHandler;

namespace
{
std::string_view mode;
HttpRequestHandler startRequest;
std::atomic_uint poolLimits{}, legacyOptions{}, isolatedHops{}, highAutologonHops{}, waiting{}, drained{};
std::atomic_bool releaseClose{}, releaseSession{}, sessionDrained{};

void check(bool ok, const char* message)
{
    if (!ok)
        throw std::runtime_error(message);
}

HttpResponse fetch(const HttpRequestOptions& options)
{
    auto request = startRequest(options);
    check(request != nullptr, "could not start request");
    auto deadline = std::chrono::steady_clock::now() + 5s;
    do
    {
        if (auto result = request->takeResponse())
        {
            check(!request->takeResponse(), "response delivered twice");
            if (!result->error.empty())
                std::fprintf(stderr, "%s: %s\n", options.url.c_str(), result->error.c_str());
            return std::move(*result);
        }
        std::this_thread::sleep_for(2ms);
    } while (std::chrono::steady_clock::now() < deadline);
    throw std::runtime_error("request stalled");
}

void testDownloads(const std::string& base)
{
    namespace fs = std::filesystem;
    const auto dir = fs::absolute("script-http-" + std::to_string(GetCurrentProcessId()));
    check(fs::create_directory(dir), "could not create isolated download directory");
    struct Cleanup
    {
        fs::path dir;
        ~Cleanup() { std::error_code ec; fs::remove_all(dir, ec); }
    } cleanup{ dir };
    const auto destination = dir / u8"result-\u2605";
    const auto utf8 = destination.u8string();
    HttpRequestOptions options;
    options.saveTo.assign(utf8.begin(), utf8.end());
    options.url = base + "/download-redirect";
    auto response = fetch(options);
    constexpr std::size_t length = 1024 * 1024 + 2;
    check(response.status == 200 && response.body.empty() && response.error.empty() && response.download
          && response.download->size() == length && !fs::exists(destination), "large download was not staged");
    check(response.download->commit(), "could not publish finished download");
    {
        std::ifstream in(destination, std::ios::binary);
        std::string data{ std::istreambuf_iterator<char>(in), {} };
        check(data.size() == length, "incorrect saved length");
        for (std::size_t i = 0; i < data.size(); ++i)
            check(data[i] == (i % 2 == 0 ? '\0' : 'x'), "incorrect saved content");
    }
    fs::remove(destination);

    options.url = base + "/download-error";
    auto httpError = fetch(options);
    check(httpError.status == 404 && httpError.error.empty() && httpError.body.empty() && !httpError.download
          && fs::is_empty(dir), "HTTP error body was retained");
    options.url = base + "/reset-empty";
    auto empty = fetch(options);
    check(empty.status == 205 && empty.error.empty() && empty.download && empty.download->size() == 0
          && empty.download->commit() && fs::file_size(destination) == 0, "valid empty download was not staged");
    fs::remove(destination);

    for (auto path : { "/truncated", "/reset-nonzero", "/unknown-coding" })
    {
        options.url = base + path;
        auto failure = fetch(options);
        check(failure.status == 0 && !failure.error.empty() && failure.body.empty() && !failure.download
              && fs::is_empty(dir), "invalid response left a staged download");
    }
    options.url = base + "/download-oversize";
    auto overLimit = fetch(options);
    check(overLimit.error == "HTTP response body exceeds size limit" && !overLimit.download && fs::is_empty(dir),
          "oversize declared download was not rejected at headers");

    options.url = base + "/slow";
    auto request = startRequest(options);
    check(request != nullptr, "could not start cancellable download");
    auto deadline = std::chrono::steady_clock::now() + 2s;
    while (fs::is_empty(dir) && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(2ms);
    check(!fs::is_empty(dir) && !fs::exists(destination), "slow download was not staged");
    request->cancel();
    check(!request->takeResponse(), "cancelled download was delivered");
    deadline = std::chrono::steady_clock::now() + 2s;
    while (!fs::is_empty(dir) && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(2ms);
    check(fs::is_empty(dir), "cancelled download was not discarded");
}

void testFaults(const std::string& base)
{
    HttpRequestOptions options;
    if (mode == "handles")
    {
        options.url = base + "/fixed";
        DWORD baseline{};
        for (int batch = 0; batch < 2; ++batch)
        {
            for (int i = 0; i < 64; ++i)
                check(fetch(options).body == "12345678", "handle stress request failed");
            auto until = std::chrono::steady_clock::now() + 5s;
            while (drained < 64u * (batch + 1) && std::chrono::steady_clock::now() < until)
                std::this_thread::sleep_for(2ms);
            check(drained == 64u * (batch + 1), "completed requests did not drain");
            DWORD count{};
            check(GetProcessHandleCount(GetCurrentProcess(), &count), "could not measure handles");
            if (batch == 0) baseline = count;
            else check(count <= baseline + 16, "process handles accumulated across successful requests");
        }
    }
    else if (mode == "serial-redirect")
    {
        options.url = base + "/redirect";
        options.timeout = 3s;
        auto response = fetch(options);
        check(response.status == 200 && response.error.empty() && response.body == "done",
              "redirect held the serial server in its first response");
    }
    else if (mode == "legacy" || mode == "drain")
    {
        options.url = base + "/redirect";
        options.method = "PATCH";
        options.headers = { { "X-Script", "yes" } };
        options.body = "redirected";
        auto result = fetch(options);
        check(result.status == 418 && result.body == options.body && result.error.empty(),
              "isolated redirect did not complete");
        if (mode == "legacy")
        {
            check(poolLimits == 3 && legacyOptions == 1 && isolatedHops == 2 && highAutologonHops == 2,
                  "fallback did not isolate the session and both requests");
            return;
        }

        options = {};
        options.url = base + "/slow";
        options.timeout = 250ms;
        check(fetch(options).error == "HTTP request timed out", "timeout hidden by native cleanup");
        auto until = std::chrono::steady_clock::now() + 2s;
        while (waiting < 2 && std::chrono::steady_clock::now() < until)
            std::this_thread::sleep_for(2ms);
        check(waiting == 2 && drained == 0, "did not hold both workers in native cleanup");
        startRequest = {}; // Workers still own the shared session until both are done.
        releaseClose.store(true);
        releaseClose.notify_all();
        until = std::chrono::steady_clock::now() + 5s;
        // Two redirected request handles, one stalled request, and one shared session.
        while (waiting < 4 && std::chrono::steady_clock::now() < until)
            std::this_thread::sleep_for(2ms);
        check(waiting == 4 && drained == 3, "workers did not reach final session shutdown");

        startRequest = CreateScriptHttpRequestHandler();
        options.url = base + "/fixed";
        options.timeout = 5s;
        std::vector<std::unique_ptr<HttpRequest>> requests;
        for (int i = 0; i < 32; ++i)
        {
            auto request = startRequest(options);
            if (!request) break;
            requests.push_back(std::move(request));
        }
        releaseSession.store(true);
        releaseSession.notify_all();
        check(!requests.empty() && requests.size() < 32, "worker in session shutdown was not counted");
        until = std::chrono::steady_clock::now() + 5s;
        while (!sessionDrained && std::chrono::steady_clock::now() < until)
            std::this_thread::sleep_for(2ms);
        check(sessionDrained, "final session shutdown stalled");
    }
    else
    {
        options.url = base + "/forbidden";
        auto failure = fetch(options);
        bool invalid = mode == "legacy-failure";
        check(failure.status == 0 && failure.error == (invalid ? "Could not configure HTTP transport"
                                                               : "Could not isolate HTTP connections")
              && legacyOptions == (invalid ? 1u : 0u), "unexpected fail-open or fallback");
    }
}

void run(const std::string& base)
{
    testDownloads(base);
    HttpRequestOptions options;
    options.url = base + "/";
    options.method = "CONNECT";
    check(fetch(options).error == "HTTP tunnels are not supported", "CONNECT was not rejected");
    options = {};
    options.url = base + "/redirect";
    options.method = "PATCH";
    options.body = std::string("a\0b", 3);
    options.headers = { { "X-Script", "yes" } };
    auto response = fetch(options);
    check(response.status == 418 && response.error.empty() && response.body == options.body,
          "binary PATCH, status or redirect changed");
    check(std::count(response.headers.begin(), response.headers.end(),
                     std::pair<std::string, std::string>("X-Duplicate", "yes")) == 2, "lost duplicate fields");

    options = {};
    for (auto path : { "?q=a@b%2Fc#ignore", "/query-redirect" })
    {
        options.url = base + path;
        auto query = fetch(options);
        check(query.status == 200 && query.body == "/?q=a@b%2Fc", "pathless query or fragment changed");
    }

    for (auto url : { std::string("http://127.0.0.1:0/"), std::string("http://[::1]:000?q=1"),
                      base + "/zero-port" })
    {
        options.url = url;
        check(fetch(options).error == "Invalid HTTP port", "explicit zero port reached the transport");
    }

    options.url = base + "/pad/";
    options.url.resize(2048, 'a');
    check(fetch(options).body == options.url.substr(base.size()), "exact-limit URL changed");
    options.url.push_back('a');
    check(fetch(options).error == "Invalid or oversized HTTP URL", "oversized initial URL accepted");
    options.url = base + "/long-location";
    check(fetch(options).error == "Invalid or oversized HTTP URL", "oversized Location reached URL resolver");
    options.url = base + "/long-combined";
    check(fetch(options).error == "Invalid or oversized HTTP redirect", "oversized combined URL accepted");

    for (auto path : { "/cross", "/userinfo", "/loop", "/many", "/wide" })
    {
        options.url = base + path;
        auto denied = fetch(options);
        check(denied.status == 0 && !denied.error.empty(), "unsafe redirect/oversized headers accepted");
    }

    options.url = "http://user@" + base.substr(7) + "/forbidden";
    check(!fetch(options).error.empty(), "accepted initial userinfo");
    options.url = base + "/compressed";
    options.maxResponseBytes = 7;
    auto tooBig = fetch(options);
    check(tooBig.body.empty() && !tooBig.error.empty() && tooBig.error.size() <= 7,
          "decompressed body or error exceeded budget");
    options.maxResponseBytes = 8;
    check(fetch(options).body == "12345678", "exact size response rejected");
    for (auto path : { "/fixed", "/chunked" })
    {
        options.url = base + path;
        auto decoded = fetch(options);
        check(decoded.status == 200 && decoded.error.empty() && decoded.body == "12345678",
              "valid decoded or framed body rejected");
    }

    options = {};
    for (auto path : { "/deflate", "/unknown-coding", "/stacked-coding", "/duplicate-coding" })
    {
        options.url = base + path;
        auto encoded = fetch(options);
        check(encoded.status == 0 && encoded.body.empty() && encoded.error == "Unsupported HTTP response content encoding",
              "remaining encoded body accepted");
    }
    options.url = base + "/truncated";
    auto truncated = fetch(options);
    check(truncated.status == 0 && truncated.body.empty() && !truncated.error.empty(),
          "premature EOF yielded a partial fixed-length body");

    options.maxResponseBytes = 1;
    options.url = base + "/not-modified";
    auto notModified = fetch(options);
    check(notModified.status == 304 && notModified.body.empty() && notModified.error.empty(), "304 metadata rejected");
    options.method = "HEAD";
    options.url = base + "/metadata";
    auto head = fetch(options);
    check(head.status == 200 && head.body.empty() && head.error.empty(), "HEAD metadata rejected");

    options = {};
    options.url = base + "/forbidden";
    options.headers = { { "tE", "gzip, trailers" } };
    check(fetch(options).error == "Unsupported HTTP request header", "caller negotiated transfer codings");
    options.headers.clear();
    for (auto path : { "/transfer-list", "/transfer-fields", "/reset-payload", "/reset-chunked-empty", "/reset-nonzero" })
    {
        options.url = base + path;
        auto invalid = fetch(options);
        check(invalid.status == 0 && invalid.body.empty() && !invalid.error.empty(),
              "compound transfer coding or forbidden 205 payload accepted");
    }
    options.url = base + "/reset-empty";
    auto reset = fetch(options);
    check(reset.status == 205 && reset.error.empty() && reset.body.empty(), "valid framed 205 rejected");

    options = {};
    options.url = base + "/slow";
    options.timeout = 5s;
    check(fetch(options).body == "x", "slow fixture did not complete with a sufficient deadline");
    options.timeout = 250ms;
    auto before = std::chrono::steady_clock::now();
    auto timeout = fetch(options);
    check(timeout.status == 0 && timeout.error == "HTTP request timed out"
          && std::chrono::steady_clock::now() - before < 2s, "deadline did not interrupt the slow response");
    options.timeout = 5s;
    auto request = startRequest(options);
    check(request != nullptr, "could not start cancellable request");
    std::this_thread::sleep_for(100ms);
    auto start = std::chrono::steady_clock::now();
    request->cancel();
    request->cancel();
    check(!request->takeResponse(), "cancelled response delivered");
    request.reset();
    check(std::chrono::steady_clock::now() - start < 1s, "destruction waited for the server");
}
}

BOOL script_http_api::setOption(HINTERNET handle, DWORD key, void* data, DWORD size)
{
    if (key == WINHTTP_OPTION_DISABLE_GLOBAL_POOLING && (mode == "legacy" || mode == "legacy-failure" || mode == "denied"))
    {
        SetLastError(mode == "denied" ? ERROR_ACCESS_DENIED : ERROR_WINHTTP_INVALID_OPTION);
        return FALSE;
    }
    if (data && size == sizeof(DWORD))
    {
        DWORD value = *static_cast<DWORD*>(data);
        if (value > 0 && value < INFINITE)
        {
            if (key == WINHTTP_OPTION_MAX_CONNS_PER_SERVER) poolLimits.fetch_or(1);
            if (key == WINHTTP_OPTION_MAX_CONNS_PER_1_0_SERVER) poolLimits.fetch_or(2);
        }
        if (key == WINHTTP_OPTION_ENABLE_HTTP_PROTOCOL && value == 0)
        {
            ++legacyOptions;
            if (mode == "legacy-failure")
            {
                SetLastError(ERROR_ACCESS_DENIED);
                return FALSE;
            }
        }
        constexpr DWORD required = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_KEEP_ALIVE;
        if (key == WINHTTP_OPTION_DISABLE_FEATURE && (value & required) == required) ++isolatedHops;
        if (key == WINHTTP_OPTION_AUTOLOGON_POLICY && value == WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH) ++highAutologonHops;
    }
    return WinHttpSetOption(handle, key, data, size);
}

void script_http_api::waitForClose(HANDLE event) noexcept
{
    auto index = mode == "drain" ? ++waiting : 0u;
    if (index)
    {
        releaseClose.wait(false);
        if (index >= 4)
            releaseSession.wait(false);
    }
    WaitForSingleObject(event, INFINITE);
    ++drained;
    if (index == 4)
        sessionDrained = true;
}

int main(int argc, char** argv)
{
    try
    {
        check(argc == 2 || argc == 3, "expected fixture URL and optional fault mode");
        startRequest = CreateScriptHttpRequestHandler();
        if (argc == 2)
            run(argv[1]);
        else
        {
            mode = argv[2];
            testFaults(argv[1]);
        }
    }
    catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
    return 0;
}

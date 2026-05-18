#include "network_speed_test/http_speed_test.h"

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace network_speed_test {
namespace {

constexpr wchar_t kUserAgent[] = L"NetworkSpeedTest/1.0";
constexpr wchar_t kHost[] = L"speed.cloudflare.com";
constexpr std::size_t kBufferSize = 64 * 1024;

struct InternetHandle {
    HINTERNET value = nullptr;

    explicit InternetHandle(HINTERNET handle = nullptr) : value(handle) {}
    ~InternetHandle()
    {
        if (value) {
            WinHttpCloseHandle(value);
        }
    }

    InternetHandle(const InternetHandle&) = delete;
    InternetHandle& operator=(const InternetHandle&) = delete;

    InternetHandle(InternetHandle&& other) noexcept : value(other.value)
    {
        other.value = nullptr;
    }

    InternetHandle& operator=(InternetHandle&& other) noexcept
    {
        if (this != &other) {
            if (value) {
                WinHttpCloseHandle(value);
            }
            value = other.value;
            other.value = nullptr;
        }

        return *this;
    }
};

std::string lastWindowsError(const std::string& prefix)
{
    const DWORD errorCode = GetLastError();
    return prefix + " Windows error code: " + std::to_string(errorCode);
}

double calculateMbps(std::size_t bytes, double seconds)
{
    if (seconds <= 0.0) {
        return 0.0;
    }

    return (static_cast<double>(bytes) * 8.0) / (seconds * 1'000'000.0);
}

InternetHandle openSession()
{
    return InternetHandle(WinHttpOpen(
        kUserAgent,
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0));
}

InternetHandle openConnection(HINTERNET session)
{
    return InternetHandle(WinHttpConnect(session, kHost, INTERNET_DEFAULT_HTTPS_PORT, 0));
}

} // namespace

SpeedTestResult runDownloadTest(std::size_t bytesToDownload)
{
    SpeedTestResult result;
    const std::wstring path = L"/__down?bytes=" + std::to_wstring(bytesToDownload);

    InternetHandle session = openSession();
    if (!session.value) {
        result.error = lastWindowsError("Failed to open WinHTTP session.");
        return result;
    }

    InternetHandle connection = openConnection(session.value);
    if (!connection.value) {
        result.error = lastWindowsError("Failed to connect to speed test server.");
        return result;
    }

    InternetHandle request(WinHttpOpenRequest(
        connection.value,
        L"GET",
        path.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE));

    if (!request.value) {
        result.error = lastWindowsError("Failed to create download request.");
        return result;
    }

    const auto start = std::chrono::steady_clock::now();

    if (!WinHttpSendRequest(request.value, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        result.error = lastWindowsError("Failed to send download request.");
        return result;
    }

    if (!WinHttpReceiveResponse(request.value, nullptr)) {
        result.error = lastWindowsError("Failed to receive download response.");
        return result;
    }

    std::vector<std::uint8_t> buffer(kBufferSize);
    DWORD bytesRead = 0;
    while (WinHttpReadData(request.value, buffer.data(), static_cast<DWORD>(buffer.size()), &bytesRead) && bytesRead > 0) {
        result.bytesTransferred += bytesRead;
    }

    const auto end = std::chrono::steady_clock::now();
    result.durationSeconds = std::chrono::duration<double>(end - start).count();
    result.megabitsPerSecond = calculateMbps(result.bytesTransferred, result.durationSeconds);
    result.success = result.bytesTransferred > 0;

    if (!result.success) {
        result.error = "Download completed without receiving data.";
    }

    return result;
}

SpeedTestResult runUploadTest(std::size_t bytesToUpload)
{
    SpeedTestResult result;
    if (bytesToUpload > static_cast<std::size_t>(std::numeric_limits<DWORD>::max())) {
        result.error = "Upload size is too large for a single WinHTTP request.";
        return result;
    }

    InternetHandle session = openSession();
    if (!session.value) {
        result.error = lastWindowsError("Failed to open WinHTTP session.");
        return result;
    }

    InternetHandle connection = openConnection(session.value);
    if (!connection.value) {
        result.error = lastWindowsError("Failed to connect to speed test server.");
        return result;
    }

    InternetHandle request(WinHttpOpenRequest(
        connection.value,
        L"POST",
        L"/__up",
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE));

    if (!request.value) {
        result.error = lastWindowsError("Failed to create upload request.");
        return result;
    }

    const wchar_t headers[] = L"Content-Type: application/octet-stream\r\n";
    if (!WinHttpSendRequest(
            request.value,
            headers,
            static_cast<DWORD>(-1L),
            WINHTTP_NO_REQUEST_DATA,
            0,
            static_cast<DWORD>(bytesToUpload),
            0)) {
        result.error = lastWindowsError("Failed to send upload request headers.");
        return result;
    }

    std::vector<std::uint8_t> buffer(kBufferSize, 0x41);
    std::size_t remaining = bytesToUpload;
    const auto start = std::chrono::steady_clock::now();

    while (remaining > 0) {
        const DWORD chunkSize = static_cast<DWORD>(std::min<std::size_t>(remaining, buffer.size()));
        DWORD bytesWritten = 0;

        if (!WinHttpWriteData(request.value, buffer.data(), chunkSize, &bytesWritten)) {
            result.error = lastWindowsError("Failed while uploading data.");
            return result;
        }

        if (bytesWritten == 0) {
            result.error = "Upload stopped before all data was sent.";
            return result;
        }

        result.bytesTransferred += bytesWritten;
        remaining -= bytesWritten;
    }

    if (!WinHttpReceiveResponse(request.value, nullptr)) {
        result.error = lastWindowsError("Failed to receive upload response.");
        return result;
    }

    const auto end = std::chrono::steady_clock::now();
    result.durationSeconds = std::chrono::duration<double>(end - start).count();
    result.megabitsPerSecond = calculateMbps(result.bytesTransferred, result.durationSeconds);
    result.success = result.bytesTransferred == bytesToUpload;

    return result;
}

} // namespace network_speed_test

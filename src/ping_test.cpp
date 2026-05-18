#include "network_speed_test/ping_test.h"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>

#include <algorithm>
#include <memory>
#include <numeric>
#include <string>
#include <vector>

namespace network_speed_test {
namespace {

struct WinsockSession {
    bool started = false;

    WinsockSession()
    {
        WSADATA data{};
        started = WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }

    ~WinsockSession()
    {
        if (started) {
            WSACleanup();
        }
    }
};

struct AddrInfoDeleter {
    void operator()(addrinfo* info) const
    {
        if (info) {
            freeaddrinfo(info);
        }
    }
};

bool resolveIpv4Address(const std::string& host, IPAddr& outAddress, std::string& error)
{
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* rawResult = nullptr;
    const int status = getaddrinfo(host.c_str(), nullptr, &hints, &rawResult);
    std::unique_ptr<addrinfo, AddrInfoDeleter> result(rawResult);

    if (status != 0 || !result) {
        error = "Could not resolve host: " + host;
        return false;
    }

    const auto* ipv4 = reinterpret_cast<sockaddr_in*>(result->ai_addr);
    outAddress = ipv4->sin_addr.S_un.S_addr;
    return true;
}

double average(const std::vector<unsigned long>& values)
{
    if (values.empty()) {
        return 0.0;
    }

    const double total = std::accumulate(values.begin(), values.end(), 0.0);
    return total / static_cast<double>(values.size());
}

double jitter(const std::vector<unsigned long>& values)
{
    if (values.size() < 2) {
        return 0.0;
    }

    double totalDelta = 0.0;
    for (std::size_t i = 1; i < values.size(); ++i) {
        const auto high = std::max(values[i], values[i - 1]);
        const auto low = std::min(values[i], values[i - 1]);
        totalDelta += static_cast<double>(high - low);
    }

    return totalDelta / static_cast<double>(values.size() - 1);
}

} // namespace

PingTestResult runPingTest(const std::string& host, std::size_t packetCount, unsigned long timeoutMs)
{
    PingTestResult result;
    result.packetsSent = packetCount;

    if (packetCount == 0) {
        result.error = "Packet count must be greater than zero.";
        return result;
    }

    WinsockSession winsock;
    if (!winsock.started) {
        result.error = "Failed to initialize Winsock.";
        return result;
    }

    IPAddr destination{};
    if (!resolveIpv4Address(host, destination, result.error)) {
        return result;
    }

    HANDLE icmp = IcmpCreateFile();
    if (icmp == INVALID_HANDLE_VALUE) {
        result.error = "Failed to create ICMP handle.";
        return result;
    }

    const char payload[] = "network-speed-test";
    const DWORD replySize = sizeof(ICMP_ECHO_REPLY) + sizeof(payload) + 8;
    std::vector<unsigned char> replyBuffer(replySize);

    for (std::size_t i = 0; i < packetCount; ++i) {
        const DWORD replies = IcmpSendEcho(
            icmp,
            destination,
            const_cast<char*>(payload),
            sizeof(payload),
            nullptr,
            replyBuffer.data(),
            static_cast<DWORD>(replyBuffer.size()),
            timeoutMs);

        if (replies > 0) {
            const auto* reply = reinterpret_cast<ICMP_ECHO_REPLY*>(replyBuffer.data());
            if (reply->Status == IP_SUCCESS) {
                result.samplesMs.push_back(reply->RoundTripTime);
            }
        }
    }

    IcmpCloseHandle(icmp);

    result.packetsReceived = result.samplesMs.size();
    result.packetLossPercent = (static_cast<double>(result.packetsSent - result.packetsReceived) /
                                static_cast<double>(result.packetsSent)) *
                               100.0;
    result.averageLatencyMs = average(result.samplesMs);
    result.jitterMs = jitter(result.samplesMs);
    result.success = result.packetsReceived > 0;

    if (!result.success) {
        result.error = "No ICMP replies received from " + host + ".";
    }

    return result;
}

} // namespace network_speed_test

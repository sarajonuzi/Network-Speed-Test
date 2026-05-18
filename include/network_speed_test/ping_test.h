#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace network_speed_test {

struct PingTestResult {
    bool success = false;
    std::string error;
    std::size_t packetsSent = 0;
    std::size_t packetsReceived = 0;
    double packetLossPercent = 0.0;
    double averageLatencyMs = 0.0;
    double jitterMs = 0.0;
    std::vector<unsigned long> samplesMs;
};

PingTestResult runPingTest(const std::string& host, std::size_t packetCount, unsigned long timeoutMs);

} // namespace network_speed_test

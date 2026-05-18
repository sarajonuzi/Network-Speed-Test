#pragma once

#include <cstddef>
#include <string>

namespace network_speed_test {

struct SpeedTestResult {
    bool success = false;
    std::string error;
    std::size_t bytesTransferred = 0;
    double durationSeconds = 0.0;
    double megabitsPerSecond = 0.0;
};

SpeedTestResult runDownloadTest(std::size_t bytesToDownload);
SpeedTestResult runUploadTest(std::size_t bytesToUpload);

} // namespace network_speed_test

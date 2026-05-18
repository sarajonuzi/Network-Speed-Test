#include "network_speed_test/http_speed_test.h"
#include "network_speed_test/ping_test.h"

#include <windows.h>

#include <iomanip>
#include <iostream>
#include <limits>
#include <string>

namespace {

constexpr std::size_t kDefaultDownloadBytes = 30 * 1024 * 1024;
constexpr std::size_t kDefaultUploadBytes = 10 * 1024 * 1024;
constexpr std::size_t kDefaultPingPackets = 5;
constexpr unsigned long kDefaultPingTimeoutMs = 1000;

namespace color {
constexpr const char* reset = "\x1b[0m";
constexpr const char* bold = "\x1b[1m";
constexpr const char* dim = "\x1b[2m";
constexpr const char* cyan = "\x1b[36m";
constexpr const char* green = "\x1b[32m";
constexpr const char* yellow = "\x1b[33m";
constexpr const char* red = "\x1b[31m";
constexpr const char* blue = "\x1b[34m";
} // namespace color

void enableTerminalColors()
{
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (output == INVALID_HANDLE_VALUE) {
        return;
    }

    DWORD mode = 0;
    if (!GetConsoleMode(output, &mode)) {
        return;
    }

    SetConsoleMode(output, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
}

void setWindowTitle()
{
    SetConsoleTitleW(L"Network Speed Test");
}

int readMenuChoice()
{
    int choice = 0;
    std::cout << color::bold << color::cyan << "\nSelect an option: " << color::reset;

    if (!(std::cin >> choice)) {
        std::cin.clear();
        std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
        return -1;
    }

    return choice;
}

std::size_t readSizeInMb(const std::string& prompt, std::size_t defaultMb)
{
    std::cout << prompt << " [" << defaultMb << " MB]: ";

    std::string input;
    std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
    std::getline(std::cin, input);

    if (input.empty()) {
        return defaultMb * 1024 * 1024;
    }

    try {
        const auto value = std::stoul(input);
        return value * 1024 * 1024;
    } catch (...) {
        std::cout << "Invalid size. Using " << defaultMb << " MB.\n";
        return defaultMb * 1024 * 1024;
    }
}

void waitForEnter()
{
    std::cout << "\n" << color::dim << "Press Enter to return to the menu..." << color::reset;
    std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
    std::cin.get();
}

void printSpeedResult(const std::string& title, const network_speed_test::SpeedTestResult& result)
{
    std::cout << "\n" << color::bold << color::blue << "== " << title << " ==\n" << color::reset;

    if (!result.success) {
        std::cout << color::red << "Error: " << result.error << color::reset << "\n";
        return;
    }

    std::cout << std::fixed << std::setprecision(2);
    std::cout << color::green << "Status: OK" << color::reset << "\n";
    std::cout << "Transferred : " << static_cast<double>(result.bytesTransferred) / (1024.0 * 1024.0) << " MB\n";
    std::cout << "Duration    : " << result.durationSeconds << " seconds\n";
    std::cout << "Speed       : " << color::bold << result.megabitsPerSecond << " Mbps" << color::reset << "\n";
}

void printPingResult(const network_speed_test::PingTestResult& result)
{
    std::cout << "\n" << color::bold << color::blue << "== PING / JITTER / PACKET LOSS ==\n" << color::reset;

    if (!result.success) {
        std::cout << color::red << "Error: " << result.error << color::reset << "\n";
    } else {
        std::cout << color::green << "Status: OK" << color::reset << "\n";
    }

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Packets sent    : " << result.packetsSent << "\n";
    std::cout << "Packets received: " << result.packetsReceived << "\n";
    std::cout << "Packet loss     : " << result.packetLossPercent << "%\n";
    std::cout << "Average latency : " << color::bold << result.averageLatencyMs << " ms" << color::reset << "\n";
    std::cout << "Jitter          : " << result.jitterMs << " ms\n";
}

void printMenu()
{
    std::cout << "\n";
    std::cout << color::bold << color::cyan << "========================================\n";
    std::cout << "        NETWORK SPEED TEST TOOL         \n";
    std::cout << "========================================\n" << color::reset;
    std::cout << color::dim << "Server: speed.cloudflare.com | Ping host: google.com\n" << color::reset;
    std::cout << "\n";
    std::cout << color::yellow << "  1" << color::reset << "  Download speed test\n";
    std::cout << color::yellow << "  2" << color::reset << "  Upload speed test\n";
    std::cout << color::yellow << "  3" << color::reset << "  Ping / jitter / packet loss\n";
    std::cout << color::yellow << "  4" << color::reset << "  Run all tests\n";
    std::cout << color::yellow << "  5" << color::reset << "  Exit\n";
}

void printUsage()
{
    std::cout << "Usage:\n";
    std::cout << "  network_speed_test                 Start interactive menu\n";
    std::cout << "  network_speed_test --download [mb] Run download test\n";
    std::cout << "  network_speed_test --upload [mb]   Run upload test\n";
    std::cout << "  network_speed_test --ping [host]   Run ping test\n";
    std::cout << "  network_speed_test --all           Run all tests with defaults\n";
}

std::size_t parseMbOrDefault(const char* value, std::size_t defaultMb)
{
    if (!value) {
        return defaultMb * 1024 * 1024;
    }

    try {
        return std::stoul(value) * 1024 * 1024;
    } catch (...) {
        return defaultMb * 1024 * 1024;
    }
}

int runCommandLineMode(int argc, char* argv[])
{
    const std::string command = argv[1];

    if (command == "--help" || command == "-h") {
        printUsage();
        return 0;
    }

    if (command == "--download") {
        const auto bytes = parseMbOrDefault(argc >= 3 ? argv[2] : nullptr, kDefaultDownloadBytes / (1024 * 1024));
        printSpeedResult("DOWNLOAD TEST", network_speed_test::runDownloadTest(bytes));
        return 0;
    }

    if (command == "--upload") {
        const auto bytes = parseMbOrDefault(argc >= 3 ? argv[2] : nullptr, kDefaultUploadBytes / (1024 * 1024));
        printSpeedResult("UPLOAD TEST", network_speed_test::runUploadTest(bytes));
        return 0;
    }

    if (command == "--ping") {
        const std::string host = argc >= 3 ? argv[2] : "google.com";
        printPingResult(network_speed_test::runPingTest(host, kDefaultPingPackets, kDefaultPingTimeoutMs));
        return 0;
    }

    if (command == "--all") {
        printSpeedResult("DOWNLOAD TEST", network_speed_test::runDownloadTest(kDefaultDownloadBytes));
        printSpeedResult("UPLOAD TEST", network_speed_test::runUploadTest(kDefaultUploadBytes));
        printPingResult(network_speed_test::runPingTest("google.com", kDefaultPingPackets, kDefaultPingTimeoutMs));
        return 0;
    }

    printUsage();
    return 1;
}

} // namespace

int main(int argc, char* argv[])
{
    enableTerminalColors();
    setWindowTitle();

    if (argc > 1) {
        return runCommandLineMode(argc, argv);
    }

    while (true) {
        printMenu();
        const int choice = readMenuChoice();

        switch (choice) {
        case 1: {
            const auto bytes = readSizeInMb("Download size", kDefaultDownloadBytes / (1024 * 1024));
            printSpeedResult("DOWNLOAD TEST", network_speed_test::runDownloadTest(bytes));
            waitForEnter();
            break;
        }
        case 2: {
            const auto bytes = readSizeInMb("Upload size", kDefaultUploadBytes / (1024 * 1024));
            printSpeedResult("UPLOAD TEST", network_speed_test::runUploadTest(bytes));
            waitForEnter();
            break;
        }
        case 3:
            printPingResult(network_speed_test::runPingTest("google.com", kDefaultPingPackets, kDefaultPingTimeoutMs));
            waitForEnter();
            break;
        case 4:
            printSpeedResult("DOWNLOAD TEST", network_speed_test::runDownloadTest(kDefaultDownloadBytes));
            printSpeedResult("UPLOAD TEST", network_speed_test::runUploadTest(kDefaultUploadBytes));
            printPingResult(network_speed_test::runPingTest("google.com", kDefaultPingPackets, kDefaultPingTimeoutMs));
            waitForEnter();
            break;
        case 5:
            std::cout << "Program terminated.\n";
            return 0;
        default:
            std::cout << "Invalid option.\n";
            break;
        }
    }
}

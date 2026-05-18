# Network Speed Test

A small Windows command-line utility for checking download speed, upload speed, latency, jitter, and packet loss.

## Features

- Download speed test over HTTPS with WinHTTP
- Upload speed test over HTTPS with WinHTTP
- Latency, jitter, and packet loss test with the Windows ICMP API
- Simple colored interactive terminal menu with command-line shortcuts
- CMake-based build

## Requirements

- Windows 10 or newer
- CMake 3.20+
- A C++17 compiler, such as MinGW-w64 or MSVC

## Build

```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
```

If you are using Visual Studio Build Tools, use the default CMake generator instead:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

## Run

With MinGW:

```powershell
.\build\network_speed_test.exe
```

With Visual Studio multi-config generators:

```powershell
.\build\Release\network_speed_test.exe
```

You can also run a specific test without opening the interactive menu:

```powershell
.\network_speed_test.exe --ping google.com
.\network_speed_test.exe --download 30
.\network_speed_test.exe --upload 10
.\network_speed_test.exe --all
```

If CMake is not installed, MinGW can build the project directly:

```powershell
g++ -std=c++17 -Wall -Wextra -pedantic src\main.cpp src\http_speed_test.cpp src\ping_test.cpp -Iinclude -o network_speed_test.exe -lwinhttp -liphlpapi -lws2_32
```

## Notes

Network measurements can vary depending on Wi-Fi quality, server load, VPN/proxy settings, antivirus inspection, and other traffic on the same connection. Run each test a few times for a better picture.

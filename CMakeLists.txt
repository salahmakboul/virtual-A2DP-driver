cmake_minimum_required(VERSION 3.20)
project(VirtualA2DP CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(VirtualA2DP
    src/main.cpp
    src/bluetooth/DeviceDiscovery.cpp
    src/bluetooth/L2capSocket.cpp
    src/avdtp/AvdtpSession.cpp
    src/codec/SbcEncoder.cpp
    src/audio/WasapiCapture.cpp
)

target_include_directories(VirtualA2DP PRIVATE src)

target_link_libraries(VirtualA2DP PRIVATE
    Ws2_32
    Bthprops
    ole32
    avrt
)

target_compile_definitions(VirtualA2DP PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00   # Windows 10+
)

# ── Optional: uncomment after installing vcpkg + ffmpeg ──────────────────
# find_package(FFMPEG REQUIRED)
# target_link_libraries(VirtualA2DP PRIVATE avcodec avutil)

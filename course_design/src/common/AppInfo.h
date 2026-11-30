#pragma once

#include <QString>

namespace SmartHome {

inline constexpr const char* kAppVersion = "1.0.0";
inline constexpr quint16 kDefaultTcpPort = 9000;
inline constexpr int kHeartbeatIntervalMs = 5000;
inline constexpr int kOfflineTimeoutMs = 15000;
inline constexpr int kCommandTimeoutMs = 3000;

} // namespace SmartHome

#pragma once

#include "../SecretBuffer.hpp"
#include <cstddef>

namespace net
{
    constexpr std::size_t kMaxSsidLength = 32;
    constexpr std::size_t kMinPasswordLength = 8;
    constexpr std::size_t kMaxPasswordLength = 64;

    struct WifiCredentials
    {
        SecretBuffer<kMaxSsidLength> ssid;
        SecretBuffer<kMaxPasswordLength> password; // Empty for open networks

        void MoveFrom(WifiCredentials & other)
        {
            ssid.MoveFrom(other.ssid);
            password.MoveFrom(other.password);
        }

        void Wipe()
        {
            ssid.Wipe();
            password.Wipe();
        }
    };
} // namespace net

#pragma once

#include <cstdint>
#include <optional>

namespace net
{
    struct TimeOfDay
    {
        uint32_t hours = 0;
        uint32_t minutes = 0;
        uint32_t seconds = 0;
    };

    // Reads the current time in CONFIG_OPENTEMPO_TIMEZONE from timeapi.io over HTTPS. Blocks.
    std::optional<TimeOfDay> FetchTime();
} // namespace net

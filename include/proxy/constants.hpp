#pragma once

#include <cstddef>

namespace proxy
{
    namespace{
    inline constexpr std::size_t DEFAULT_BUFFER_SIZE = 8192; // 8 KiB
    inline constexpr std::size_t MAX_HEADER_SIZE     = 16384; // 16 KiB
    }
}
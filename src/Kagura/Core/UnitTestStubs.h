#pragma once

#ifdef KAGURA_UNIT_TEST

#include <cstdint>

namespace RE
{
    using FormID = std::uint32_t;

    class Actor
    {
    public:
        [[nodiscard]] FormID GetFormID() const { return 0; }
    };
}

namespace logger
{
    template <class... Args>
    void warn(Args&&...)
    {}
}

#endif
#pragma once
#include <cstdint>

// CRTP base for typed 32-bit masks. Implementations derive from BitMask<Self>,
// inherit the constructors (`using BitMask::BitMask;`) and declare their named bits
// as static constants, e.g. `Self::stop | Self::pause`.
template <typename Derived>
struct BitMask {
    uint32_t bits = 0;

    //-------------------------------------------Constructors 
    constexpr BitMask() noexcept = default;
    constexpr explicit BitMask(uint32_t raw) noexcept : bits(raw) {}

    //---------------------------------------------------------------------------------Methods 
    [[nodiscard]] friend constexpr Derived operator|(Derived lhs, Derived rhs) noexcept {
        return Derived{lhs.bits | rhs.bits};
    }

    [[nodiscard]] friend constexpr Derived operator&(Derived lhs, Derived rhs) noexcept {
        return Derived{lhs.bits & rhs.bits};
    }

    [[nodiscard]] friend constexpr Derived operator^(Derived lhs, Derived rhs) noexcept {
        return Derived{lhs.bits ^ rhs.bits};
    }

    [[nodiscard]] friend constexpr Derived operator~(Derived val) noexcept {
        return Derived{~val.bits};
    }

    constexpr Derived& operator|=(Derived rhs) noexcept {
        bits |= rhs.bits;
        return static_cast<Derived&>(*this);
    }

    constexpr Derived& operator&=(Derived rhs) noexcept {
        bits &= rhs.bits;
        return static_cast<Derived&>(*this);
    }

    constexpr explicit operator bool() const noexcept { return bits != 0; }
    constexpr explicit operator uint32_t() const noexcept { return bits; }

    friend constexpr bool operator==(Derived lhs, Derived rhs) noexcept {
        return lhs.bits == rhs.bits;
    }
    friend constexpr bool operator!=(Derived lhs, Derived rhs) noexcept {
        return lhs.bits != rhs.bits;
    }
};

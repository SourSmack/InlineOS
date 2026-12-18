#pragma once
#include <cstdint>

/**
 * CRTP base for typed 32-bit masks. Two masks of different types can't be mixed, so a bit meant
 * for one direction or module can't be sent to another by mistake.
 *
 * A mask derives from BitMaskOperations< Self >, inherits the constructors and declares its named
 * bits as static constants.
 *
 * @param Derived The mask type itself.
 *
 * Example usage:
 * @code{c}
 * struct MyEvent : BitMaskOperations< MyEvent > {
 *     using BitMaskOperations::BitMaskOperations ;
 *     static const MyEvent ready , failed ;
 * };
 * inline constexpr MyEvent MyEvent::ready  { 1u << 0 } ;
 * inline constexpr MyEvent MyEvent::failed { 1u << 1 } ;
 *
 * MyEvent both = MyEvent::ready | MyEvent::failed ;
 * @endcode
 */
template <typename Derived>
struct BitMaskOperations {
    uint32_t bits = 0;

    /*-----------------------------------------------------------*/

    /* Constructors */
    constexpr BitMaskOperations() noexcept = default;
    constexpr explicit BitMaskOperations(uint32_t raw) noexcept : bits(raw) {}

    /*-----------------------------------------------------------*/

    /* Methods */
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

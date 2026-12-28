#pragma once
/* Time conversion of the esp/freertos implementation. */
#include <cstdint>
#include "freertos/FreeRTOS.h"

/**
 * Converts milliseconds to ticks, rounding down. Unlike the default pdMS_TO_TICKS() it doesn't
 * overflow for long times ( from about 72 minutes with a 1000 Hz tick ).
 *
 * @param ms Time in milliseconds.
 *
 * @return Time in ticks.
 */
constexpr TickType_t msToTicks( const uint32_t ms ) {
    if constexpr ( 1000u % configTICK_RATE_HZ == 0u ) {
        return ms / ( 1000u / configTICK_RATE_HZ ) ;   /* no 64-bit division for the usual tick rates */
    } else {
        const uint64_t ticks = static_cast< uint64_t >( ms ) * configTICK_RATE_HZ / 1000u ;
        return ticks < portMAX_DELAY ? static_cast< TickType_t >( ticks ) : portMAX_DELAY - 1 ;
    }
}

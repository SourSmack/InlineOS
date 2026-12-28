#pragma once
/* esp / FreeRTOS implementation of EventGroup. */
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "Mutex.hpp"
#include "Ticks.hpp"

#define EVENT_GROUP_TEMPLATE template< class GroupType , class Buffer_t , class Mutex_t >
#define EVENT_GROUP EventGroup< GroupType , Buffer_t , Mutex_t >

/* portMAX_DELAY is 64-bit on the Linux port; the API takes 32-bit ms, waitBits maps it back. */
EVENT_GROUP_TEMPLATE
uint32_t EVENT_GROUP::MAX_DELAY = static_cast<uint32_t>(portMAX_DELAY);

EVENT_GROUP_TEMPLATE
EVENT_GROUP::EventGroup()
    : eventGroup_t( xEventGroupCreateStatic( &buffer ) ) {}

EVENT_GROUP_TEMPLATE
EVENT_GROUP::~EventGroup() {
    vEventGroupDelete(eventGroup_t);
}

EVENT_GROUP_TEMPLATE
GroupType &EVENT_GROUP::handle() {
    return eventGroup_t;
}

EVENT_GROUP_TEMPLATE
bool EVENT_GROUP::waitBits(uint32_t message, uint32_t delay) {
    /* Not under `lock`: waiting while holding it would block setBits() from other tasks (deadlock).
     * xEventGroupWaitBits is atomic on its own. */
    const TickType_t ticks = (delay == MAX_DELAY) ? portMAX_DELAY : msToTicks(delay);
    auto res = xEventGroupWaitBits(eventGroup_t, message, pdTRUE, pdTRUE, ticks);
    return (message & res) == message;
}

EVENT_GROUP_TEMPLATE
bool EVENT_GROUP::setBits(uint32_t message) {
    lock.lock();
    /* xEventGroupSetBits can't fail; its return value may already have the bits
     * cleared by a woken waiter, so checking it would report false negatives. */
    xEventGroupSetBits(eventGroup_t, message);
    lock.unlock();
    return true;
}

EVENT_GROUP_TEMPLATE
uint32_t EVENT_GROUP::clearBits(uint32_t message) {
    lock.lock();
    const uint32_t before = xEventGroupClearBits(eventGroup_t, message);
    lock.unlock();
    return before;
}

#undef EVENT_GROUP_TEMPLATE
#undef EVENT_GROUP

/**
 * Mutex_t of an event group that needs no mutex: xEventGroupSetBits() and xEventGroupClearBits() are
 * atomic on their own. A real one would also be unsafe here: setBits() wakes the waiter before it
 * unlocks, and the waiter may destroy the event group.
 */
struct NoMutex {
    void lock() {}
    void unlock() {}
} ;

/**
 * The EventGroup of the esp/freertos implementation.
 */
using FreeRTOSEventGroup = EventGroup< EventGroupHandle_t , StaticEventGroup_t , NoMutex > ;

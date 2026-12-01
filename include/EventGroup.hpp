#pragma once

#include "etl/optional.h"
#include "etl/array.h"
#include <cstdint>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

// Owns its event group: the kernel object lives in a static buffer inside this object,
// so aggregating classes only hold an EventGroup<> member (no heap, no extra fields).
template <class GroupType>
class EventGroup {
private:
    StaticEventGroup_t buffer {};
    GroupType eventGroup_t { xEventGroupCreateStatic( &buffer ) };

public:
    static uint32_t MAX_DELAY;

    EventGroup() = default;
    ~EventGroup();

    // The handle points into `buffer` - the object must never be copied or moved.
    EventGroup(const EventGroup &) = delete;
    EventGroup &operator=(const EventGroup &) = delete;

    // Raw handle for APIs that need it (e.g. xEventGroupSetBitsFromISR in an ISR).
    GroupType &handle() { return eventGroup_t; }

    // Waits for ALL bits of `message` and clears them; delay in ms, MAX_DELAY waits forever.
    bool waitBits(uint32_t message, uint32_t delay);

    bool setBits(uint32_t message);

    // Clears `message` bits, returns the bits as they were before clearing.
    uint32_t clearBits(uint32_t message);
};

#include "EventGroup.cpp"

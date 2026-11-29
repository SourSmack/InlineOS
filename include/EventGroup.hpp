#pragma once

#include "etl/optional.h"
#include "etl/array.h"
#include <cstdint>

template <class GroupType>
class EventGroup {
private:
    // GroupType is a handle (e.g. EventGroupHandle_t) - store it by value,
    // so the object doesn't depend on the lifetime of the caller's variable.
    GroupType eventGroup_t;

public:
    static uint32_t MAX_DELAY;

    static etl::optional<EventGroup> create(GroupType &p_eventGroup, uint32_t bits);

    explicit EventGroup(GroupType &p_eventGroup);

    // delay in ms; MAX_DELAY waits forever
    bool waitBits(uint32_t message, uint32_t delay);

    bool setBits(uint32_t message);
};

#include "EventGroup.cpp"

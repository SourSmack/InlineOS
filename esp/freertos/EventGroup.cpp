#pragma once
#include "freertos/event_groups.h"

template <class GroupType>
uint32_t EventGroup<GroupType>::MAX_DELAY = portMAX_DELAY;

template <class GroupType>
etl::optional<EventGroup<GroupType>> EventGroup<GroupType>::create(GroupType &p_eventGroup, uint32_t bits) {
    if (p_eventGroup == nullptr) return etl::nullopt;
    return EventGroup<GroupType>{p_eventGroup};
}

template <class GroupType>
EventGroup<GroupType>::EventGroup(GroupType &p_eventGroup) 
    : eventGroup_t(p_eventGroup) {}

template <class GroupType>
bool EventGroup<GroupType>::waitBits(uint32_t message, uint32_t delay) {
    const TickType_t ticks = (delay == MAX_DELAY) ? portMAX_DELAY : pdMS_TO_TICKS(delay);
    auto res = xEventGroupWaitBits(eventGroup_t, message, pdTRUE, pdTRUE, ticks);
    return (message & res) == message;
}

template <class GroupType>
bool EventGroup<GroupType>::setBits(uint32_t message) {
    // xEventGroupSetBits can't fail; its return value may already have the bits
    // cleared by a woken waiter, so checking it would report false negatives.
    xEventGroupSetBits(eventGroup_t, message);
    return true;
}

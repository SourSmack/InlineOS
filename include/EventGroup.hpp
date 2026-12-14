#pragma once

#include <cstdint>

// Event group interface - the implementation is provided by the platform ( <platform>/EventGroup.cpp ,
// esp/freertos: FreeRTOSEventGroup = EventGroup< EventGroupHandle_t , StaticEventGroup_t , FreeRTOSMutex > ).
// Owns its event group: the kernel object lives in a static buffer inside this object,
// so aggregating classes only hold an EventGroup<> member (no heap, no extra fields).
// setBits / clearBits are serialized by Mutex_t ( lock() / unlock() ).
template< class GroupType , class Buffer_t , class Mutex_t >
class EventGroup {
private:
    Buffer_t buffer {} ;       // kernel object storage
    GroupType eventGroup_t ;   // points into `buffer`
    Mutex_t lock {} ;          // guards setBits / clearBits

public:
    static uint32_t MAX_DELAY;

    EventGroup() ;
    ~EventGroup() ;

    // The handle points into `buffer` - the object must never be copied or moved.
    EventGroup(const EventGroup &) = delete;
    EventGroup &operator=(const EventGroup &) = delete;

    // Raw handle for APIs that need it (e.g. xEventGroupSetBitsFromISR in an ISR) - bypasses the mutex.
    GroupType &handle() ;

    // Waits for ALL bits of `message` and clears them; delay in ms, MAX_DELAY waits forever.
    bool waitBits(uint32_t message, uint32_t delay);

    bool setBits(uint32_t message);

    // Clears `message` bits, returns the bits as they were before clearing.
    uint32_t clearBits(uint32_t message);
};

#include "EventGroup.cpp"

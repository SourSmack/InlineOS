#pragma once

#include <cstdint>

/**
 * Event group interface. The implementation is provided by the platform
 * ( <platform>/EventGroup.cpp ). In esp/freertos: FreeRTOSEventGroup = EventGroup<
 * EventGroupHandle_t , StaticEventGroup_t , NoMutex >.
 *
 * The kernel object lives in a static buffer inside this object, so no heap is used and the owner
 * only holds one EventGroup member. setBits() and clearBits() are serialised by Mutex_t, which may be
 * empty ( NoMutex ) when the platform's operations are atomic on their own.
 *
 * The object must never be copied or moved, because the handle points into its own buffer.
 *
 * @param GroupType Event group handle of the platform.
 * @param Buffer_t Storage of the kernel object.
 * @param Mutex_t Mutex with lock() and unlock().
 *
 * Example usage:
 * @code{c}
 * FreeRTOSEventGroup events ;
 *
 * events.setBits( 1u << 0 ) ;                     // one task
 * events.waitBits( 1u << 0 , events.MAX_DELAY ) ; // another task
 * @endcode
 */
template< class GroupType , class Buffer_t , class Mutex_t >
class EventGroup {
private:
    Buffer_t buffer ;          /* kernel object storage, initialised by the kernel */
    GroupType eventGroup_t ;   /* points into `buffer` */
    Mutex_t lock {} ;          /* guards setBits / clearBits */

public:
    /* Waits forever. Constant, so the compiler can drop the check for it. */
    static constexpr uint32_t MAX_DELAY = UINT32_MAX;

    EventGroup() ;
    ~EventGroup() ;

    /* The handle points into `buffer` - the object must never be copied or moved. */
    EventGroup(const EventGroup &) = delete;
    EventGroup &operator=(const EventGroup &) = delete;

    /**
     * Returns the raw handle, for an API that needs it ( e.g. xEventGroupSetBitsFromISR() in an
     * interrupt ). Calls made with the handle bypass the mutex.
     *
     * @return Reference to the event group handle.
     */
    GroupType &handle() ;

    /**
     * Blocks until ALL bits of `message` are set, then clears them.
     *
     * @param message Bits to wait for.
     * @param delay Maximum time to wait, in milliseconds. MAX_DELAY waits forever.
     *
     * @return true if all the bits were set, false if the time ran out.
     */
    bool waitBits(uint32_t message, uint32_t delay);

    /**
     * Sets bits and unblocks the tasks waiting for them. Must not be called from an interrupt, see
     * handle().
     *
     * @param message Bits to set.
     *
     * @return Always true.
     */
    bool setBits(uint32_t message);

    /**
     * Clears bits.
     *
     * @param message Bits to clear.
     *
     * @return The bits as they were before clearing.
     */
    uint32_t clearBits(uint32_t message);
};

#include "EventGroup.cpp"

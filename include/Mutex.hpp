#pragma once

/**
 * Mutex interface. The implementation is provided by the platform ( <platform>/Mutex.cpp ). In
 * esp/freertos: FreeRTOSMutex = Mutex< SemaphoreHandle_t , StaticSemaphore_t >.
 *
 * The kernel object lives in a static buffer inside this object, so no heap is used. The object
 * must never be copied or moved, because the handle points into its own buffer.
 *
 * @param Handle_t Mutex handle of the platform.
 * @param Buffer_t Storage of the kernel object.
 */
template< class Handle_t , class Buffer_t >
class Mutex {
private:
    Buffer_t buffer ;      /* kernel object storage, initialised by the kernel */
    Handle_t handle ;      /* points into `buffer` */

public:
    Mutex() ;
    ~Mutex() ;

    /* The handle points into `buffer` - never copy or move. */
    Mutex( const Mutex & ) = delete ;
    Mutex &operator=( const Mutex & ) = delete ;

    /**
     * Takes the mutex, blocking until it is free. The mutex is not recursive: the task holding it
     * must not take it again.
     */
    void lock() ;

    /**
     * Gives the mutex back. Must be called by the task that took it.
     */
    void unlock() ;
};

#include "Mutex.cpp"

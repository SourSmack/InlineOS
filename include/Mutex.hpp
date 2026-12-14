#pragma once

// Mutex interface - the implementation is provided by the platform ( <platform>/Mutex.cpp ,
// esp/freertos: FreeRTOSMutex = Mutex< SemaphoreHandle_t , StaticSemaphore_t > ).
// The kernel object lives in a static buffer inside this object (no heap).
template< class Handle_t , class Buffer_t >
class Mutex {
private:
    Buffer_t buffer {} ;   // kernel object storage
    Handle_t handle ;      // points into `buffer`

public:
    Mutex() ;
    ~Mutex() ;

    // The handle points into `buffer` - never copy or move.
    Mutex( const Mutex & ) = delete ;
    Mutex &operator=( const Mutex & ) = delete ;

    void lock() ;
    void unlock() ;
};

#include "Mutex.cpp"

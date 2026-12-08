#pragma once
#include <cstdint>
#include <concepts>
#include <type_traits>
#include "etl/optional.h"
#include "etl/vector.h"
#include "etl/atomic.h"

#include "BitMask.hpp"

// ---------------------------------------------------------------- event layouts
//
// A layout is a BitMask<Self> implementation whose named bits are static constants
// (Self::stop, Self::pause, ...). The bits themselves live in kernel objects
// (child's TCB / Mission's event group). Users can pass their own layouts to add
// named bits next to the ones Mission needs.

template< class E >
concept MissionEventLayout =
    std::derived_from< E , BitMask< E > > &&
    sizeof( E ) == sizeof( uint32_t ) &&
    std::is_trivially_copyable_v< E > ;

// Parent -> child (notification value in the child's TCB): Mission needs `stop`.
template< class E >
concept FromParentEventLayout =
    MissionEventLayout< E > &&
    requires { { E::stop } -> std::same_as< const E& > ; } ;

// Child -> parent (Mission's event group): Mission needs `finished` and `reserved`
// (bits the child may never set - their meaning is defined by the implementation),
// `finished` must not lie in the reserved bits.
// Default layouts (fromParentEvent / fromChildEvent) are provided by the implementation.
template< class E >
concept FromChildEventLayout =
    MissionEventLayout< E > &&
    requires {
        { E::finished } -> std::same_as< const E& > ;
        { E::reserved } -> std::same_as< const E& > ;
    } &&
    ( E::finished.bits != 0u ) &&
    ( ( E::finished.bits & E::reserved.bits ) == 0u ) ;


template<
    class TaskHandle_t  ,
    class EventGroup_t , 
    FromParentEventLayout FromParent ,
    FromChildEventLayout FromChild
>
class Mission {
public:

    using fromParentEvent = FromParent ;
    using fromChildEvent = FromChild ;
    static_assert( !std::same_as< fromParentEvent , fromChildEvent > ,
                   "parent->child and child->parent layouts must be different types (direction safety)" );

    // Child's view of the Mission - the only thing the task function gets.
    // The child can't start/join/stop its own task, the parent can't call these.
    class Context {
    public:
        bool stopRequested() ;
        bool waitForNotify( const fromParentEvent mask , const uint32_t p_delay ) ;
        bool notifyParent( const fromChildEvent event ) ;

        void waitMS( const uint32_t ms ) { Mission::waitMS( ms ) ; }
        void yield() { Mission::yield() ; }

    private:
        friend Mission ;
        explicit Context( Mission &p_mission ) : mission( p_mission ) {}
        Mission &mission ;
    };

private:
    friend class FREERTOSTest ;

    TaskHandle_t taskHandle { nullptr };


    volatile bool taskRunning { false } ;
    // Parent-side only: a started run that hasn't been joined yet.
    bool joinable { false } ;



    void (*task)( Context& , void* ) ;
    void * arg ;
    uint32_t stackSize { 2048 } ;
    uint32_t priority { 4 } ;

    EventGroup_t fromChildEvents {} ;

    Context ctx { *this } ;



    static void _trampolineTask( void * self );

    // Everything the child may set: event group bits except `finished` and the reserved bits.
    static constexpr uint32_t fromChildFreeSpaceMask() {
        return ( ~( fromChildEvent::finished | fromChildEvent::reserved ) ).bits ;
    }


public:

    static  unsigned long MAX_DELAY ;

    Mission( void (*p_task)( Context& , void* ) , void * p_arg ,  uint32_t p_stackSize , uint32_t p_priority ) ;

    ~Mission(){
        auto i{ 5 } ;
        while( i--){
            if ( join()) break ;
        }
    }

    // Context and the event group refer to this object - it must never be copied or moved.
    Mission( const Mission & ) = delete ;
    Mission &operator=( const Mission & ) = delete ;

    bool notify( const fromParentEvent message ) ;

    bool requestStop()  ;
    // Requests stop and waits (ms) until the task function returns.
    bool join( const uint32_t ms = MAX_DELAY );

    bool start() ;
    bool isRunning();

    // Waits for all the child's bits in `mask` (without `finished`) and clears them.
    bool waitForChild( const fromChildEvent mask , const uint32_t ms ) ;
    // Returns and clears the child's bits (without `finished`) without blocking.
    fromChildEvent checkChild() ;

    static void waitMS( const uint32_t ms ) ;

    static void yield() ;
};

#include "Mission.cpp"

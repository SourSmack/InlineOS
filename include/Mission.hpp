#pragma once
#include <cstdint>
#include <concepts>
#include <type_traits>
#include "etl/optional.h"
#include "etl/vector.h"
#include "etl/atomic.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "EventGroup.hpp"


// ---------------------------------------------------------------- event layouts
//
// A layout is a union { struct { named bit-fields }; uint32_t bits; } - bit names only,
// the bits themselves live in kernel objects (child's TCB / Mission's event group).
// Users can pass their own layouts to add named bits next to the ones Mission needs.
// Not checkable at compile time: that the struct is anonymous and where the bits are placed.

template< class E >
concept MissionEventLayout =
    std::is_union_v< E > &&
    sizeof( E ) == sizeof( uint32_t ) &&
    std::is_trivially_copyable_v< E > &&
    requires( E e ) {
        { e.bits } -> std::same_as< uint32_t& > ;
    };

// Parent -> child (notification value in the child's TCB): Mission needs `stop`.
template< class E >
concept ParentToChildEventLayout = MissionEventLayout< E > && requires( E e ) { e.stop = 1u ; };

// Child -> parent (Mission's event group, only the low 24 bits are usable): Mission needs `finished`.
template< class E >
concept ChildToParentEventLayout = MissionEventLayout< E > && requires( E e ) { e.finished = 1u ; };

union DefaultParentToChildEvent {
    struct {
        uint32_t freeSpace : 29 ;
        uint32_t stop      : 1 ;
        uint32_t pause     : 1 ;
        uint32_t resume    : 1 ;
    };
    uint32_t bits ;
};

union DefaultChildToParentEvent {
    struct {
        uint32_t freeSpace : 23 ;
        uint32_t finished  : 1 ;
        uint32_t           : 8 ;   // reserved by FreeRTOS event groups
    };
    uint32_t bits ;
};


template<
    class T ,
    ParentToChildEventLayout ParentToChild = DefaultParentToChildEvent ,
    ChildToParentEventLayout ChildToParent = DefaultChildToParentEvent
>
class Mission {
public:

    using parentToChildEvent = ParentToChild ;
    using childToParentEvent = ChildToParent ;
    static_assert( !std::same_as< parentToChildEvent , childToParentEvent > ,
                   "parent->child and child->parent layouts must be different types (direction safety)" );

    // Child's view of the Mission - the only thing the task function gets.
    // The child can't start/join/stop its own task, the parent can't call these.
    class Context {
    public:
        bool stopRequested() ;
        bool waitForNotify( const parentToChildEvent mask , const uint32_t p_delay ) ;
        bool notifyParent( const childToParentEvent event ) ;

        void waitMS( const uint32_t ms ) { Mission::waitMS( ms ) ; }
        void yield() { Mission::yield() ; }

    private:
        friend Mission ;
        explicit Context( Mission &p_mission ) : mission( p_mission ) {}
        Mission &mission ;
    };

private:
    friend class FREERTOSTest ;

    T taskHandle { nullptr };


    volatile bool taskRunning { false } ;
    // Parent-side only: a started run that hasn't been joined yet.
    bool joinable { false } ;



    void (*task)( Context& , void* ) ;
    void * arg ;
    uint32_t stackSize ;
    uint32_t priority ;

    EventGroup< EventGroupHandle_t > childToParentEvents {} ;

    Context ctx { *this } ;



    static void _trampolineTask( void * self );

    static uint32_t childToParentFreeSpaceMask() ;
    static uint32_t finishedBit() ;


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

    bool notify( const parentToChildEvent message ) ;

    bool requestStop()  ;
    // Requests stop and waits (ms) until the task function returns.
    bool join( const uint32_t ms = MAX_DELAY );

    bool start() ;
    bool isRunning();

    // Waits for all the child's bits in `mask` (without `finished`) and clears them.
    bool waitForChild( const childToParentEvent mask , const uint32_t ms ) ;
    // Returns and clears the child's bits (without `finished`) without blocking.
    childToParentEvent checkChild() ;

    static void waitMS( const uint32_t ms ) ;

    static void yield() ;
};

#include "Mission.cpp"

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
// (execution's TCB / Mission's event group). Users can pass their own layouts to add
// named bits next to the ones Mission needs.

template< class E >
concept MissionEventLayout =
    std::derived_from< E , BitMask< E > > &&
    sizeof( E ) == sizeof( uint32_t ) &&
    std::is_trivially_copyable_v< E > ;

// Caller -> execution (notification value in the execution's TCB): Mission needs `stop`.
template< class E >
concept FromCallerEventLayout =
    MissionEventLayout< E > &&
    requires { { E::stop } -> std::same_as< const E& > ; } ;

// Execution -> caller (Mission's event group): Mission needs `finished` and `reserved`
// (bits the execution may never set - their meaning is defined by the implementation),
// `finished` must not lie in the reserved bits.
// Default layouts (fromCallerEvent / fromExecutionEvent) are provided by the implementation.
template< class E >
concept FromExecutionEventLayout =
    MissionEventLayout< E > &&
    requires {
        { E::finished } -> std::same_as< const E& > ;
        { E::reserved } -> std::same_as< const E& > ;
    } &&
    ( E::finished.bits != 0u ) &&
    ( ( E::finished.bits & E::reserved.bits ) == 0u ) ;


// ---------------------------------------------------------------- bundle
//
// Everything Mission is built from comes in one type (a bundle):
//   TaskHandle    - task handle of the platform
//   EventGroup    - execution -> caller event group ( setBits / clearBits / waitBits )
//   FromCaller    - caller -> execution layout ( FromCallerEventLayout )
//   FromExecution - execution -> caller layout ( FromExecutionEventLayout )
// Default: DefaultMissionBundle , provided by the implementation ( esp/freertos/Mission.cpp ).
// Swap one type: derive from the default and replace that member , e.g.
//   struct MyBundle : DefaultMissionBundle { using FromCaller = MyFromCallerEvent ; } ;
// Fully custom: MissionBundleFactory< TaskHandle , EventGroup , FromCaller , FromExecution >.
template< class B >
concept MissionBundle =
    requires {
        typename B::TaskHandle ;
        typename B::EventGroup ;
        typename B::FromCaller ;
        typename B::FromExecution ;
    } &&
    FromCallerEventLayout< typename B::FromCaller > &&
    FromExecutionEventLayout< typename B::FromExecution > ;

template<
    class TaskHandle_t ,
    class EventGroup_t ,
    class FromCaller_t ,
    class FromExecution_t
>
struct MissionBundleFactory {
    using TaskHandle    = TaskHandle_t ;
    using EventGroup    = EventGroup_t ;
    using FromCaller    = FromCaller_t ;
    using FromExecution = FromExecution_t ;
};


template< MissionBundle Bundle >
class Mission {
public:

    using taskHandle_t = typename Bundle::TaskHandle ;
    using eventGroup_t = typename Bundle::EventGroup ;
    using fromCallerEvent = typename Bundle::FromCaller ;
    using fromExecutionEvent = typename Bundle::FromExecution ;
    static_assert( !std::same_as< fromCallerEvent , fromExecutionEvent > ,
                   "caller->execution and execution->caller layouts must be different types (direction safety)" );

    // Execution's view of the Mission - the only thing the task function gets.
    // The execution can't start/join/stop its own task, the caller can't call these.
    class Context {
    public:
        bool stopRequested() ;
        bool waitForNotify( const fromCallerEvent mask , const uint32_t p_delay ) ;
        bool notifyCaller( const fromExecutionEvent event ) ;

        void waitMS( const uint32_t ms ) { Mission::waitMS( ms ) ; }
        void yield() { Mission::yield() ; }

    private:
        friend Mission ;
        explicit Context( Mission &p_mission ) : mission( p_mission ) {}
        Mission &mission ;
    };

private:
    friend class FREERTOSTest ;

    taskHandle_t taskHandle { nullptr };


    volatile bool taskRunning { false } ;
    // Caller-side only: a started run that hasn't been joined yet.
    bool joinable { false } ;



    void (*task)( Context& , void* ) ;
    void * arg ;
    uint32_t stackSize { 2048 } ;
    uint32_t priority { 4 } ;

    eventGroup_t fromExecutionEvents {} ;

    Context ctx { *this } ;



    static void _trampolineTask( void * self );

    // Everything the execution may set: event group bits except `finished` and the reserved bits.
    static constexpr uint32_t fromExecutionFreeSpaceMask() {
        return ( ~( fromExecutionEvent::finished | fromExecutionEvent::reserved ) ).bits ;
    }


public:

    static  unsigned long MAX_DELAY ;

    Mission( void (*p_task)( Context& , void* ) , void * p_arg ,  uint32_t p_stackSize , uint32_t p_priority ) ;
    // stackSize / priority keep their defaults.
    Mission( void (*p_task)( Context& , void* ) , void * p_arg ) ;

    ~Mission(){
        auto i{ 5 } ;
        while( i--){
            if ( join()) break ;
        }
    }

    // Context and the event group refer to this object - it must never be copied or moved.
    Mission( const Mission & ) = delete ;
    Mission &operator=( const Mission & ) = delete ;

    bool notify( const fromCallerEvent message ) ;

    bool requestStop()  ;
    // Requests stop and waits (ms) until the task function returns.
    bool join( const uint32_t ms = MAX_DELAY );

    bool start() ;
    bool isRunning();

    // Waits for all the execution's bits in `mask` (without `finished`) and clears them.
    bool waitForExecution( const fromExecutionEvent mask , const uint32_t ms ) ;
    // Returns and clears the execution's bits (without `finished`) without blocking.
    fromExecutionEvent checkExecution() ;

    // Execution -> caller event group of this Mission (it lives here).
    eventGroup_t &eventGroup() ;

    static void waitMS( const uint32_t ms ) ;

    static void yield() ;
};

#include "Mission.cpp"

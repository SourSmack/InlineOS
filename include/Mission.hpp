#pragma once
#include <cstdint>
#include "etl/type_traits.h"
#include "etl/optional.h"
#include "etl/vector.h"
#include "etl/atomic.h"

#include "BitMaskOperations.hpp"

/*-----------------------------------------------------------*/

/**
 * Event layouts.
 *
 * A layout is a BitMaskOperations< Self > type whose named bits are static constants
 * ( Self::stopMission , Self::pauseMission , ... ). The bits themselves live in kernel objects:
 * the notification value in the execution's TCB and the event group of the Mission.
 *
 * Pass your own layouts to add named bits next to the ones Mission needs. The default layouts
 * ( fromMissionEvent , fromExecutionEvent ) are provided by the implementation.
 */
namespace Concept {
    /**
     * true if E can be used as an event layout: it derives from BitMaskOperations< E >, is 32 bits
     * wide and trivially copyable.
     */
    template< class E >
    inline constexpr bool MissionEventLayout =
        etl::is_base_of_v< BitMaskOperations< E > , E > &&
        etl::is_convertible_v< const E* , const BitMaskOperations< E >* > &&
        sizeof( E ) == sizeof( uint32_t ) &&
        etl::is_trivially_copyable_v< E > ;

    namespace detail {
        template< class E , class = void >
        struct HasStopMission : etl::false_type {} ;
        template< class E >
        struct HasStopMission< E , etl::void_t< decltype( ( E::stopMission ) ) > >
            : etl::is_same< decltype( ( E::stopMission ) ) , const E& > {} ;

        template< class E , class = void >
        struct HasExecutionBits : etl::false_type {} ;
        template< class E >
        struct HasExecutionBits< E , etl::void_t< decltype( ( E::missionFinished ) ) , decltype( ( E::reservedEventBits ) ) > >
            : etl::bool_constant< etl::is_same_v< decltype( ( E::missionFinished ) ) , const E& > &&
                                  etl::is_same_v< decltype( ( E::reservedEventBits ) ) , const E& > > {} ;

        /* the values are read only when the layout has both bits */
        template< class E , class = void >
        struct IsFromExecutionEventLayout : etl::false_type {} ;
        template< class E >
        struct IsFromExecutionEventLayout< E , etl::enable_if_t< MissionEventLayout< E > && HasExecutionBits< E >::value > >
            : etl::bool_constant< ( E::missionFinished.bits != 0u ) &&
                                  ( ( E::missionFinished.bits & E::reservedEventBits.bits ) == 0u ) > {} ;
    }

    /**
     * true if E is a Mission -> execution layout ( notification value in the execution's TCB ).
     *
     * Mission needs the bit `stopMission`.
     */
    template< class E >
    inline constexpr bool FromMissionEventLayout =
        MissionEventLayout< E > && detail::HasStopMission< E >::value ;

    /**
     * true if E is an execution -> Mission layout ( event group of the Mission ).
     *
     * Mission needs the bit `missionFinished` and the mask `reservedEventBits`: bits the execution
     * may never set, their meaning is defined by the implementation. `missionFinished` must not
     * lie in the reserved bits.
     */
    template< class E >
    inline constexpr bool FromExecutionEventLayout = detail::IsFromExecutionEventLayout< E >::value ;
}


/*-----------------------------------------------------------*/

/**
 * Bundles.
 *
 * Mission is built from two bundles of types.
 *
 * Platform, what it runs on:
 * - TaskHandle: task handle of the platform.
 * - EventGroup: execution -> Mission event group with setBits(), clearBits() and waitBits().
 * - TaskStorage< StackSize >: memory of a task. Only needed when the Mission has a StackSize.
 *
 * Behaviour, how it works:
 * - FromMission: Mission -> execution layout ( Concept::FromMissionEventLayout ).
 * - FromExecution: execution -> Mission layout ( Concept::FromExecutionEventLayout ).
 *
 * The defaults DefaultMissionPlatformBundle and DefaultMissionBehaviourBundle are provided by the
 * implementation ( esp/freertos/Mission.cpp ). To swap one type, derive from the default and
 * replace that member. A fully custom bundle is made with MissionPlatformBundle or
 * MissionBehaviourBundle.
 *
 * Example usage:
 * @code{c}
 * struct MyBehaviour : DefaultMissionBehaviourBundle { using FromMission = MyFromMissionEvent ; } ;
 *
 * using MyMission = Mission< DefaultMissionPlatformBundle , MyBehaviour > ;
 * @endcode
 */
namespace Concept {
    namespace detail {
        template< class P , class = void >
        struct IsMissionPlatform : etl::false_type {} ;
        template< class P >
        struct IsMissionPlatform< P , etl::void_t< typename P::TaskHandle , typename P::EventGroup > > : etl::true_type {} ;

        template< class B , class = void >
        struct IsMissionBehaviour : etl::false_type {} ;
        template< class B >
        struct IsMissionBehaviour< B , etl::void_t< typename B::FromMission , typename B::FromExecution > >
            : etl::bool_constant< FromMissionEventLayout< typename B::FromMission > &&
                                  FromExecutionEventLayout< typename B::FromExecution > > {} ;
    }

    /**
     * true if P can be the Platform of a Mission: it provides TaskHandle and EventGroup.
     */
    template< class P >
    inline constexpr bool MissionPlatform = detail::IsMissionPlatform< P >::value ;

    /**
     * true if B can be the Behaviour of a Mission: it provides valid FromMission and FromExecution
     * layouts.
     */
    template< class B >
    inline constexpr bool MissionBehaviour = detail::IsMissionBehaviour< B >::value ;
}

/**
 * Fully custom Platform bundle of a Mission.
 *
 * @param TaskHandle_t Task handle of the platform.
 * @param EventGroup_t Event group type.
 */
template<
    class TaskHandle_t ,
    class EventGroup_t
>
struct MissionPlatformBundle {
    using TaskHandle = TaskHandle_t ;
    using EventGroup = EventGroup_t ;
};

/**
 * Fully custom Behaviour bundle of a Mission.
 *
 * @param FromMission_t Mission -> execution layout.
 * @param FromExecution_t Execution -> Mission layout.
 */
template<
    class FromMission_t ,
    class FromExecution_t
>
struct MissionBehaviourBundle {
    using FromMission   = FromMission_t ;
    using FromExecution = FromExecution_t ;
};


namespace Concept::detail {
    /* Memory of the task inside a Mission, nothing when it comes from the heap. */
    template< class Platform , uint32_t StackSize >
    struct MissionTaskStorage { using type = typename Platform::template TaskStorage< StackSize > ; } ;
    template< class Platform >
    struct MissionTaskStorage< Platform , 0 > { struct type {} ; } ;
}

/**
 * A task together with its two-way signalling.
 *
 * The owner of the Mission starts and stops the task and sends it events. The task function only
 * gets an Execution, its own view of the Mission, so it can't start, join or stop itself.
 *
 * The object must never be copied or moved, because the task refers to it. The destructor stops
 * the task and waits for it.
 *
 * @param Platform What it runs on, see Concept::MissionPlatform.
 * @param Behaviour How it works, see Concept::MissionBehaviour.
 * @param StackSize 0: the memory of the task comes from the heap, the stack size is an argument of
 *   the constructor. Otherwise: stack size, in the unit of the platform's task creation function
 *   ( ESP-IDF: bytes ), and the memory of the task is inside the Mission. start() and join() are then
 *   faster and start() can't run out of memory, but the Mission takes that RAM for its whole life.
 *   Make such a Mission global or a member, not a local variable: it has to fit the stack.
 *
 * Example usage:
 * @code{c}
 * using MyMission = Mission< DefaultMissionPlatformBundle , DefaultMissionBehaviourBundle > ;
 *
 * void blink( MyMission::Execution &execution , void *arg )
 * {
 *     while ( !execution.stopRequested() ) {
 *         toggleLed() ;
 *         execution.waitMS( 500 ) ;
 *     }
 * }
 *
 * MyMission mission { blink , nullptr } ;
 *
 * mission.start() ;
 * // ...
 * mission.join() ;    // requests the stop and waits for blink() to return
 * @endcode
 */
template< class Platform , class Behaviour , uint32_t StackSize = 0 >
class Mission {
    static_assert( Concept::MissionPlatform< Platform > , "Mission: Platform must provide TaskHandle , EventGroup" ) ;
    static_assert( Concept::MissionBehaviour< Behaviour > , "Mission: Behaviour must provide FromMission ( Concept::FromMissionEventLayout ) , FromExecution ( Concept::FromExecutionEventLayout )" ) ;

public:

    using taskHandle_t = typename Platform::TaskHandle ;
    using eventGroup_t = typename Platform::EventGroup ;
    using fromMissionEvent = typename Behaviour::FromMission ;
    using fromExecutionEvent = typename Behaviour::FromExecution ;
    static_assert( !etl::is_same_v< fromMissionEvent , fromExecutionEvent > ,
                   "Mission->execution and execution->Mission layouts must be different types (direction safety)" );

    /**
     * The execution's view of the Mission, the only thing the task function gets. Its methods may
     * only be called from that task.
     */
    class Execution {
    public:
        /**
         * Checks, without blocking, whether the owner asked the execution to stop. The task
         * function should return soon after this returns true.
         *
         * The request is cleared by reading it, so it is reported only once.
         *
         * @return true if a stop was requested.
         */
        bool stopRequested() ;

        /**
         * Blocks until the Mission sends an event from `mask`, then clears the bits of `mask`.
         *
         * @param mask Events to wait for. One of them is enough.
         * @param p_delay Maximum time to wait, in milliseconds. MAX_DELAY waits forever, 0 only
         *   checks.
         *
         * @return true if at least one of the events was received. false if the time ran out, or
         *   if the task was woken by an event outside `mask`.
         */
        bool waitForMissionEvents( const fromMissionEvent mask , const uint32_t p_delay ) ;

        /**
         * Takes events sent by the Mission, without blocking. The taken ones are cleared, the
         * others stay.
         *
         * Checking several events this way is cheaper than one by one.
         *
         * @param mask Events to take.
         *
         * @return The events from `mask` that were sent.
         */
        fromMissionEvent takeMissionEvents( const fromMissionEvent mask ) ;

        /**
         * Sends events to the Mission. `missionFinished` and the reserved bits are removed from
         * `event`.
         *
         * @param event Events to set in the event group of the Mission.
         *
         * @return true if the events were set, false if nothing was left to set.
         */
        bool notifyMission( const fromExecutionEvent event ) ;

        /**
         * Blocks the execution, see Mission::waitMS().
         *
         * @param ms Time to wait, in milliseconds.
         */
        void waitMS( const uint32_t ms ) { Mission::waitMS( ms ) ; }

        /**
         * Lets other ready tasks of the same priority run, see Mission::yield().
         */
        void yield() { Mission::yield() ; }

    private:
        friend Mission ;
        explicit Execution( Mission &p_mission ) : mission( p_mission ) {}
        Mission &mission ;
    };

private:
    friend class FREERTOSTest ;

    taskHandle_t taskHandle { nullptr };


    volatile bool taskRunning { false } ;
    /* Owner-side only: a started run that hasn't been joined yet. */
    bool joinable { false } ;
    typename Concept::detail::MissionTaskStorage< Platform , StackSize >::type taskStorage ;   /* not initialised, start() does it */
    /* Priority of the task that waits in join(), 0 if there is none. */
    volatile uint32_t joinPriority { 0 } ;



    void (*task)( Execution& , void* ) ;
    void * arg ;
    uint32_t stackSize { 2048 } ;
    uint32_t priority { 4 } ;

    eventGroup_t fromExecutionEvents {} ;

    Execution execution { *this } ;



    static void _trampolineTask( void * self );

    /* Everything the execution may set: event group bits except `missionFinished` and the reserved bits. */
    static constexpr uint32_t fromExecutionFreeSpaceMask() {
        return ( ~( fromExecutionEvent::missionFinished | fromExecutionEvent::reservedEventBits ) ).bits ;
    }


public:

    /* Waits forever. Constant, so the compiler can drop the check for it. */
    static constexpr uint32_t MAX_DELAY = UINT32_MAX ;

    /**
     * Creates a Mission without a StackSize, without starting it, see start().
     *
     * @param p_task Task function. The execution ends when it returns.
     * @param p_arg Argument passed to the task function. It must outlive the execution.
     * @param p_stackSize Stack size, in the unit of the platform's task creation function
     *   ( ESP-IDF: bytes ).
     * @param p_priority Priority of the task.
     */
    Mission( void (*p_task)( Execution& , void* ) , void * p_arg ,  uint32_t p_stackSize , uint32_t p_priority ) ;

    /**
     * Creates a Mission with a StackSize without starting it, see start().
     *
     * @param p_task Task function. The execution ends when it returns.
     * @param p_arg Argument passed to the task function. It must outlive the execution.
     * @param p_priority Priority of the task.
     */
    Mission( void (*p_task)( Execution& , void* ) , void * p_arg , uint32_t p_priority ) ;

    /**
     * Same as above, with the default priority ( 4 ) and, without a StackSize, the default stack size
     * ( 2048 ).
     *
     * @param p_task Task function. The execution ends when it returns.
     * @param p_arg Argument passed to the task function. It must outlive the execution.
     */
    Mission( void (*p_task)( Execution& , void* ) , void * p_arg ) ;

    /**
     * Stops the execution and waits until it finishes, trying join() up to 5 times.
     */
    ~Mission(){
        auto i{ 5 } ;
        while( i--){
            if ( join()) break ;
        }
    }

    /* Execution and the event group refer to this object - it must never be copied or moved. */
    Mission( const Mission & ) = delete ;
    Mission &operator=( const Mission & ) = delete ;

    /**
     * Sends events to the execution.
     *
     * @param message Events to set in the notification value of the task.
     *
     * @return true if the events were sent, false if there is no task ( before start() or after
     *   join() ).
     */
    bool notifyExecution( const fromMissionEvent message ) ;

    /**
     * Takes back events sent with notifyExecution() that the execution hasn't received yet.
     *
     * @param message Events to take back.
     *
     * @return true if at least one of them was still waiting, false if the execution already
     *   received them or there is no task.
     */
    bool cancelExecutionEvents( const fromMissionEvent message ) ;

    /**
     * Asks the execution to stop, without waiting for it. Use join() to stop it and wait.
     *
     * @return true if the request was sent.
     */
    bool requestExecutionStop()  ;

    /**
     * Asks the execution to stop, blocks until the task function returns and deletes the task. The
     * Mission may be destroyed right after that.
     *
     * An execution that returned by itself keeps its task ( suspended ) and stack until join(), the
     * next start() or the destructor.
     *
     * @param ms Maximum time to wait, in milliseconds. MAX_DELAY waits forever.
     *
     * @return true if the execution finished, or if there was nothing to join. false if the
     *   request failed or the time ran out; join() can then be called again.
     */
    bool join( const uint32_t ms = MAX_DELAY );

    /**
     * Creates the task and runs the task function in it.
     *
     * @return true if the task was created. false if it is already running, there is no task
     *   function or the task couldn't be created.
     */
    bool start() ;

    /**
     * Checks whether the task function is running.
     *
     * @return true from start() until the task function returns.
     */
    bool isRunning();

    /**
     * Blocks until the execution has sent ALL events from `mask`, then clears them.
     * `missionFinished` and the reserved bits are removed from `mask`.
     *
     * @param mask Events to wait for.
     * @param ms Maximum time to wait, in milliseconds. MAX_DELAY waits forever, 0 only checks.
     *
     * @return true if all the events were received. false if the time ran out or nothing was left
     *   to wait for.
     */
    bool waitForExecutionEvents( const fromExecutionEvent mask , const uint32_t ms ) ;

    /**
     * Takes all events sent by the execution, without blocking. `missionFinished` and the reserved
     * bits are left alone.
     *
     * All the free bits are cleared, including the ones set by other code through eventGroup().
     *
     * @return The events that were set.
     */
    fromExecutionEvent takeExecutionEvents() ;

    /**
     * Returns the execution -> Mission event group, which lives in this object.
     *
     * Any code may set and read the free bits. `missionFinished` and the reserved bits belong to
     * Mission, join() depends on them.
     *
     * @return Reference to the event group.
     */
    eventGroup_t &eventGroup() ;

    /**
     * Blocks the calling task.
     *
     * @param ms Time to wait, in milliseconds.
     */
    static void waitMS( const uint32_t ms ) ;

    /**
     * Lets other ready tasks of the same priority run.
     */
    static void yield() ;
};

#include "Mission.cpp"

#pragma once

#include "etl/atomic.h"
#include <cstdint>
#include "etl/type_traits.h"
#include "Mission.hpp"


/*-----------------------------------------------------------*/

/**
 * Bundles.
 *
 * Courier is built from the two bundles of Mission.
 *
 * Platform: Concept::MissionPlatform ( TaskHandle , EventGroup ).
 *
 * Behaviour: Concept::MissionBehaviour ( FromMission , FromExecution ) plus:
 * - Transport: functor type with template< class Self > bool operator()( Self& ), one transfer
 *   step. It is created on use ( Transport{}( self ) ). It returns false on a transfer failure,
 *   reported as transferExhaustion.
 *
 * FromMission needs the bits `pauseMission` and `resumeMission`, FromExecution needs
 * `executionPaused` and `transferExhaustion`.
 *
 * The defaults DefaultMissionPlatformBundle and DefaultCourierBehaviourBundle ( without
 * Transport ) are provided by the implementation ( esp/freertos/Mission.cpp , Courier.cpp ).
 */
namespace Concept {
    namespace detail {
        template< class B , class = void >
        struct IsCourierBehaviour : etl::false_type {} ;
        template< class B >
        struct IsCourierBehaviour< B , etl::void_t< typename B::Transport ,
                                                    decltype( ( B::FromMission::pauseMission ) ) ,
                                                    decltype( ( B::FromMission::resumeMission ) ) ,
                                                    decltype( ( B::FromExecution::executionPaused ) ) ,
                                                    decltype( ( B::FromExecution::transferExhaustion ) ) > >
            : etl::bool_constant< MissionBehaviour< B > &&
                                  etl::is_same_v< decltype( ( B::FromMission::pauseMission ) )         , const typename B::FromMission& > &&
                                  etl::is_same_v< decltype( ( B::FromMission::resumeMission ) )        , const typename B::FromMission& > &&
                                  etl::is_same_v< decltype( ( B::FromExecution::executionPaused ) )    , const typename B::FromExecution& > &&
                                  etl::is_same_v< decltype( ( B::FromExecution::transferExhaustion ) ) , const typename B::FromExecution& > > {} ;
    }

    /**
     * true if B can be the Behaviour of a Courier: a valid Mission Behaviour with the Courier's
     * bits and a Transport.
     */
    template< class B >
    inline constexpr bool CourierBehaviour = detail::IsCourierBehaviour< B >::value ;
}


/**
 * Runs Transport in a loop in its own task. The loop can be paused, and it pauses itself after a
 * transfer failure. Then the owner must call resumeTransfer().
 *
 * @param Platform What it runs on, see Concept::MissionPlatform.
 * @param Behaviour How it works, see Concept::CourierBehaviour.
 * @param Self Type of the owner, passed to Transport.
 * @param StackSize Stack size of the transfer task, kept inside the Courier. 0: 2048 from the heap.
 *   See Mission.
 *
 * Example usage:
 * @code{c}
 * struct MyTransport {
 *     template< class Self > bool operator()( Self &self ) { return self.sendNext() ; }
 * } ;
 * struct MyBehaviour : DefaultCourierBehaviourBundle { using Transport = MyTransport ; } ;
 *
 * class Sender {
 *     Courier< DefaultMissionPlatformBundle , MyBehaviour , Sender > courier { *this } ;
 * public:
 *     bool sendNext() ;
 *     bool begin() { return courier.startTransfer() ; }
 * } ;
 * @endcode
 */
template< class Platform , class Behaviour , class Self , uint32_t StackSize = 0 >
class Courier {
    static_assert( Concept::MissionPlatform< Platform > , "Courier: Platform must provide TaskHandle , EventGroup" ) ;
    static_assert( Concept::CourierBehaviour< Behaviour > , "Courier: Behaviour must provide FromMission ( + pauseMission , resumeMission ) , FromExecution ( + executionPaused , transferExhaustion ) , Transport" ) ;

private:
    using Mission_t          = Mission< Platform , Behaviour , StackSize > ;
    using Transport          = typename Behaviour::Transport ;
    using fromMissionEvent   = typename Mission_t::fromMissionEvent ;
    using fromExecutionEvent = typename Mission_t::fromExecutionEvent ;

    /**
     * Task function: calls Transport in a loop.
     *
     * @param execution Execution's view of the task.
     * @param courier The Courier object.
     */
    static void transfer(typename Mission_t::Execution &execution, void * courier);

    /**
     * Reports a pause to the Mission and sleeps. Runs in the transfer task.
     *
     * @param execution Execution's view of the task.
     * @param status Events reported together with `executionPaused`.
     *
     * @return true if the transfer was resumed, false if a stop was requested.
     */
    bool waitForResume(typename Mission_t::Execution &execution, fromExecutionEvent status);

    Self &owner ;

    /* true while the transfer task sleeps in waitForResume() and wasn't resumed yet */
    etl::atomic< bool > transferPaused { false } ;

    /* declared last - its task may only run once everything above exists */
    Mission_t task ;
public:
    using eventGroup_t = typename Mission_t::eventGroup_t ;

    /**
     * Creates a Courier without starting the transfer, see startTransfer().
     *
     * @param p_owner Object passed to Transport. It must outlive the Courier.
     */
    explicit Courier( Self & p_owner ) ;

    /**
     * Asks the transfer task to pause and waits until it confirms, for up to 500 ms. The task
     * confirms between two transfer steps. If it doesn't confirm in time, the request is taken back.
     *
     * @return true if the transfer is paused, also when it already was. false if it isn't running or
     *   didn't pause in time - then it keeps running.
     */
    bool pauseTransfer();

    /**
     * Resumes a transfer paused by pauseTransfer() or by a transfer failure
     * ( `transferExhaustion` ).
     *
     * @return true if the task was asked to resume, false if the transfer isn't paused.
     */
    bool resumeTransfer();

    /**
     * Stops the transfer task and waits until it finishes. A paused transfer can be stopped too.
     *
     * @return true if the task finished or wasn't running.
     */
    bool stopTransfer();

    /**
     * Starts the transfer task.
     *
     * @return true if the task was started. false if it is already running or couldn't be created.
     */
    bool startTransfer();

    /**
     * Checks whether the transfer task runs. A transfer paused by pauseTransfer() or by a
     * transfer failure still runs.
     *
     * @return true between startTransfer() and stopTransfer().
     */
    bool isTransferRunning();

    /**
     * Takes the events reported by the transfer task, without blocking.
     *
     * @param status Events to take. When empty, all events are taken and all the free bits are
     *   cleared, including the ones set by other code through eventGroup().
     *
     * @return When `status` is empty: all events that were set. Otherwise `status` if all its
     *   events were set ( they are cleared ), an empty event if not.
     */
    fromExecutionEvent takeTransferEvents(fromExecutionEvent status = {});

    /**
     * Returns the event group of the Mission running the transfer.
     *
     * Any code may set and read the free bits. `executionPaused` and `transferExhaustion` belong
     * to Courier, see also Mission::eventGroup().
     *
     * @return Reference to the event group.
     */
    eventGroup_t &eventGroup();
};


#include "Courier.cpp"

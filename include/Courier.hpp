#pragma once

#include <cstdint>
#include "Mission.hpp"


// ---------------------------------------------------------------- bundle
//
// Courier is built from one bundle - a MissionBundle ( TaskHandle , EventGroup , FromCaller , FromExecution )
// plus:
//   Transport - functor type: template<class Self> bool operator()( Self& ) - one transfer step ,
//               created on use ( Transport{}( self ) ) ; false - transfer failure ( transferExhaustion )
// FromCaller needs `pause` / `resume` , FromExecution needs `paused` / `transferExhaustion`.
// Default Mission part: DefaultCourierBundle , provided by the implementation ( esp/freertos/Courier.cpp ).
template< class B >
concept CourierBundle =
    MissionBundle< B > &&
    requires {
        typename B::Transport ;
        { B::FromCaller::pause }                 -> std::same_as< const typename B::FromCaller& > ;
        { B::FromCaller::resume }                -> std::same_as< const typename B::FromCaller& > ;
        { B::FromExecution::paused }             -> std::same_as< const typename B::FromExecution& > ;
        { B::FromExecution::transferExhaustion } -> std::same_as< const typename B::FromExecution& > ;
    } ;


template< CourierBundle Bundle , class Self >
class Courier {
private:
    using Mission_t          = Mission< Bundle > ;
    using Transport          = typename Bundle::Transport ;
    using fromCallerEvent    = typename Mission_t::fromCallerEvent ;
    using fromExecutionEvent = typename Mission_t::fromExecutionEvent ;

    static void transfer(typename Mission_t::Context &ctx, void * context);

    Mission_t task ;
public:
    using eventGroup_t = typename Mission_t::eventGroup_t ;

    // `owner` is the object passed to Transport.
    explicit Courier( Self & owner ) ;

    bool pauseTransfer();
    bool stopTransfer();
    bool startTransfer();

    // Empty `status`: returns and clears the reported bits.
    // Otherwise: returns `status` if all its bits were reported (and clears them), an empty event if not.
    fromExecutionEvent verifyStatus(fromExecutionEvent status = {});

    // Event group of the Mission running the transfer.
    eventGroup_t &eventGroup();
};


#include "Courier.cpp"

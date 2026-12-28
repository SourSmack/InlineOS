/*-----------------------------------------------------------*/

/**
 * Default Mission -> execution layout of a Courier: notification value in the execution's TCB.
 */
struct courierFromMissionEvent : BitMaskOperations< courierFromMissionEvent > {
    using BitMaskOperations::BitMaskOperations ;
    static const courierFromMissionEvent freeEventBits , stopMission , pauseMission , resumeMission ;
};
inline constexpr courierFromMissionEvent courierFromMissionEvent::freeEventBits { 0x1FFFFFFFu } ;
inline constexpr courierFromMissionEvent courierFromMissionEvent::stopMission   { 1u << 29 } ;
inline constexpr courierFromMissionEvent courierFromMissionEvent::pauseMission  { 1u << 30 } ;
inline constexpr courierFromMissionEvent courierFromMissionEvent::resumeMission { 1u << 31 } ;
static_assert( ( courierFromMissionEvent::freeEventBits | courierFromMissionEvent::stopMission | courierFromMissionEvent::pauseMission | courierFromMissionEvent::resumeMission ).bits == 0xFFFFFFFFu ) ;

/**
 * Default execution -> Mission layout of a Courier: FreeRTOS event group with the transfer
 * statuses reported by the transfer task.
 */
struct courierFromExecutionEvent : BitMaskOperations< courierFromExecutionEvent > {
    using BitMaskOperations::BitMaskOperations ;
    static const courierFromExecutionEvent freeEventBits , transferExhaustion , executionPaused , missionFinished , reservedEventBits ;
};
inline constexpr courierFromExecutionEvent courierFromExecutionEvent::freeEventBits      { 0x007FFFE7u } ;
inline constexpr courierFromExecutionEvent courierFromExecutionEvent::transferExhaustion { 1u << 3 } ;
inline constexpr courierFromExecutionEvent courierFromExecutionEvent::executionPaused    { 1u << 4 } ;
inline constexpr courierFromExecutionEvent courierFromExecutionEvent::missionFinished    { 1u << 23 } ;
inline constexpr courierFromExecutionEvent courierFromExecutionEvent::reservedEventBits  { 0xFF000000u } ; /* top 8 bits of a FreeRTOS event group */
static_assert( ( courierFromExecutionEvent::freeEventBits | courierFromExecutionEvent::transferExhaustion | courierFromExecutionEvent::executionPaused | courierFromExecutionEvent::missionFinished | courierFromExecutionEvent::reservedEventBits ).bits == 0xFFFFFFFFu ) ;
static_assert( ( courierFromExecutionEvent::freeEventBits.bits + courierFromExecutionEvent::transferExhaustion.bits + courierFromExecutionEvent::executionPaused.bits + courierFromExecutionEvent::missionFinished.bits + courierFromExecutionEvent::reservedEventBits.bits ) == 0xFFFFFFFFu ,
               "courierFromExecutionEvent bits must not overlap" ) ;

/*-----------------------------------------------------------*/

/**
 * Default Behaviour bundle of a Courier, without Transport: a generic Courier doesn't know one, so
 * the user's bundle adds it.
 *
 * Example usage:
 * @code{c}
 * struct MyCourierBehaviour : DefaultCourierBehaviourBundle { using Transport = MyTransport ; } ;
 * @endcode
 */
struct DefaultCourierBehaviourBundle : DefaultMissionBehaviourBundle {
    using FromMission   = courierFromMissionEvent ;
    using FromExecution = courierFromExecutionEvent ;
};


/* Shorthand for the out-of-class definitions below. */
#define COURIER_TEMPLATE template< class Platform , class Behaviour , class Self , uint32_t StackSize >
#define COURIER Courier< Platform , Behaviour , Self , StackSize >

COURIER_TEMPLATE
COURIER::Courier(Self &p_owner)
    : owner{ p_owner } , task{ transfer , this }
{}

COURIER_TEMPLATE
bool COURIER::waitForResume(typename Mission_t::Execution &execution, const fromExecutionEvent status) {
    /* Set before the notification, so a Mission that sees it can resume the transfer. */
    transferPaused = true ;
    execution.notifyMission( status | fromExecutionEvent::executionPaused ) ;

    while ( !execution.stopRequested() ) {
        if ( execution.waitForMissionEvents( fromMissionEvent::resumeMission , Mission_t::MAX_DELAY ) ) return true ;
    }
    transferPaused = false ;   /* the task ends - nothing left to resume */
    return false ;
}

COURIER_TEMPLATE
void COURIER::transfer(typename Mission_t::Execution &execution, void * courier) {
    auto& self = *static_cast<Courier*>(courier);

    for (;;) {
        const auto requests = execution.takeMissionEvents(fromMissionEvent::stopMission | fromMissionEvent::pauseMission) ;
        if (requests & fromMissionEvent::stopMission) return ;
        if (requests & fromMissionEvent::pauseMission) {
            if (!self.waitForResume(execution, {})) return ;
        }

        /* Transport is a functor type - created on use */
        if (!Transport{}(self.owner)) {
            if (!self.waitForResume(execution, fromExecutionEvent::transferExhaustion)) return ;
        }
    }
}

COURIER_TEMPLATE
bool COURIER::pauseTransfer() {
    /* Already asleep, also after a transfer failure. It wouldn't confirm a second request. */
    if ( transferPaused ) return true ;
    if ( !task.notifyExecution( fromMissionEvent::pauseMission )) return false ;
    /* Up to 5 attempts of 100 ms each for the task to report `executionPaused`. */
    constexpr uint32_t attemptMS { 100 } ;
    for ( uint8_t i { 0 } ; i < 5 ; ++i ) {
        if ( task.waitForExecutionEvents( fromExecutionEvent::executionPaused , attemptMS ) ) return true ;
    }
    /* Take the request back, otherwise the transfer would pause later, after false was returned.
     * It may still have paused by itself after a transfer failure. */
    if ( task.cancelExecutionEvents( fromMissionEvent::pauseMission ) ) return transferPaused ;
    /* The task has just received it - the confirmation is on its way. */
    return task.waitForExecutionEvents( fromExecutionEvent::executionPaused , attemptMS ) ;
}

COURIER_TEMPLATE
bool COURIER::resumeTransfer() {
    /* At most one resumeMission per pause - a spare one would end the next pause at once. */
    if ( !transferPaused.exchange( false ) ) return false ;
    /* Not left for the next pauseTransfer(), which would take it as its confirmation. */
    task.eventGroup().clearBits( fromExecutionEvent::executionPaused.bits ) ;
    /* A pause requested while a transfer was failing is still waiting. It would pause again. */
    task.cancelExecutionEvents( fromMissionEvent::pauseMission ) ;
    return task.notifyExecution( fromMissionEvent::resumeMission ) ;
}

COURIER_TEMPLATE
bool COURIER::stopTransfer() {
    /* join() sends `stopMission` and waits for `missionFinished` (waitForExecutionEvents() can't see `missionFinished` - it's Mission's own bit). */
    return task.join() ;
}

COURIER_TEMPLATE
bool COURIER::startTransfer() {
    /* A confirmation left by the previous run would confirm the first pauseTransfer() too early. */
    if ( !task.isRunning() ) task.eventGroup().clearBits( fromExecutionEvent::executionPaused.bits ) ;
    /* task.start() handles invariants */
    return  task.start() ;
}

COURIER_TEMPLATE
bool COURIER::isTransferRunning() {
    return task.isRunning() ;
}

COURIER_TEMPLATE
typename COURIER::fromExecutionEvent COURIER::takeTransferEvents(fromExecutionEvent status) {
    /* Mission side: statuses reported by the transfer task through notifyMission(). */
    if (status) {
        return task.waitForExecutionEvents(status, 0) ? status : fromExecutionEvent{};
    }
    return task.takeExecutionEvents();
}

COURIER_TEMPLATE
typename COURIER::eventGroup_t &COURIER::eventGroup() {
    return task.eventGroup();
}

#undef COURIER
#undef COURIER_TEMPLATE

/* Platform headers and default layouts of the esp/freertos implementation. */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "EventGroup.hpp"


/*-----------------------------------------------------------*/

/**
 * Default Mission -> execution layout: notification value in the execution's TCB, all 32 bits
 * usable.
 */
struct fromMissionEvent : BitMaskOperations< fromMissionEvent > {
    using BitMaskOperations::BitMaskOperations ; /* inheriting constructors */
    static const fromMissionEvent freeEventBits , stopMission , pauseMission , resumeMission ;
};
inline constexpr fromMissionEvent fromMissionEvent::freeEventBits { 0x1FFFFFFFu } ;
inline constexpr fromMissionEvent fromMissionEvent::stopMission   { 1u << 29 } ;
inline constexpr fromMissionEvent fromMissionEvent::pauseMission  { 1u << 30 } ;
inline constexpr fromMissionEvent fromMissionEvent::resumeMission { 1u << 31 } ;
static_assert( ( fromMissionEvent::freeEventBits | fromMissionEvent::stopMission | fromMissionEvent::pauseMission | fromMissionEvent::resumeMission ).bits == 0xFFFFFFFFu ) ;

/**
 * Default execution -> Mission layout: FreeRTOS event group of the Mission. FreeRTOS reserves the
 * top 8 bits.
 */
struct fromExecutionEvent : BitMaskOperations< fromExecutionEvent > {
    using BitMaskOperations::BitMaskOperations ;
    static const fromExecutionEvent freeEventBits , missionFinished , reservedEventBits ;
};
inline constexpr fromExecutionEvent fromExecutionEvent::freeEventBits     { 0x007FFFFFu } ;
inline constexpr fromExecutionEvent fromExecutionEvent::missionFinished   { 1u << 23 } ;
inline constexpr fromExecutionEvent fromExecutionEvent::reservedEventBits { 0xFF000000u } ; /* top 8 bits of a FreeRTOS event group */
static_assert( ( fromExecutionEvent::freeEventBits | fromExecutionEvent::missionFinished | fromExecutionEvent::reservedEventBits ).bits == 0xFFFFFFFFu ) ;
static_assert( ( fromExecutionEvent::freeEventBits & fromExecutionEvent::missionFinished ).bits == 0u ) ;

/*-----------------------------------------------------------*/

/**
 * Memory of a FreeRTOS task: control block and stack.
 *
 * @param StackSize Stack size, in the unit of xTaskCreateStatic() ( ESP-IDF: bytes ).
 */
template< uint32_t StackSize >
struct FreeRTOSTaskStorage {
    StaticTask_t controlBlock ;
    StackType_t stack[ StackSize ] ;
};

/**
 * Default Platform bundle of a Mission: FreeRTOS task and event group.
 */
struct DefaultMissionPlatformBundle {
    using TaskHandle = TaskHandle_t ;
    using EventGroup = FreeRTOSEventGroup ;
    template< uint32_t StackSize > using TaskStorage = FreeRTOSTaskStorage< StackSize > ;
};

/**
 * Default Behaviour bundle of a Mission: the default event layouts. Swap one type by deriving.
 *
 * Example usage:
 * @code{c}
 * struct MyBehaviour : DefaultMissionBehaviourBundle { using FromMission = MyFromMissionEvent ; } ;
 * @endcode
 */
struct DefaultMissionBehaviourBundle {
    using FromMission   = fromMissionEvent ;
    using FromExecution = fromExecutionEvent ;
};


/* Shorthand for the out-of-class definitions below. */
#define MISSION_TEMPLATE template< class Platform , class Behaviour , uint32_t StackSize >
#define MISSION Mission< Platform , Behaviour , StackSize >

MISSION_TEMPLATE
MISSION::Mission( void (*p_task)( Execution& , void* ) , void * p_arg ,  uint32_t p_stackSize , uint32_t p_priority )
    : task( p_task ) , arg( p_arg ) , stackSize( p_stackSize ) , priority( p_priority )
{
    static_assert( StackSize == 0 , "Mission: the stack size is already given by StackSize - leave it out here" ) ;
    static_assert( ( fromExecutionEvent::reservedEventBits.bits & 0xFF000000u ) == 0xFF000000u ,
                   "FreeRTOS event groups reserve the top 8 bits - `reservedEventBits` must cover them" ) ;
}

MISSION_TEMPLATE
MISSION::Mission( void (*p_task)( Execution& , void* ) , void * p_arg , uint32_t p_priority )
    : task( p_task ) , arg( p_arg ) , priority( p_priority )
{
    static_assert( StackSize != 0 , "Mission: give the stack size too, or use StackSize" ) ;
    static_assert( ( fromExecutionEvent::reservedEventBits.bits & 0xFF000000u ) == 0xFF000000u ,
                   "FreeRTOS event groups reserve the top 8 bits - `reservedEventBits` must cover them" ) ;
}

MISSION_TEMPLATE
MISSION::Mission( void (*p_task)( Execution& , void* ) , void * p_arg )
    : task( p_task ) , arg( p_arg )
{
    static_assert( ( fromExecutionEvent::reservedEventBits.bits & 0xFF000000u ) == 0xFF000000u ,
                   "FreeRTOS event groups reserve the top 8 bits - `reservedEventBits` must cover them" ) ;
}

MISSION_TEMPLATE
void MISSION::_trampolineTask( void * self ){
    auto &instance = *static_cast< MISSION* >( self ) ;
    /* xTaskCreateStatic() only returns the handle. This task may run before start() stores it. */
    if constexpr ( StackSize != 0 ) instance.taskHandle = xTaskGetCurrentTaskHandle() ;
    instance.task( instance.execution , instance.arg ) ;

    instance.taskRunning = false ;
    /* setBits() wakes join(). With the same priority it doesn't preempt this task, which can then
     * suspend right away instead of being switched out and back in once more. */
    const UBaseType_t joinPriority = instance.joinPriority ;
    if ( joinPriority > instance.priority ) vTaskPrioritySet( nullptr , joinPriority ) ;
    instance.fromExecutionEvents.setBits( fromExecutionEvent::missionFinished.bits ) ;
    /* The task doesn't delete itself: join() waits until it is suspended and then deletes it. So
     * `taskHandle` stays valid until then, and join() can't return while this task still runs. */
    for ( ;; ) vTaskSuspend( nullptr ) ;
}

MISSION_TEMPLATE
bool MISSION::notifyExecution( const fromMissionEvent message )   {
    if ( taskHandle == nullptr ) return false ;   /* not started yet, or already joined */
    auto result = xTaskNotify( taskHandle , message.bits , eSetBits ) ;
    if ( result != pdPASS) return false ;
    return true ;
}

MISSION_TEMPLATE
bool MISSION::cancelExecutionEvents( const fromMissionEvent message ) {
    if ( taskHandle == nullptr ) return false ;
    return ( ulTaskNotifyValueClear( taskHandle , message.bits ) & message.bits ) != 0 ;
}

MISSION_TEMPLATE
bool MISSION::requestExecutionStop()  {
    return notifyExecution( fromMissionEvent::stopMission ) ;
}

MISSION_TEMPLATE
bool MISSION::join( const uint32_t ms ){
    if ( !joinable ) return true ;
    const UBaseType_t callerPriority = uxTaskPriorityGet( nullptr ) ;
    joinPriority = callerPriority ;   /* before the request, see _trampolineTask() */
    if ( taskRunning && !requestExecutionStop() ) return false ;

    if ( !fromExecutionEvents.waitBits( fromExecutionEvent::missionFinished.bits , ms ) ) {
        joinPriority = 0 ;
        return false ;
    }
    /* Usually already suspended. Otherwise only the way from setBits() to vTaskSuspend() is left: the
     * task was finishing before join() was called, runs on the other core or was switched out. With
     * the priority of the caller a yield is enough and there is no need to wait a tick. */
    if ( eTaskGetState( taskHandle ) != eSuspended ) {
        if ( uxTaskPriorityGet( taskHandle ) < callerPriority ) vTaskPrioritySet( taskHandle , callerPriority ) ;
        while ( eTaskGetState( taskHandle ) != eSuspended ) taskYIELD() ;
    }
    vTaskDelete( taskHandle ) ;
    taskHandle = nullptr ;
    joinable = false ;
    return true  ;
}

MISSION_TEMPLATE
bool MISSION::start() {
    if ( taskRunning ) return false ;
    if ( task == nullptr ) return false ;
    /* The previous execution returned by itself and wasn't joined: clean it up first. */
    if ( !join() ) return false ;

    fromExecutionEvents.clearBits( fromExecutionEvent::missionFinished.bits ) ;
    /* Set before creation so a join() right after start() can't miss the running task. */
    taskRunning = true ;
    joinable = true ;
    joinPriority = 0 ;
    bool created { false } ;
    if constexpr ( StackSize != 0 ) {
        taskHandle = xTaskCreateStatic( _trampolineTask , "task" , StackSize , this , priority , taskStorage.stack , &taskStorage.controlBlock ) ;
        created = taskHandle != nullptr ;
    } else {
        created = xTaskCreate( _trampolineTask , "task" , stackSize , this , priority , &taskHandle ) == pdPASS ;
    }
    if ( !created ) {
        taskRunning = false ;
        joinable = false ;
        taskHandle = nullptr ;
        return false ;
    }
    return true;
}

MISSION_TEMPLATE
bool MISSION::waitForExecutionEvents( const fromExecutionEvent mask , const uint32_t ms ){
    const uint32_t childBits = mask.bits & fromExecutionFreeSpaceMask() ;
    if ( !childBits ) return false ;
    return fromExecutionEvents.waitBits( childBits , ms ) ;
}

MISSION_TEMPLATE
typename MISSION::fromExecutionEvent MISSION::takeExecutionEvents(){
    return fromExecutionEvent { fromExecutionEvents.clearBits( fromExecutionFreeSpaceMask() ) & fromExecutionFreeSpaceMask() } ;
}


/*-----------------------------------------------------------*/

/* Execution (execution side) */

MISSION_TEMPLATE
bool MISSION::Execution::stopRequested(){
    return static_cast< bool >( takeMissionEvents( fromMissionEvent::stopMission ) ) ;
}

MISSION_TEMPLATE
typename MISSION::fromMissionEvent MISSION::Execution::takeMissionEvents( const fromMissionEvent mask ){
    /* The value holds every event that was sent and not taken yet, so one kernel call is enough. */
    return fromMissionEvent { ulTaskNotifyValueClear( nullptr , mask.bits ) } & mask ;
}

MISSION_TEMPLATE
bool MISSION::Execution::waitForMissionEvents( const fromMissionEvent mask , const uint32_t p_delay ){
    if ( takeMissionEvents( mask ) ) return true ;
    if ( p_delay == 0 ) return false ;

    const TickType_t delay = ( p_delay == MAX_DELAY ) ? portMAX_DELAY : msToTicks( p_delay ) ;
    const TickType_t start = xTaskGetTickCount() ;
    TickType_t left { delay } ;
    for ( ;; ) {
        uint32_t result { 0 } ;
        if ( !xTaskNotifyWait( 0 ,  mask.bits , &result , left )) return false ;
        if ( result ) return ( result & mask.bits ) != 0 ;

        /* Woken by an event that was already taken ( takeMissionEvents() leaves its notification ):
         * wait for the rest of the time. */
        if ( delay == portMAX_DELAY ) continue ;
        const TickType_t elapsed = xTaskGetTickCount() - start ;
        if ( elapsed >= delay ) return false ;
        left = delay - elapsed ;
    }
}

MISSION_TEMPLATE
bool MISSION::Execution::notifyMission( const fromExecutionEvent event ){
    const uint32_t childBits = event.bits & fromExecutionFreeSpaceMask() ;
    if ( !childBits ) return false ;
    return mission.fromExecutionEvents.setBits( childBits ) ;
}


/*-----------------------------------------------------------*/

/* this-task utilities */

MISSION_TEMPLATE
void MISSION::waitMS( const uint32_t ms ) {
    vTaskDelay( msToTicks( ms ) ) ;
}


MISSION_TEMPLATE
void MISSION::yield(){
    taskYIELD() ;
}

MISSION_TEMPLATE
bool MISSION::isRunning(){ return taskRunning ; }

MISSION_TEMPLATE
typename MISSION::eventGroup_t &MISSION::eventGroup(){ return fromExecutionEvents ; }

#undef MISSION
#undef MISSION_TEMPLATE

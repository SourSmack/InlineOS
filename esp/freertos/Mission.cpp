

template< class T >
unsigned long Mission<T>::MAX_DELAY = portMAX_DELAY;

template< class T >
etl::optional< Mission<T> > Mission<T>::create( void (*task)(void*arg) , void * arg ,  uint32_t stackSize , uint32_t priority )  {
    Mission<T> tmp{ task ,arg , stackSize , priority } ;
    
    return tmp;
}

template< class T >
void Mission<T>::_task( void * self ){
    auto &instance = *static_cast<Mission<T>*>( self ) ;
    instance.task( instance.arg ) ;

    // Clear the flag BEFORE deleting: vTaskDelete on the calling task never returns.
    // `instance` must not be touched afterwards - join() may destroy it right away.
    instance.taskRunning = false ;
    vTaskDelete( nullptr ) ;
}

template< class T >
uint32_t Mission<T>::checkOnFlags(){
        uint32_t result{ 0 } ;
        xTaskNotifyWait( 0 , ~(uint32_t)0 , &result , 0 );
        return result ;
}

template< class T >
bool Mission<T>::notify( const uint32_t message )   {
    auto result = xTaskNotify( taskHandle , message , eSetBits ) ;
    if ( result != pdPASS) return false ; 
    return true ;
}

template< class T >
bool Mission<T>::requestStop()  {
    auto result = xTaskNotify( taskHandle , event.flags.stop , eSetBits  ) ;
    if ( result != pdPASS) return false ; 
    return true ;
}

template< class T >
bool Mission<T>::join(){
    if ( !taskRunning ) return true ;
    if ( !requestStop() ) return false ;
    // Sleep instead of yield: yield never lets a lower-priority task run.
    while ( taskRunning ){ vTaskDelay( 1 ) ; }
    return true  ;
}

template< class T >
bool Mission<T>::start() {
    if ( taskRunning ) return true ;
    if ( task == nullptr ) return false ;

    // Set before creation so a join() right after start() can't miss the running task.
    taskRunning = true ;
    auto result  = xTaskCreate( _task , "task" , stackSize , this , priority , &taskHandle ) ;
    if ( result != pdPASS ) {
        taskRunning = false ;
        return false ;
    }
    return true; 
} 


template< class T >
bool Mission<T>::stopRequested(   ){
    uint32_t result { 0 } ;
    if ( !xTaskNotifyWait( 0 , event.flags.stop ,  &result , 0  )) return false ;
    if ( result & event.flags.stop ) return true ;
    return false ;
}

template< class T >
bool Mission<T>::waitForNotify( const uint32_t waitBitMask , const uint32_t p_delay ){
    uint32_t result { 0 } ;
    auto delay = ( p_delay == MAX_DELAY ) ? (  portMAX_DELAY ) : pdMS_TO_TICKS( p_delay ) ;
    if ( !xTaskNotifyWait( 0 ,  waitBitMask , &result , delay )) return false ;

    if ( result & waitBitMask )  return true ;

    return false  ;

}

template< class T >
void Mission<T>::waitMS( const uint32_t ms ) {
    vTaskDelay( pdMS_TO_TICKS( ms ) ) ;
}


template< class T >
void Mission<T>::yield(){
    taskYIELD() ;
}

template< class T >
bool Mission<T>::isRunning(){ return taskRunning ; }


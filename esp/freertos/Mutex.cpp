#pragma once
/* esp / FreeRTOS implementation of Mutex. */
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

template< class Handle_t , class Buffer_t >
Mutex< Handle_t , Buffer_t >::Mutex()
    : handle( xSemaphoreCreateMutexStatic( &buffer ) ) {}

template< class Handle_t , class Buffer_t >
Mutex< Handle_t , Buffer_t >::~Mutex() {
    vSemaphoreDelete( handle ) ;
}

template< class Handle_t , class Buffer_t >
void Mutex< Handle_t , Buffer_t >::lock() {
    xSemaphoreTake( handle , portMAX_DELAY ) ;
}

template< class Handle_t , class Buffer_t >
void Mutex< Handle_t , Buffer_t >::unlock() {
    xSemaphoreGive( handle ) ;
}

/**
 * The Mutex of the esp/freertos implementation.
 */
using FreeRTOSMutex = Mutex< SemaphoreHandle_t , StaticSemaphore_t > ;

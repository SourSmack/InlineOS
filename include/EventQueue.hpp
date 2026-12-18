#pragma once

/**
 * Thin wrapper over a queue handle created elsewhere. It doesn't own the queue and never deletes
 * it.
 *
 * @param T Queue handle of the platform ( esp/freertos: QueueHandle_t ).
 */
template <class T>
class EventQueue {
private:
    T queueHandle{nullptr}; 

public:
    /**
     * Wraps an existing queue.
     *
     * @param handle Handle of the queue.
     */
    explicit EventQueue(T handle);

    /**
     * Returns the wrapped handle.
     *
     * @return The handle given to the constructor.
     */
    T operator*();

    /**
     * Takes the oldest item out of the queue.
     *
     * @param event Buffer the item is copied into. It must be at least as large as the queue's
     *   item.
     * @param ticksToWait Maximum time to wait for an item, in ticks ( not milliseconds ).
     *
     * @return true if an item was received, false if the queue stayed empty.
     */
    bool receive(void* event, uint32_t ticksToWait);
};


#include "EventQueue.cpp"

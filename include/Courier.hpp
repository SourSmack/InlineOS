#pragma once

#include <cstdint>
#include "Mission.hpp"


template<
    class Mission_t  ,
    class Self,
    bool (*TransportData)(Self&),
    bool (*DestinationAvailable)(Self&) = nullptr,
    bool (*SourceAvailable)(Self&) = nullptr
>
class Courier {
private:
    Mission_t &task;

    static void transfer(typename Mission_t::Context &ctx, void * context);

public:
    explicit Courier( Mission_t &p_task);

    bool pauseTransfer();
    bool stopTransfer();
    bool startTransfer();

    // Empty `status`: returns and clears the reported bits.
    // Otherwise: returns `status` if all its bits were reported (and clears them), an empty event if not.
    typename Mission_t::fromChildEvent verifyStatus(typename Mission_t::fromChildEvent status = {});
};


#include "Courier.cpp"

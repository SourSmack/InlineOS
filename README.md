# InlineOS

Thin C++ templates for tasks, events, queues and mutexes on top of an RTOS.

<!-- hero:begin -->
<picture><source media="(prefers-color-scheme: dark)" srcset="docs/performance/img/hero-dark.svg"><img src="docs/performance/img/hero-light.svg" alt="Median overhead 0%, mean overhead 2%"></picture>
<!-- hero:end -->

## Performance

<!-- tabs:begin -->
<p><a href="README.md#performance"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/performance/img/tab-freertos-on-dark.svg"><img src="docs/performance/img/tab-freertos-on-light.svg" alt="FreeRTOS" width="33%"></picture></a><a href="docs/performance/linux.md#performance"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/performance/img/tab-linux-off-dark.svg"><img src="docs/performance/img/tab-linux-off-light.svg" alt="Linux" width="33%"></picture></a><a href="docs/performance/zephyr.md#performance"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/performance/img/tab-zephyr-off-dark.svg"><img src="docs/performance/img/tab-zephyr-off-light.svg" alt="Zephyr" width="33%"></picture></a></p>
<!-- tabs:end -->

<!-- race:begin -->
<picture><source media="(prefers-color-scheme: dark)" srcset="docs/performance/img/freertos-esp32c3-dark.svg"><img src="docs/performance/img/freertos-esp32c3-light.svg" alt="Photo finish of every operation on ESP32-C3"></picture>

<details>
<summary><b>Same race on ESP32</b></summary>
<br>

<picture><source media="(prefers-color-scheme: dark)" srcset="docs/performance/img/freertos-esp32-dark.svg"><img src="docs/performance/img/freertos-esp32-light.svg" alt="Photo finish of every operation on ESP32"></picture>

</details>
<!-- race:end -->

<details>
<summary><b>All numbers</b></summary>
<br>

<!-- table:begin -->
| Operation | ESP32-C3: InlineOS | ESP32-C3: FreeRTOS | Result | ESP32: InlineOS | ESP32: FreeRTOS | Result |
| --- | ---: | ---: | --- | ---: | ---: | --- |
| **Events between a Mission and its task** | | | | | | |
| notifyExecution() | 84 | 83 | tie | 128 | 126 | FreeRTOS 2% faster |
| waitForExecutionEvents() | 138 | 138 | tie | 147 | 147 | tie |
| takeExecutionEvents() | 70 | 70 | tie | 107 | 107 | tie |
| Execution::stopRequested() | 73 | 73 | tie | 127 | 127 | tie |
| waitForMissionEvents(), nothing sent | 72 | 72 | tie | 127 | 127 | tie |
| waitForMissionEvents(), event ready | 76 | 76 | tie | 128 | 128 | tie |
| Execution::notifyMission() | 118 | 117 | tie | 192 | 191 | tie |
| event to the task and back | 1495 | 1467 | FreeRTOS 2% faster | 3060 | 3039 | FreeRTOS 1% faster |
| **Task life** | | | | | | |
| start() + join() | 5497 | 5213 | FreeRTOS 5% faster | 8033 | 7597 | FreeRTOS 6% faster |
| start() + join(), low-priority caller | 6362 | 5884 | FreeRTOS 8% faster | 9707 | 9019 | FreeRTOS 8% faster |
| same with StackSize | 3746 | 3476 | FreeRTOS 8% faster | 5752 | 5313 | FreeRTOS 8% faster |
| same with StackSize, low-priority caller | 4582 | 4147 | FreeRTOS 10% faster | 7386 | 6735 | FreeRTOS 10% faster |
| **EventGroup** | | | | | | |
| setBits() | 117 | 117 | tie | 191 | 191 | tie |
| clearBits() | 60 | 60 | tie | 106 | 106 | tie |
| waitBits(), bit ready | 138 | 138 | tie | 147 | 147 | tie |
| create + destroy | 134 | 134 | tie | 220 | 220 | tie |
| **Mutex** | | | | | | |
| lock() + unlock() | 226 | 226 | tie | 522 | 522 | tie |
| create + destroy | 250 | 250 | tie | 470 | 470 | tie |
| **EventQueue** | | | | | | |
| receive(), item ready | 109 | 109 | tie | 180 | 180 | tie |
| **Courier** | | | | | | |
| one turn of the transfer loop | 89 | 86 | FreeRTOS 3% faster | 139 | 142 | InlineOS 2% faster |
| takeTransferEvents() | 70 | 70 | tie | 107 | 107 | tie |
| pauseTransfer() + resumeTransfer() | 1686 | 1494 | FreeRTOS 13% faster | 3334 | 3062 | FreeRTOS 9% faster |
| **BitMaskOperations** | | | | | | |
| (a \| b) & ~c and == | 6 | 6 | tie | 8 | 8 | tie |
<!-- table:end -->

</details>

### Mean overhead by optimization level

<!-- optimizations:begin -->
| Optimization | ESP32-C3 | ESP32 |
| --- | ---: | ---: |
| `-O2` | +2.2% | +1.7% |
| `-Os` | +3.1% | +2.6% |
| `-Og` | +11.9% | +8.3% |
<!-- optimizations:end -->

ESP-IDF builds with `-Og` by default. For the speed above, choose *Optimize for performance* in `menuconfig`.

### How it was measured

- **Instructions, not microseconds.** The numbers are instructions executed in Espressif's QEMU with `-icount`, so they hardly vary between runs. They leave out flash cache and memory waits. Real hardware hasn't been measured yet.
- **A strong opponent.** Bare FreeRTOS means the shortest FreeRTOS code we could write for the same job, not typical code. For `start()` + `join()` it gives the same guarantee: the task is gone when the call returns.
- **No contention.** Interrupts are masked around single operations, and nothing else competes for the object.
- **A tie** is a difference of at most one instruction.
- Median of 1000 runs, 100 for `start()` + `join()`. The whole benchmark was repeated three times.

ESP-IDF v5.5.7, GCC 14.4.0, InlineOS `c17ebbe`. The data is in [`docs/performance/data`](docs/performance/data), and `python3 docs/performance/generate.py` redraws everything from it.

## What is inside

| Class | What it does |
| --- | --- |
| `Mission` | Owns a task: start it, send it events, ask it to stop and wait until it is gone |
| `Courier` | A `Mission` that repeats a transfer step, with pause, resume and stop |
| `EventGroup` | Bits that tasks set, clear and wait for |
| `EventQueue` | Receives from a queue owned by someone else |
| `Mutex` | A mutex with priority inheritance |

```cpp
#include "Mission.hpp"

using MyMission = Mission< DefaultMissionPlatformBundle , DefaultMissionBehaviourBundle > ;

void blink( MyMission::Execution &execution , void *arg )
{
    while ( !execution.stopRequested() ) {
        toggleLed() ;
        execution.waitMS( 500 ) ;
    }
}

MyMission mission { blink , nullptr } ;

mission.start() ;
// ...
mission.join() ;    // asks blink() to stop and waits until its task is deleted
```

`Mission< ... , 2048 >` keeps a 2048-byte stack inside the object instead of on the heap. That makes `start()` + `join()` about 30% cheaper, and `start()` can't run out of memory.

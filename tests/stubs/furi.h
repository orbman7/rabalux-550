// The few parts of the Flipper's furi.h that rabalux_lamp.c uses, for tests/test_lamp.c
#pragma once

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define furi_check assert

typedef struct FuriEventLoop FuriEventLoop;
typedef struct FuriEventLoopTimer FuriEventLoopTimer;
typedef void (*FuriEventLoopTimerCallback)(void* context);
typedef enum {
    FuriEventLoopTimerTypeOnce,
} FuriEventLoopTimerType;

uint32_t furi_get_tick(void);
uint32_t furi_ms_to_ticks(uint32_t ms);
void furi_delay_ms(uint32_t ms);
FuriEventLoopTimer* furi_event_loop_timer_alloc(
    FuriEventLoop* loop,
    FuriEventLoopTimerCallback callback,
    FuriEventLoopTimerType type,
    void* context);
void furi_event_loop_timer_free(FuriEventLoopTimer* timer);
void furi_event_loop_timer_start(FuriEventLoopTimer* timer, uint32_t interval);

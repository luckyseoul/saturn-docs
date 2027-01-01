// Types and register access for the scheduler benchmark.
#pragma once
#include "sched.h"

typedef signed char s8;
typedef short s16;
typedef long long s64;
#define IO8(a) (*(volatile u8 *)(a))
#define IO16(a) (*(volatile u16 *)(a))
#define IO32(a) (*(volatile u32 *)(a))

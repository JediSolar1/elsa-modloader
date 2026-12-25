// Only for the test program on a PC (Microsoft C++): stand-ins for a few compiler features.
#pragma once
#include <cstring>
#include <intrin.h>
#define __ATOMIC_ACQUIRE 0
#define __ATOMIC_RELEASE 0
#define __ATOMIC_RELAXED 0
#define __ATOMIC_ACQ_REL 0
#define __atomic_fetch_sub(p, v, o) _InterlockedExchangeAdd((long*)(p), -(v))
#define __atomic_exchange_n(p, v, o) _InterlockedExchange((long*)(p), (v))
#define __atomic_store_n(p, v, o) _InterlockedExchange((long*)(p), (v))
#define __atomic_load_n(p, o) (*(volatile long*)(p))
#undef GetFileSize

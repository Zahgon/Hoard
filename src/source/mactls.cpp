/*

  The Hoard Multiprocessor Memory Allocator
  www.hoard.org

  Author: Emery Berger, http://www.emeryberger.com
  Copyright (c) 1998-2020 Emery Berger

  See the LICENSE file at the top-level directory of this
  distribution and at http://github.com/emeryberger/Hoard.

*/

#if !defined(__APPLE__)
#error "This file is intended for use with MacOS systems only."
#endif

#include <unistd.h>
#include <dlfcn.h>
#include <pthread.h>
#include <utility>

#include "heaplayers.h"
#include "hoard/hoardtlab.h"
#include "hoard/mactlsfast.h"

// Required by the replacement printf library (https://github.com/emeryberger/printf)
extern "C" {
  void _putchar(char ch) { __builtin_trap() /* STUB: not implemented */; }
}

extern Hoard::HoardHeapType * getMainHoardHeap();

static pthread_key_t theHeapKey;
static pthread_once_t key_once = PTHREAD_ONCE_INIT;

//----------------------------------------------------------------------
// Fast TLS slot access (mimalloc-style optimization)
//
// On macOS, __thread variables go through _tlv_get_addr which is slow.
// Instead, we directly access an unused pthread TLS slot (slot 89).
// This gives us a single memory load instead of a function call.
//
// The accessors (hoardGetTlsHeap/hoardSetTlsHeap) and the inline
// getCustomHeap() fast path live in hoard/mactlsfast.h so that every
// caller (notably the malloc/free entry points in libhoard.cpp) can
// inline them; only the first-access slow path lives here.
//----------------------------------------------------------------------

static inline TheCustomHeapType* getTlsHeap() { __builtin_trap() /* STUB: not implemented */; }

static inline void setTlsHeap(TheCustomHeapType* value) { __builtin_trap() /* STUB: not implemented */; }

// Called when the thread goes away. This clears out the TLAB and then
// reclaims the memory allocated to hold it. It also clears both TLS
// locations so explicit pthread_exit cleanup and pthread-key cleanup do
// not run twice for the same thread.
static void destroyThatHeap(TheCustomHeapType * heap) { __builtin_trap() /* STUB: not implemented */; }

static void deleteThatHeap(void * p) { __builtin_trap() /* STUB: not implemented */; }

static void make_heap_key() { __builtin_trap() /* STUB: not implemented */; }

static bool initializedTSD = false;

static bool initTSD() { __builtin_trap() /* STUB: not implemented */; }

bool isCustomHeapInitialized() { __builtin_trap() /* STUB: not implemented */; }

static TheCustomHeapType * initializeCustomHeap() { __builtin_trap() /* STUB: not implemented */; }

// Slow path for the inline getCustomHeap() in mactlsfast.h:
// first access on this thread, initialize.
TheCustomHeapType * hoardSlowGetCustomHeap() { __builtin_trap() /* STUB: not implemented */; }


//
// Intercept thread creation and destruction to flush the TLABs.
//


extern "C" {
  typedef void * (*threadFunctionType)(void * arg);
}

// A special routine we call on explicit pthread_exit and on normal returns
// from the wrapper. Threads not created through our wrapper are cleaned by
// the pthread-key destructor above.
static void exitRoutine() { __builtin_trap() /* STUB: not implemented */; }

extern "C" {
  static inline void * startMeUp(void * a) { __builtin_trap() /* STUB: not implemented */; }
}


extern volatile bool anyThreadCreated;


// Intercept thread creation. We need this to first associate
// a heap with the thread and instantiate the thread-specific heap
// (TLAB).  When the thread ends, we relinquish the assigned heap and
// free up the TLAB.


extern "C" void xxpthread_exit(void * value_ptr) { __builtin_trap() /* STUB: not implemented */; }

extern "C" int xxpthread_create(pthread_t *thread,
                                const pthread_attr_t *attr,
                                void * (*start_routine)(void *),
                                void * arg) { __builtin_trap() /* STUB: not implemented */; }


MAC_INTERPOSE(xxpthread_create, pthread_create);
MAC_INTERPOSE(xxpthread_exit, pthread_exit);

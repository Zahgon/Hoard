/*

  The Hoard Multiprocessor Memory Allocator
  www.hoard.org

  Author: Emery Berger, http://www.emeryberger.com
  Copyright (c) 1998-2020 Emery Berger

  See the LICENSE file at the top-level directory of this
  distribution and at http://github.com/emeryberger/Hoard.

*/

/*
 * This file leverages compiler support for thread-local variables for
 * access to thread-local heaps, when available. It also intercepts
 * thread completions to flush these local heaps, returning any unused
 * memory to the global Hoard heap. On Windows, this happens in
 * DllMain. On Unix platforms, we interpose our own versions of
 * pthread_create and pthread_exit.
 */

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-variable"
#pragma clang diagnostic ignored "-Wunused-value"
#endif

// For now, we only use thread-local variables (__thread) for certain
// compilers and systems.

// Compute the version of gcc we're compiling with (if any).
#define GCC_VERSION (__GNUC__ * 10000	    \
                     + __GNUC_MINOR__ * 100 \
                     + __GNUC_PATCHLEVEL__)

  //      !defined(__APPLE__))

#if (((defined(GCC_VERSION) && (GCC_VERSION >= 30300)) &&	\
      !defined(__SVR4))						\
  && !defined(__APPLE__) \
     || defined(__SUNPRO_CC)					\
     || defined(__FreeBSD__))
#define USE_THREAD_KEYWORD 1
#endif

#if !defined(USE_THREAD_KEYWORD)
#include <pthread.h>
#endif

#if defined(__SVR4) || defined(__FreeBSD__) || defined(__NetBSD__)
#include <dlfcn.h>
#endif

#include <unistd.h>
#include <new>
#include <utility>
#include <iostream>


#include "hoard/hoardtlab.h"

// Required by the replacement printf library (https://github.com/emeryberger/printf)
extern "C" {
  void _putchar(char ch) { __builtin_trap() /* STUB: not implemented */; }
}

extern Hoard::HoardHeapType * getMainHoardHeap();

#if defined(USE_THREAD_KEYWORD)

// Thread-specific buffers and pointers to hold the TLAB.

// Optimization to accelerate thread-local access. This precludes the
// use of Hoard in a dlopen module, but is MUCH faster.

#if !defined(INITIAL_EXEC_ATTR)
#if !defined(__APPLE__)
#define INITIAL_EXEC_ATTR __attribute__((tls_model ("initial-exec")))
#else
#define INITIAL_EXEC_ATTR
#endif
#endif

#define BUFFER_SIZE (sizeof(TheCustomHeapType) / sizeof(double) + 1)

static __thread double tlabBuffer[BUFFER_SIZE] INITIAL_EXEC_ATTR;
// Exported for inline TLS access in inlinetls.h
__thread TheCustomHeapType * theTLAB INITIAL_EXEC_ATTR = nullptr;

// Initialize the TLAB - exported for inlinetls.h cold path.

TheCustomHeapType * initializeCustomHeap() __attribute__((constructor));

TheCustomHeapType * initializeCustomHeap() { __builtin_trap() /* STUB: not implemented */; }

// Get the TLAB.

bool isCustomHeapInitialized() { __builtin_trap() /* STUB: not implemented */; }

TheCustomHeapType * getCustomHeap() { __builtin_trap() /* STUB: not implemented */; }



#else // !defined(USE_THREAD_KEYWORD)



static pthread_key_t theHeapKey;
static pthread_once_t key_once = PTHREAD_ONCE_INIT;

// Called when the thread goes away.  This function clears out the
// TLAB and then reclaims the memory allocated to hold it.

static void deleteThatHeap(void * p) { __builtin_trap() /* STUB: not implemented */; }

static void make_heap_key() { __builtin_trap() /* STUB: not implemented */; }

static void initTSD() __attribute__((constructor));

static bool initializedTSD = false;

static void initTSD() { __builtin_trap() /* STUB: not implemented */; }

bool isCustomHeapInitialized() { __builtin_trap() /* STUB: not implemented */; }

static TheCustomHeapType * initializeCustomHeap() { __builtin_trap() /* STUB: not implemented */; }

TheCustomHeapType * getCustomHeap() { __builtin_trap() /* STUB: not implemented */; }

#endif


//
// Intercept thread creation and destruction to flush the TLABs.
//

extern "C" {
  typedef void * (*threadFunctionType)(void * arg);

  typedef
  int (*pthread_create_function)(pthread_t *thread,
                                 const pthread_attr_t *attr,
                                 threadFunctionType start_routine,
                                 void *arg);

  typedef
  void (*pthread_exit_function)(void * arg);
}


// A special routine we call on thread exit to free up some resources.
static void exitRoutine() { __builtin_trap() /* STUB: not implemented */; }

extern "C" {
  static inline void * startMeUp(void * a) { __builtin_trap() /* STUB: not implemented */; }
}

extern volatile bool anyThreadCreated;


// Intercept thread creation. We need this to first associate
// a heap with the thread and instantiate the thread-specific heap
// (TLAB).  When the thread ends, we relinquish the assigned heap and
// free up the TLAB.

#if defined(__SVR4)

extern "C" {
  typedef
  int (*thr_create_function)(void * stack_base,
                             size_t stack_size,
                             void * (*start_routine)(void *),
                             void * arg,
                             long flags,
                             thread_t * new_thread_id);

  typedef
  void (*thr_exit_function)(void * arg);

}

extern "C" int thr_create (void * stack_base,
                           size_t stack_size,
                           void * (*start_routine)(void *),
                           void * arg,
                           long flags,
                           thread_t * new_tid) { __builtin_trap() /* STUB: not implemented */; }


extern "C" void thr_exit (void * value_ptr) { __builtin_trap() /* STUB: not implemented */; }

#endif


#if defined(__APPLE__)
// #error "This file should not be used on Mac OS platforms."
#else

extern "C" void pthread_exit (void *value_ptr) { __builtin_trap() /* STUB: not implemented */; }

extern "C" int pthread_create (pthread_t *thread,
                               const pthread_attr_t *attr,
                               void * (*start_routine)(void *),
                               void * arg)
#if !defined(__SUNPRO_CC) && !defined(__APPLE__) && !defined(__FreeBSD__) && !defined(__NetBSD__) && !defined(__MUSL__)
  throw ()
#endif
{
  // Force initialization of the TLAB before our first thread is created.
  static volatile TheCustomHeapType * t = initializeCustomHeap();

#if defined(__linux__) || defined(__APPLE__)
  char fname[] = "pthread_create";
#else
  char fname[] = "_pthread_create";
#endif

  // A pointer to the library version of pthread_create.
  static auto real_pthread_create =
    reinterpret_cast<pthread_create_function>
    (reinterpret_cast<intptr_t>(dlsym(RTLD_NEXT, fname)));

  anyThreadCreated = true;

  auto * args =
    // new (_heap.malloc(sizeof(pair<threadFunctionType, void*>)))
    new
    pair<threadFunctionType, void *> (start_routine, arg);

  int result = (*real_pthread_create)(thread, attr, startMeUp, args);

  return result;
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#endif



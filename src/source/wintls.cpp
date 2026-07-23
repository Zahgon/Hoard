// -*- C++ -*-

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
#if defined(_WIN32)

#include <new>

#pragma warning(disable: 4447) // Disable weird warning about threading model.

// Windows TLS functions.

#include "VERSION.h"

#define versionMessage "Using the Hoard memory allocator (http://www.hoard.org), version " HOARD_VERSION_STRING "\n"

#include "hoardheap.h"
#include "hoardtlab.h"

using namespace Hoard;

// Required by the replacement printf library (https://github.com/emeryberger/printf)
extern "C" {
  void _putchar(char ch) { __builtin_trap() /* STUB: not implemented */; }
}

#define USE_DECLSPEC_THREADLOCAL 0

#if USE_DECLSPEC_THREADLOCAL
__declspec(thread) TheCustomHeapType * threadLocalHeap = NULL;
#else
DWORD LocalTLABIndex = TLS_OUT_OF_INDEXES;
#endif

extern HoardHeapType * getMainHoardHeap();

static TheCustomHeapType * initializeCustomHeap()
{ __builtin_trap() /* STUB: not implemented */; }

bool isCustomHeapInitialized() { __builtin_trap() /* STUB: not implemented */; }

// Track if TLS is ready (set in DLL_PROCESS_ATTACH after TlsAlloc)
static bool g_tlsReady = false;

TheCustomHeapType * getCustomHeap() { __builtin_trap() /* STUB: not implemented */; }

// alloc8 library provides these initialization functions
extern "C" void InitializeAlloc8();
extern "C" void FinalizeAlloc8();


//
// Intercept thread creation and destruction to flush the TLABs.
//

#include <iostream>
using namespace std;

// example usage: debugMessage(L"Hello, world.\n");
void debugMessage(const wchar_t * lpBuff) { __builtin_trap() /* STUB: not implemented */; }

extern "C" void _CRT_INIT();

extern "C" {

  BOOL APIENTRY DllMain (HANDLE hinstDLL,
			 DWORD fdwReason,
			 LPVOID lpreserved)
  { __builtin_trap() /* STUB: not implemented */; }
}

#endif // _WIN32

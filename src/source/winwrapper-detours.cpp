/* -*- C++ -*- */

/*
 * @file winwrapper-detours.cpp
 * @brief  Replaces malloc family on Windows using Microsoft Detours.
 * @author Emery Berger <http://www.emeryberger.org>
 * @note   Copyright (C) 2011-2024 by Emery Berger.
 *
 * This implementation uses Microsoft Detours for function interposition,
 * replacing the manual x86 code patching approach in winwrapper.cpp.
 *
 * Detours provides:
 * - Thread-safe transaction-based hooking
 * - Proper trampolines for calling original functions
 * - Better handling of edge cases (hot-patching, etc.)
 * - Support for both 32-bit and 64-bit
 */

#include <windows.h>
#include <errno.h>
#include <psapi.h>
#include <stdio.h>
#include <tchar.h>
#include <new>

// Microsoft Detours header
#include <detours.h>

#pragma comment(lib, "detours.lib")

extern "C" {
  void * xxmalloc(size_t);
  void   xxfree(void *);
  size_t xxmalloc_usable_size(void *);
  void   xxmalloc_lock(void);
  void   xxmalloc_unlock(void);
}

//
// Foreign Pointer Handling
//
// When Hoard is injected via Detours, the target program may have allocated
// memory BEFORE our hooks were installed. These "foreign" pointers must be
// handled gracefully to avoid crashes.
//
// OPTIMIZATION: After initialization completes, we skip the expensive SEH check
// since all new allocations go through Hoard. Only use SEH during the
// initialization window when foreign pointers may exist.
//

// Set to true after InitializeWinWrapper completes - enables fast path
static volatile bool g_initComplete = false;

// Get the usable size of a pointer safely. Returns 0 for foreign pointers.
// Uses SEH to catch access violations when reading superblock headers
// for pointers that weren't allocated by Hoard.
static size_t SafeGetHoardSize(void * ptr) { __builtin_trap() /* STUB: not implemented */; }

// Check if a pointer was allocated by Hoard
static inline bool IsHoardPointer(void * ptr) { __builtin_trap() /* STUB: not implemented */; }

#ifdef _DEBUG
#error "This library must be compiled in release mode."
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#if (_WIN32_WINNT < 0x0500)
#define _WIN32_WINNT 0x0500
#endif

#pragma inline_depth(255)

#pragma warning(disable: 4273)
#pragma warning(disable: 4098)
#pragma warning(disable: 4355)
#pragma warning(disable: 4074)

//
// Original function pointers (trampolines)
//

// C++ operators - 64-bit mangled names
static void * (WINAPI * Real_new_64)(size_t) = nullptr;
static void * (WINAPI * Real_new_array_64)(size_t) = nullptr;
static void   (WINAPI * Real_delete_64)(void *) = nullptr;
static void   (WINAPI * Real_delete_array_64)(void *) = nullptr;

// C++ operators - 32-bit mangled names
static void * (WINAPI * Real_new_32)(size_t) = nullptr;
static void * (WINAPI * Real_new_array_32)(size_t) = nullptr;
static void   (WINAPI * Real_delete_32)(void *) = nullptr;
static void   (WINAPI * Real_delete_array_32)(void *) = nullptr;

// C++ nothrow variants
static void * (WINAPI * Real_new_nothrow)(size_t, const std::nothrow_t&) = nullptr;
static void * (WINAPI * Real_new_array_nothrow)(size_t, const std::nothrow_t&) = nullptr;
static void   (WINAPI * Real_delete_nothrow)(void *, const std::nothrow_t&) = nullptr;
static void   (WINAPI * Real_delete_array_nothrow)(void *, const std::nothrow_t&) = nullptr;

// Standard C allocation functions
static void * (__cdecl * Real_malloc)(size_t) = nullptr;
static void   (__cdecl * Real_free)(void *) = nullptr;
static void * (__cdecl * Real_calloc)(size_t, size_t) = nullptr;
static void * (__cdecl * Real_realloc)(void *, size_t) = nullptr;
static size_t (__cdecl * Real_msize)(void *) = nullptr;
static void * (__cdecl * Real_expand)(void *, size_t) = nullptr;
static void * (__cdecl * Real_recalloc)(void *, size_t, size_t) = nullptr;
static char * (__cdecl * Real_strdup)(const char *) = nullptr;

// CRT internal variants
static void * (__cdecl * Real_malloc_base)(size_t) = nullptr;
static void * (__cdecl * Real_malloc_crt)(size_t) = nullptr;
static void   (__cdecl * Real_free_base)(void *) = nullptr;
static void   (__cdecl * Real_free_crt)(void *) = nullptr;
static void * (__cdecl * Real_realloc_base)(void *, size_t) = nullptr;
static void * (__cdecl * Real_realloc_crt)(void *, size_t) = nullptr;
static void * (__cdecl * Real_calloc_base)(size_t, size_t) = nullptr;
static void * (__cdecl * Real_calloc_crt)(size_t, size_t) = nullptr;

// Debug CRT functions
static void * (__cdecl * Real_malloc_dbg)(size_t, int, const char *, int) = nullptr;
static void   (__cdecl * Real_free_dbg)(void *, int) = nullptr;
static void * (__cdecl * Real_realloc_dbg)(void *, size_t, int, const char *, int) = nullptr;
static void * (__cdecl * Real_calloc_dbg)(size_t, size_t, int, const char *, int) = nullptr;
static size_t (__cdecl * Real_msize_dbg)(void *, int) = nullptr;
static void * (__cdecl * Real_expand_dbg)(void *, size_t, int, const char *, int) = nullptr;
static void * (__cdecl * Real_recalloc_dbg)(void *, size_t, size_t, int, const char *, int) = nullptr;

// Windows Heap API
static LPVOID (WINAPI * Real_HeapAlloc)(HANDLE, DWORD, SIZE_T) = nullptr;
static BOOL   (WINAPI * Real_HeapFree)(HANDLE, DWORD, LPVOID) = nullptr;
static LPVOID (WINAPI * Real_HeapReAlloc)(HANDLE, DWORD, LPVOID, SIZE_T) = nullptr;
static SIZE_T (WINAPI * Real_HeapSize)(HANDLE, DWORD, LPCVOID) = nullptr;
static SIZE_T (WINAPI * Real_HeapCompact)(HANDLE, DWORD) = nullptr;
static BOOL   (WINAPI * Real_HeapValidate)(HANDLE, DWORD, LPCVOID) = nullptr;
static BOOL   (WINAPI * Real_HeapWalk)(HANDLE, LPPROCESS_HEAP_ENTRY) = nullptr;

// RTL Heap API (ntdll.dll)
static PVOID  (NTAPI * Real_RtlAllocateHeap)(PVOID, ULONG, SIZE_T) = nullptr;
static BOOLEAN(NTAPI * Real_RtlFreeHeap)(PVOID, ULONG, PVOID) = nullptr;
static ULONG  (NTAPI * Real_RtlSizeHeap)(PVOID, ULONG, PVOID) = nullptr;

// Exit functions
static void   (__cdecl * Real_exit)(int) = nullptr;
static void   (__cdecl * Real__exit)(int) = nullptr;
static int    (__cdecl * Real_atexit)(void (*)(void)) = nullptr;
static _onexit_t (__cdecl * Real__onexit)(_onexit_t) = nullptr;
static void   (__cdecl * Real__cexit)(void) = nullptr;
static void   (__cdecl * Real__c_exit)(void) = nullptr;

//
// Exit function handling
//

static const int MAX_EXIT_FUNCTIONS = 2048;
static _onexit_t exitFunctions[MAX_EXIT_FUNCTIONS];
static int exitFunctionsRegistered = 0;

static void executeRegisteredFunctions() { __builtin_trap() /* STUB: not implemented */; }

//
// Replacement functions (detours)
//

// Debug: Uncomment HOARD_VERIFY_DELAY to add artificial delay for verification
// #define HOARD_VERIFY_DELAY 1

#ifdef HOARD_VERIFY_DELAY
static volatile long g_allocCount = 0;
#endif

static void * __cdecl Detour_malloc(size_t sz) { __builtin_trap() /* STUB: not implemented */; }

static void __cdecl Detour_free(void * ptr) { __builtin_trap() /* STUB: not implemented */; }

static void * __cdecl Detour_calloc(size_t num, size_t size) { __builtin_trap() /* STUB: not implemented */; }

static void * __cdecl Detour_realloc(void * ptr, size_t sz) { __builtin_trap() /* STUB: not implemented */; }

static size_t __cdecl Detour_msize(void * ptr) { __builtin_trap() /* STUB: not implemented */; }

static void * __cdecl Detour_expand(void * ptr, size_t newSize) { __builtin_trap() /* STUB: not implemented */; }

static void * __cdecl Detour_recalloc(void * memblock, size_t num, size_t size) { __builtin_trap() /* STUB: not implemented */; }

static char * __cdecl Detour_strdup(const char * s) { __builtin_trap() /* STUB: not implemented */; }

// Debug variants
static void * __cdecl Detour_malloc_dbg(size_t size, int blockType, const char * filename, int linenumber) { __builtin_trap() /* STUB: not implemented */; }

static void __cdecl Detour_free_dbg(void * userData, int blockType) { __builtin_trap() /* STUB: not implemented */; }

static void * __cdecl Detour_realloc_dbg(void * userData, size_t newSize, int blockType, const char * filename, int linenumber) { __builtin_trap() /* STUB: not implemented */; }

static void * __cdecl Detour_calloc_dbg(size_t num, size_t size, int blockType, const char * filename, int linenumber) { __builtin_trap() /* STUB: not implemented */; }

static size_t __cdecl Detour_msize_dbg(void * userData, int blockType) { __builtin_trap() /* STUB: not implemented */; }

static void * __cdecl Detour_expand_dbg(void * userData, size_t newSize, int blockType, const char * filename, int linenumber) { __builtin_trap() /* STUB: not implemented */; }

static void * __cdecl Detour_recalloc_dbg(void * memblock, size_t num, size_t size, int blockType, const char * filename, int linenumber) { __builtin_trap() /* STUB: not implemented */; }

// Windows Heap API replacements
static LPVOID WINAPI Detour_HeapAlloc(HANDLE hHeap, DWORD dwFlags, SIZE_T dwBytes) { __builtin_trap() /* STUB: not implemented */; }

static BOOL WINAPI Detour_HeapFree(HANDLE hHeap, DWORD dwFlags, LPVOID lpMem) { __builtin_trap() /* STUB: not implemented */; }

static LPVOID WINAPI Detour_HeapReAlloc(HANDLE hHeap, DWORD dwFlags, LPVOID lpMem, SIZE_T dwBytes) { __builtin_trap() /* STUB: not implemented */; }

static SIZE_T WINAPI Detour_HeapSize(HANDLE hHeap, DWORD dwFlags, LPCVOID lpMem) { __builtin_trap() /* STUB: not implemented */; }

static SIZE_T WINAPI Detour_HeapCompact(HANDLE hHeap, DWORD dwFlags) { __builtin_trap() /* STUB: not implemented */; }

static BOOL WINAPI Detour_HeapValidate(HANDLE hHeap, DWORD dwFlags, LPCVOID lpMem) { __builtin_trap() /* STUB: not implemented */; }

static BOOL WINAPI Detour_HeapWalk(HANDLE hHeap, LPPROCESS_HEAP_ENTRY lpEntry) { __builtin_trap() /* STUB: not implemented */; }

// RTL Heap API replacements
static PVOID NTAPI Detour_RtlAllocateHeap(PVOID HeapHandle, ULONG Flags, SIZE_T Size) { __builtin_trap() /* STUB: not implemented */; }

static BOOLEAN NTAPI Detour_RtlFreeHeap(PVOID HeapHandle, ULONG Flags, PVOID HeapBase) { __builtin_trap() /* STUB: not implemented */; }

static ULONG NTAPI Detour_RtlSizeHeap(PVOID HeapHandle, ULONG Flags, PVOID MemoryPointer) { __builtin_trap() /* STUB: not implemented */; }

// Exit function replacements
static void __cdecl Detour_exit(int status) { __builtin_trap() /* STUB: not implemented */; }

static void __cdecl Detour__exit(int status) { __builtin_trap() /* STUB: not implemented */; }

static int __cdecl Detour_atexit(void (*fn)(void)) { __builtin_trap() /* STUB: not implemented */; }

static _onexit_t __cdecl Detour__onexit(_onexit_t fn) { __builtin_trap() /* STUB: not implemented */; }

static void __cdecl Detour__cexit() { __builtin_trap() /* STUB: not implemented */; }

static void __cdecl Detour__c_exit() { __builtin_trap() /* STUB: not implemented */; }

//
// Helper structure for detour attachment
//

struct DetourEntry {
  const char * name;
  void ** ppOriginal;
  void * pDetour;
  bool attached;
};

//
// Attach a single detour for a function from a module
//
static bool AttachDetour(HMODULE hModule, DetourEntry * entry) { __builtin_trap() /* STUB: not implemented */; }

//
// Detach a single detour
//
static void DetachDetour(DetourEntry * entry) { __builtin_trap() /* STUB: not implemented */; }

//
// Global detour entries
//

#define DETOUR_ENTRY(name, detour) { #name, (void **)&Real_##name, (void *)detour, false }
#define DETOUR_ENTRY_MANGLED(mangledName, realPtr, detour) { mangledName, (void **)&realPtr, (void *)detour, false }

static DetourEntry g_CRTDetours[] = {
  // Standard C allocation
  DETOUR_ENTRY(malloc, Detour_malloc),
  DETOUR_ENTRY(free, Detour_free),
  DETOUR_ENTRY(calloc, Detour_calloc),
  DETOUR_ENTRY(realloc, Detour_realloc),
  DETOUR_ENTRY_MANGLED("_msize", Real_msize, Detour_msize),
  DETOUR_ENTRY_MANGLED("_expand", Real_expand, Detour_expand),
  DETOUR_ENTRY_MANGLED("_recalloc", Real_recalloc, Detour_recalloc),
  DETOUR_ENTRY(strdup, Detour_strdup),

  // CRT internal variants
  DETOUR_ENTRY_MANGLED("_malloc_base", Real_malloc_base, Detour_malloc),
  DETOUR_ENTRY_MANGLED("_malloc_crt", Real_malloc_crt, Detour_malloc),
  DETOUR_ENTRY_MANGLED("_free_base", Real_free_base, Detour_free),
  DETOUR_ENTRY_MANGLED("_free_crt", Real_free_crt, Detour_free),
  DETOUR_ENTRY_MANGLED("_realloc_base", Real_realloc_base, Detour_realloc),
  DETOUR_ENTRY_MANGLED("_realloc_crt", Real_realloc_crt, Detour_realloc),
  DETOUR_ENTRY_MANGLED("_calloc_base", Real_calloc_base, Detour_calloc),
  DETOUR_ENTRY_MANGLED("_calloc_crt", Real_calloc_crt, Detour_calloc),

  // Debug CRT
  DETOUR_ENTRY_MANGLED("_malloc_dbg", Real_malloc_dbg, Detour_malloc_dbg),
  DETOUR_ENTRY_MANGLED("_free_dbg", Real_free_dbg, Detour_free_dbg),
  DETOUR_ENTRY_MANGLED("_realloc_dbg", Real_realloc_dbg, Detour_realloc_dbg),
  DETOUR_ENTRY_MANGLED("_calloc_dbg", Real_calloc_dbg, Detour_calloc_dbg),
  DETOUR_ENTRY_MANGLED("_msize_dbg", Real_msize_dbg, Detour_msize_dbg),
  DETOUR_ENTRY_MANGLED("_expand_dbg", Real_expand_dbg, Detour_expand_dbg),
  DETOUR_ENTRY_MANGLED("_recalloc_dbg", Real_recalloc_dbg, Detour_recalloc_dbg),

  // NOTE: Exit functions are NOT intercepted - they cause intermittent hangs
  // and are not needed for memory allocation replacement.

  // C++ operators - 64-bit
  DETOUR_ENTRY_MANGLED("??2@YAPEAX_K@Z", Real_new_64, Detour_malloc),          // operator new(size_t)
  DETOUR_ENTRY_MANGLED("??_U@YAPEAX_K@Z", Real_new_array_64, Detour_malloc),   // operator new[](size_t)
  DETOUR_ENTRY_MANGLED("??3@YAXPEAX@Z", Real_delete_64, Detour_free),          // operator delete(void*)
  DETOUR_ENTRY_MANGLED("??_V@YAXPEAX@Z", Real_delete_array_64, Detour_free),   // operator delete[](void*)

  // C++ operators - 32-bit
  DETOUR_ENTRY_MANGLED("??2@YAPAXI@Z", Real_new_32, Detour_malloc),            // operator new(unsigned int)
  DETOUR_ENTRY_MANGLED("??_U@YAPAXI@Z", Real_new_array_32, Detour_malloc),     // operator new[](unsigned int)
  DETOUR_ENTRY_MANGLED("??3@YAXPAX@Z", Real_delete_32, Detour_free),           // operator delete(void*)
  DETOUR_ENTRY_MANGLED("??_V@YAXPAX@Z", Real_delete_array_32, Detour_free),    // operator delete[](void*)
};

static DetourEntry g_KernelDetours[] = {
  // Windows Heap API
  DETOUR_ENTRY(HeapAlloc, Detour_HeapAlloc),
  DETOUR_ENTRY(HeapFree, Detour_HeapFree),
  DETOUR_ENTRY(HeapReAlloc, Detour_HeapReAlloc),
  DETOUR_ENTRY(HeapSize, Detour_HeapSize),
  DETOUR_ENTRY(HeapCompact, Detour_HeapCompact),
  DETOUR_ENTRY(HeapValidate, Detour_HeapValidate),
  DETOUR_ENTRY(HeapWalk, Detour_HeapWalk),
};

static DetourEntry g_NtdllDetours[] = {
  // RTL Heap API
  DETOUR_ENTRY(RtlAllocateHeap, Detour_RtlAllocateHeap),
  DETOUR_ENTRY(RtlFreeHeap, Detour_RtlFreeHeap),
  DETOUR_ENTRY(RtlSizeHeap, Detour_RtlSizeHeap),
};

//
// Install all detours
//
static bool InstallDetours() { __builtin_trap() /* STUB: not implemented */; }

//
// Remove all detours
//
static void RemoveDetours() { __builtin_trap() /* STUB: not implemented */; }

//
// Public API called from wintls.cpp
//

extern "C" void InitializeWinWrapper() { __builtin_trap() /* STUB: not implemented */; }

extern "C" void FinalizeWinWrapper() { __builtin_trap() /* STUB: not implemented */; }

//
// DLL export for reference (prevents linker from stripping)
//
extern "C" __declspec(dllexport) int ReferenceWinWrapperStub;

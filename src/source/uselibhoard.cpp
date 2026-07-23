/* -*- C++ -*- */

/*

  The Hoard Multiprocessor Memory Allocator
  www.hoard.org

  Author: Emery Berger, http://www.emeryberger.com
  Copyright (c) 1998-2020 Emery Berger

  See the LICENSE file at the top-level directory of this
  distribution and at http://github.com/emeryberger/Hoard.

*/

// Link this code with your executable to use winhoard.

#if defined(_WIN32)

#include <windows.h>
//#include <iostream>

#if defined(_WIN64)
#pragma comment(linker, "/include:ReferenceHoard")
#else
#pragma comment(linker, "/include:_ReferenceHoard")
#endif

extern "C" {

  __declspec(dllimport) int ReferenceWinWrapperStub;
  
  void ReferenceHoard()
  { __builtin_trap() /* STUB: not implemented */; }

}

#endif

/*

  The Hoard Multiprocessor Memory Allocator
  www.hoard.org

  Author: Emery Berger, http://www.emeryberger.com
  Copyright (c) 1998-2020 Emery Berger

  See the LICENSE file at the top-level directory of this
  distribution and at http://github.com/emeryberger/Hoard.

*/

#include "dynamichashtable.h"

#include <iostream>
#include <sstream>

using namespace std;

//#include "heaplayers.h"
using namespace HL;

class Item {
public:

  Item()
    : _hash (0)
  { __builtin_trap() /* STUB: not implemented */; }

  Item (unsigned long value,
	string s)
    : _hash (value),
      _str (s)
  { __builtin_trap() /* STUB: not implemented */; }

  unsigned long hashCode() const { __builtin_trap() /* STUB: not implemented */; }

  const string& getString() const { __builtin_trap() /* STUB: not implemented */; }

private:
  unsigned long _hash;
  string _str;
};

int
main()
{ __builtin_trap() /* STUB: not implemented */; }

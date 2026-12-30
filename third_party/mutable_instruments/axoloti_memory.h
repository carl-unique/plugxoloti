// Stands in for the header of the same name in the firmware, which only says in which memory of the board to put things.
// CMakeLists.txt also puts it in front of every file for Microsoft's compiler, which does not know __attribute__.
#pragma once
#ifdef _MSC_VER
 #define __attribute__(x)
#endif

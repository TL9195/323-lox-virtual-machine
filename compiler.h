#ifndef clox_compiler_h
#define clox_compiler_h

#include "chunk.h"
#include "table.h"

/*
Compile source into chunk.
Returns true on success.
vm_strings / vm_objects are passed through to string allocation. 
*/
bool compile(const char* source, Chunk* chunk,
             Table* vm_strings, Obj** vm_objects);

#endif

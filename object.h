#ifndef clox_object_h
#define clox_object_h

#include "common.h"
#include "value.h"
#include "table.h"

/* FNV-1a hash for string interning */
static inline uint32_t hashString(const char* key, int length) {
    uint32_t hash = 2166136261u;
    for (int i = 0; i < length; i++) {
        hash ^= (uint8_t)key[i];
        hash *= 16777619;
    }
    return hash;
}

/* 
Allocate a string.
'vm_strings' is the global intern table pointer supplied by the VM.
*/
ObjString* allocateString(Table* vm_strings, Obj** objects,
                          char* chars, int length, uint32_t hash);

ObjString* copyString(Table* vm_strings, Obj** objects,
                      const char* chars, int length);

ObjString* takeString(Table* vm_strings, Obj** objects,
                      char* chars, int length);

void freeObjects(Obj* objects);

#endif

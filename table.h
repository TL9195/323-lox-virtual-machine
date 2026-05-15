#ifndef clox_table_h
#define clox_table_h

#include "common.h"
#include "value.h"

/*
Open-addressing hash table with linear probing.
Keys are always interned ObjString*. 
*/

typedef struct {
    ObjString* key;
    Value      value;
} Entry;

typedef struct {
    int    count;
    int    capacity;
    Entry* entries;
} Table;

void  initTable(Table* table);
void  freeTable(Table* table);
bool  tableGet(Table* table, ObjString* key, Value* out);
bool  tableSet(Table* table, ObjString* key, Value value);
bool  tableDelete(Table* table, ObjString* key);
void  tableAddAll(Table* from, Table* to);

/* Used by string interning: find a string with matching content */
ObjString* tableFindString(Table* table,
                           const char* chars, int length, uint32_t hash);

#endif

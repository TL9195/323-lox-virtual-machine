#ifndef clox_value_h
#define clox_value_h

#include "common.h"

/* Forward declarations */
typedef struct ObjString ObjString;
typedef struct Obj Obj;

/* Value types */
typedef enum {
    VAL_BOOL,
    VAL_NIL,
    VAL_NUMBER,
    VAL_OBJ,   /* heap-allocated: strings */
} ValueType;

/* Object types (heap) */
typedef enum {
    OBJ_STRING,
} ObjType;

struct Obj {
    ObjType type;
    struct Obj* next;   /* intrusive linked list for GC */
};

struct ObjString {
    Obj obj;
    int length;
    char* chars;
    uint32_t hash;      /* cached FNV-1a hash for interning */
};

/* Tagged union Value */
typedef struct {
    ValueType type;
    union {
        bool   boolean;
        double number;
        Obj*   obj;
    } as;
} Value;

/* Constructors */
#define BOOL_VAL(v)     ((Value){VAL_BOOL,   {.boolean = (v)}})
#define NIL_VAL         ((Value){VAL_NIL,    {.number  = 0}})
#define NUMBER_VAL(v)   ((Value){VAL_NUMBER, {.number  = (v)}})
#define OBJ_VAL(o)      ((Value){VAL_OBJ,   {.obj     = (Obj*)(o)}})

/* Type checks */
#define IS_BOOL(v)      ((v).type == VAL_BOOL)
#define IS_NIL(v)       ((v).type == VAL_NIL)
#define IS_NUMBER(v)    ((v).type == VAL_NUMBER)
#define IS_OBJ(v)       ((v).type == VAL_OBJ)
#define IS_STRING(v)    (IS_OBJ(v) && AS_OBJ(v)->type == OBJ_STRING)

/* Accessors */
#define AS_BOOL(v)      ((v).as.boolean)
#define AS_NUMBER(v)    ((v).as.number)
#define AS_OBJ(v)       ((v).as.obj)
#define AS_STRING(v)    ((ObjString*)AS_OBJ(v))
#define AS_CSTRING(v)   (AS_STRING(v)->chars)

/* Dynamic array of Values (constant pool) */
typedef struct {
    int count;
    int capacity;
    Value* values;
} ValueArray;

void initValueArray(ValueArray* array);
void writeValueArray(ValueArray* array, Value value);
void freeValueArray(ValueArray* array);
void printValue(Value value);
bool valuesEqual(Value a, Value b);

#endif

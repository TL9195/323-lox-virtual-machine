#include "value.h"
#include "object.h"

void initValueArray(ValueArray* array) {
    array->count    = 0;
    array->capacity = 0;
    array->values   = NULL;
}

void writeValueArray(ValueArray* array, Value value) {
    if (array->capacity < array->count + 1) {
        int old = array->capacity;
        array->capacity = old < 8 ? 8 : old * 2;
        array->values   = realloc(array->values, sizeof(Value) * array->capacity);
    }
    array->values[array->count++] = value;
}

void freeValueArray(ValueArray* array) {
    free(array->values);
    initValueArray(array);
}

void printValue(Value value) {
    switch (value.type) {
        case VAL_BOOL:   printf(AS_BOOL(value) ? "true" : "false"); break;
        case VAL_NIL:    printf("nil");                              break;
        case VAL_NUMBER: printf("%g", AS_NUMBER(value));             break;
        case VAL_OBJ:
            if (IS_STRING(value)) printf("%s", AS_CSTRING(value));
            break;
    }
}

bool valuesEqual(Value a, Value b) {
    if (a.type != b.type) return false;
    switch (a.type) {
        case VAL_BOOL:   return AS_BOOL(a) == AS_BOOL(b);
        case VAL_NIL:    return true;
        case VAL_NUMBER: return AS_NUMBER(a) == AS_NUMBER(b);
        /* String interning: pointer equality is sufficient */
        case VAL_OBJ:    return AS_OBJ(a) == AS_OBJ(b);
        default:         return false;
    }
}

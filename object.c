#include "object.h"

/* Register an object in the VM's intrusive linked list */
static void trackObject(Obj** objects, Obj* obj) {
    obj->next = *objects;
    *objects  = obj;
}

ObjString* allocateString(Table* vm_strings, Obj** objects,
                          char* chars, int length, uint32_t hash) {
    /* Check intern table first (O(1) pointer equality after this) */
    ObjString* interned = tableFindString(vm_strings, chars, length, hash);
    if (interned != NULL) {
        free(chars);   /* discard the duplicate */
        return interned;
    }

    ObjString* str = malloc(sizeof(ObjString));
    str->obj.type  = OBJ_STRING;
    str->obj.next  = NULL;
    str->chars     = chars;
    str->length    = length;
    str->hash      = hash;

    trackObject(objects, (Obj*)str);

    /* Intern it – value is NIL */
    tableSet(vm_strings, str, NIL_VAL);
    return str;
}

/* Copy an externally-owned char* into a fresh heap allocation. */
ObjString* copyString(Table* vm_strings, Obj** objects,
                      const char* chars, int length) {
    uint32_t hash  = hashString(chars, length);
    ObjString* interned = tableFindString(vm_strings, chars, length, hash);
    if (interned != NULL) return interned;

    char* heap = malloc(length + 1);
    memcpy(heap, chars, length);
    heap[length] = '\0';
    return allocateString(vm_strings, objects, heap, length, hash);
}

/* Take ownership of an already-heap-allocated char*. */
ObjString* takeString(Table* vm_strings, Obj** objects,
                      char* chars, int length) {
    uint32_t hash = hashString(chars, length);
    return allocateString(vm_strings, objects, chars, length, hash);
}

void freeObjects(Obj* objects) {
    Obj* obj = objects;
    while (obj != NULL) {
        Obj* next = obj->next;
        if (obj->type == OBJ_STRING) {
            ObjString* s = (ObjString*)obj;
            free(s->chars);
        }
        free(obj);
        obj = next;
    }
}

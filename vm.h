#ifndef clox_vm_h
#define clox_vm_h

#include "chunk.h"
#include "table.h"

typedef enum {
    INTERPRET_OK,
    INTERPRET_COMPILE_ERROR,
    INTERPRET_RUNTIME_ERROR,
} InterpretResult;

typedef struct {
    Chunk*   chunk;
    uint8_t* ip;              /* instruction pointer */
    Value    stack[STACK_MAX];
    Value*   stackTop;        
    Table    globals;         
    Table    strings;         
    Obj*     objects;         
} VM;

extern VM vm;   /* single global VM instance */

void            initVM(void);
void            freeVM(void);
InterpretResult interpret(const char* source, bool disasmOnly);

#endif

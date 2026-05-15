#ifndef clox_chunk_h
#define clox_chunk_h

#include "common.h"
#include "value.h"

/*
 Opcode definitions
 Each opcode is one byte.  Operands follow inline.
*/
typedef enum {
    /* Constants */
    OP_CONSTANT,      /* [index 1B]  push constants[index] */

    /* Literals */
    OP_NIL,           /* push nil   */
    OP_TRUE,          /* push true  */
    OP_FALSE,         /* push false */

    /* Arithmetic */
    OP_ADD,           /* pop b, pop a → push a+b  (also string concat) */
    OP_SUBTRACT,      /* pop b, pop a → push a-b  */
    OP_MULTIPLY,      /* pop b, pop a → push a*b  */
    OP_DIVIDE,        /* pop b, pop a → push a/b  */
    OP_NEGATE,        /* pop a        → push -a   */

    /* Comparison */
    OP_EQUAL,         /* pop b, pop a → push a==b */
    OP_NOT_EQUAL,     /* pop b, pop a → push a!=b */
    OP_GREATER,       /* pop b, pop a → push a>b  */
    OP_GREATER_EQUAL, /* pop b, pop a → push a>=b */
    OP_LESS,          /* pop b, pop a → push a<b  */
    OP_LESS_EQUAL,    /* pop b, pop a → push a<=b */

    /* Logical */
    OP_NOT,           /* pop a → push !a          */

    /* Variables (globals) */
    OP_DEFINE_GLOBAL, /* [index 1B]  constants[index] = name; globals[name] = pop() */
    OP_GET_GLOBAL,    /* [index 1B]  push globals[constants[index]]                 */
    OP_SET_GLOBAL,    /* [index 1B]  globals[constants[index]] = peek(0)            */

    /* Control flow via jumps */
    OP_JUMP,          /* [offset 2B] ip += offset (unconditional)        */
    OP_JUMP_IF_FALSE, /* [offset 2B] if !peek(0): ip += offset           */
    OP_LOOP,          /* [offset 2B] ip -= offset  (back-edge)           */

    /* Stack bookkeeping */
    OP_POP,           /* discard top of stack                            */

    /* I/O */
    OP_PRINT,         /* pop() and print to stdout                       */

    /* Exit */
    OP_RETURN,        /* exit VM loop                                    */
} OpCode;

/*
 Chunk: linear bytecode container
*/
typedef struct {
    int   count;
    int   capacity;
    uint8_t* code;         /* flat byte array of opcodes + operands */
    int*     lines;        /* parallel line-number array            */
    ValueArray constants;  /* constant pool (numbers, strings)      */
} Chunk;

void initChunk(Chunk* chunk);
void freeChunk(Chunk* chunk);
void writeChunk(Chunk* chunk, uint8_t byte, int line);
int  addConstant(Chunk* chunk, Value value);

#endif

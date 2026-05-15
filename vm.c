#include "vm.h"
#include "compiler.h"
#include "debug.h"
#include "object.h"
#include <stdarg.h>

VM vm;  /* global VM instance */

/* Stack helpers */
static void  resetStack(void)        { vm.stackTop = vm.stack; }
static void  push(Value v)           { *vm.stackTop++ = v; }
static Value pop(void)               { return *--vm.stackTop; }
static Value peek(int distance)      { return vm.stackTop[-1 - distance]; }
static bool  isFalsy(Value v)        { return IS_NIL(v) || (IS_BOOL(v) && !AS_BOOL(v)); }

/* Runtime error */
static void runtimeError(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fputs("\n", stderr);

    size_t instr = vm.ip - vm.chunk->code - 1;
    int line     = vm.chunk->lines[instr];
    fprintf(stderr, "[line %d] in script\n", line);
    resetStack();
}

void initVM(void) {
    resetStack();
    vm.objects = NULL;
    initTable(&vm.globals);
    initTable(&vm.strings);
}

void freeVM(void) {
    freeTable(&vm.globals);
    freeTable(&vm.strings);
    freeObjects(vm.objects);
}

/* String concatenation helper */
static void concatenate(void) {
    ObjString* b = AS_STRING(peek(0));
    ObjString* a = AS_STRING(peek(1));
    int len  = a->length + b->length;
    char* buf = malloc(len + 1);
    memcpy(buf,              a->chars, a->length);
    memcpy(buf + a->length,  b->chars, b->length);
    buf[len] = '\0';
    ObjString* result = takeString(&vm.strings, &vm.objects, buf, len);
    pop(); pop();
    push(OBJ_VAL(result));
}

/*
Main fetch–decode–execute loop
*/
static InterpretResult run(void) {
#define READ_BYTE()     (*vm.ip++)
#define READ_SHORT()    (vm.ip += 2, (uint16_t)((vm.ip[-2] << 8) | vm.ip[-1]))
#define READ_CONSTANT() (vm.chunk->constants.values[READ_BYTE()])
#define READ_STRING()   AS_STRING(READ_CONSTANT())

#define BINARY_OP(valueType, op)                                 \
    do {                                                         \
        if (!IS_NUMBER(peek(0)) || !IS_NUMBER(peek(1))) {        \
            runtimeError("Operands must be numbers.");           \
            return INTERPRET_RUNTIME_ERROR;                      \
        }                                                        \
        double b = AS_NUMBER(pop());                             \
        double a = AS_NUMBER(pop());                             \
        push(valueType(a op b));                                 \
    } while (false)

    for (;;) {
        uint8_t instruction = READ_BYTE();
        switch (instruction) {

            case OP_CONSTANT: push(READ_CONSTANT()); break;
            case OP_NIL:      push(NIL_VAL);         break;
            case OP_TRUE:     push(BOOL_VAL(true));  break;
            case OP_FALSE:    push(BOOL_VAL(false)); break;

            case OP_ADD:
                if (IS_STRING(peek(0)) && IS_STRING(peek(1))) {
                    concatenate();
                } else if (IS_NUMBER(peek(0)) && IS_NUMBER(peek(1))) {
                    double b = AS_NUMBER(pop());
                    double a = AS_NUMBER(pop());
                    push(NUMBER_VAL(a + b));
                } else {
                    runtimeError("Operands must be two numbers or two strings.");
                    return INTERPRET_RUNTIME_ERROR;
                }
                break;

            case OP_SUBTRACT:      BINARY_OP(NUMBER_VAL, -); break;
            case OP_MULTIPLY:      BINARY_OP(NUMBER_VAL, *); break;
            case OP_DIVIDE:        BINARY_OP(NUMBER_VAL, /); break;

            case OP_NEGATE:
                if (!IS_NUMBER(peek(0))) {
                    runtimeError("Operand must be a number.");
                    return INTERPRET_RUNTIME_ERROR;
                }
                push(NUMBER_VAL(-AS_NUMBER(pop())));
                break;

            case OP_NOT:           push(BOOL_VAL(isFalsy(pop()))); break;

            case OP_EQUAL: {
                Value b = pop(), a = pop();
                push(BOOL_VAL(valuesEqual(a, b)));
                break;
            }
            case OP_NOT_EQUAL: {
                Value b = pop(), a = pop();
                push(BOOL_VAL(!valuesEqual(a, b)));
                break;
            }
            case OP_GREATER:       BINARY_OP(BOOL_VAL, >);  break;
            case OP_GREATER_EQUAL: BINARY_OP(BOOL_VAL, >=); break;
            case OP_LESS:          BINARY_OP(BOOL_VAL, <);  break;
            case OP_LESS_EQUAL:    BINARY_OP(BOOL_VAL, <=); break;

            case OP_PRINT:
                printValue(pop());
                printf("\n");
                break;

            case OP_POP: pop(); break;

            case OP_DEFINE_GLOBAL: {
                ObjString* name = READ_STRING();
                tableSet(&vm.globals, name, peek(0));
                pop();
                break;
            }
            case OP_GET_GLOBAL: {
                ObjString* name = READ_STRING();
                Value value;
                if (!tableGet(&vm.globals, name, &value)) {
                    runtimeError("Undefined variable '%s'.", name->chars);
                    return INTERPRET_RUNTIME_ERROR;
                }
                push(value);
                break;
            }
            case OP_SET_GLOBAL: {
                ObjString* name = READ_STRING();
                if (tableSet(&vm.globals, name, peek(0))) {
                    /* tableSet returns true when NEW key – variable not declared */
                    tableDelete(&vm.globals, name);
                    runtimeError("Undefined variable '%s'.", name->chars);
                    return INTERPRET_RUNTIME_ERROR;
                }
                break;
            }

            case OP_JUMP: {
                uint16_t offset = READ_SHORT();
                vm.ip += offset;
                break;
            }
            case OP_JUMP_IF_FALSE: {
                uint16_t offset = READ_SHORT();
                if (isFalsy(peek(0))) vm.ip += offset;
                break;
            }
            case OP_LOOP: {
                uint16_t offset = READ_SHORT();
                vm.ip -= offset;
                break;
            }

            case OP_RETURN:
                return INTERPRET_OK;

            default:
                runtimeError("Unknown opcode %d.", instruction);
                return INTERPRET_RUNTIME_ERROR;
        }
    }

#undef READ_BYTE
#undef READ_SHORT
#undef READ_CONSTANT
#undef READ_STRING
#undef BINARY_OP
}

/*
Public entry point
disasmOnly = true  → compile + disassemble, no execution (-d flag)
disasmOnly = false → compile + execute
*/
InterpretResult interpret(const char* source, bool disasmOnly) {
    Chunk chunk;
    initChunk(&chunk);

    if (!compile(source, &chunk, &vm.strings, &vm.objects)) {
        freeChunk(&chunk);
        return INTERPRET_COMPILE_ERROR;
    }

    if (disasmOnly) {
        disassembleChunk(&chunk, "script");
        freeChunk(&chunk);
        return INTERPRET_OK;
    }

    vm.chunk = &chunk;
    vm.ip    = chunk.code;

    InterpretResult result = run();
    freeChunk(&chunk);
    return result;
}

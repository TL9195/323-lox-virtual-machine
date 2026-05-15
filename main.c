#include "common.h"
#include "vm.h"

/* Read entire file into heap-allocated string */
static char* readFile(const char* path) {
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        fprintf(stderr, "Could not open file \"%s\".\n", path);
        exit(74);
    }
    fseek(file, 0L, SEEK_END);
    size_t size = ftell(file);
    rewind(file);

    char* buf = malloc(size + 1);
    if (buf == NULL) {
        fprintf(stderr, "Not enough memory to read \"%s\".\n", path);
        exit(74);
    }
    size_t read = fread(buf, sizeof(char), size, file);
    buf[read] = '\0';
    fclose(file);
    return buf;
}

static void runFile(const char* path, bool disasmOnly) {
    char* source = readFile(path);
    InterpretResult result = interpret(source, disasmOnly);
    free(source);

    if (result == INTERPRET_COMPILE_ERROR) exit(65);
    if (result == INTERPRET_RUNTIME_ERROR) exit(70);
}

static void repl(void) {
    char line[1024];
    printf("Lox VM  (CPSC 323)  —  type 'exit' to quit\n");
    for (;;) {
        printf("> ");
        if (!fgets(line, sizeof(line), stdin)) { printf("\n"); break; }
        if (strncmp(line, "exit", 4) == 0)    break;
        interpret(line, false);
    }
}

/*
lox              → interactive REPL
lox script.lox   → run file
lox -d script.lox → disassemble only (no execution)
*/
int main(int argc, char* argv[]) {
    initVM();

    if (argc == 1) {
        repl();
    } else if (argc == 2) {
        runFile(argv[1], false);
    } else if (argc == 3 && strcmp(argv[1], "-d") == 0) {
        runFile(argv[2], true);   /* -d flag: disassemble, no execute */
    } else {
        fprintf(stderr, "Usage: lox [-d] [script]\n");
        exit(64);
    }

    freeVM();
    return 0;
}

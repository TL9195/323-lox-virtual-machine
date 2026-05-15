#include "compiler.h"
#include "scanner.h"
#include "object.h"
#include "debug.h"

/*
Parser state
*/
typedef struct {
    Token current;
    Token previous;
    bool  hadError;
    bool  panicMode;
} Parser;

typedef enum {
    PREC_NONE,
    PREC_ASSIGNMENT,   /* =        */
    PREC_OR,           /* or       */
    PREC_AND,          /* and      */
    PREC_EQUALITY,     /* == !=    */
    PREC_COMPARISON,   /* < > <= >= */
    PREC_TERM,         /* + -      */
    PREC_FACTOR,       /* * /      */
    PREC_UNARY,        /* ! -      */
    PREC_CALL,         /* . ()     */
    PREC_PRIMARY,
} Precedence;

typedef void (*ParseFn)(bool canAssign);

typedef struct {
    ParseFn    prefix;
    ParseFn    infix;
    Precedence precedence;
} ParseRule;

/* Global compiler state */
static Parser   parser;
static Chunk*   compilingChunk;
static Table*   strings;
static Obj**    objects;

/* Forward declarations */
static void expression(void);
static void statement(void);
static void declaration(void);
static ParseRule* getRule(TokenType type);
static void parsePrecedence(Precedence precedence);

/*
Error helpers
*/
static void errorAt(Token* token, const char* msg) {
    if (parser.panicMode) return;
    parser.panicMode = true;
    fprintf(stderr, "[line %d] Error", token->line);
    if (token->type == TOKEN_EOF)
        fprintf(stderr, " at end");
    else if (token->type != TOKEN_ERROR)
        fprintf(stderr, " at '%.*s'", token->length, token->start);
    fprintf(stderr, ": %s\n", msg);
    parser.hadError = true;
}

static void error(const char* msg)         { errorAt(&parser.previous, msg); }
static void errorAtCurrent(const char* msg){ errorAt(&parser.current,  msg); }

/*
Scanner bridge
*/
static void advance(void) {
    parser.previous = parser.current;
    for (;;) {
        parser.current = scanToken();
        if (parser.current.type != TOKEN_ERROR) break;
        errorAtCurrent(parser.current.start);
    }
}

static void consume(TokenType type, const char* msg) {
    if (parser.current.type == type) { advance(); return; }
    errorAtCurrent(msg);
}

static bool check(TokenType type) { return parser.current.type == type; }

static bool matchTok(TokenType type) {
    if (!check(type)) return false;
    advance();
    return true;
}

/*
Emit helpers
*/
static Chunk* currentChunk(void) { return compilingChunk; }

static void emitByte(uint8_t byte) {
    writeChunk(currentChunk(), byte, parser.previous.line);
}

static void emitBytes(uint8_t a, uint8_t b) { emitByte(a); emitByte(b); }

static void emitReturn(void) { emitByte(OP_RETURN); }

static uint8_t makeConstant(Value value) {
    int idx = addConstant(currentChunk(), value);
    if (idx > UINT8_MAX) { error("Too many constants in one chunk."); return 0; }
    return (uint8_t)idx;
}

static void emitConstant(Value value) {
    emitBytes(OP_CONSTANT, makeConstant(value));
}

/* Jump patching */
static int emitJump(uint8_t instruction) {
    emitByte(instruction);
    emitByte(0xff);   /* placeholder high byte */
    emitByte(0xff);   /* placeholder low byte  */
    return currentChunk()->count - 2;
}

static void patchJump(int offset) {
    int jump = currentChunk()->count - offset - 2;
    if (jump > UINT16_MAX) error("Too much code to jump over.");
    currentChunk()->code[offset]     = (jump >> 8) & 0xff;
    currentChunk()->code[offset + 1] =  jump       & 0xff;
}

static void emitLoop(int loopStart) {
    emitByte(OP_LOOP);
    int offset = currentChunk()->count - loopStart + 2;
    if (offset > UINT16_MAX) error("Loop body too large.");
    emitByte((offset >> 8) & 0xff);
    emitByte( offset       & 0xff);
}

/*
Synchronise after error (panic-mode recovery)
*/
static void synchronize(void) {
    parser.panicMode = false;
    while (parser.current.type != TOKEN_EOF) {
        if (parser.previous.type == TOKEN_SEMICOLON) return;
        switch (parser.current.type) {
            case TOKEN_CLASS: case TOKEN_FUN: case TOKEN_VAR:
            case TOKEN_FOR:   case TOKEN_IF:  case TOKEN_WHILE:
            case TOKEN_PRINT: case TOKEN_RETURN:
                return;
            default: ;
        }
        advance();
    }
}

/*
Identifier constant (for variable names)
*/
static uint8_t identifierConstant(Token* name) {
    ObjString* s = copyString(strings, objects, name->start, name->length);
    return makeConstant(OBJ_VAL(s));
}

/*
Parse functions (Pratt table entries)
*/
static void number(bool canAssign) {
    double value = strtod(parser.previous.start, NULL);
    emitConstant(NUMBER_VAL(value));
}

static void string_(bool canAssign) {
    /* Strip surrounding quotes */
    ObjString* s = copyString(strings, objects,
                               parser.previous.start + 1,
                               parser.previous.length - 2);
    emitConstant(OBJ_VAL(s));
}

static void literal(bool canAssign) {
    switch (parser.previous.type) {
        case TOKEN_FALSE: emitByte(OP_FALSE); break;
        case TOKEN_NIL:   emitByte(OP_NIL);   break;
        case TOKEN_TRUE:  emitByte(OP_TRUE);  break;
        default: return;
    }
}

static void grouping(bool canAssign) {
    expression();
    consume(TOKEN_RIGHT_PAREN, "Expected ')' after expression.");
}

static void unary(bool canAssign) {
    TokenType op = parser.previous.type;
    parsePrecedence(PREC_UNARY);
    switch (op) {
        case TOKEN_BANG:  emitByte(OP_NOT);    break;
        case TOKEN_MINUS: emitByte(OP_NEGATE); break;
        default: return;
    }
}

static void binary(bool canAssign) {
    TokenType op = parser.previous.type;
    ParseRule* rule = getRule(op);
    parsePrecedence((Precedence)(rule->precedence + 1));

    switch (op) {
        case TOKEN_PLUS:          emitByte(OP_ADD);           break;
        case TOKEN_MINUS:         emitByte(OP_SUBTRACT);      break;
        case TOKEN_STAR:          emitByte(OP_MULTIPLY);      break;
        case TOKEN_SLASH:         emitByte(OP_DIVIDE);        break;
        case TOKEN_BANG_EQUAL:    emitByte(OP_NOT_EQUAL);     break;
        case TOKEN_EQUAL_EQUAL:   emitByte(OP_EQUAL);         break;
        case TOKEN_GREATER:       emitByte(OP_GREATER);       break;
        case TOKEN_GREATER_EQUAL: emitByte(OP_GREATER_EQUAL); break;
        case TOKEN_LESS:          emitByte(OP_LESS);          break;
        case TOKEN_LESS_EQUAL:    emitByte(OP_LESS_EQUAL);    break;
        default: return;
    }
}

static void and_(bool canAssign) {
    int endJump = emitJump(OP_JUMP_IF_FALSE);
    emitByte(OP_POP);
    parsePrecedence(PREC_AND);
    patchJump(endJump);
}

static void or_(bool canAssign) {
    int elseJump = emitJump(OP_JUMP_IF_FALSE);
    int endJump  = emitJump(OP_JUMP);
    patchJump(elseJump);
    emitByte(OP_POP);
    parsePrecedence(PREC_OR);
    patchJump(endJump);
}

static void namedVariable(Token name, bool canAssign) {
    uint8_t arg = identifierConstant(&name);
    if (canAssign && matchTok(TOKEN_EQUAL)) {
        expression();
        emitBytes(OP_SET_GLOBAL, arg);
    } else {
        emitBytes(OP_GET_GLOBAL, arg);
    }
}

static void variable(bool canAssign) {
    namedVariable(parser.previous, canAssign);
}

/*
Pratt parse table
*/
static ParseRule rules[] = {
    [TOKEN_LEFT_PAREN]    = {grouping, NULL,    PREC_NONE},
    [TOKEN_RIGHT_PAREN]   = {NULL,     NULL,    PREC_NONE},
    [TOKEN_LEFT_BRACE]    = {NULL,     NULL,    PREC_NONE},
    [TOKEN_RIGHT_BRACE]   = {NULL,     NULL,    PREC_NONE},
    [TOKEN_COMMA]         = {NULL,     NULL,    PREC_NONE},
    [TOKEN_DOT]           = {NULL,     NULL,    PREC_NONE},
    [TOKEN_MINUS]         = {unary,    binary,  PREC_TERM},
    [TOKEN_PLUS]          = {NULL,     binary,  PREC_TERM},
    [TOKEN_SEMICOLON]     = {NULL,     NULL,    PREC_NONE},
    [TOKEN_SLASH]         = {NULL,     binary,  PREC_FACTOR},
    [TOKEN_STAR]          = {NULL,     binary,  PREC_FACTOR},
    [TOKEN_BANG]          = {unary,    NULL,    PREC_NONE},
    [TOKEN_BANG_EQUAL]    = {NULL,     binary,  PREC_EQUALITY},
    [TOKEN_EQUAL]         = {NULL,     NULL,    PREC_NONE},
    [TOKEN_EQUAL_EQUAL]   = {NULL,     binary,  PREC_EQUALITY},
    [TOKEN_GREATER]       = {NULL,     binary,  PREC_COMPARISON},
    [TOKEN_GREATER_EQUAL] = {NULL,     binary,  PREC_COMPARISON},
    [TOKEN_LESS]          = {NULL,     binary,  PREC_COMPARISON},
    [TOKEN_LESS_EQUAL]    = {NULL,     binary,  PREC_COMPARISON},
    [TOKEN_IDENTIFIER]    = {variable, NULL,    PREC_NONE},
    [TOKEN_STRING]        = {string_,  NULL,    PREC_NONE},
    [TOKEN_NUMBER]        = {number,   NULL,    PREC_NONE},
    [TOKEN_AND]           = {NULL,     and_,    PREC_AND},
    [TOKEN_CLASS]         = {NULL,     NULL,    PREC_NONE},
    [TOKEN_ELSE]          = {NULL,     NULL,    PREC_NONE},
    [TOKEN_FALSE]         = {literal,  NULL,    PREC_NONE},
    [TOKEN_FOR]           = {NULL,     NULL,    PREC_NONE},
    [TOKEN_FUN]           = {NULL,     NULL,    PREC_NONE},
    [TOKEN_IF]            = {NULL,     NULL,    PREC_NONE},
    [TOKEN_NIL]           = {literal,  NULL,    PREC_NONE},
    [TOKEN_OR]            = {NULL,     or_,     PREC_OR},
    [TOKEN_PRINT]         = {NULL,     NULL,    PREC_NONE},
    [TOKEN_RETURN]        = {NULL,     NULL,    PREC_NONE},
    [TOKEN_SUPER]         = {NULL,     NULL,    PREC_NONE},
    [TOKEN_THIS]          = {NULL,     NULL,    PREC_NONE},
    [TOKEN_TRUE]          = {literal,  NULL,    PREC_NONE},
    [TOKEN_VAR]           = {NULL,     NULL,    PREC_NONE},
    [TOKEN_WHILE]         = {NULL,     NULL,    PREC_NONE},
    [TOKEN_ERROR]         = {NULL,     NULL,    PREC_NONE},
    [TOKEN_EOF]           = {NULL,     NULL,    PREC_NONE},
};

static ParseRule* getRule(TokenType type) { return &rules[type]; }

static void parsePrecedence(Precedence precedence) {
    advance();
    ParseFn prefixRule = getRule(parser.previous.type)->prefix;
    if (prefixRule == NULL) { error("Expected expression."); return; }
    bool canAssign = precedence <= PREC_ASSIGNMENT;
    prefixRule(canAssign);
    while (precedence <= getRule(parser.current.type)->precedence) {
        advance();
        ParseFn infixRule = getRule(parser.previous.type)->infix;
        infixRule(canAssign);
    }
    if (canAssign && matchTok(TOKEN_EQUAL))
        error("Invalid assignment target.");
}

static void expression(void) { parsePrecedence(PREC_ASSIGNMENT); }

/*
Statements
*/
static void printStatement(void) {
    expression();
    consume(TOKEN_SEMICOLON, "Expected ';' after value.");
    emitByte(OP_PRINT);
}

static void expressionStatement(void) {
    expression();
    consume(TOKEN_SEMICOLON, "Expected ';' after expression.");
    emitByte(OP_POP);
}

static void block(void) {
    while (!check(TOKEN_RIGHT_BRACE) && !check(TOKEN_EOF))
        declaration();
    consume(TOKEN_RIGHT_BRACE, "Expected '}' after block.");
}

static void ifStatement(void) {
    consume(TOKEN_LEFT_PAREN,  "Expected '(' after 'if'.");
    expression();
    consume(TOKEN_RIGHT_PAREN, "Expected ')' after condition.");

    int thenJump = emitJump(OP_JUMP_IF_FALSE);
    emitByte(OP_POP);
    statement();

    int elseJump = emitJump(OP_JUMP);
    patchJump(thenJump);
    emitByte(OP_POP);

    if (matchTok(TOKEN_ELSE)) statement();
    patchJump(elseJump);
}

static void whileStatement(void) {
    int loopStart = currentChunk()->count;

    consume(TOKEN_LEFT_PAREN,  "Expected '(' after 'while'.");
    expression();
    consume(TOKEN_RIGHT_PAREN, "Expected ')' after condition.");

    int exitJump = emitJump(OP_JUMP_IF_FALSE);
    emitByte(OP_POP);
    statement();
    emitLoop(loopStart);

    patchJump(exitJump);
    emitByte(OP_POP);
}

static void forStatement(void) {
    consume(TOKEN_LEFT_PAREN, "Expected '(' after 'for'.");

    /* Initializer */
    if (matchTok(TOKEN_SEMICOLON)) {
        /* no initializer */
    } else if (matchTok(TOKEN_VAR)) {
        /* var declaration in init clause */
        Token name = parser.current;
        consume(TOKEN_IDENTIFIER, "Expected variable name.");
        if (matchTok(TOKEN_EQUAL)) expression();
        else emitByte(OP_NIL);
        consume(TOKEN_SEMICOLON, "Expected ';' after variable declaration.");
        uint8_t arg = identifierConstant(&name);
        emitBytes(OP_DEFINE_GLOBAL, arg);
    } else {
        expressionStatement();
    }

    int loopStart = currentChunk()->count;
    int exitJump  = -1;

    /* Condition */
    if (!matchTok(TOKEN_SEMICOLON)) {
        expression();
        consume(TOKEN_SEMICOLON, "Expected ';' after loop condition.");
        exitJump = emitJump(OP_JUMP_IF_FALSE);
        emitByte(OP_POP);
    }

    /* Increment: compile, but jump over it before the body */
    if (!matchTok(TOKEN_RIGHT_PAREN)) {
        int bodyJump      = emitJump(OP_JUMP);
        int incrementStart = currentChunk()->count;
        expression();
        emitByte(OP_POP);
        consume(TOKEN_RIGHT_PAREN, "Expected ')' after for clauses.");
        emitLoop(loopStart);
        loopStart = incrementStart;
        patchJump(bodyJump);
    }

    statement();
    emitLoop(loopStart);

    if (exitJump != -1) {
        patchJump(exitJump);
        emitByte(OP_POP);
    }
}

static void statement(void) {
    if      (matchTok(TOKEN_PRINT)) printStatement();
    else if (matchTok(TOKEN_IF))    ifStatement();
    else if (matchTok(TOKEN_WHILE)) whileStatement();
    else if (matchTok(TOKEN_FOR))   forStatement();
    else if (matchTok(TOKEN_LEFT_BRACE)) block();
    else                            expressionStatement();
}

/*
Declarations
*/
static void varDeclaration(void) {
    consume(TOKEN_IDENTIFIER, "Expected variable name.");
    uint8_t global = identifierConstant(&parser.previous);

    if (matchTok(TOKEN_EQUAL)) expression();
    else                       emitByte(OP_NIL);

    consume(TOKEN_SEMICOLON, "Expected ';' after variable declaration.");
    emitBytes(OP_DEFINE_GLOBAL, global);
}

static void declaration(void) {
    if (matchTok(TOKEN_VAR)) varDeclaration();
    else                     statement();
    if (parser.panicMode)    synchronize();
}

/*
Entry point
*/
bool compile(const char* source, Chunk* chunk,
             Table* vm_strings_, Obj** vm_objects_) {
    initScanner(source);
    compilingChunk = chunk;
    strings        = vm_strings_;
    objects        = vm_objects_;

    parser.hadError  = false;
    parser.panicMode = false;

    advance();
    while (!matchTok(TOKEN_EOF)) declaration();
    emitReturn();

    return !parser.hadError;
}

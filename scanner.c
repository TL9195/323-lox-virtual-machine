#include "scanner.h"
#include <stdbool.h>
#include <string.h>

typedef struct {
    const char* start;
    const char* current;
    int line;
} Scanner;

static Scanner scanner;

void initScanner(const char* source) {
    scanner.start   = source;
    scanner.current = source;
    scanner.line    = 1;
}

static bool isAtEnd(void)          { return *scanner.current == '\0'; }
static char advance(void)          { return *scanner.current++; }
static char peek(void)             { return *scanner.current; }
static char peekNext(void)         { return isAtEnd() ? '\0' : scanner.current[1]; }
static bool isDigit(char c)        { return c >= '0' && c <= '9'; }
static bool isAlpha(char c)        { return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_'; }

static bool match(char expected) {
    if (isAtEnd() || *scanner.current != expected) return false;
    scanner.current++;
    return true;
}
static Token makeToken(TokenType type) {
    Token t;
    t.type   = type;
    t.start  = scanner.start;
    t.length = (int)(scanner.current - scanner.start);
    t.line   = scanner.line;
    return t;
}

static Token errorToken(const char* msg) {
    Token t;
    t.type   = TOKEN_ERROR;
    t.start  = msg;
    t.length = (int)strlen(msg);
    t.line   = scanner.line;
    return t;
}

static void skipWhitespace(void) {
    for (;;) {
        char c = peek();
        switch (c) {
            case ' ': case '\r': case '\t': advance(); break;
            case '\n': scanner.line++; advance(); break;
            case '/':
                if (peekNext() == '/') {
                    while (peek() != '\n' && !isAtEnd()) advance();
                } else return;
                break;
            default: return;
        }
    }
}

static TokenType checkKeyword(int start, int len,
                               const char* rest, TokenType type) {
    if (scanner.current - scanner.start == start + len &&
        memcmp(scanner.start + start, rest, len) == 0) return type;
    return TOKEN_IDENTIFIER;
}

static TokenType identifierType(void) {
    switch (scanner.start[0]) {
        case 'a': return checkKeyword(1,2,"nd",  TOKEN_AND);
        case 'c': return checkKeyword(1,4,"lass", TOKEN_CLASS);
        case 'e': return checkKeyword(1,3,"lse",  TOKEN_ELSE);
        case 'f':
            if (scanner.current - scanner.start > 1) {
                switch (scanner.start[1]) {
                    case 'a': return checkKeyword(2,3,"lse", TOKEN_FALSE);
                    case 'o': return checkKeyword(2,1,"r",   TOKEN_FOR);
                    case 'u': return checkKeyword(2,1,"n",   TOKEN_FUN);
                }
            }
            break;
        case 'i': return checkKeyword(1,1,"f",   TOKEN_IF);
        case 'n': return checkKeyword(1,2,"il",  TOKEN_NIL);
        case 'o': return checkKeyword(1,1,"r",   TOKEN_OR);
        case 'p': return checkKeyword(1,4,"rint",TOKEN_PRINT);
        case 'r': return checkKeyword(1,5,"eturn",TOKEN_RETURN);
        case 's': return checkKeyword(1,4,"uper", TOKEN_SUPER);
        case 't':
            if (scanner.current - scanner.start > 1) {
                switch (scanner.start[1]) {
                    case 'h': return checkKeyword(2,2,"is",  TOKEN_THIS);
                    case 'r': return checkKeyword(2,2,"ue",  TOKEN_TRUE);
                }
            }
            break;
        case 'v': return checkKeyword(1,2,"ar",  TOKEN_VAR);
        case 'w': return checkKeyword(1,4,"hile",TOKEN_WHILE);
    }
    return TOKEN_IDENTIFIER;
}

static Token string(void) {
    while (peek() != '"' && !isAtEnd()) {
        if (peek() == '\n') scanner.line++;
        advance();
    }
    if (isAtEnd()) return errorToken("Unterminated string.");
    advance(); /* closing quote */
    return makeToken(TOKEN_STRING);
}

static Token number(void) {
    while (isDigit(peek())) advance();
    if (peek() == '.' && isDigit(peekNext())) {
        advance();
        while (isDigit(peek())) advance();
    }
    return makeToken(TOKEN_NUMBER);
}

static Token identifier(void) {
    while (isAlpha(peek()) || isDigit(peek())) advance();
    return makeToken(identifierType());
}

Token scanToken(void) {
    skipWhitespace();
    scanner.start = scanner.current;
    if (isAtEnd()) return makeToken(TOKEN_EOF);

    char c = advance();
    if (isDigit(c))  return number();
    if (isAlpha(c))  return identifier();

    switch (c) {
        case '(': return makeToken(TOKEN_LEFT_PAREN);
        case ')': return makeToken(TOKEN_RIGHT_PAREN);
        case '{': return makeToken(TOKEN_LEFT_BRACE);
        case '}': return makeToken(TOKEN_RIGHT_BRACE);
        case ';': return makeToken(TOKEN_SEMICOLON);
        case ',': return makeToken(TOKEN_COMMA);
        case '.': return makeToken(TOKEN_DOT);
        case '-': return makeToken(TOKEN_MINUS);
        case '+': return makeToken(TOKEN_PLUS);
        case '/': return makeToken(TOKEN_SLASH);
        case '*': return makeToken(TOKEN_STAR);
        case '!': return makeToken(match('=') ? TOKEN_BANG_EQUAL    : TOKEN_BANG);
        case '=': return makeToken(match('=') ? TOKEN_EQUAL_EQUAL   : TOKEN_EQUAL);
        case '<': return makeToken(match('=') ? TOKEN_LESS_EQUAL    : TOKEN_LESS);
        case '>': return makeToken(match('=') ? TOKEN_GREATER_EQUAL : TOKEN_GREATER);
        case '"': return string();
    }
    return errorToken("Unexpected character.");
}

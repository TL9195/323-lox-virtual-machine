#ifndef clox_debug_h
#define clox_debug_h

#include "chunk.h"

/* Print every instruction in the chunk */
void disassembleChunk(Chunk* chunk, const char* name);

/* Disassemble a single instruction; returns offset of next instruction */
int  disassembleInstruction(Chunk* chunk, int offset);

#endif

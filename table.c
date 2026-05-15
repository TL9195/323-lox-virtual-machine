#include "table.h"
#include "object.h"

#define TABLE_MAX_LOAD 0.75

void initTable(Table* table) {
    table->count    = 0;
    table->capacity = 0;
    table->entries  = NULL;
}

void freeTable(Table* table) {
    free(table->entries);
    initTable(table);
}

/* Find the slot for key. */
static Entry* findEntry(Entry* entries, int capacity, ObjString* key) {
    uint32_t idx = key->hash % capacity;
    Entry* tombstone = NULL;
    for (;;) {
        Entry* entry = &entries[idx];
        if (entry->key == NULL) {
            if (IS_NIL(entry->value)) {
                /* Empty slot */
                return tombstone != NULL ? tombstone : entry;
            } else {
                /* Tombstone */
                if (tombstone == NULL) tombstone = entry;
            }
        } else if (entry->key == key) {
            return entry;
        }
        idx = (idx + 1) % capacity;
    }
}

static void adjustCapacity(Table* table, int capacity) {
    Entry* entries = malloc(sizeof(Entry) * capacity);
    for (int i = 0; i < capacity; i++) {
        entries[i].key   = NULL;
        entries[i].value = NIL_VAL;
    }
    /* Re-insert existing entries (tombstones dropped) */
    table->count = 0;
    for (int i = 0; i < table->capacity; i++) {
        Entry* src = &table->entries[i];
        if (src->key == NULL) continue;
        Entry* dst = findEntry(entries, capacity, src->key);
        dst->key   = src->key;
        dst->value = src->value;
        table->count++;
    }
    free(table->entries);
    table->entries  = entries;
    table->capacity = capacity;
}

bool tableGet(Table* table, ObjString* key, Value* out) {
    if (table->count == 0) return false;
    Entry* e = findEntry(table->entries, table->capacity, key);
    if (e->key == NULL) return false;
    *out = e->value;
    return true;
}

bool tableSet(Table* table, ObjString* key, Value value) {
    if (table->count + 1 > table->capacity * TABLE_MAX_LOAD) {
        int cap = table->capacity < 8 ? 8 : table->capacity * 2;
        adjustCapacity(table, cap);
    }
    Entry* e    = findEntry(table->entries, table->capacity, key);
    bool isNew  = (e->key == NULL);
    if (isNew && IS_NIL(e->value)) table->count++;
    e->key   = key;
    e->value = value;
    return isNew;
}

bool tableDelete(Table* table, ObjString* key) {
    if (table->count == 0) return false;
    Entry* e = findEntry(table->entries, table->capacity, key);
    if (e->key == NULL) return false;
    /* Place tombstone */
    e->key   = NULL;
    e->value = BOOL_VAL(true);
    return true;
}

void tableAddAll(Table* from, Table* to) {
    for (int i = 0; i < from->capacity; i++) {
        Entry* e = &from->entries[i];
        if (e->key != NULL) tableSet(to, e->key, e->value);
    }
}

/* String interning: find an existing string by content, not pointer. */
ObjString* tableFindString(Table* table,
                           const char* chars, int length, uint32_t hash) {
    if (table->count == 0) return NULL;
    uint32_t idx = hash % table->capacity;
    for (;;) {
        Entry* e = &table->entries[idx];
        if (e->key == NULL) {
            if (IS_NIL(e->value)) return NULL;
        } else if (e->key->length == length &&
                   e->key->hash   == hash   &&
                   memcmp(e->key->chars, chars, length) == 0) {
            return e->key;
        }
        idx = (idx + 1) % table->capacity;
    }
}

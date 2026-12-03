#ifndef SCHEDULX_MEMORY_H
#define SCHEDULX_MEMORY_H
#include <stddef.h>
#define MEMORY_TOTAL 256
#define MEMORY_SEGMENTS 128
#define MEMORY_NAME 48
typedef struct {int id,start,size,zero_initialized;char name[MEMORY_NAME];} MemorySegment;
typedef struct {MemorySegment segments[MEMORY_SEGMENTS];int count,next_id;char message[128];} MemoryState;
void memory_init(MemoryState *state);
int memory_allocate(MemoryState *state,int size,const char *strategy,const char *name);
int memory_calloc(MemoryState *state,int count,int element_size,const char *strategy,const char *name);
int memory_reallocate(MemoryState *state,int id,int new_size);
int memory_free(MemoryState *state,int id);
int memory_compact(MemoryState *state);
void memory_state_json(const MemoryState *state,char *out,size_t cap);
#endif

/******************************************************
 * Copyright Grégory Mounié 2018-2022                 *
 * This code is distributed under the GLPv3+ licence. *
 * Ce code est distribué sous la licence GPLv3+.      *
 ******************************************************/

#include <sys/mman.h>
#include <assert.h>
#include <stdint.h>
#include "mem.h"
#include "mem_internals.h"
#include <string.h>
unsigned long knuth_mmix_one_round(unsigned long in)
{
    return in * 6364136223846793005UL % 1442695040888963407UL;
}

[[nodiscard]]
void *mark_memarea_and_get_user_ptr(ssize_t size, uint8_t *ptr, MemKind k){

    unsigned long magic = knuth_mmix_one_round((unsigned long) ptr);
    magic = (magic & ~0x3UL) | ((unsigned long)k & 0x3UL);

    memcpy(ptr, &size, sizeof(uint64_t));
    memcpy(ptr + 8, &magic, sizeof(uint64_t));

    uint8_t *end = ptr + size - 16;
    memcpy(end, &magic, sizeof(uint64_t));
    memcpy(end + 8, &size, sizeof(uint64_t));

    return ptr + 16;
}



Alloc mark_check_and_get_alloc(void *ptr)
{
    Alloc a;
    uint8_t* start = (uint8_t*)ptr - 16;

    uint64_t total_size;
    unsigned long magic;
    memcpy(&total_size, start, sizeof(uint64_t));
    memcpy(&magic, start + 8, sizeof(uint64_t));

    uint8_t *end = start + total_size - 16;
    uint64_t total_size_end;
    unsigned long magic_end;
    memcpy(&magic_end, end, sizeof(uint64_t));
    memcpy(&total_size_end, end + 8, sizeof(uint64_t));

    assert(total_size == total_size_end);
    assert(magic == magic_end);

    MemKind kind = (MemKind)(magic & 0x3UL);

    a.ptr = start;
    a.size = total_size;
    a.kind = kind;

    return a;
}


unsigned long
mem_realloc_small() {
    assert(arena.chunkpool == 0);
    unsigned long size = (FIRST_ALLOC_SMALL << arena.small_next_exponant);
    arena.chunkpool = mmap(0,
			   size,
			   PROT_READ | PROT_WRITE | PROT_EXEC,
			   MAP_PRIVATE | MAP_ANONYMOUS,
			   -1,
			   0);
    if (arena.chunkpool == MAP_FAILED)
	handle_fatalError("small realloc");
    arena.small_next_exponant++;
    return size;
}

unsigned long
mem_realloc_medium() {
    uint32_t indice = FIRST_ALLOC_MEDIUM_EXPOSANT + arena.medium_next_exponant;
    assert(arena.TZL[indice] == 0);
    unsigned long size = (FIRST_ALLOC_MEDIUM << arena.medium_next_exponant);
    assert( size == (1UL << indice));
    arena.TZL[indice] = mmap(0,
			     size*2, // twice the size to allign
			     PROT_READ | PROT_WRITE | PROT_EXEC,
			     MAP_PRIVATE | MAP_ANONYMOUS,
			     -1,
			     0);
    if (arena.TZL[indice] == MAP_FAILED)
	handle_fatalError("medium realloc");
    // align allocation to a multiple of the size
    // for buddy algo
    arena.TZL[indice] += (size - (((intptr_t)arena.TZL[indice]) % size));
    arena.medium_next_exponant++;
    return size; // lie on allocation size, but never free
}


// used for test in buddy algo
unsigned int
nb_TZL_entries() {
    int nb = 0;
    
    for(int i=0; i < TZL_SIZE; i++)
	if ( arena.TZL[i] )
	    nb ++;

    return nb;
}

/******************************************************
 * Copyright Grégory Mounié 2018                      *
 * This code is distributed under the GLPv3+ licence. *
 * Ce code est distribué sous la licence GPLv3+.      *
 ******************************************************/

#include <assert.h>
#include "mem.h"
#include "mem_internals.h"

void *
emalloc_small(unsigned long size)
{
    if (arena.chunkpool == NULL){
        unsigned long taille = mem_realloc_small();
        uint8_t *tete = (uint8_t*)arena.chunkpool;
        uint64_t nbChunks = taille/CHUNKSIZE;
        for (uint64_t i=0;i<nbChunks - 1;i++){
            void ** tmp = (void**)(tete + i*CHUNKSIZE);
            *tmp = (void*) (tete + (i+1)*CHUNKSIZE);
        }
        void ** fin = (void**)(tete + (nbChunks-1)*CHUNKSIZE);
        *fin = NULL;
    }
    
    void* elt = arena.chunkpool;
    arena.chunkpool = *(void**)(arena.chunkpool);

    return mark_memarea_and_get_user_ptr(CHUNKSIZE, elt, SMALL_KIND);
}

void efree_small(Alloc a) {
    void* chunk = a.ptr;
    *(void**) chunk = arena.chunkpool;
    arena.chunkpool = chunk;
}

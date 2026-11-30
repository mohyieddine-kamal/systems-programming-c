/******************************************************
 * Copyright Grégory Mounié 2018                      *
 * This code is distributed under the GLPv3+ licence. *
 * Ce code est distribué sous la licence GPLv3+.      *
 ******************************************************/

#include <stdint.h>
#include <assert.h>
#include "mem.h"
#include "mem_internals.h"

unsigned int puiss2(unsigned long size) {
    unsigned int p=0;
    size = size -1; // allocation start in 0
    while(size) {  // get the largest bit
	p++;
	size >>= 1;
    }
    return p;
}

// Indice de la première liste TZL non vide à partir de 'indice', -1 sinon
static int plus_petit_bloc_libre(uint32_t indice) {
    for (uint32_t i = indice; i < TZL_SIZE; i++)
        if (arena.TZL[i])
            return (int)i;
    return -1;
}

void *
emalloc_medium(unsigned long size)
{
    assert(size < LARGEALLOC);
    assert(size > SMALLALLOC);
    uint32_t indice = puiss2(size + 32);

    // Plus petit bloc libre de taille >= 2^indice. Si aucun n'existe, on
    // agrandit le pool : la taille double à chaque appel, il peut donc
    // falloir plusieurs agrandissements pour une grosse requête.
    int dernier_indice_rempli = plus_petit_bloc_libre(indice);
    while (dernier_indice_rempli < 0) {
        mem_realloc_medium();
        dernier_indice_rempli = plus_petit_bloc_libre(indice);
    }
    //Address du bloc qu'on va prendre
    void* block = arena.TZL[dernier_indice_rempli];
    arena.TZL[dernier_indice_rempli] = *(void**)block;
    for (int32_t i=dernier_indice_rempli;i>(int32_t)indice;i--){
        uint64_t sizeBlock = 0x1UL << (i-1);
        //On divise le bloc en 2 parties : le bloc initial et le buddy
        void* buddy = (uint8_t*)block + sizeBlock;
        *(void**) buddy = 0;
        arena.TZL[i-1] = buddy;
    }
    return mark_memarea_and_get_user_ptr(0x1UL << indice, block, MEDIUM_KIND);
}


void efree_medium(Alloc a) {
    void* addr = a.ptr;
    uint64_t size = a.size;
    uint32_t indice = puiss2(a.size);
    while (indice < TZL_SIZE - 1){
        void* buddy = (void*)((uint64_t)addr ^ size);
        void** prec = &arena.TZL[indice];
        void* tmp = arena.TZL[indice];
        int trouve = 0;
        //On cherche si le buddy est dans l'entrée suivante
        while (tmp){
            if (tmp == buddy){
                //On supprime l'élément
                *prec = *(void**)tmp;
                trouve = 1;
                break;
            }
            prec = (void**) tmp;
            tmp = *(void**) tmp;
        }

        if (!trouve){
            *(void**)addr = arena.TZL[indice];
            arena.TZL[indice] = addr;
            return;
        }
        //On fusionne les deux addresses
        if (addr > buddy){
            addr = buddy;
        }
        size = size << 1;
        indice+=1;
    }
}



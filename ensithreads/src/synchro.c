#include "ensitheora.h"
#include "synchro.h"
#include <pthread.h>
/* les variables pour la synchro, ici */
pthread_cond_t taille_fenetre = PTHREAD_COND_INITIALIZER;
pthread_cond_t fenetre_texture = PTHREAD_COND_INITIALIZER;
pthread_mutex_t mutex_fenetre = PTHREAD_MUTEX_INITIALIZER;
int fenetre_ok = 0;
int texture_ok = 0;

pthread_mutex_t prod_cons = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t peut_prod = PTHREAD_COND_INITIALIZER;
pthread_cond_t peut_cons = PTHREAD_COND_INITIALIZER;
unsigned int nbr_textures_deposees = 0;
/* l'implantation des fonctions de synchro ici */
void envoiTailleFenetre([[maybe_unused]] th_ycbcr_buffer buffer) {
    pthread_mutex_lock(&mutex_fenetre);

    windowsx = buffer[0].width;
    windowsy = buffer[0].height;

    fenetre_ok = 1;

    pthread_cond_signal(&taille_fenetre);
    pthread_mutex_unlock(&mutex_fenetre);
}

void attendreTailleFenetre() {
    pthread_mutex_lock(&mutex_fenetre);

    //Pour éviter les appels fantôme
    while(!fenetre_ok && !fini){ 
        pthread_cond_wait(&taille_fenetre, &mutex_fenetre);
    }
    pthread_mutex_unlock(&mutex_fenetre);
}

void signalerFenetreEtTexturePrete() {
    pthread_mutex_lock(&mutex_fenetre);

    pthread_cond_signal(&fenetre_texture);
    texture_ok = 1;

    pthread_mutex_unlock(&mutex_fenetre);
}

void attendreFenetreTexture() {
    pthread_mutex_lock(&mutex_fenetre);

    //Pareil, on veut éviter les réveils fantôme
    while(!texture_ok && !fini){
        pthread_cond_wait(&fenetre_texture, &mutex_fenetre);    
    }
    
    pthread_mutex_unlock(&mutex_fenetre);
}

bool debutConsommerTexture() {
    pthread_mutex_lock(&prod_cons);
    while (nbr_textures_deposees == 0 && !fini){
        pthread_cond_wait(&peut_cons, &prod_cons);
    }
    bool continuer = !fini;
    pthread_mutex_unlock(&prod_cons);
    return continuer;
}

void finConsommerTexture() {
    pthread_mutex_lock(&prod_cons);
    nbr_textures_deposees--;
    if (nbr_textures_deposees == NBTEX - 1){
        pthread_cond_signal(&peut_prod);
    }
    pthread_mutex_unlock(&prod_cons);
}

bool debutDeposerTexture() {
    pthread_mutex_lock(&prod_cons);
    while (nbr_textures_deposees >= NBTEX && !fini){
        pthread_cond_wait(&peut_prod, &prod_cons);
    }
    bool continuer = !fini;
    pthread_mutex_unlock(&prod_cons);
    return continuer;
}

void finDeposerTexture() {
    pthread_mutex_lock(&prod_cons);
    nbr_textures_deposees++;
    if (nbr_textures_deposees == 1){
        pthread_cond_signal(&peut_cons);
    }
    pthread_mutex_unlock(&prod_cons);

}

/* Fin de lecture : on positionne fini sous chaque verrou puis on réveille
   tous les threads bloqués, sinon un producteur ou un consommateur en
   attente ne verrait jamais la fin et le join du main bloquerait. */
void signalerFin() {
    pthread_mutex_lock(&prod_cons);
    fini = true;
    pthread_cond_broadcast(&peut_prod);
    pthread_cond_broadcast(&peut_cons);
    pthread_mutex_unlock(&prod_cons);

    pthread_mutex_lock(&mutex_fenetre);
    pthread_cond_broadcast(&taille_fenetre);
    pthread_cond_broadcast(&fenetre_texture);
    pthread_mutex_unlock(&mutex_fenetre);
}

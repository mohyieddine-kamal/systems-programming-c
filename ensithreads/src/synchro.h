#ifndef SYNCHRO_H
#define SYNCHRO_H

#include "ensitheora.h"
#include <stdbool.h>
#include <stdatomic.h>

/* Passe à true à la fin de la lecture (fin de fichier ou fenêtre fermée) */
extern _Atomic bool fini;

/* Les extern des variables pour la synchro ici */

/* Fonctions de synchro à implanter */

void envoiTailleFenetre(th_ycbcr_buffer buffer);
void attendreTailleFenetre();

void attendreFenetreTexture();
void signalerFenetreEtTexturePrete();

/* Retournent false si la lecture est terminée (fini) */
bool debutConsommerTexture();
void finConsommerTexture();

bool debutDeposerTexture();
void finDeposerTexture();

/* Termine la lecture et réveille tous les threads en attente */
void signalerFin();

#endif

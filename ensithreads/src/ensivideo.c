#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <unistd.h>

#include <pthread.h>
#include "oggstream.h"
#include "stream_common.h"
#include "ensivideo.h"

pthread_t theora2sdlthread;

int main(int argc, char *argv[static argc+1]) {
  int res;

  pthread_t theora;
  pthread_t vorbis;
  if (argc != 2) {
    fprintf(stderr, "Usage: %s FILE.ogv\n", argv[0]);
    exit(EXIT_FAILURE);
  }
  assert(argc == 2);

  // Initialisation de la SDL
  res = SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS);
  atexit(SDL_Quit);
  assert(res == 0);

  // Un thread par flux : le lecteur vorbis (son) et le lecteur theora
  // (vidéo), qui lance lui-même le thread d'affichage draw2SDL
  pthread_create(&vorbis, NULL, vorbisStreamReader, argv[1]);
  pthread_create(&theora, NULL, theoraStreamReader, argv[1]);

  // attendre la fin du son
  pthread_join(vorbis, NULL);
  // 1 seconde de son est mise en avance dans le tampon audio :
  // on attend qu'elle soit jouée avant de quitter
  sleep(1);

  pthread_join(theora, NULL);
  if (theora2sdl_lance)
    pthread_join(theora2sdlthread, NULL);

  exit(EXIT_SUCCESS);
}

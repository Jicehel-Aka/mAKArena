/*
===============================================================================
  ai_task.h — La recherche dans sa propre tache (mAKArena)
-------------------------------------------------------------------------------
  POURQUOI. Au niveau Difficile, la recherche peut tourner 4 secondes. Appelee
  depuis la boucle de jeu, elle FIGE la console : plus d'affichage, plus de son,
  le combo de retour au loader ne repond plus. On croirait a un plantage.
  (Lecon apprise sur AKA Chess, et reappliquee ici d'emblee.)

  Chaque jeu fournit une fonction qui fait SA recherche et range SON resultat.
  La tache ne connait rien des jeux — elle appelle un pointeur.
===============================================================================
*/
#pragma once
#include <cstdint>

namespace shell {

typedef void (*AiFn)();

void ai_init();
void ai_request(AiFn fn);
bool ai_busy();
bool ai_take_done();          // vrai UNE fois, quand la recherche vient de finir
void ai_abort();              // interrompt : les moteurs testent ce drapeau

// Drapeau d'interruption, passe aux moteurs de recherche.
volatile bool* ai_stop_flag();

} // namespace shell

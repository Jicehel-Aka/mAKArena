/*
===============================================================================
  game_module.h — L'interface commune des jeux (mAKArena)
-------------------------------------------------------------------------------
  Quatre jeux, une seule coquille. Chaque jeu se resume a six fonctions : la
  coquille s'occupe du reste (menus, regles, options, langue, sauvegarde, retour
  au loader). Ajouter un 5e jeu, c'est ecrire ces six fonctions — et rien d'autre.
===============================================================================
*/
#pragma once
#include <cstdint>
#include "i18n.h"

namespace shell {

// Resultat du point de vue du JOUEUR HUMAIN.
enum Outcome : int8_t { OUT_ONGOING = 0, OUT_WIN = 1, OUT_LOSS = -1, OUT_DRAW = 2 };

struct GameModule {
    i18n::GameId id;

    // Demarre une partie. `level` : 0 = Simple, 1 = Normal, 2 = Difficile.
    // `human_first` : le joueur commence-t-il ?
    void (*start)(int level, bool human_first);

    // Une frame. Gere les entrees et lance l'IA quand c'est son tour.
    void (*update)(uint32_t now_ms);

    // Dessine le plateau (la coquille dessine les bandeaux autour).
    void (*draw)(uint32_t now_ms);

    Outcome (*outcome)();

    void (*undo)();
    void (*redo)();

    // Ligne d'etat affichee en bas (score, trait, message...). Peut renvoyer "".
    const char* (*status)();
};

// Les quatre jeux.
const GameModule& module_othello();
const GameModule& module_connect4();
const GameModule& module_gomoku();
const GameModule& module_oware();
const GameModule& module_breakthrough();

} // namespace shell

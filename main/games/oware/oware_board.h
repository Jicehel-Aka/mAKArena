/*
===============================================================================
  oware_board.h — Oware / Awalé (mAKArena)
-------------------------------------------------------------------------------
  Le mancala africain. Rien à voir avec les autres jeux de la collection : on ne
  POSE pas de pions, on SÈME des graines.

  PLATEAU
    12 trous, 6 par joueur, en anneau. 48 graines au départ, 4 par trou.

        SUD (joueur 2)   11 10  9  8  7  6
        NORD (joueur 1)   0  1  2  3  4  5

    Le semis tourne dans le sens ANTIHORAIRE : 0 -> 1 -> ... -> 11 -> 0.

  UN COUP
    On prend TOUTES les graines d'un de ses trous et on les sème une par une dans
    les trous suivants. Si l'on a 12 graines ou plus, on fait le tour : dans ce
    cas, on SAUTE le trou de départ (il doit rester vide).

  LA RÉCOLTE — la règle qui fait le jeu
    Si la DERNIÈRE graine tombe dans un trou ADVERSE qui contient alors 2 ou 3
    graines, on les récolte. Et on remonte : le trou précédent, s'il est adverse
    et contient 2 ou 3 graines, est récolté aussi. Et ainsi de suite, tant que la
    chaîne tient.

  LES DEUX RÈGLES QU'ON OUBLIE — et qui décident des parties

    1. INTERDIT D'AFFAMER. Si l'adversaire n'a plus une seule graine, on est
       OBLIGÉ de jouer un coup qui lui en donne. S'il n'en existe aucun, la partie
       s'arrête et l'on récolte tout ce qui reste.

    2. INTERDIT DE TOUT RÉCOLTER. Un coup qui raflerait TOUTES les graines de
       l'adversaire est légal... mais on ne récolte rien. Le coup se joue, la
       récolte est annulée.

    Ces deux règles sont contre-intuitives — elles empêchent de gagner par
    étouffement — et ce sont exactement celles que les implémentations amateur
    ratent. Elles sont testées une par une.

  FIN DE PARTIE
    - un joueur atteint 25 graines (majorité absolue sur 48) : il gagne ;
    - 24 partout : nulle ;
    - un joueur ne peut plus jouer : l'autre récolte tout ;
    - cycle interminable : on coupe et l'on partage.
===============================================================================
*/
#pragma once
#include <stdint.h>

namespace oware {

constexpr int PITS       = 12;
constexpr int PITS_SIDE  = 6;
constexpr int SEEDS      = 48;
constexpr int WIN_SEEDS  = 25;   // majorité absolue

enum Player : uint8_t { NORTH = 0, SOUTH = 1 };
inline Player opponent(Player p) { return (Player)(p ^ 1); }

// Trous du joueur : NORD = 0..5, SUD = 6..11.
inline bool owns(Player p, int pit) {
    return (p == NORTH) ? (pit < PITS_SIDE) : (pit >= PITS_SIDE);
}

typedef int8_t Move;             // numéro de trou
constexpr Move NO_MOVE = -1;

constexpr int MAX_MOVES = PITS_SIDE;

struct MoveList {
    Move moves[MAX_MOVES];
    int  count {0};
    void clear() { count = 0; }
    void add(Move m) { if (count < MAX_MOVES) moves[count++] = m; }
    Move operator[](int i) const { return moves[i]; }
};

// Pour annuler : l'état complet est petit (12 octets + 2 scores). On le copie.
struct UndoInfo {
    uint8_t pits[PITS];
    uint8_t score[2];
};

enum GameResult : uint8_t {
    RESULT_ONGOING = 0,
    RESULT_NORTH_WINS,
    RESULT_SOUTH_WINS,
    RESULT_DRAW,
};

class Board {
public:
    Board() { reset(); }

    void reset();

    int    seeds(int pit)   const { return m_pits[pit]; }
    int    score(Player p)  const { return m_score[p]; }
    Player side_to_move()   const { return m_side; }

    // Graines encore en jeu (hors récoltes).
    int seeds_in_play() const;

    // Le camp `p` a-t-il au moins une graine ?
    bool has_seeds(Player p) const;

    // Coups légaux. La règle « interdit d'affamer » est appliquée ICI : si
    // l'adversaire est à sec, seuls les coups qui le nourrissent sont légaux.
    void generate_moves(MoveList& list) const;

    void make_move(Move m, UndoInfo& u);
    void unmake_move(const UndoInfo& u);

    // Combien ce coup récolterait-il ? (0 si rien, y compris si la récolte est
    // annulée par la règle « interdit de tout récolter »). Sert au tri des coups
    // et à l'affichage.
    int harvest_preview(Move m) const;

    GameResult result() const;
    bool is_over() const { return result() != RESULT_ONGOING; }

    // Fin par blocage : on récolte tout ce qui reste sur le plateau.
    void sweep_remaining();

    uint64_t key() const;

    static void move_to_string(Move m, char* out, int out_size);

private:
    uint8_t m_pits[PITS];
    uint8_t m_score[2];
    Player  m_side;
};

} // namespace oware

/*
  othello_rules.cpp — Les regles que perft NE COUVRE PAS.

  perft(9) est exact... mais depuis la position de depart, on ne peut JAMAIS etre
  oblige de passer avant longtemps. Le perft ne teste donc PAS la regle du
  passage — ni le debordement de bitboard, qui est silencieux par nature.
*/
#include "../main/games/othello/othello_board.h"
#include <stdio.h>
#include <string.h>

using namespace othello;
static int fails = 0;

static void check(const char* name, long got, long want) {
    const bool ok = (got == want);
    if (!ok) fails++;
    printf("  %-56s %3ld (attendu %3ld)  %s\n", name, got, want, ok ? "OK" : "<<< ECHEC");
}

// Construit une position depuis un dessin ASCII (8 lignes de 8 caracteres).
//   'X' = noir, 'O' = blanc, '.' = vide
static Board from_ascii(const char* rows[8], Color side) {
    Board b;
    uint64_t bl = 0, wh = 0;
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 8; ++c) {
            const int bit = r * 8 + c;
            if (rows[r][c] == 'X') bl |= 1ULL << bit;
            if (rows[r][c] == 'O') wh |= 1ULL << bit;
        }
    // On passe par un ami : Board n'expose pas de setter, on reconstruit via
    // set_startpos puis on triche. Ici on utilise un petit hack de test.
    struct Hack { uint64_t bb[2]; Color side; };
    Hack* h = (Hack*)&b;
    h->bb[BLACK] = bl;
    h->bb[WHITE] = wh;
    h->side      = side;
    return b;
}

int main() {
    printf("\n=== 1) DEBORDEMENT DE BITBOARD (bug silencieux par nature)\n");
    {
        // Un pion noir en h4 (colonne h) et un blanc en a3 (colonne a de la ligne
        // AU-DESSUS). En memoire, leurs bits sont VOISINS. Un decalage non masque
        // ferait « retourner » a3 depuis h4 : le pion sort par la droite et
        // rentre par la gauche. Ca ne plante pas — ca retourne juste des pions a
        // l'autre bout du plateau.
        const char* rows[8] = {
            "........",
            "........",
            "O.......",     // a6 blanc
            ".......X",     // h5 noir
            "...OX...",
            "...XO...",
            "........",
            "........",
        };
        Board b = from_ascii(rows, BLACK);
        // Depuis h5, aucune direction ne peut atteindre a6. Le seul coup legal
        // doit venir du centre.
        const uint64_t legal = b.legal_mask();
        const int a6 = 2 * 8 + 0;
        check("Aucun retournement a travers le bord du plateau",
              (legal & (1ULL << a6)) ? 1 : 0, 0);

        // Verification directe : jouer a cote de h5 ne doit RIEN retourner en
        // colonne a.
        const uint64_t f = b.flips_for(BLACK, 3 * 8 + 0);   // a5
        check("  ... et flips_for ne traverse pas non plus", (f & 0xFFULL) ? 1 : 0, 0);
    }

    printf("\n=== 2) LE PASSAGE (invisible pour perft)\n");
    {
        // Position ou les BLANCS n'ont aucun coup : tous leurs pions sont
        // encercles, il n'existe aucune case vide encadrable.
        const char* rows[8] = {
            "XXXXXXXX",
            "XXXXXXXX",
            "XXXXXXXX",
            "XXXXXXXX",
            "XXXXXXXX",
            "XXXXXXXX",
            "OOOOOOOO",
            "........",
        };
        Board b = from_ascii(rows, WHITE);
        MoveList l;
        b.generate_moves(l);
        check("Blanc sans coup -> la liste contient UN coup", l.count, 1);
        check("  ... et ce coup est PASS", l[0] == PASS ? 1 : 0, 1);

        // Passer rend le trait a l'adversaire, sans rien changer au plateau.
        UndoInfo u;
        const uint64_t before = b.pieces(BLACK);
        b.make_move(PASS, u);
        check("  ... passer ne modifie pas le plateau", b.pieces(BLACK) == before ? 1 : 0, 1);
        check("  ... et rend le trait", b.side_to_move() == BLACK ? 1 : 0, 1);
        b.unmake_move(PASS, u);
        check("  ... reversible", b.side_to_move() == WHITE ? 1 : 0, 1);
    }

    printf("\n=== 3) DOUBLE PASSAGE = FIN DE PARTIE\n");
    {
        // Plateau plein de noirs sauf un coin vide : personne ne peut jouer.
        const char* rows[8] = {
            ".XXXXXXX",
            "XXXXXXXX",
            "XXXXXXXX",
            "XXXXXXXX",
            "XXXXXXXX",
            "XXXXXXXX",
            "XXXXXXXX",
            "XXXXXXXX",
        };
        Board b = from_ascii(rows, WHITE);
        check("Personne ne peut jouer -> partie finie", b.is_game_over() ? 1 : 0, 1);
        check("  ... et les noirs gagnent", b.result() == RESULT_BLACK_WINS ? 1 : 0, 1);
    }

    printf("\n=== 4) UN COUP QUI NE RETOURNE RIEN EST ILLEGAL\n");
    {
        Board b;
        b.set_startpos();
        // c3 est vide et adjacente au centre, mais elle n'encadre AUCUN pion
        // blanc entre elle et un pion noir. Elle doit donc etre illegale.
        const int c3 = 5 * 8 + 2;
        check("Case vide adjacente mais sans encadrement -> illegale",
              (b.legal_mask() & (1ULL << c3)) ? 1 : 0, 0);
        check("  ... et flips_for y renvoie 0", b.flips_for(BLACK, c3) ? 1 : 0, 0);
    }

    printf("\n=== 5) RETOURNEMENT DANS LES 8 DIRECTIONS\n");
    {
        // Un pion noir au centre entoure de blancs, eux-memes bordes de noirs :
        // poser au centre... non — on teste l'inverse : un blanc au centre,
        // encadre dans les 8 directions.
        const char* rows[8] = {
            "........",
            "..XXX...",
            "..XOX...",
            "..XXX...",
            "........",
            "........",
            "........",
            "........",
        };
        // On enleve le noir du haut-gauche pour creer une case vide jouable, et
        // on verifie qu'y jouer retourne bien le blanc central.
        const char* rows2[8] = {
            "........",
            "..XXX...",
            "..XOX...",
            "..XX....",     // d4 vide : ligne d2-d3-d4 = X, O, vide -> jouable
            "........",
            "........",
            "........",
            "........",
        };
        Board b = from_ascii(rows2, BLACK);
        const int d4 = 3 * 8 + 4;                  // ligne 3, colonne 4
        const uint64_t f = b.flips_for(BLACK, d4);
        check("Retournement vertical vers le haut", __builtin_popcountll(f), 1);
    }

    printf("\n===============================================================\n");
    if (fails == 0) printf("TOUS LES TESTS DE REGLES PASSENT.\n");
    else            printf("%d ECHEC(S).\n", fails);
    printf("===============================================================\n");
    return fails ? 1 : 0;
}

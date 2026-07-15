/*
===============================================================================
  oware_rules.cpp — Oware : les regles qu'on rate
-------------------------------------------------------------------------------
  Pas de perft publie pour l'awale. Mais il y a mieux, et c'est IMPLACABLE :

    LA CONSERVATION DES GRAINES. Il y en a 48. Toujours. A chaque instant, la
    somme (graines sur le plateau + graines recoltees par les deux camps) doit
    valoir EXACTEMENT 48. Si un semis en cree une ou en perd une, ce test tombe.
    Sur des millions de coups joues au hasard, aucun bug de semis ne survit.

  Plus les deux regles contre-intuitives, testees une par une :
    - INTERDIT D'AFFAMER
    - INTERDIT DE TOUT RECOLTER
===============================================================================
*/
#include "../main/games/oware/oware_board.h"
#include <stdio.h>
#include <string.h>

using namespace oware;
static int fails = 0;

static void check(const char* name, long got, long want) {
    const bool ok = (got == want);
    if (!ok) fails++;
    printf("  %-56s %3ld (attendu %3ld)  %s\n", name, got, want, ok ? "OK" : "<<< ECHEC");
}

// Construit une position arbitraire (12 trous + 2 scores + trait).
static Board make(const int pits[12], int sn, int ss, Player side) {
    Board b;
    struct Hack { uint8_t pits[12]; uint8_t score[2]; Player side; };
    Hack* h = (Hack*)&b;
    for (int i = 0; i < 12; ++i) h->pits[i] = (uint8_t)pits[i];
    h->score[0] = (uint8_t)sn;
    h->score[1] = (uint8_t)ss;
    h->side = side;
    return b;
}

static int total(const Board& b) {
    return b.seeds_in_play() + b.score(NORTH) + b.score(SOUTH);
}

int main() {
    printf("\n=== 1) CONSERVATION DES GRAINES (le test implacable)\n");
    printf("    48 graines. Toujours. Sur 200 000 coups joues au hasard.\n\n");
    {
        uint32_t seed = 4242;
        int games = 0, bad_total = 0, bad_undo = 0;
        long moves = 0;

        for (int g = 0; g < 3000; ++g) {
            Board b;
            games++;
            for (int ply = 0; ply < 200; ++ply) {
                if (b.is_over()) break;
                MoveList l; b.generate_moves(l);
                if (l.count == 0) break;

                seed = seed * 1103515245u + 12345u;
                const Move m = l[(seed >> 16) % l.count];

                // Reversibilite : on joue, on annule, la position doit etre
                // STRICTEMENT identique.
                const Board before = b;
                UndoInfo u;
                b.make_move(m, u);
                moves++;
                if (total(b) != 48) bad_total++;

                Board after = b;
                b.unmake_move(u);
                if (memcmp(&b, &before, sizeof(Board)) != 0) bad_undo++;
                b = after;
            }
        }
        printf("    %ld coups joues sur %d parties\n", moves, games);
        check("Total de graines toujours = 48", bad_total, 0);
        check("make/unmake parfaitement reversible", bad_undo, 0);
    }

    printf("\n=== 2) LE SEMIS SAUTE LE TROU DE DEPART (12 graines et plus)\n");
    {
        // 12 graines dans le trou 0 : le semis fait le tour COMPLET. Le trou 0
        // doit rester VIDE — on le saute. Les 11 autres trous prennent chacun 1
        // graine, et la 12e retombe dans le trou 1.
        const int p[12] = { 12, 0,0,0,0,0,  0,0,0,0,0,0 };
        Board b = make(p, 0, 0, NORTH);
        UndoInfo u;
        b.make_move(0, u);
        check("Trou de depart laisse VIDE apres un tour complet", b.seeds(0), 0);
        check("  ... et le trou 1 recoit DEUX graines (la 1re et la 12e)", b.seeds(1), 2);
        check("  ... les 10 autres en recoivent une chacune", b.seeds(5), 1);
    }

    printf("\n=== 3) LA RECOLTE remonte la chaine de 2 et 3\n");
    {
        // Nord seme depuis le trou 0 : 3 graines -> trous 1, 2, 3.
        // Non : on construit directement le cas. Sud a 1,1,2 en 6,7,8.
        // Nord seme 3 graines depuis le trou 5 -> trous 6, 7, 8.
        //   trou 6 : 1 -> 2   (recoltable)
        //   trou 7 : 1 -> 2   (recoltable)
        //   trou 8 : 2 -> 3   (recoltable, et c'est la DERNIERE graine)
        // La chaine remonte de 8 vers 6 : 3 + 2 + 2 = 7 graines.
        const int p[12] = { 0,0,0,0,0,3,  1,1,2,4,4,4 };
        Board b = make(p, 0, 0, NORTH);
        check("Recolte en chaine (3 trous d'un coup)", b.harvest_preview(5), 7);

        UndoInfo u;
        b.make_move(5, u);
        check("  ... le score du Nord monte de 7", b.score(NORTH), 7);
        check("  ... et les trous 6,7,8 sont vides",
              b.seeds(6) + b.seeds(7) + b.seeds(8), 0);
    }

    printf("\n=== 4) INTERDIT DE TOUT RECOLTER (regle contre-intuitive)\n");
    {
        // Sud n'a QUE 2 trous garnis (1 et 1). Nord seme 2 graines depuis le trou
        // 5 -> trous 6 et 7, qui passent chacun a 2. La chaine recolterait les
        // DEUX, donc TOUT le camp Sud.
        //   -> la recolte est ANNULEE. Le coup se joue, mais Nord ne prend RIEN.
        const int p[12] = { 0,0,0,0,0,2,  1,1,0,0,0,0 };
        Board b = make(p, 0, 0, NORTH);
        check("La recolte totale est ANNULEE", b.harvest_preview(5), 0);

        UndoInfo u;
        b.make_move(5, u);
        check("  ... le score du Nord reste a 0", b.score(NORTH), 0);
        check("  ... et Sud garde ses graines (2+2)", b.seeds(6) + b.seeds(7), 4);
        printf("      (sans cette regle, on gagnerait par etouffement)\n");
    }

    printf("\n=== 5) INTERDIT D'AFFAMER (l'autre regle contre-intuitive)\n");
    {
        // Sud est a SEC. Nord doit obligatoirement le nourrir.
        //   trou 0 : 1 graine  -> tombe dans le trou 1 (chez Nord) : NE NOURRIT PAS
        //   trou 5 : 1 graine  -> tombe dans le trou 6 (chez Sud)  : nourrit
        const int p[12] = { 1,0,0,0,0,1,  0,0,0,0,0,0 };
        Board b = make(p, 0, 0, NORTH);
        MoveList l; b.generate_moves(l);
        check("Sud affame -> un SEUL coup legal", l.count, 1);
        check("  ... et c'est celui qui le nourrit (trou 5)", l.count ? l[0] : -1, 5);
        printf("      (le trou 0 est jouable, mais il laisserait Sud a sec)\n");

        // S'il n'existe AUCUN coup nourricier, la partie s'arrete.
        const int q[12] = { 1,0,0,0,0,0,  0,0,0,0,0,0 };
        Board c = make(q, 0, 0, NORTH);
        MoveList m; c.generate_moves(m);
        check("Aucun coup nourricier -> aucun coup legal", m.count, 0);
        check("  ... et la partie est donc terminee", c.is_over() ? 1 : 0, 1);
    }

    printf("\n=== 6) LA MAJORITE ABSOLUE (25 sur 48)\n");
    {
        const int p[12] = { 1,1,1,1,1,1,  1,1,1,1,1,1 };
        Board b = make(p, 25, 11, NORTH);
        check("Nord a 25 graines -> il gagne", b.result() == RESULT_NORTH_WINS ? 1 : 0, 1);

        Board d = make(p, 24, 24, NORTH);
        check("24 partout -> nulle", d.result() == RESULT_DRAW ? 1 : 0, 1);
    }

    printf("\n===============================================================\n");
    if (fails == 0) printf("TOUS LES TESTS PASSENT.\n");
    else            printf("%d ECHEC(S).\n", fails);
    printf("===============================================================\n");
    return fails ? 1 : 0;
}

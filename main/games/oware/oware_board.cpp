/*
===============================================================================
  oware_board.cpp — Oware / Awale (mAKArena)
===============================================================================
*/
#include "oware_board.h"
#include <string.h>
#include <stdio.h>

namespace oware {

// =============================================================================
//  Deux operations DISTINCTES : semer, puis recolter.
//
//  Ma premiere version les melangeait dans une seule fonction, avec un chemin
//  d'annulation de recolte qui tournait en rond. Separer les deux rend chaque
//  regle lisible — et surtout, rend la regle « interdit de tout recolter »
//  triviale : il suffit de NE PAS appliquer la recolte.
// =============================================================================

// Seme les graines du trou `pit`. Renvoie le DERNIER trou seme.
static int sow(int pit, uint8_t* pits) {
    int hand = pits[pit];
    pits[pit] = 0;

    int cur = pit;
    while (hand > 0) {
        cur = (cur + 1) % PITS;
        // On SAUTE le trou de depart si l'on fait le tour complet : il doit
        // rester vide. Avec 12 graines ou plus, ca arrive — et l'oublier decale
        // tout le semis d'un cran.
        if (cur == pit) continue;
        pits[cur]++;
        hand--;
    }
    return cur;
}

// Recolte depuis le dernier trou seme, en remontant. Vide les trous recoltes et
// renvoie le total.
static int harvest(uint8_t* pits, int last, Player who) {
    int total = 0;
    int scan  = last;

    // On remonte TANT QUE le trou est ADVERSE et contient 2 ou 3 graines.
    // Le test owns() arrete la chaine des qu'on atteint son propre camp : pas
    // besoin de compter les tours.
    while (!owns(who, scan) && (pits[scan] == 2 || pits[scan] == 3)) {
        total += pits[scan];
        pits[scan] = 0;
        scan = (scan - 1 + PITS) % PITS;
    }
    return total;
}

static bool side_has_seeds(const uint8_t* pits, Player p) {
    const int from = (p == NORTH) ? 0 : PITS_SIDE;
    for (int i = from; i < from + PITS_SIDE; ++i)
        if (pits[i]) return true;
    return false;
}

// =============================================================================
void Board::reset() {
    for (int i = 0; i < PITS; ++i) m_pits[i] = 4;
    m_score[0] = 0;
    m_score[1] = 0;
    m_side     = NORTH;
}

int Board::seeds_in_play() const {
    int n = 0;
    for (int i = 0; i < PITS; ++i) n += m_pits[i];
    return n;
}

bool Board::has_seeds(Player p) const { return side_has_seeds(m_pits, p); }

// -----------------------------------------------------------------------------
// Applique un coup sur une copie. Renvoie la recolte (0 si elle est ANNULEE).
// C'est le coeur du jeu, et les deux regles contre-intuitives sont ici.
// -----------------------------------------------------------------------------
static int apply(const uint8_t* in, uint8_t* out, int pit, Player who) {
    memcpy(out, in, PITS);
    const int last = sow(pit, out);

    uint8_t after[PITS];
    memcpy(after, out, PITS);
    const int h = harvest(after, last, who);

    // --- REGLE : INTERDIT DE TOUT RECOLTER -----------------------------------
    // Si la recolte privait l'adversaire de TOUTES ses graines, elle est ANNULEE.
    // Le coup se joue quand meme — on a « touche » les graines sans avoir le
    // droit de les prendre. C'est ce qui empeche de gagner par etouffement.
    if (h > 0 && !side_has_seeds(after, opponent(who)))
        return 0;                       // `out` contient le plateau APRES SEMIS, sans recolte

    memcpy(out, after, PITS);
    return h;
}

void Board::generate_moves(MoveList& list) const {
    list.clear();

    const Player me   = m_side;
    const Player opp  = opponent(me);
    const int    from = (me == NORTH) ? 0 : PITS_SIDE;

    const bool opp_starving = !has_seeds(opp);

    for (int i = from; i < from + PITS_SIDE; ++i) {
        if (m_pits[i] == 0) continue;

        // --- REGLE : INTERDIT D'AFFAMER --------------------------------------
        // Si l'adversaire est a sec, seuls les coups qui lui DONNENT au moins une
        // graine sont legaux. Sans cette regle, on gagnerait en l'etouffant, et le
        // jeu perdrait tout son sel.
        //
        // Il suffit de regarder l'etat APRES SEMIS : si la recolte devait tout
        // prendre, elle serait de toute facon annulee (regle ci-dessus), donc
        // l'adversaire garderait ses graines.
        if (opp_starving) {
            uint8_t tmp[PITS];
            memcpy(tmp, m_pits, PITS);
            sow(i, tmp);
            if (!side_has_seeds(tmp, opp)) continue;
        }

        list.add((Move)i);
    }
}

void Board::make_move(Move m, UndoInfo& u) {
    memcpy(u.pits, m_pits, PITS);
    u.score[0] = m_score[0];
    u.score[1] = m_score[1];

    const Player me = m_side;

    uint8_t out[PITS];
    const int h = apply(m_pits, out, m, me);

    memcpy(m_pits, out, PITS);
    m_score[me] = (uint8_t)(m_score[me] + h);
    m_side = opponent(m_side);
}

void Board::unmake_move(const UndoInfo& u) {
    memcpy(m_pits, u.pits, PITS);
    m_score[0] = u.score[0];
    m_score[1] = u.score[1];
    m_side     = opponent(m_side);
}

int Board::harvest_preview(Move m) const {
    uint8_t out[PITS];
    return apply(m_pits, out, m, m_side);
}

void Board::sweep_remaining() {
    for (int i = 0; i < PITS; ++i) {
        if (!m_pits[i]) continue;
        const Player p = (i < PITS_SIDE) ? NORTH : SOUTH;
        m_score[p] = (uint8_t)(m_score[p] + m_pits[i]);
        m_pits[i] = 0;
    }
}

GameResult Board::result() const {
    if (m_score[NORTH] >= WIN_SEEDS) return RESULT_NORTH_WINS;
    if (m_score[SOUTH] >= WIN_SEEDS) return RESULT_SOUTH_WINS;
    if (m_score[NORTH] == 24 && m_score[SOUTH] == 24) return RESULT_DRAW;

    MoveList l;
    generate_moves(l);
    if (l.count == 0) {
        // Blocage : chacun recolte son cote.
        int s[2] = { m_score[0], m_score[1] };
        for (int i = 0; i < PITS; ++i)
            s[(i < PITS_SIDE) ? NORTH : SOUTH] += m_pits[i];
        if (s[NORTH] > s[SOUTH]) return RESULT_NORTH_WINS;
        if (s[SOUTH] > s[NORTH]) return RESULT_SOUTH_WINS;
        return RESULT_DRAW;
    }
    return RESULT_ONGOING;
}

uint64_t Board::key() const {
    uint64_t h = 0;
    for (int i = 0; i < PITS; ++i) h = h * 51 + m_pits[i];
    h = h * 51 + m_score[0];
    h = h * 2  + m_side;
    h ^= h >> 30;  h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 27;  h *= 0x94D049BB133111EBULL;
    h ^= h >> 31;
    return h;
}

void Board::move_to_string(Move m, char* out, int out_size) {
    if (m == NO_MOVE) { snprintf(out, out_size, "--"); return; }
    if (m < PITS_SIDE) snprintf(out, out_size, "%c", (char)('A' + m));
    else               snprintf(out, out_size, "%c", (char)('a' + (m - PITS_SIDE)));
}

} // namespace oware

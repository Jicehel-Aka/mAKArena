#!/usr/bin/env python3
"""
 gen_i18n.py — Textes de l'mAKArena (5 langues latines)

 Les REGLES de chaque jeu sont ici aussi : ce sont des chaines comme les autres.
 Elles sont volontairement COURTES — une regle qu'on ne lit pas ne sert a rien.
 Chaque ligne tient en 38 caracteres (320 px / 8 px, moins les marges).
"""
import os, sys

LANGS = ['fr', 'en', 'de', 'es', 'it']
LANG_NAMES = ['Français', 'English', 'Deutsch', 'Español', 'Italiano']

S = [
 # --- coquille ---------------------------------------------------------------
 ('TITLE',        "mAKArena",              "AKAdemy",              "mAKArena",            "AKAdemia",            "AKAdemia"),
 ('SUBTITLE',     "Jeux de plateau",       "Board games",          "Brettspiele",         "Juegos de mesa",      "Giochi da tavolo"),
 ('PRESS_A',      "Appuyez sur A",         "Press A",              "Drücke A",            "Pulsa A",             "Premi A"),
 ('PLAY',         "Jouer",                 "Play",                 "Spielen",             "Jugar",               "Gioca"),
 ('RULES',        "Règles du jeu",         "Rules",                "Spielregeln",         "Reglas",              "Regole"),
 ('CONTROLS',     "Commandes",             "Controls",             "Steuerung",           "Controles",           "Comandi"),
 ('OPTIONS',      "Options",               "Options",              "Optionen",            "Opciones",            "Opzioni"),
 ('QUIT',         "Quitter",               "Quit",                 "Beenden",             "Salir",               "Esci"),
 ('BACK',         "Retour",                "Back",                 "Zurück",              "Volver",              "Indietro"),
 ('LEVEL',        "Niveau",                "Level",                "Stufe",               "Nivel",               "Livello"),
 ('LVL_1',        "Simple",                "Simple",               "Einfach",             "Sencillo",            "Facile"),
 ('LVL_2',        "Normal",                "Normal",               "Normal",              "Normal",              "Normale"),
 ('LVL_3',        "Difficile",             "Hard",                 "Schwer",              "Difícil",             "Difficile"),
 ('LANG',         "Langue",                "Language",             "Sprache",             "Idioma",              "Lingua"),
 ('MUSIC',        "Musique",               "Music",                "Musik",               "Música",              "Musica"),
 ('SFX',          "Effets",                "Effects",              "Effekte",             "Efectos",             "Effetti"),
 ('HINTS',        "Aide coups",            "Move hints",           "Zughilfe",            "Ayuda",               "Aiuto mosse"),
 ('CALIB',        "Recalibrer joystick",   "Recalibrate joystick", "Joystick kalibrieren","Calibrar joystick",   "Calibra joystick"),
 ('YES',          "OUI",                   "YES",                  "JA",                  "SI",                  "SI"),
 ('NO',           "NON",                   "NO",                   "NEIN",                "NO",                  "NO"),
 ('QUIT_CONFIRM', "Quitter le jeu ?",      "Quit the game?",       "Spiel beenden?",      "¿Salir del juego?",   "Uscire dal gioco?"),
 ('YOUR_TURN',    "À vous",                "Your turn",            "Du bist dran",        "Tu turno",            "Tocca a te"),
 ('THINKING',     "Réflexion",             "Thinking",             "Denkt",               "Pensando",            "Pensa"),
 ('YOU_WIN',      "VOUS GAGNEZ !",         "YOU WIN!",             "DU GEWINNST!",        "¡GANAS!",             "HAI VINTO!"),
 ('YOU_LOSE',     "VOUS PERDEZ",           "YOU LOSE",             "DU VERLIERST",        "PIERDES",             "HAI PERSO"),
 ('DRAW',         "ÉGALITÉ",               "DRAW",                 "UNENTSCHIEDEN",       "EMPATE",              "PAREGGIO"),
 ('PASS',         "Vous passez",           "You pass",             "Du setzt aus",        "Pasas",               "Passi"),
 ('AI_PASS',      "L'adversaire passe",    "Opponent passes",      "Gegner setzt aus",    "El rival pasa",       "L'avversario passa"),
 ('UNDONE',       "Coup annulé",           "Move undone",          "Zug zurück",          "Jugada anulada",      "Mossa annullata"),
 ('REDONE',       "Coup rejoué",           "Move redone",          "Zug wiederholt",      "Jugada rehecha",      "Mossa ripetuta"),
 ('ILLEGAL',      "Coup impossible",       "Illegal move",         "Ungültiger Zug",      "Jugada ilegal",       "Mossa illegale"),
 ('MORE',         "Suite : bas",           "More: down",           "Weiter: unten",       "Más: abajo",          "Altro: giù"),
 # --- barres d'aide (40 caracteres MAXIMUM : 320 px / 8 px) -------------------
 ('HELP_GAME',    "A:jouer B:annul D:defaire R1:refaire",
                  "A:play B:cancel D:undo R1:redo",
                  "A:Zug B:Abbr. D:zurück R1:vor",
                  "A:jugar B:anular D:atrás R1:rehacer",
                  "A:gioca B:annulla D:indietro R1:avanti"),
 ('HELP_MENU',    "A: valider     B: retour",
                  "A: confirm     B: back",
                  "A: bestätigen  B: zurück",
                  "A: aceptar     B: volver",
                  "A: conferma    B: indietro"),
 # --- noms des jeux ----------------------------------------------------------
 ('G_OTHELLO',    "Othello",               "Othello",              "Othello",             "Othello",             "Othello"),
 ('G_CONNECT4',   "Puissance 4",           "Connect Four",         "Vier gewinnt",        "Conecta 4",           "Forza 4"),
 ('G_GOMOKU',     "Gomoku",                "Gomoku",               "Gomoku",              "Gomoku",              "Gomoku"),
 ('G_OWARE',      "Awalé",                 "Oware",                "Oware",               "Oware",               "Oware"),
 ('G_BREAK',      "Breakthrough",          "Breakthrough",         "Breakthrough",        "Breakthrough",        "Breakthrough"),
 ('SCREENSHOT',   "Capture d'écran",       "Screenshot",           "Screenshot",          "Captura",             "Screenshot"),
 ('SHOT_OK',      "Capture enregistrée",   "Screenshot saved",     "Screenshot gespeich.","Captura guardada",    "Screenshot salvato"),
]

# --- REGLES : une chaine par ligne, elles s'affichent a la suite ---------------
# Chaque ligne : 38 caracteres MAXIMUM.
RULES = {
 'BREAK': [
  ("Vos pions avancent d'UNE case :",       "Your pawns move ONE square:",         "Deine Bauern ziehen EIN Feld:",       "Tus peones avanzan UNA casilla:",    "I pedoni avanzano UNA casella:"),
  ("tout droit ou en diagonale, vers",      "straight or diagonally forward,",     "gerade oder diagonal vorwaerts,",     "recto o en diagonal, hacia",         "dritto o in diagonale, in avanti"),
  ("l'avant, sur une case VIDE.",           "onto an EMPTY square.",               "auf ein LEERES Feld.",                "adelante, a una casilla VACIA.",     "su una casella VUOTA."),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("Ils capturent UNIQUEMENT en",           "They capture ONLY diagonally",        "Sie schlagen NUR diagonal",           "Capturan SOLO en diagonal",          "Catturano SOLO in diagonale"),
  ("diagonale avant. JAMAIS tout droit :",  "forward. NEVER straight ahead:",      "vorwaerts. NIE geradeaus:",           "hacia adelante. NUNCA de frente:",   "in avanti. MAI dritto:"),
  ("un pion adverse juste devant vous",     "an enemy pawn right in front of",     "ein Bauer direkt davor BLOCKIERT.",   "un peon justo delante te BLOQUEA.",  "un pedone davanti ti BLOCCA."),
  ("vous BLOQUE.",                          "you BLOCKS you.",                     "",                                    "",                                   ""),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("Gagne le premier qui atteint la",       "First to reach the opponent's back",  "Wer die gegnerische Grundreihe",      "Gana quien llegue a la fila del",    "Vince chi arriva alla traversa"),
  ("rangee adverse. Ou celui qui capture",  "row wins. Or who captures all",       "erreicht, gewinnt. Oder wer alle",    "rival. O quien capture todos.",      "avversaria. O chi cattura tutto."),
  ("tous les pions ennemis.",               "enemy pawns.",                        "Bauern schlaegt.",                    "",                                   ""),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("CONSEIL : un pion isole tombe. La",     "TIP: a lone pawn falls. Strength",    "TIPP: ein einzelner Bauer faellt.",   "CONSEJO: un peon solo cae. La",      "CONSIGLIO: un pedone solo cade."),
  ("force vient des COLONNES de pions",     "comes from COLUMNS of pawns that",    "Staerke kommt aus SPALTEN, die",      "fuerza viene de COLUMNAS que se",    "La forza viene da COLONNE che si"),
  ("qui se protegent entre eux.",           "protect each other.",                 "sich gegenseitig decken.",            "protegen entre si.",                 "proteggono a vicenda."),
 ],
 'OTHELLO': [
  ("Posez un pion de facon a ENCADRER",     "Place a disc so it BRACKETS",         "Setze einen Stein, der gegnerische",  "Coloca una ficha ENCERRANDO",        "Posiziona un disco RACCHIUDENDO"),
  ("des pions adverses entre le votre",     "opponent discs between it and",       "Steine zwischen ihm und einem",       "fichas rivales entre ella y",        "dischi avversari tra esso e"),
  ("et un autre des votres. Tous les",      "another of yours. All bracketed",     "eigenen einschliesst. Alle",          "otra tuya. Todas las fichas",        "un altro tuo. Tutti i dischi"),
  ("pions encadres sont RETOURNES.",        "discs are FLIPPED.",                  "Steine werden UMGEDREHT.",            "encerradas se GIRAN.",               "racchiusi si GIRANO."),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("Un coup qui ne retourne rien est",      "A move that flips nothing is",        "Ein Zug ohne Umdrehung ist",          "Una jugada que no gira nada es",     "Una mossa che non gira nulla"),
  ("ILLEGAL. Si vous n'avez aucun coup,",   "ILLEGAL. With no legal move you",     "UNGUELTIG. Ohne Zug setzt man aus.",  "ILEGAL. Sin jugada, PASAS.",         "e' ILLEGALE. Senza mosse, PASSI."),
  ("vous PASSEZ. Si les deux camps",        "PASS. If both pass, the game ends.",  "Setzen beide aus, endet das Spiel.",  "Si ambos pasan, la partida acaba.",  "Se entrambi passano, finisce."),
  ("passent, la partie est finie.",         "",                                    "",                                    "",                                   ""),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("Le vainqueur a le plus de pions.",      "Most discs wins.",                    "Wer mehr Steine hat, gewinnt.",       "Gana quien tenga mas fichas.",       "Vince chi ha piu' dischi."),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("CONSEIL : les COINS ne peuvent",        "TIP: CORNERS can never be",           "TIPP: ECKEN sind unumdrehbar.",       "CONSEJO: las ESQUINAS no se",        "CONSIGLIO: gli ANGOLI non si"),
  ("jamais etre retournes. Et avoir le",    "flipped. And having the most",        "Und die meisten Steine zu haben",     "giran nunca. Y tener mas fichas",     "girano mai. E avere piu' dischi"),
  ("plus de pions au milieu de la partie",  "discs mid-game is often BAD.",        "ist mittendrin oft SCHLECHT.",        "a mitad de partida suele ser MALO.", "a meta' partita e' spesso MALE."),
  ("est souvent MAUVAIS.",                  "",                                    "",                                    "",                                   ""),
 ],
 'CONNECT4': [
  ("Faites tomber un jeton dans une",       "Drop a disc into a column.",          "Wirf einen Stein in eine Spalte.",    "Deja caer una ficha en una",         "Fai cadere un gettone in una"),
  ("colonne. Il se pose sur la premiere",   "It lands on the lowest free cell.",   "Er faellt auf das unterste Feld.",    "columna. Cae en el hueco libre",     "colonna. Cade nel posto libero"),
  ("case libre.",                           "",                                    "",                                    "mas bajo.",                          "piu' in basso."),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("Alignez QUATRE jetons : en ligne,",     "Line up FOUR: row, column or",        "Vier in einer Reihe, Spalte oder",    "Alinea CUATRO: fila, columna o",     "Allinea QUATTRO: riga, colonna"),
  ("en colonne ou en diagonale.",           "diagonal.",                           "Diagonale.",                          "diagonal.",                          "o diagonale."),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("ATTENTION : ce jeu est RESOLU. Au",     "NOTE: this game is SOLVED. At",       "ACHTUNG: dieses Spiel ist GELOEST.",  "AVISO: este juego esta RESUELTO.",   "NOTA: questo gioco e' RISOLTO."),
  ("niveau Difficile, l'ordinateur ne",     "Hard level, the computer never",      "Auf Schwer verliert der Rechner",     "En Dificil, la maquina nunca",       "A Difficile, il computer non"),
  ("perd JAMAIS s'il commence. C'est le",   "loses if it starts. That is the",     "NIE, wenn er beginnt. So ist das",    "pierde si empieza. Es el juego,",     "perde MAI se inizia. E' il gioco,"),
  ("jeu qui est ainsi, pas la machine.",    "game, not the machine.",              "Spiel, nicht die Maschine.",          "no la maquina.",                     "non la macchina."),
 ],
 'GOMOKU': [
  ("Posez une pierre sur une",              "Place a stone on an empty",           "Setze einen Stein auf einen",         "Coloca una piedra en una",           "Posiziona una pietra su un"),
  ("intersection vide.",                    "intersection.",                       "leeren Punkt.",                       "interseccion vacia.",                "incrocio vuoto."),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("Le premier qui aligne CINQ pierres",    "First to line up FIVE stones wins:",  "Wer FUENF in einer Reihe hat,",       "Gana quien alinee CINCO piedras:",   "Vince chi allinea CINQUE pietre:"),
  ("gagne : ligne, colonne ou diagonale.",  "row, column or diagonal.",            "gewinnt: Reihe, Spalte, Diagonale.",  "fila, columna o diagonal.",          "riga, colonna o diagonale."),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("CONSEIL : un QUATRE OUVERT (libre",     "TIP: an OPEN FOUR (free at both",     "TIPP: eine OFFENE VIER (beidseitig",  "CONSEJO: un CUATRO ABIERTO (libre",  "CONSIGLIO: un QUATTRO APERTO"),
  ("des deux cotes) est imparable :",       "ends) cannot be stopped: only one",   "frei) ist unaufhaltsam: nur ein",     "por ambos lados) es imparable:",      "(libero ai due lati) e' imparabile:"),
  ("l'adversaire ne peut boucher qu'un",    "end can be blocked.",                 "Ende kann blockiert werden.",         "solo se puede tapar un lado.",       "si puo' bloccare un solo lato."),
  ("seul cote. Surveillez les TROIS",       "Watch for OPEN THREES.",              "Achte auf OFFENE DREIER.",            "Vigila los TRES ABIERTOS.",          "Attento ai TRE APERTI."),
  ("OUVERTS de l'adversaire.",              "",                                    "",                                    "",                                   ""),
 ],
 'OWARE': [
  ("Prenez TOUTES les graines d'un de",     "Take ALL seeds from one of your",     "Nimm ALLE Samen aus einer deiner",    "Toma TODAS las semillas de uno",     "Prendi TUTTI i semi da una tua"),
  ("vos trous et semez-les une par une",    "pits and sow them one by one,",       "Mulden und saee sie einzeln",         "de tus hoyos y siembralas una",      "buca e seminali uno a uno,"),
  ("dans les trous suivants, dans le",      "counterclockwise.",                   "gegen den Uhrzeigersinn.",            "a una en sentido antihorario.",      "in senso antiorario."),
  ("sens antihoraire.",                     "",                                    "",                                    "",                                   ""),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("RECOLTE : si la DERNIERE graine tombe", "HARVEST: if the LAST seed lands in",  "ERNTE: faellt der LETZTE Samen in",   "COSECHA: si la ULTIMA semilla cae",  "RACCOLTA: se l'ULTIMO seme cade"),
  ("dans un trou ADVERSE qui contient",     "an ENEMY pit with 2 or 3 seeds,",     "eine GEGNER-Mulde mit 2 oder 3",      "en un hoyo RIVAL con 2 o 3",         "in una buca AVVERSARIA con 2 o 3"),
  ("alors 2 ou 3 graines, vous les",        "you take them. Then keep going",      "Samen, nimmst du sie. Und weiter",    "semillas, las tomas. Y sigues",      "semi, li prendi. E continui"),
  ("prenez. Et vous remontez : le trou",    "backwards while the chain holds.",    "rueckwaerts, solange es passt.",      "hacia atras mientras siga.",         "indietro finche' la catena tiene."),
  ("precedent aussi, tant que ca tient.",   "",                                    "",                                    "",                                   ""),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("DEUX REGLES SURPRENANTES :",            "TWO SURPRISING RULES:",               "ZWEI UEBERRASCHENDE REGELN:",         "DOS REGLAS SORPRENDENTES:",          "DUE REGOLE SORPRENDENTI:"),
  ("- Si l'adversaire n'a plus rien, vous", "- If the enemy is empty, you MUST",   "- Ist der Gegner leer, MUSST du",     "- Si el rival esta vacio, DEBES",    "- Se l'avversario e' vuoto, DEVI"),
  ("  DEVEZ le nourrir.",                   "  feed him.",                         "  ihn fuettern.",                     "  alimentarlo.",                     "  nutrirlo."),
  ("- Un coup qui prendrait TOUTES ses",    "- A move taking ALL his seeds is",    "- Ein Zug, der ALLES nimmt, wird",     "- Una jugada que se lo lleve TODO",  "- Una mossa che prende TUTTO si"),
  ("  graines se joue, mais ne recolte",    "  played, but harvests NOTHING.",     "  gespielt, erntet aber NICHTS.",     "  se juega, pero NO cosecha.",       "  gioca, ma NON raccoglie."),
  ("  RIEN.",                               "",                                    "",                                    "",                                   ""),
  ("",                                       "",                                    "",                                    "",                                   ""),
  ("Le premier a 25 graines gagne.",        "First to 25 seeds wins.",             "Wer 25 Samen hat, gewinnt.",          "Gana quien llegue a 25 semillas.",   "Vince chi arriva a 25 semi."),
 ],
}

CONTROLS = {
 'FR': ["D-Pad : deplacer le curseur",
        "A     : jouer / valider",
        "B     : annuler la selection",
        "D     : defaire le dernier coup",
        "R1    : refaire",
        "MENU  : menu en partie",
        "",
        "RUN + MENU (500 ms) : retour au",
        "loader de la console."],
 'EN': ["D-Pad : move the cursor",
        "A     : play / confirm",
        "B     : cancel selection",
        "D     : undo last move",
        "R1    : redo",
        "MENU  : in-game menu",
        "",
        "RUN + MENU (500 ms) : back to the",
        "console loader."],
 'DE': ["D-Pad : Cursor bewegen",
        "A     : ziehen / bestaetigen",
        "B     : Auswahl abbrechen",
        "D     : Zug zuruecknehmen",
        "R1    : wiederholen",
        "MENU  : Spielmenue",
        "",
        "RUN + MENU (500 ms) : zurueck zum",
        "Loader."],
 'ES': ["D-Pad : mover el cursor",
        "A     : jugar / aceptar",
        "B     : anular seleccion",
        "D     : deshacer",
        "R1    : rehacer",
        "MENU  : menu en partida",
        "",
        "RUN + MENU (500 ms) : volver al",
        "loader."],
 'IT': ["D-Pad : muovi il cursore",
        "A     : gioca / conferma",
        "B     : annulla selezione",
        "D     : annulla mossa",
        "R1    : ripeti",
        "MENU  : menu in partita",
        "",
        "RUN + MENU (500 ms) : torna al",
        "loader."],
}


def esc(t):
    return t.replace('\\', '\\\\').replace('"', '\\"')


def main(out):
    os.makedirs(out, exist_ok=True)
    games = list(RULES.keys())

    with open(os.path.join(out, 'i18n.h'), 'w', encoding='utf-8') as f:
        f.write("/*\n  i18n.h — GENERE par tools/gen_i18n.py, ne pas editer.\n"
                "  5 langues latines. Les REGLES de chaque jeu sont ici aussi : ce sont\n"
                "  des chaines comme les autres, et elles doivent tenir en 38 colonnes.\n*/\n"
                "#pragma once\n#include <cstdint>\n\nnamespace i18n {\n\n")
        f.write("enum Lang : uint8_t {\n")
        for i, l in enumerate(LANGS):
            f.write(f"    LANG_{l.upper()} = {i},\n")
        f.write("    LANG_COUNT\n};\n\nenum StrId : uint16_t {\n")
        for k, *_ in S:
            f.write(f"    STR_{k},\n")
        f.write("    STR_COUNT\n};\n\n")
        f.write("enum GameId : uint8_t {\n")
        for g in games:
            f.write(f"    GAME_{g},\n")
        f.write("    GAME_COUNT\n};\n\n")
        f.write("void  set_lang(Lang l);\nLang  lang();\n"
                "const char* T(StrId id);\n"
                "const char* lang_name(Lang l);\n\n"
                "// Regles d'un jeu : `n` lignes, recuperees une par une.\n"
                "int         rules_lines(GameId g);\n"
                "const char* rules_line(GameId g, int i);\n\n"
                "// Commandes (identiques pour tous les jeux).\n"
                "int         controls_lines();\n"
                "const char* controls_line(int i);\n\n"
                "} // namespace i18n\n")

    with open(os.path.join(out, 'i18n.cpp'), 'w', encoding='utf-8') as f:
        f.write('#include "i18n.h"\n\nnamespace i18n {\n\n')
        f.write("static const char* const NAMES[LANG_COUNT] = {\n")
        for n in LANG_NAMES:
            f.write(f'    "{esc(n)}",\n')
        f.write("};\n\n")

        f.write("static const char* const TABLE[LANG_COUNT][STR_COUNT] = {\n")
        for li in range(len(LANGS)):
            f.write(f"    {{ // {LANG_NAMES[li]}\n")
            for row in S:
                f.write(f'        "{esc(row[1 + li])}",\n')
            f.write("    },\n")
        f.write("};\n\n")

        for g in games:
            rows = RULES[g]
            f.write(f"static const char* const RULES_{g}[LANG_COUNT][{len(rows)}] = {{\n")
            for li in range(len(LANGS)):
                f.write("    {\n")
                for r in rows:
                    f.write(f'        "{esc(r[li])}",\n')
                f.write("    },\n")
            f.write("};\n")
            f.write(f"constexpr int RULES_{g}_N = {len(rows)};\n\n")

        f.write(f"static const char* const CONTROLS[LANG_COUNT][{len(CONTROLS['FR'])}] = {{\n")
        for l in LANGS:
            f.write("    {\n")
            for line in CONTROLS[l.upper()]:
                f.write(f'        "{esc(line)}",\n')
            f.write("    },\n")
        f.write("};\n")
        f.write(f"constexpr int CONTROLS_N = {len(CONTROLS['FR'])};\n\n")

        f.write("""static Lang g_lang = LANG_FR;

void set_lang(Lang l) { if (l < LANG_COUNT) g_lang = l; }
Lang lang()           { return g_lang; }

const char* T(StrId id)        { return (id < STR_COUNT) ? TABLE[g_lang][id] : "?"; }
const char* lang_name(Lang l)  { return (l < LANG_COUNT) ? NAMES[l] : "?"; }

int rules_lines(GameId g) {
    switch (g) {
""")
        for g in games:
            f.write(f"        case GAME_{g}: return RULES_{g}_N;\n")
        f.write("        default: return 0;\n    }\n}\n\n")

        f.write("const char* rules_line(GameId g, int i) {\n    switch (g) {\n")
        for g in games:
            f.write(f"        case GAME_{g}: return (i < RULES_{g}_N) ? RULES_{g}[g_lang][i] : \"\";\n")
        f.write("        default: return \"\";\n    }\n}\n\n")

        f.write("int         controls_lines()      { return CONTROLS_N; }\n"
                "const char* controls_line(int i)  { return (i < CONTROLS_N) ? CONTROLS[g_lang][i] : \"\"; }\n\n"
                "} // namespace i18n\n")

    print(f"genere -> {out}/i18n.{{h,cpp}}  ({len(S)} chaines + regles de {len(games)} jeux, "
          f"x {len(LANGS)} langues)")


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'main/shell')

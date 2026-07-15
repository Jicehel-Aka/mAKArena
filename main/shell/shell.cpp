/*
===============================================================================
  shell.cpp — La coquille (mAKArena)
-------------------------------------------------------------------------------
  Un ecran d'accueil, un menu, cinq jeux.

  COMMANDES
    MENU (appui court)  ouvre le menu
    MENU (appui LONG)   capture d'ecran
    RUN + MENU (500 ms) retour au loader   (gere par la tache systeme)
    A / B               valider / annuler
    D / R1              defaire / refaire
===============================================================================
*/
#include "shell.h"
#include "game_module.h"
#include "ai_task.h"
#include "ui.h"
#include "i18n.h"
#include "save.h"
#include "../core/graphics.h"
#include "../core/input.h"
#include "../core/audio.h"
#include "../tasks/task_system.h"
#include <stdio.h>
#include <string.h>

extern "C" const uint8_t title_bin_start[] asm("_binary_title_bin_start");

namespace shell {

using namespace core;

enum class State : uint8_t {
    Title, Menu, Playing, InGameMenu, Rules, Controls, Options, GameOver, ConfirmQuit
};

static const GameModule* GAMES[5];
static int  s_game   = 0;
static State s_state = State::Title;
static int  s_sel    = 0;
static int  s_scroll = 0;
static save::Config s_cfg;
static uint32_t s_now = 0;
static char s_msg[44] = "";
static uint32_t s_msg_until = 0;

// Appui LONG sur MENU = capture d'ecran. Appui court = menu.
// On ne peut donc pas agir au FRONT MONTANT : il faut attendre le relachement
// pour savoir de quel appui il s'agissait.
constexpr uint32_t MENU_LONG_MS = 600;
static bool     s_menu_down = false;
static uint32_t s_menu_at   = 0;
static bool     s_shot_done = false;

static void say(const char* m) { snprintf(s_msg, sizeof s_msg, "%s", m); s_msg_until = s_now + 2000; }

static void take_screenshot() {
    char path[64];
    if (graphics_save_screenshot_bmp(path, sizeof path)) {
        const char* n = strrchr(path, '/');
        (void)n;
        say(i18n::T(i18n::STR_SHOT_OK));
        sfx_menu_ok();
    } else {
        say("!");
        sfx_illegal();
    }
}

// Gere le bouton MENU : court -> menu, long -> capture.
static bool menu_pressed_short() {
    const bool held = input_is_held(Button::Menu);

    if (held && !s_menu_down) { s_menu_down = true; s_menu_at = s_now; s_shot_done = false; }

    if (held && s_menu_down && !s_shot_done && (s_now - s_menu_at) >= MENU_LONG_MS) {
        take_screenshot();
        s_shot_done = true;            // et on ne rouvrira PAS le menu au relachement
    }

    if (!held && s_menu_down) {
        s_menu_down = false;
        if (!s_shot_done) return true; // c'etait un appui COURT
    }
    return false;
}

// -----------------------------------------------------------------------------
static void start_game() {
    ai_abort();
    GAMES[s_game]->start(s_cfg.level, s_cfg.human_first != 0);
    audio_play_tune(Tune::Game);
    s_state = State::Playing;
}

static bool menu_nav(int& idx, int n) {
    if (input_repeat(Button::Up))   { idx = (idx + n - 1) % n; sfx_cursor(); }
    if (input_repeat(Button::Down)) { idx = (idx + 1) % n;     sfx_cursor(); }
    if (input_was_pressed(Button::A)) { sfx_menu_ok(); return true; }
    return false;
}

// --- MENU PRINCIPAL ----------------------------------------------------------
// Le JEU en premier (c'est ce qu'on vient chercher), les reglages en dessous.
enum MenuItem { MI_GAME = 0, MI_PLAY, MI_RULES, MI_CONTROLS, MI_LEVEL, MI_LANG,
                MI_MUSIC, MI_SFX, MI_CALIB, MI_QUIT, MI_COUNT };

static void update_menu() {
    const int dir = (input_repeat(Button::Right) ? 1 : 0) - (input_repeat(Button::Left) ? 1 : 0);

    if (dir) {
        switch (s_sel) {
            case MI_GAME:  s_game = (s_game + 5 + dir) % 5; break;
            case MI_LEVEL: s_cfg.level = (uint8_t)((s_cfg.level + 3 + dir) % 3); break;
            case MI_LANG: {
                const int l = ((int)s_cfg.language + i18n::LANG_COUNT + dir) % i18n::LANG_COUNT;
                s_cfg.language = (uint8_t)l;
                i18n::set_lang((i18n::Lang)l);
                break;
            }
            case MI_MUSIC: {
                int v = s_cfg.music_vol + dir * 10;
                if (v < 0) v = 0;
                if (v > 100) v = 100;
                s_cfg.music_vol = (uint8_t)v;
                audio_set_music_volume(v / 100.0f);
                break;
            }
            case MI_SFX: {
                int v = s_cfg.sfx_vol + dir * 10;
                if (v < 0) v = 0;
                if (v > 100) v = 100;
                s_cfg.sfx_vol = (uint8_t)v;
                audio_set_sfx_volume(v / 100.0f);
                break;
            }
            default: break;
        }
        sfx_cursor();
    }

    if (menu_nav(s_sel, MI_COUNT)) {
        switch (s_sel) {
            case MI_PLAY:     start_game(); break;
            case MI_RULES:    s_scroll = 0; s_state = State::Rules;    break;
            case MI_CONTROLS: s_scroll = 0; s_state = State::Controls; break;
            case MI_CALIB:    input_request_calibration(); say(i18n::T(i18n::STR_CALIB)); break;
            case MI_QUIT:     s_sel = 1; s_state = State::ConfirmQuit; break;
            default: break;
        }
    }

    if (input_was_pressed(Button::B)) { sfx_menu_back(); save::save(s_cfg); s_state = State::Title; }
}

static void draw_menu_screen() {
    static char l[MI_COUNT][40];
    snprintf(l[MI_GAME],  40, "%-9s < %s >", i18n::T(i18n::STR_PLAY),
             i18n::T((i18n::StrId)(i18n::STR_G_OTHELLO + s_game)));
    snprintf(l[MI_PLAY],  40, ">> %s <<", i18n::T(i18n::STR_PLAY));
    snprintf(l[MI_RULES], 40, "%s", i18n::T(i18n::STR_RULES));
    snprintf(l[MI_CONTROLS], 40, "%s", i18n::T(i18n::STR_CONTROLS));
    static const i18n::StrId LVL[3] = { i18n::STR_LVL_1, i18n::STR_LVL_2, i18n::STR_LVL_3 };
    snprintf(l[MI_LEVEL], 40, "%-9s < %s >", i18n::T(i18n::STR_LEVEL),
             i18n::T(LVL[s_cfg.level < 3 ? s_cfg.level : 1]));
    snprintf(l[MI_LANG],  40, "%-9s < %s >", i18n::T(i18n::STR_LANG),
             i18n::lang_name((i18n::Lang)s_cfg.language));
    snprintf(l[MI_MUSIC], 40, "%-9s < %d%% >", i18n::T(i18n::STR_MUSIC), s_cfg.music_vol);
    snprintf(l[MI_SFX],   40, "%-9s < %d%% >", i18n::T(i18n::STR_SFX), s_cfg.sfx_vol);
    snprintf(l[MI_CALIB], 40, "%s", i18n::T(i18n::STR_CALIB));
    snprintf(l[MI_QUIT],  40, "%s", i18n::T(i18n::STR_QUIT));

    ui::Menu m { i18n::T(i18n::STR_TITLE),
        { l[0], l[1], l[2], l[3], l[4], l[5], l[6], l[7], l[8], l[9] }, MI_COUNT };
    ui::draw_menu(m, s_sel);
}

// --- VISIONNEUSES ------------------------------------------------------------
static i18n::GameId cur_id() { return GAMES[s_game]->id; }
static const char* rules_ln(int i) { return i18n::rules_line(cur_id(), i); }

static void update_text(int n) {
    constexpr int PER = 18;
    if (input_repeat(Button::Down) && s_scroll + PER < n) { s_scroll++; sfx_cursor(); }
    if (input_repeat(Button::Up)   && s_scroll > 0)       { s_scroll--; sfx_cursor(); }
    if (input_was_pressed(Button::B) || input_was_pressed(Button::A)) {
        sfx_menu_back();
        s_state = State::Menu;
    }
}

// --- EN PARTIE ---------------------------------------------------------------
static void update_playing() {
    if (GAMES[s_game]->outcome() != OUT_ONGOING) {
        const Outcome o = GAMES[s_game]->outcome();
        audio_play_tune(o == OUT_WIN ? Tune::Victory : Tune::Defeat);
        if (o == OUT_WIN) sfx_promote(); else sfx_gameover();
        s_state = State::GameOver;
        return;
    }

    GAMES[s_game]->update(s_now);

    if (input_was_pressed(Button::D)) { ai_abort(); GAMES[s_game]->undo(); sfx_cancel(); say(i18n::T(i18n::STR_UNDONE)); }
    if (input_was_pressed(Button::R1)) { GAMES[s_game]->redo(); sfx_select(); say(i18n::T(i18n::STR_REDONE)); }
}

// =============================================================================
void init() {
    ui::init_palette();

    GAMES[0] = &module_othello();
    GAMES[1] = &module_connect4();
    GAMES[2] = &module_gomoku();
    GAMES[3] = &module_oware();
    GAMES[4] = &module_breakthrough();

    if (!save::load(s_cfg)) { s_cfg = save::Config{}; save::save(s_cfg); }
    if (s_cfg.language >= i18n::LANG_COUNT) s_cfg.language = 0;
    if (s_cfg.level >= 3) s_cfg.level = 1;
    i18n::set_lang((i18n::Lang)s_cfg.language);
    audio_set_music_volume(s_cfg.music_vol / 100.0f);
    audio_set_sfx_volume(s_cfg.sfx_vol / 100.0f);

    s_state = State::Title;
}

void update(uint32_t now) {
    s_now = now;
    audio_music_tick(now);
    if (now >= s_msg_until) s_msg[0] = 0;

    // Le bouton MENU est traite PARTOUT, quel que soit l'ecran : l'appui long
    // (capture) doit marcher meme pendant une partie.
    const bool menu_short = menu_pressed_short();

    switch (s_state) {
        case State::Title:
            audio_play_tune(Tune::Title);
            if (input_was_pressed(Button::A) || menu_short) {
                sfx_menu_ok(); s_sel = 0; s_state = State::Menu;
            }
            break;

        case State::Menu:      update_menu(); break;
        case State::Rules:     update_text(i18n::rules_lines(cur_id())); break;
        case State::Controls:  update_text(i18n::controls_lines()); break;

        case State::Playing:
            if (menu_short) { ai_abort(); sfx_menu_ok(); s_sel = 0; s_state = State::InGameMenu; }
            else update_playing();
            break;

        case State::InGameMenu: {
            if (menu_nav(s_sel, 4)) {
                switch (s_sel) {
                    case 0: s_state = State::Playing; break;
                    case 1: s_scroll = 0; s_state = State::Rules; break;
                    case 2: start_game(); break;                        // recommencer
                    case 3: save::save(s_cfg); audio_play_tune(Tune::Title);
                            s_sel = 0; s_state = State::Menu; break;
                }
            }
            if (input_was_pressed(Button::B)) { sfx_menu_back(); s_state = State::Playing; }
            break;
        }

        case State::GameOver:
            if (input_was_pressed(Button::A) || input_was_pressed(Button::B)) {
                sfx_menu_ok();
                audio_play_tune(Tune::Title);
                s_sel = 0;
                s_state = State::Menu;
            }
            break;

        case State::ConfirmQuit:
            if (menu_nav(s_sel, 2)) {
                if (s_sel == 0) { save::save(s_cfg); audio_stop_music(); tasks::return_to_loader(); }
                else            { s_sel = 0; s_state = State::Menu; }
            }
            if (input_was_pressed(Button::B)) { sfx_menu_back(); s_sel = 0; s_state = State::Menu; }
            break;

        default: break;
    }
}

void draw() {
    if (s_state == State::Title) {
        graphics_draw_fullscreen565((const uint16_t*)title_bin_start);
        graphics_draw_text_center_raw(ui::SCR_H - 13, i18n::T(i18n::STR_PRESS_A), ui::C_TEXT);
        return;
    }

    if (s_state == State::Rules) {
        ui::text_page(i18n::T(i18n::STR_RULES), rules_ln,
                      i18n::rules_lines(cur_id()), s_scroll, 18);
        return;
    }
    if (s_state == State::Controls) {
        ui::text_page(i18n::T(i18n::STR_CONTROLS), i18n::controls_line,
                      i18n::controls_lines(), s_scroll, 18);
        return;
    }

    graphics_fill_rect_raw(0, 0, ui::SCR_W, ui::SCR_H, ui::C_BG);

    const bool in_game = (s_state == State::Playing || s_state == State::InGameMenu
                       || s_state == State::GameOver);

    if (in_game) {
        GAMES[s_game]->draw(s_now);

        static const i18n::StrId LVL[3] = { i18n::STR_LVL_1, i18n::STR_LVL_2, i18n::STR_LVL_3 };
        char left[40];
        snprintf(left, sizeof left, "%s - %s",
                 i18n::T((i18n::StrId)(i18n::STR_G_OTHELLO + s_game)),
                 i18n::T(LVL[s_cfg.level < 3 ? s_cfg.level : 1]));
        ui::top_bar(left, nullptr, ai_busy(), s_now);
        ui::bottom_bar(s_msg[0] ? s_msg : GAMES[s_game]->status(),
                       s_state != State::Playing);
    }

    switch (s_state) {
        case State::Menu: draw_menu_screen(); break;

        case State::InGameMenu: {
            const ui::Menu m { i18n::T(i18n::STR_TITLE),
                { i18n::T(i18n::STR_PLAY), i18n::T(i18n::STR_RULES),
                  i18n::T(i18n::STR_PLAY), i18n::T(i18n::STR_BACK) }, 4 };
            ui::draw_menu(m, s_sel);
            break;
        }
        case State::GameOver: {
            const Outcome o = GAMES[s_game]->outcome();
            const char* t = i18n::T(o == OUT_WIN ? i18n::STR_YOU_WIN
                                  : o == OUT_LOSS ? i18n::STR_YOU_LOSE : i18n::STR_DRAW);
            const ui::Menu m { t, { i18n::T(i18n::STR_BACK) }, 1 };
            ui::draw_menu(m, 0);
            break;
        }
        case State::ConfirmQuit: {
            const ui::Menu m { i18n::T(i18n::STR_QUIT_CONFIRM),
                { i18n::T(i18n::STR_YES), i18n::T(i18n::STR_NO) }, 2 };
            ui::draw_menu(m, s_sel);
            break;
        }
        default: break;
    }
}

} // namespace shell

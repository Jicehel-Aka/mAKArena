/*
  task_game.cpp — Boucle principale (mAKArena). 30 fps, CPU 1.
  L'IA et l'audio sont sur le CPU 0 : la console reste fluide meme quand le
  moteur reflechit plusieurs secondes.
*/
#include "task_game.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gb_core.h"
#include "../core/graphics.h"
#include "../core/input.h"
#include "../shell/shell.h"
#include "../shell/ai_task.h"

extern gb_core g_core;

namespace tasks {

void task_game(void*) {
    core::graphics_init();
    shell::ai_init();
    shell::init();

    TickType_t last = xTaskGetTickCount();
    while (true) {
        const uint32_t now = g_core.get_millis();

        core::input_poll(now);
        shell::update(now);
        shell::draw();

        // SANS CET APPEL, L'ECRAN RESTE NOIR. Le framebuffer n'est transfere a la
        // dalle que par graphics_present() (= g_gfx.update()).
        core::graphics_present();

        vTaskDelayUntil(&last, pdMS_TO_TICKS(33));
    }
}

}

#include "ai_task.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace shell {

static volatile bool s_request = false;
static volatile bool s_busy    = false;
static volatile bool s_done    = false;
static volatile bool s_stop    = false;
static AiFn          s_fn      = nullptr;

volatile bool* ai_stop_flag() { return &s_stop; }

static void ai_task(void*) {
    while (true) {
        if (!s_request) { vTaskDelay(pdMS_TO_TICKS(5)); continue; }
        s_request = false;
        s_busy    = true;
        s_stop    = false;

        if (s_fn) s_fn();

        s_busy = false;
        s_done = true;
    }
}

void ai_init() {
    // CPU 0, priorite 4 : SOUS la tache systeme (priorite 6, qui lit les boutons)
    // et sous le mixeur audio (5). La boucle de jeu, elle, a le CPU 1 pour elle.
    // 16 Ko de pile : les moteurs ne mettent rien de volumineux sur la pile, mais
    // la recursion en consomme.
    xTaskCreatePinnedToCore(ai_task, "AiTask", 16384, nullptr, 4, nullptr, 0);
}

void ai_request(AiFn fn) {
    if (s_busy) return;
    s_fn      = fn;
    s_done    = false;
    s_request = true;
}

bool ai_busy() { return s_busy || s_request; }

bool ai_take_done() {
    if (!s_done) return false;
    s_done = false;
    return true;
}

void ai_abort() { s_stop = true; s_request = false; }

} // namespace shell

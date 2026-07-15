idf_component_register(
    SRCS
        app_main.cpp
        core/graphics.cpp
        core/input.cpp
        core/audio.cpp

        shell/shell.cpp
        shell/ui.cpp
        shell/i18n.cpp
        shell/save.cpp
        shell/ai_task.cpp

        games/othello/othello_board.cpp
        games/othello/othello_eval.cpp
        games/othello/othello_search.cpp
        games/othello/othello_view.cpp

        games/connect4/connect4_board.cpp
        games/connect4/connect4_search.cpp
        games/connect4/connect4_view.cpp

        games/gomoku/gomoku_board.cpp
        games/gomoku/gomoku_search.cpp
        games/gomoku/gomoku_view.cpp

        games/oware/oware_board.cpp
        games/oware/oware_search.cpp
        games/oware/oware_view.cpp

        games/breakthrough/breakthrough_board.cpp
        games/breakthrough/breakthrough_search.cpp
        games/breakthrough/breakthrough_view.cpp

        tasks/task_system.cpp
        tasks/task_game.cpp

        assets/gfx/font_accents.cpp

    INCLUDE_DIRS
        . core shell tasks games assets/gfx

    EMBED_FILES
        assets/title.bin

    # RAPPEL : les composants vont dans REQUIRES, PAS dans INCLUDE_DIRS.
    REQUIRES
        gamebuino nvs_flash app_update esp_partition esp_system fatfs
)

#pragma once
// Port-only inspection and integration fixture bridge. The generated Game header
// declares this friend; the preserved/reference headers remain unchanged.
#include "game.h"
struct SdlGameAccess {
    static World &world(Game &g) {
        return g.world;
    }
    static Locator &locator(Game &g) {
        return g.locator;
    }
    static Ui &ui(Game &g) {
        return g.ui;
    }
    static bool playing(Game &g) {
        return g.gameOn;
    }
    static bool title(Game &g) {
        return g.levelTitleTime;
    }
    static int level(Game &g) {
        return g.level;
    }
    static int scenario(Game &g) {
        return g.scenario;
    }
    static int style(Game &g) {
        return g.style;
    }
    static bool pendingTransition(Game &g) {
        return g.newLevelTime;
    }
    static void new_game(Game &g) {
        Ui::menu_new_game_CB(&g.ui, 0, 0);
    }
    static void scenario_override(Game &g, Game::Scenario s) {
        g.scenarioOverride = s;
    }
    static void next_level(Game &g) {
        g.new_level();
    }
    static void finish_title(Game &g) {
        while (g.levelTitleTime)
            g.clock();
    }
    static Id exit_id(Game &g) {
        return g.xitId;
    }
    static Id home_id(Game &g) {
        return g.homeId;
    }
    static Id trapdoor_id(Game &g) {
        return g.trapdoorId;
    }
    static int pending_enemies(Game &g) {
        return g.enemiesNumNext;
    }
    static bool paused(Game &g) {
        return g.pause;
    }
    static GameObjects &objects(Game &g) {
        return g.gameObjects;
    }
    static void harmless(Game &g) {
        g.intelHarmless = True;
    }
    static void pause(Game &g, bool paused) {
        g.ui.set_pause(paused);
        g.pause = paused;
    }
};

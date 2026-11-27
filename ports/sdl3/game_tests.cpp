// Integration fixtures exercise the original Game/Ui callbacks and real predicates.
#include "native.h"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
// The legacy headers define min/max macros; load them after platform/standard headers.
#include "game_access.h"
#undef min
#undef max
static void require(bool ok, const char *msg) {
    if (!ok)
        throw std::runtime_error(msg);
}
static void drain(Game &g) {
    for (int d = 0; d < g.get_dpy_max(); ++d)
        while (XEventsQueued(g.get_dpy(d), 0)) {
            XEvent e;
            XNextEvent(g.get_dpy(d), &e);
            g.process_event(d, &e);
        }
}
static void tick(Game &g, int n = 1) {
    for (int i = 0; i < n; ++i) {
        drain(g);
        g.clock();
    }
}
static void start(Game &g) {
    SdlGameAccess::new_game(g);
    tick(g);
    SdlGameAccess::finish_title(g);
    tick(g, 3);
}
static void style(Game &g, int mode, int humans = 1) {
    auto &ui = SdlGameAccess::ui(g);
    std::string count = std::to_string(humans);
    Ui::menu_humans_num_CB(&ui, count.c_str());
    switch (mode) {
    case UIsettings::TRAINING:
        Ui::menu_training_CB(&ui, nullptr, True);
        break;
    case UIsettings::LEVELS:
        Ui::menu_levels_CB(&ui, nullptr, True);
        break;
    case UIsettings::SCENARIOS:
        Ui::menu_scenarios_CB(&ui, nullptr, True);
        break;
    case UIsettings::KILL:
        Ui::menu_kill_CB(&ui, nullptr, True);
        break;
    case UIsettings::DUEL:
        Ui::menu_duel_CB(&ui, nullptr, True);
        break;
    case UIsettings::EXTENDED:
        Ui::menu_extended_CB(&ui, nullptr, True);
        break;
    }
    start(g);
    require(SdlGameAccess::style(g) == mode, "mode callback failed");
}
static Physical *player(Game &g, int n = 0) {
    auto &l = SdlGameAccess::locator(g);
    return l.lookup(l.get_human(n)->get_id());
}
static void relocate_middle(Physical *p, const Pos &middle) {
    auto moving = static_cast<Moving *>(p);
    moving->relocate(moving->get_raw_pos() + (middle - p->get_area().get_middle()));
}
static void touch(Game &g, Physical *target) {
    auto p = player(g);
    relocate_middle(p, target->get_area().get_middle());
    SdlGameAccess::locator(g).clock();
    static_cast<Touchable *>(target)->act();
}
static void kill_enemies(Game &g) {
    PhysicalIter iter(SdlGameAccess::locator(g));
    while (auto p = iter())
        if (p->get_intel() && p->get_intel()->is_enemy())
            p->kill_self();
}
static void await_level(Game &g, int old, int turns = 800) {
    for (int i = 0; i < turns && SdlGameAccess::level(g) == old; ++i)
        tick(g);
    require(SdlGameAccess::level(g) > old, "scenario did not advance");
}
static void menu_tests(Game &g) {
    require(native_find_text("New Game"), "original menus not rendered");
    native_click(native_find_text("New Game"));
    tick(g);
    SdlGameAccess::finish_title(g);
    tick(g, 3);
    require(SdlGameAccess::playing(g), "New Game click failed");
    native_click(native_find_text("Kill, Kill, Kill"));
    tick(g);
    require(SdlGameAccess::style(g) == UIsettings::TRAINING, "style applied before reset");
    auto field = native_find_text("Machines:");
    native_click(field);
    drain(g);
    native_event(field->display, field, KeyPress, SDL_SCANCODE_7);
    native_event(field->display, field, KeyPress, SDL_SCANCODE_RETURN);
    tick(g);
    require(SdlGameAccess::pending_enemies(g) == 7, "editable machine count not committed");
    native_click(native_find_text("Show controls"));
    drain(g);
    bool controls = false;
    for (auto w : native_windows())
        if (w->title == "Controls" && w->mapped)
            controls = true;
    require(controls, "controls dialog not mapped");
    native_click(native_find_text("Set controls"));
    drain(g);
    Window learn = nullptr;
    for (auto w : native_windows())
        if (w->title == "Set Controls")
            learn = w;
    require(learn && learn->mapped, "learn dialog not mapped");
    native_remote_input(learn, KeyPress, SDL_SCANCODE_V, 0, 0, 0);
    drain(g);
    require(native_find_text("is v."), "control learning did not consume key");
    native_click(native_find_text("Set controls"));
    drain(g);
    require(!learn->mapped, "learn dialog did not close");
    std::cout << "PASS menus, pending style, numeric field, Show controls, Set controls\n";
}
static void life_tests(Game &g) {
    auto &l = SdlGameAccess::locator(g);
    auto human = l.get_human(0);
    require(human->get_lives() == 2, "initial total/extra lives wrong");
    human->add_enemy_kill();
    auto old = human->get_id();
    player(g)->kill_self();
    tick(g);
    require(!human->alive(), "human did not die");
    SdlGameAccess::pause(g, true);
    tick(g, 100);
    require(!human->alive() && human->get_lives() == 2, "pause advanced respawn");
    SdlGameAccess::pause(g, false);
    tick(g, 68);
    require(!human->alive(), "respawn occurred early");
    tick(g);
    require(human->alive() && human->get_lives() == 1, "70-turn respawn boundary failed");
    require(human->get_id() != old, "respawn reused body identifier");
    require(human->get_enemy_kills() == 1, "respawn discarded score");
    tick(g, 2);
    require(player(g), "new body not tracked");
    player(g)->kill_self();
    tick(g, 70);
    require(human->alive() && human->get_lives() == 0, "final incarnation missing");
    tick(g, 2);
    player(g)->kill_self();
    tick(g, 140);
    require(!human->alive() && !SdlGameAccess::playing(g), "exhausted lives did not end game");
    style(g, UIsettings::EXTENDED, 2);
    human = l.get_human(0);
    require(human->get_lives() == IT_INFINITE_LIVES, "extended lives finite");
    for (int i = 0; i < 4; ++i) {
        require(player(g), "missing extended body");
        player(g)->kill_self();
        tick(g, 72);
        require(human->alive() && human->get_lives() == IT_INFINITE_LIVES,
                "extended respawn failed");
    }
    std::cout
        << "PASS lives, pause, exact respawn boundary, body IDs, exhaustion, infinite lives\n";
}
static void scenario_tests(Game &g, const std::string &name) {
    auto mode = name == "exterminate"     ? Game::EXTERMINATE
                : name.find("bonus") == 0 ? Game::BONUS
                : name == "hive"          ? Game::HIVE
                : name == "flag"          ? Game::FLAG
                : name == "fire-demon"    ? Game::FIRE_DEMON
                                          : Game::LEMMINGS;
    SdlGameAccess::scenario_override(g, mode);
    SdlGameAccess::harmless(g);
    style(g, UIsettings::SCENARIOS);
    auto &l = SdlGameAccess::locator(g);
    require(l.get_human(0)->get_lives() == 9, "scenario lives not ten total");
    int old = SdlGameAccess::level(g);
    if (mode == Game::HIVE) {
        auto exit = l.lookup(SdlGameAccess::exit_id(g));
        require(exit, "missing hive exit");
        touch(g, exit);
        tick(g);
        await_level(g, old);
    } else if (mode == Game::FLAG) {
        std::vector<Id> flags;
        PhysicalIter iter(l);
        while (auto p = iter())
            if (p->get_class_id() == A_Flag)
                flags.push_back(p->get_id());
        for (auto id : flags)
            if (auto p = l.lookup(id)) {
                touch(g, p);
                tick(g);
            }
        tick(g, 2);
        await_level(g, old);
    } else if (mode == Game::LEMMINGS) {
        auto trap = static_cast<Trapdoor *>(l.lookup(SdlGameAccess::trapdoor_id(g)));
        auto home = static_cast<Home *>(l.lookup(SdlGameAccess::home_id(g)));
        require(trap && home, "missing home/trapdoor");
        bool fail = name == "lemmings-failure";
        int target = fail ? 26 : 15;
        int handled = 0;
        for (int attempt = 0; attempt < target + 2 && handled < target; ++attempt) {
            for (int t = 0; t < 50; ++t)
                trap->act();
            l.clock();
            l.clock();
            IntelId *ids;
            int count = trap->get_lemmings_out(ids);
            while (handled < count && handled < target) {
                auto brain = l.lookup(ids[handled++]);
                auto p = brain ? l.lookup(brain->get_id()) : nullptr;
                if (!p)
                    continue;
                if (fail)
                    p->kill_self();
                else
                    relocate_middle(p, home->get_area().get_middle());
            }
            l.clock();
            home->act();
            l.clock();
            tick(g);
        }
        if (fail) {
            require(SdlGameAccess::pendingTransition(g), "lemming failure did not schedule retry");
            tick(g, 55);
            require(SdlGameAccess::level(g) == old, "failed lemming level advanced");
            require(SdlGameAccess::scenario(g) == Game::LEMMINGS, "retry changed scenario");
        } else {
            require(home->get_lemmings_safe() >= 15, "lemmings not saved");
            await_level(g, old);
        }
    } else if (name == "bonus-timeout") {
        await_level(g, old, 700);
    } else {
        kill_enemies(g);
        tick(g);
        await_level(g, old);
    }
    std::cout << "PASS scenario " << name << " real completion/retry predicate\n";
}
static void transition_test(Game &g) {
    auto &l = SdlGameAccess::locator(g);
    SdlGameAccess::scenario_override(g, Game::EXTERMINATE);
    SdlGameAccess::harmless(g);
    style(g, UIsettings::SCENARIOS);
    auto p = player(g);
    Id original = p->get_id();
    auto &w = SdlGameAccess::world(g);
    auto d = new Doppel(&w, &l, w.empty_rect(Doppel::get_size_max()));
    auto kit = new MedKit(&w, &l, w.empty_rect(MedKit::get_size_max()));
    l.add(d);
    l.add(kit);
    tick(g);
    p->collide(d);
    p->collide(kit);
    l.get_human(0)->set_command(IT_ITEM_USE);
    tick(g, 2);
    Physical *clone = nullptr;
    PhysicalIter iter(l);
    while (auto body = iter())
        if (body->get_intel() && !body->get_intel()->is_human() && !body->get_intel()->is_enemy())
            clone = body;
    require(clone, "Doppel not created");
    Id cloneId = clone->get_id();
    int level = SdlGameAccess::level(g);
    kill_enemies(g);
    tick(g);
    await_level(g, level);
    require(l.lookup(original) == p && l.lookup(cloneId) == clone,
            "scenario transition discarded human or slave");
    require(p->get_items_num() == 1, "human inventory lost on transition");
    std::cout << "PASS scenario transition preserves human, Doppel and human inventory\n";
}
static void multiplayer_tests(Game &g, int count) {
    SdlGameAccess::harmless(g);
    style(g, UIsettings::DUEL, count);
    auto &l = SdlGameAccess::locator(g);
    auto &ui = SdlGameAccess::ui(g);
    require(ui.get_viewports_num() == count, "viewport count mismatch");
    for (int i = 0; i < count; ++i) {
        require(player(g, i), "player missing");
        auto &d = *native_displays()[ui.get_dpy_num(i)];
        Window top = nullptr;
        for (auto w : native_windows(&d.display))
            if (w->title == "XEvil") {
                top = w;
                break;
            }
        require(top, "missing player window");
        for (int n = 0; n < count; ++n)
            l.get_human(n)->set_command(IT_NO_COMMAND);
        unsigned int code = (count == 2 && i == 1) ? SDL_SCANCODE_SEMICOLON : SDL_SCANCODE_RIGHT;
        native_remote_input(top, KeyPress, code, 0, 0, 0);
        drain(g);
        for (int n = 0; n < count; ++n) {
            auto body = player(g, n);
            l.get_human(n)->clock(body);
            require(static_cast<Creature *>(body)->get_command() == (n == i ? IT_R : IT_NO_COMMAND),
                    "input crossed player/display boundary");
        }
        native_release(&d.display);
        drain(g);
    }
    for (int i = 1; i < count; ++i)
        l.get_human(i)->set_lives(0);
    for (int i = 1; i < count; ++i)
        player(g, i)->kill_self();
    tick(g, 55);
    require(!SdlGameAccess::playing(g) && l.get_human(0)->alive(), "Duel winner/game-over wrong");
    std::cout << "PASS " << count
              << " human/viewports, routed events, focus release and Duel victory\n";
}
int run_game_test(Game &g, const std::string &test) {
    drain(g);
    if (test == "demo") {
        require(!SdlGameAccess::playing(g), "demo skipped at startup");
        tick(g, 410);
        require(!SdlGameAccess::playing(g), "demo entered game without input");
        Window top = nullptr;
        for (auto w : native_windows())
            if (w->title == "XEvil")
                top = w;
        native_remote_input(top, KeyPress, SDL_SCANCODE_V, 0, 0, 0);
        tick(g);
        require(SdlGameAccess::playing(g), "demo input did not start game");
        std::cout << "PASS attract demo cycling and input start\n";
        return 0;
    }
    start(g);
    require(SdlGameAccess::playing(g), "training failed to start");
    if (test == "menus")
        menu_tests(g);
    else if (test == "shutdown") {
        native_click(native_find_text("Quit"));
        tick(g);
        require(native_quit(), "Quit did not request graceful shutdown");
        std::cout << "PASS original Quit callback returns to SDL runtime\n";
    } else if (test == "refill") {
        auto &l = SdlGameAccess::locator(g);
        auto &objects = SdlGameAccess::objects(g);
        objects.game_reset("doppelganger", False, False);
        objects.level_reset(SdlGameAccess::world(g).get_dim());
        objects.refill(&SdlGameAccess::world(g), &l);
        tick(g);
        Physical *item = nullptr;
        PhysicalIter iter(l);
        while (auto p = iter())
            if (p->get_class_id() == A_Doppel)
                item = p;
        require(item, "initial item refill missing");
        Id old = item->get_id();
        player(g)->collide(item);
        l.get_human(0)->set_command(IT_ITEM_USE);
        tick(g, 205);
        require(!l.lookup(old), "consumed item survived");
        bool found = false;
        PhysicalIter after(l);
        while (auto p = after())
            if (p->get_class_id() == A_Doppel)
                found = true;
        require(found, "Game refill timer did not replace consumed Doppel");
        std::cout << "PASS GameObjects and timed item refill\n";
    } else if (test == "lives")
        life_tests(g);
    else if (test == "transition")
        transition_test(g);
    else if (test == "multiplayer")
        multiplayer_tests(g, 2);
    else if (test == "six-players")
        multiplayer_tests(g, 6);
    else if (test == "modes") {
        for (int mode = 0; mode < 6; ++mode) {
            SdlGameAccess::harmless(g);
            style(g, mode, mode == UIsettings::DUEL || mode == UIsettings::EXTENDED ? 2 : 1);
            require(SdlGameAccess::playing(g), "mode failed");
        }
        std::cout << "PASS all six original game styles\n";
    } else if (test.find("scenario-") == 0)
        scenario_tests(g, test.substr(9));
    else
        throw std::runtime_error("unknown test case");
    native_present();
    return 0;
}

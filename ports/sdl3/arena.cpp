// New SDL3 shell around the recovered 1.5 bodies, physics, AI, and bitmap renderer.
// Scenario/menu orchestration remains in the separately preserved Xlib executable.
#include "drawing.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
// The engine's legacy macros must not leak into this new platform layer.
// The legacy headers define min/max macros; load them after platform/standard headers.
#include "actual.h"
#undef min
#undef max

namespace {
constexpr int width = 640, height = 256, hudHeight = 64, tickMs = 40;
void check(bool ok) {
    if (!ok)
        throw std::runtime_error(SDL_GetError());
}
class Session {
  public:
    World world{False};
    Locator locator{&world};
    Human *human = nullptr;
    Id playerId;
    char name[32] = "Human";
    bool training = false, testLoadout = false;
    int facing = IT_WEAPON_R;
    void reset() {
        locator.reset();
        Rooms rooms;
        rooms.acrossMax = 3;
        rooms.downMax = 3;
        world.set_rooms_next(rooms);
        world.reset();
        human = new Human(&world, &locator, name, 1, 0);
        locator.register_human(human);
        Physical *player = new Ninja(&world, &locator, world.empty_rect(Ninja::get_size_max()));
        locator.add(player);
        player->set_intel(human);
        playerId = player->get_id();
        if (!training)
            for (int n = 0; n < 8; ++n) {
                Physical *body;
                if (n % 3 == 0)
                    body = new Ninja(&world, &locator, world.empty_rect(Ninja::get_size_max()));
                else if (n % 3 == 1)
                    body = new Hero(&world, &locator, world.empty_rect(Hero::get_size_max()));
                else
                    body = new Alien(&world, &locator, world.empty_rect(Alien::get_size_max()));
                char enemyName[] = "Machine";
                auto brain = new Enemy(&world, &locator, enemyName, nullptr, ITnone);
                locator.register_enemy(brain);
                locator.add(body);
                body->set_intel(brain);
            }
        spawn<Doppel>();
        spawn<Stars>();
        spawn<MGun>();
        spawn<Pistol>();
        spawn<MedKit>();
        spawn<Chainsaw>();
        spawn<Grenades>();
        spawn<Cloak>();
        locator.clock();
        if (testLoadout) {
            auto item = new Doppel(&world, &locator, world.empty_rect(Doppel::get_size_max()));
            locator.add(item);
            locator.clock();
            player->collide(item);
            locator.clock();
        }
        facing = IT_WEAPON_R;
    }
    template <class T> void spawn() {
        locator.add(new T(&world, &locator, world.empty_rect(T::get_size_max())));
    }
    Physical *player() {
        return locator.lookup(playerId);
    }
    void tick(ITcommand command) {
        human->set_command(command);
        world.clock();
        locator.clock();
        while (char *message = locator.message_deq()) {
            SDL_Log("%s", message);
            delete[] message;
        }
    }
};
ITcommand movement(const bool *keys) {
    const int x = (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) -
                  (keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A]);
    const int y = (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) -
                  (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]);
    if (y < 0)
        return x < 0 ? IT_UP_L : x > 0 ? IT_UP_R : IT_UP;
    if (y > 0)
        return x < 0 ? IT_DN_L : x > 0 ? IT_DN_R : IT_DN;
    return x < 0 ? IT_L : x > 0 ? IT_R : IT_CENTER;
}
} // namespace

int main(int argc, char **argv) {
    bool smoke = false, training = false, testLoadout = false;
    std::string capture;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--smoke-test"))
            smoke = training = testLoadout = true;
        else if (!std::strcmp(argv[i], "--combat-smoke-test")) {
            smoke = testLoadout = true;
            training = false;
        } else if (!std::strcmp(argv[i], "--training"))
            training = true;
        else if (!std::strcmp(argv[i], "--doppel-test"))
            testLoadout = true;
        else if (!std::strcmp(argv[i], "--capture") && i + 1 < argc)
            capture = argv[++i];
        else if (!std::strcmp(argv[i], "--help")) {
            std::cout << "XEvil 1.5 SDL3 experimental port\nArrows/WASD move; Space attacks toward "
                         "held direction; Tab changes weapon.\nE uses item; Q changes item; G "
                         "drops item; Backspace drops weapon.\nR restarts; Esc quits. --training "
                         "removes enemies; --doppel-test grants a Doppel.\n--smoke-test runs 160 "
                         "deterministic ticks and exits; --capture FILE.bmp saves arena.\n";
            return 0;
        } else {
            std::cerr << "Unknown argument: " << argv[i] << "\n";
            return 2;
        }
    }
    try {
        check(SDL_Init(SDL_INIT_VIDEO));
        SDL_Window *window = nullptr;
        SDL_Renderer *renderer = nullptr;
        check(SDL_CreateWindowAndRenderer("XEvil 1.5 - SDL3 experimental port", width * 2,
                                          (height + hudHeight) * 2, SDL_WINDOW_RESIZABLE, &window,
                                          &renderer));
        check(SDL_SetRenderLogicalPresentation(renderer, width, height + hudHeight,
                                               SDL_LOGICAL_PRESENTATION_LETTERBOX));
        auto texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                         SDL_TEXTUREACCESS_STREAMING, width, height);
        check(texture != nullptr);
        check(SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST));
        Display display{};
        Visual visual{TrueColor};
        Xvars vars{};
        vars.dpyMax = 1;
        vars.dpy[0] = &display;
        vars.visual[0] = &visual;
        vars.depth[0] = 32;
        vars.black[0] = drawing_color("black");
        vars.white[0] = drawing_color("white");
        vars.red[0] = drawing_color("red");
        vars.green[0] = drawing_color("green4");
        vars.gc[0] = drawing_gc();
        for (int i = 0; i < Xvars::HUMAN_COLORS_NUM; ++i)
            vars.humanColors[0][i] = drawing_color(Xvars::humanColorNames[i]);
        Drawable frame = XCreatePixmap(&display, nullptr, width, height, 32);
        vars.root[0] = frame;
#ifdef _WIN32
        std::srand(smoke ? 15061996 : static_cast<unsigned int>(time(nullptr)));
#else
        srandom(smoke ? 15061996 : static_cast<unsigned int>(time(nullptr)));
#endif
        auto game = std::make_unique<Session>();
        game->training = training;
        game->testLoadout = testLoadout;
        game->reset();
        if (smoke) {
            SDL_Event use{};
            use.type = SDL_EVENT_KEY_DOWN;
            use.key.scancode = SDL_SCANCODE_E;
            check(SDL_PushEvent(&use)); // Exercise the SDL event -> item command path.
        }
        bool running = true;
        ITcommand pending = IT_NO_COMMAND;
        int turns = 0;
        bool sawClone = false;
        Uint64 next = SDL_GetTicks();
        while (running) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                if (event.type == SDL_EVENT_QUIT)
                    running = false;
                if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                    switch (event.key.scancode) {
                    case SDL_SCANCODE_ESCAPE:
                        running = false;
                        break;
                    case SDL_SCANCODE_R:
                        game->reset();
                        break;
                    case SDL_SCANCODE_E:
                        pending = IT_ITEM_USE;
                        break;
                    case SDL_SCANCODE_Q:
                        pending = IT_ITEM_CHANGE;
                        break;
                    case SDL_SCANCODE_G:
                        pending = IT_ITEM_DROP;
                        break;
                    case SDL_SCANCODE_TAB:
                        pending = IT_WEAPON_CHANGE;
                        break;
                    case SDL_SCANCODE_BACKSPACE:
                        pending = IT_WEAPON_DROP;
                        break;
                    default:
                        break;
                    }
                }
            }
            if (!running)
                break;
            Uint64 now = SDL_GetTicks();
            if (smoke || now >= next) {
                ITcommand command = movement(SDL_GetKeyboardState(nullptr));
                if (command != IT_CENTER)
                    game->facing = IT_WEAPON_R + (command - IT_R);
                if (SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_SPACE])
                    command = game->facing;
                if (pending != IT_NO_COMMAND) {
                    command = pending;
                    pending = IT_NO_COMMAND;
                }
                if (smoke && turns > 0)
                    command = turns % 60 < 30 ? IT_UP_R : IT_UP_L;
                if (smoke && turns == 0 && command != IT_ITEM_USE)
                    throw std::runtime_error(
                        "synthetic SDL E event did not reach item-use command");
                game->tick(command);
                ++turns;
                if (game->locator.neutrals_alive())
                    sawClone = true;
                next = now + tickMs;
            }
            Box view;
            view.dim = game->world.get_room_dim();
            Loc center{};
            if (auto p = game->player())
                center = p->get_area().middle_wsquare();
            Dim dim = game->world.get_dim();
            view.loc.c = std::clamp(center.c - view.dim.colMax / 2, 0,
                                    std::max(0, dim.colMax - view.dim.colMax));
            view.loc.r = std::clamp(center.r - view.dim.rowMax / 2, 0,
                                    std::max(0, dim.rowMax - view.dim.rowMax));
            game->world.draw(frame, vars, 0, view);
            game->locator.draw(frame, vars, 0, view);
            SDL_Surface *surface = drawing_surface(frame);
            check(SDL_UpdateTexture(texture, nullptr, surface->pixels, surface->pitch));
            check(SDL_SetRenderDrawColor(renderer, 22, 25, 28, 255));
            check(SDL_RenderClear(renderer));
            check(SDL_SetRenderDrawColor(renderer, 235, 235, 235, 255));
            char status[180];
            auto p = game->player();
            SDL_snprintf(status, sizeof status, "NINJA  HP %d  ENEMIES %d  SLAVES %d  %s",
                         p ? p->get_health() : -1, game->locator.enemies_alive(),
                         game->locator.neutrals_alive(), p && p->alive() ? "" : "R: RESTART");
            check(SDL_RenderDebugText(renderer, 8, 8, status));
            const char *weapon = "none";
            if (p)
                p->get_weapon_string(weapon);
            auto selectedItem = p ? p->get_item_current() : nullptr;
            SDL_snprintf(status, sizeof status, "WEAPON %s  ITEM %s", weapon,
                         selectedItem ? selectedItem->identify() : "none");
            check(SDL_RenderDebugText(renderer, 8, 20, status));
            check(SDL_RenderDebugText(renderer, 8, 32,
                                      "WASD/ARROWS MOVE  SPACE ATTACK  TAB WEAPON  E USE ITEM"));
            check(SDL_RenderDebugText(renderer, 8, 44,
                                      "Q CYCLE ITEM  G DROP ITEM  R RESTART  ESC QUIT"));
            SDL_FRect destination{0, hudHeight, width, height};
            check(SDL_RenderTexture(renderer, texture, nullptr, &destination));
            check(SDL_RenderPresent(renderer));
            if (smoke && turns >= 160) {
                if (!sawClone)
                    throw std::runtime_error("Doppel smoke check never observed a Neutral");
                if (!capture.empty())
                    check(SDL_SaveBMP(surface, capture.c_str()));
                SDL_Log("PASS SDL3 initialized, original Ninja/Doppel/AI ran %d ticks, original "
                        "bitmaps rendered; clone observed",
                        turns);
                running = false;
            }
            if (!smoke)
                SDL_Delay(2);
        }
        game->locator.reset();
        game.reset();
        drawing_free_gc(vars.gc[0]);
        drawing_shutdown();
        SDL_DestroyTexture(texture);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "XEvil SDL3: " << error.what() << "\n";
        SDL_Quit();
        return 1;
    }
}

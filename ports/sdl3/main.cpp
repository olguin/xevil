#include "native.h"
#include "network.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
// The legacy headers define min/max macros; load them after platform/standard headers.
#include "game_access.h"
#undef min
#undef max
int run_game_test(Game &, const std::string &);
static void drain(Game &game) {
    for (int d = 0; d < game.get_dpy_max(); ++d) {
        int n = XEventsQueued(game.get_dpy(d), QueuedAfterReading);
        for (int i = 0; i < n; ++i) {
            XEvent e;
            XNextEvent(game.get_dpy(d), &e);
            game.process_event(d, &e);
        }
    }
}
int main(int argc, char **argv) {
    try {
        std::string test, capture, listen, connect, token;
        int localPlayers = 1, remotePlayers = 0, frameLimit = 0, quitAfter = 0, remoteSlot = -1;
        bool autostart = false;
        std::vector<std::string> args{argv[0]};
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--listen" && i + 1 < argc)
                listen = argv[++i];
            else if (arg == "--connect" && i + 1 < argc)
                connect = argv[++i];
            else if (arg == "--token" && i + 1 < argc)
                token = argv[++i];
            else if (arg == "--local-players" && i + 1 < argc)
                localPlayers = std::stoi(argv[++i]);
            else if (arg == "--remote-players" && i + 1 < argc)
                remotePlayers = std::stoi(argv[++i]);
            else if (arg == "--remote-slot" && i + 1 < argc)
                remoteSlot = std::stoi(argv[++i]);
            else if (arg == "--frame-limit" && i + 1 < argc)
                frameLimit = std::stoi(argv[++i]);
            else if (arg == "--quit-after" && i + 1 < argc)
                quitAfter = std::stoi(argv[++i]);
            else if (arg == "--autostart")
                autostart = true;
            else if (arg == "--test-case" && i + 1 < argc)
                test = argv[++i];
            else if (arg == "--capture" && i + 1 < argc)
                capture = argv[++i];
            else if (arg == "--help") {
                std::cout
                    << "XEvil 1.5 SDL3 full game\nOriginal menus, six styles, scenarios and "
                       "lives.\n-humans N  -human_class ninja  -training  -scenarios  -scenario "
                       "hive\nDefault right controls: arrows/Home/End/PageUp/PageDown move; "
                       "Space+direction "
                       "attacks;\nTab/Backspace change/drop weapon; F/G/H use/change/drop item; 0 "
                       "pauses.\nUse Set controls to learn your keyboard. Second local player uses "
                       "original left keys.\n--local-players N  --remote-players N  --listen "
                       "HOST:PORT --token TOKEN\n--connect HOST:PORT --token TOKEN starts a remote "
                       "display client; --remote-slot N selects a stable slot for reconnecting.\n";
                return 0;
            } else
                args.push_back(arg);
        }
        if (!test.empty()) {
            args.insert(args.end(), {"-human_class", "ninja", "-training", "-no_items"});
        }
        if (!SDL_Init(SDL_INIT_VIDEO))
            throw std::runtime_error(SDL_GetError());
        if (!connect.empty()) {
            if (remoteSlot < -1 || remoteSlot > 5 || frameLimit < 0)
                throw std::runtime_error("invalid remote slot/frame limit");
            int result = run_remote_client(connect, token, frameLimit, remoteSlot);
            SDL_Quit();
            return result;
        }
        if (test == "network") {
            network_self_test();
            native_shutdown();
            SDL_Quit();
            return 0;
        }
        if (test == "six-players")
            localPlayers = 6;
        if (localPlayers < 1 || remotePlayers < 0 || localPlayers + remotePlayers > 6)
            throw std::runtime_error("one to six total humans required");
        if (remotePlayers && !listen.size())
            throw std::runtime_error("remote slots require --listen");
        if (localPlayers > 1 || remotePlayers) {
            args.insert(args.end(), {"-humans", std::to_string(localPlayers + remotePlayers)});
            for (int i = 0; i < 10; ++i) {
                std::string display = "local";
                if (i >= localPlayers && i < localPlayers + remotePlayers)
                    display = "remote-" + std::to_string(i - localPlayers);
                else if (localPlayers > 2 && i < localPlayers)
                    display = "local-" + std::to_string(i);
                // Extra observer slots share an existing display, preserving the six-display
                // ceiling.
                if (localPlayers > 2 && i >= localPlayers + remotePlayers)
                    display = "local-0";
                args.push_back("-d" + std::to_string(i));
                args.push_back(display);
            }
        }
        srandom(test.empty() ? static_cast<unsigned int>(time(nullptr)) : 15061996);
        std::vector<char *> raw;
        for (auto &s : args)
            raw.push_back(s.data());
        int count = raw.size();
        raw.push_back(nullptr);
        auto game = std::make_unique<Game>(&count, raw.data());
        std::unique_ptr<RemoteHost> host;
        if (!listen.empty()) {
            if (token.empty()) {
                std::random_device random;
                std::ostringstream out;
                out << std::hex << random() << random() << random() << random();
                token = out.str();
            }
            host = std::make_unique<RemoteHost>(listen, token);
            std::cout << "Remote host port " << host->port() << " token " << token << std::endl;
        }
        if (autostart) {
            SdlGameAccess::new_game(*game);
            game->clock();
        }
        if (!test.empty()) {
            int result = run_game_test(*game, test);
            if (!capture.empty()) {
                game->clock();
                native_present();
                native_capture(capture);
            }
            game.reset();
            native_shutdown();
            SDL_Quit();
            return result;
        }
        Uint64 next = SDL_GetTicks();
        int turns = 0;
        while (!native_quit()) {
            native_poll();
            if (host)
                host->poll();
            drain(*game);
            auto now = SDL_GetTicks();
            if (now >= next) {
                game->clock();
                next = now + std::max(1L, game->get_quanta());
                native_present();
                if (host)
                    host->present();
                ++turns;
                if (quitAfter && turns >= quitAfter)
                    break;
            }
            SDL_Delay(1);
        }
        host.reset();
        game.reset();
        native_shutdown();
        SDL_Quit();
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "XEvil SDL3: " << e.what() << "\n";
        native_shutdown();
        SDL_Quit();
        return 1;
    }
}

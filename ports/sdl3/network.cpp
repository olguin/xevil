// Trusted-LAN remote display transport. All gameplay remains authoritative on host.
#include "network.h"
#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <deque>
#include <fcntl.h>
#include <functional>
#include <iostream>
#include <map>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <set>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>
#include <zlib.h>
namespace {
using Bytes = std::vector<unsigned char>;
constexpr uint32_t version = 2, maxPacket = 9 * 1024 * 1024, maxPixels = 2 * 1024 * 1024,
                   maxQueue = 18 * 1024 * 1024;
enum Kind : uint32_t { Hello = 1, Welcome = 2, Frame = 3, Input = 4, Notice = 5 };
void require(bool ok, const char *msg) {
    if (!ok)
        throw std::runtime_error(msg);
}
void u32(Bytes &b, uint32_t value) {
    for (int i = 3; i >= 0; --i)
        b.push_back(static_cast<unsigned char>(value >> (i * 8)));
}
struct Reader {
    const Bytes &b;
    size_t pos = 0;
    uint32_t get() {
        require(pos + 4 <= b.size(), "truncated protocol integer");
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i)
            v = (v << 8) | b[pos++];
        return v;
    }
    std::string string() {
        size_t n = get();
        require(n <= 1024 && pos + n <= b.size(), "invalid protocol string");
        std::string s(reinterpret_cast<const char *>(b.data() + pos), n);
        pos += n;
        return s;
    }
    void end() {
        require(pos == b.size(), "unexpected protocol bytes");
    }
};
void string(Bytes &b, const std::string &s) {
    require(s.size() <= 1024, "string too long");
    u32(b, s.size());
    b.insert(b.end(), s.begin(), s.end());
}
Bytes packet(Kind kind, const Bytes &body) {
    require(body.size() + 4 <= maxPacket, "packet too large");
    Bytes result;
    u32(result, body.size() + 4);
    u32(result, kind);
    result.insert(result.end(), body.begin(), body.end());
    return result;
}
struct Out {
    Bytes bytes;
    size_t sent = 0;
    uint32_t frame = 0;
};
struct Channel {
    int fd = -1;
    Bytes input;
    std::deque<Out> output;
    bool closed = false;
    std::string error;
    explicit Channel(int socket = -1) : fd(socket) {}
    ~Channel() {
        if (fd >= 0)
            ::close(fd);
    }
    size_t queued() const {
        size_t n = 0;
        for (auto &o : output)
            n += o.bytes.size() - o.sent;
        return n;
    }
    void queue(Kind kind, const Bytes &body, uint32_t frame = 0) {
        if (frame) {
            for (auto i = output.begin(); i != output.end();) {
                if (i->frame == frame && !i->sent)
                    i = output.erase(i);
                else
                    ++i;
            }
        }
        auto bytes = packet(kind, body);
        if (queued() + bytes.size() > maxQueue) {
            if (frame)
                return;
            throw std::runtime_error("remote output queue full");
        }
        output.push_back({std::move(bytes), 0, frame});
    }
    void parse(const std::function<void(uint32_t, const Bytes &)> &callback) {
        size_t consumed = 0;
        while (input.size() - consumed >= 4) {
            Bytes length(input.begin() + consumed, input.begin() + consumed + 4);
            Reader r{length};
            uint32_t n = r.get();
            require(n >= 4 && n <= maxPacket, "invalid packet length");
            if (input.size() - consumed < 4 + n)
                break;
            Bytes content(input.begin() + consumed + 4, input.begin() + consumed + 4 + n);
            Reader body{content};
            uint32_t kind = body.get();
            Bytes payload(content.begin() + 4, content.end());
            callback(kind, payload);
            consumed += 4 + n;
        }
        input.erase(input.begin(), input.begin() + consumed);
    }
    void pump(const std::function<void(uint32_t, const Bytes &)> &callback) {
        if (closed)
            return;
        try {
            unsigned char data[65536];
            // Bound read work per poll so a flooding client cannot starve the game loop.
            for (int attempt = 0; attempt < 16; ++attempt) {
                ssize_t n = recv(fd, data, sizeof data, 0);
                if (n > 0) {
                    require(input.size() + n <= maxPacket + 65540, "remote input buffer full");
                    input.insert(input.end(), data, data + n);
                    parse(callback);
                } else if (n == 0) {
                    closed = true;
                    break;
                } else if (errno == EAGAIN || errno == EWOULDBLOCK)
                    break;
                else if (errno != EINTR)
                    throw std::runtime_error(std::strerror(errno));
            }
            for (int attempt = 0; !output.empty() && attempt < 16; ++attempt) {
                auto &o = output.front();
                ssize_t n = send(fd, o.bytes.data() + o.sent, o.bytes.size() - o.sent,
#ifdef MSG_NOSIGNAL
                                 MSG_NOSIGNAL
#else
                                 0
#endif
                );
                if (n > 0) {
                    o.sent += n;
                    if (o.sent == o.bytes.size())
                        output.pop_front();
                } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
                    break;
                else if (n < 0 && errno == EINTR)
                    continue;
                else
                    throw std::runtime_error("remote send failed");
            }
        } catch (const std::exception &e) {
            error = e.what();
            closed = true;
        }
    }
};
void nonblocking(int fd) {
    require(fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK) >= 0,
            "cannot make socket nonblocking");
#ifdef SO_NOSIGPIPE
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
}
struct Endpoint {
    std::string host, port;
};
Endpoint endpoint(const std::string &text) {
    auto p = text.rfind(':');
    require(p != std::string::npos && p > 0 && p + 1 < text.size(), "endpoint must be HOST:PORT");
    return {text.substr(0, p), text.substr(p + 1)};
}
int open_socket(const std::string &text, bool listener) {
    auto e = endpoint(text);
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo *addresses = nullptr;
    require(getaddrinfo(e.host.c_str(), e.port.c_str(), &hints, &addresses) == 0,
            "cannot resolve endpoint");
    int result = -1;
    for (auto p = addresses; p; p = p->ai_next) {
        int fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (fd < 0)
            continue;
        int one = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
        if (listener) {
            if (bind(fd, p->ai_addr, p->ai_addrlen) == 0 && listen(fd, 8) == 0) {
                result = fd;
                break;
            }
        } else {
            nonblocking(fd);
            int connected = connect(fd, p->ai_addr, p->ai_addrlen);
            if (connected == 0) {
                result = fd;
                break;
            }
            if (errno == EINPROGRESS) {
                pollfd pending{fd, POLLOUT, 0};
                if (::poll(&pending, 1, 3000) > 0) {
                    int error = 0;
                    socklen_t size = sizeof error;
                    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) == 0 && error == 0) {
                        result = fd;
                        break;
                    }
                    if (error)
                        errno = error;
                } else
                    errno = ETIMEDOUT;
            }
        }
        ::close(fd);
    }
    freeaddrinfo(addresses);
    if (result < 0)
        throw std::runtime_error(std::string("socket setup failed: ") + std::strerror(errno));
    nonblocking(result);
    return result;
}
uint32_t validate_hello(const Bytes &b, const std::string &token) {
    Reader r{b};
    require(r.get() == version, "incompatible remote protocol");
    require(r.string() == token, "incorrect pairing token");
    uint32_t slot = r.get();
    require(slot == UINT32_MAX || slot < 6, "invalid requested player slot");
    r.end();
    return slot;
}
void deliver_input(Display *display, const Bytes &b) {
    Reader r{b};
    uint32_t id = r.get(), type = r.get(), code = r.get(), mods = r.get(), x = r.get(), y = r.get();
    r.end();
    require(type == KeyPress || type == KeyRelease || type == ButtonPress || type == 100 ||
                type == 101,
            "invalid input type");
    require(type == ButtonPress ? (code >= 1 && code <= 3)
                                : (type >= 100 ? code == 0 : code > 0 && code < SDL_SCANCODE_COUNT),
            "invalid input code");
    require(native_window_owned(display, id), "window not assigned to client");
    Window target = nullptr;
    for (auto w : native_windows(display))
        if (w->serial == id)
            target = w;
    if (!target)
        return; // A legitimately owned window may have closed after input was sent.
    require(x <= static_cast<uint32_t>(target->surface->w) &&
                y <= static_cast<uint32_t>(target->surface->h),
            "input outside assigned window");
    if (type == 101)
        native_release(display);
    else if (type == 100) {
        if (target->title != "XEvil")
            native_close_auxiliary(target);
    } else
        native_remote_input(target, type, code, mods, x, y);
}
Bytes encode_frame(Window w) {
    Bytes b;
    u32(b, w->serial);
    u32(b, w->mapped ? 1 : 0);
    u32(b, w->surface->w);
    u32(b, w->surface->h);
    string(b, w->title);
    if (w->mapped) {
        auto s = native_composite(w);
        size_t size = static_cast<size_t>(s->w) * s->h * 4;
        require(static_cast<uint64_t>(s->w) * s->h <= maxPixels, "remote frame too large");
        Bytes pixels(size);
        require(SDL_ConvertPixels(s->w, s->h, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch,
                                  SDL_PIXELFORMAT_RGBA32, pixels.data(), s->w * 4),
                SDL_GetError());
        SDL_DestroySurface(s);
        uLongf length = compressBound(size);
        Bytes compressed(length);
        require(compress2(compressed.data(), &length, pixels.data(), size, Z_BEST_SPEED) == Z_OK,
                "frame compression failed");
        b.insert(b.end(), compressed.begin(), compressed.begin() + length);
    }
    return b;
}
struct Decoded {
    uint32_t id, width, height;
    bool mapped, destroyed;
    std::string title;
    Bytes pixels;
};
Decoded decode_frame(const Bytes &b) {
    Reader r{b};
    Decoded f;
    f.id = r.get();
    auto mapped = r.get();
    require(mapped <= 2, "invalid visibility");
    f.mapped = mapped == 1;
    f.destroyed = mapped == 2;
    f.width = r.get();
    f.height = r.get();
    f.title = r.string();
    require(f.id && f.width && f.height && f.width <= 2048 && f.height <= 2048 &&
                static_cast<uint64_t>(f.width) * f.height <= maxPixels,
            "invalid remote dimensions");
    if (f.mapped) {
        f.pixels.resize(static_cast<size_t>(f.width) * f.height * 4);
        uLongf n = f.pixels.size();
        require(uncompress(f.pixels.data(), &n, b.data() + r.pos, b.size() - r.pos) == Z_OK &&
                    n == f.pixels.size(),
                "invalid compressed frame");
    } else
        r.end();
    return f;
}
} // namespace
struct RemoteHost::Impl {
    int listener = -1;
    std::string token;
    int boundPort = 0;
    struct Peer {
        Channel channel;
        Display *display = nullptr;
        Uint64 connected = SDL_GetTicks();
        int inputs = 0;
        std::set<uint32_t> known;
        explicit Peer(int fd) : channel(fd) {}
    };
    std::vector<std::unique_ptr<Peer>> peers;
    Impl(const std::string &address, const std::string &pairing) : token(pairing) {
        require(!token.empty() && token.size() <= 128, "pairing token must be 1 to 128 characters");
        listener = open_socket(address, true);
        sockaddr_in a{};
        socklen_t n = sizeof a;
        getsockname(listener, reinterpret_cast<sockaddr *>(&a), &n);
        boundPort = ntohs(a.sin_port);
    }
    ~Impl() {
        if (listener >= 0)
            ::close(listener);
    }
    void receive(Peer &p, uint32_t kind, const Bytes &b) {
        Reader r{b};
        if (!p.display) {
            require(kind == Hello, "hello required");
            auto requested = validate_hello(b, token);
            for (auto d : native_displays())
                if (d->remote &&
                    (requested == UINT32_MAX || d->name == "remote-" + std::to_string(requested))) {
                    bool used = false;
                    for (auto &other : peers)
                        if (other.get() != &p && !other->channel.closed &&
                            other->display == &d->display)
                            used = true;
                    if (!used) {
                        p.display = &d->display;
                        break;
                    }
                }
            require(p.display, "all remote slots occupied");
            Bytes out;
            u32(out, version);
            u32(out, p.display->index);
            p.channel.queue(Welcome, out);
            SDL_Log("Remote player paired on display %d", p.display->index);
            return;
        }
        require(++p.inputs <= 2048, "client input rate exceeded");
        require(kind == Input, "unexpected client message");
        deliver_input(p.display, b);
    }
    void poll() {
        for (int n = 0; n < 8; ++n) {
            int fd = accept(listener, nullptr, nullptr);
            if (fd < 0)
                break;
            nonblocking(fd);
            if (peers.size() >= 8) {
                ::close(fd);
                continue;
            }
            peers.push_back(std::make_unique<Peer>(fd));
        }
        for (auto &p : peers) {
            p->inputs = 0;
            p->channel.pump([&](uint32_t kind, const Bytes &b) { receive(*p, kind, b); });
            if (!p->display && SDL_GetTicks() - p->connected > 5000)
                p->channel.closed = true;
        }
        for (auto i = peers.begin(); i != peers.end();)
            if ((*i)->channel.closed) {
                if ((*i)->display)
                    native_release((*i)->display);
                SDL_Log("Remote disconnected: %s", (*i)->channel.error.c_str());
                i = peers.erase(i);
            } else
                ++i;
    }
    void present() {
        for (auto &p : peers)
            if (p->display) {
                std::set<uint32_t> seen;
                for (auto w : native_windows(p->display)) {
                    p->channel.queue(Frame, encode_frame(w), w->serial);
                    seen.insert(w->serial);
                }
                for (auto id : p->known)
                    if (!seen.count(id)) {
                        Bytes b;
                        u32(b, id);
                        u32(b, 2);
                        u32(b, 1);
                        u32(b, 1);
                        string(b, "");
                        p->channel.queue(Frame, b, id);
                    }
                p->known = std::move(seen);
            }
    }
};
RemoteHost::RemoteHost(const std::string &endpoint, const std::string &token)
    : impl(std::make_unique<Impl>(endpoint, token)) {}
RemoteHost::~RemoteHost() = default;
void RemoteHost::poll() {
    impl->poll();
}
void RemoteHost::present() {
    impl->present();
}
int RemoteHost::port() const {
    return impl->boundPort;
}
int RemoteHost::clients() const {
    return impl->peers.size();
}
int run_remote_client(const std::string &address, const std::string &token, int frameLimit,
                      int remoteSlot) {
    Channel channel(open_socket(address, false));
    Bytes hello;
    u32(hello, version);
    string(hello, token);
    u32(hello, remoteSlot < 0 ? UINT32_MAX : static_cast<uint32_t>(remoteSlot));
    channel.queue(Hello, hello);
    struct View {
        SDL_Window *window = nullptr;
        SDL_Renderer *renderer = nullptr;
        SDL_Texture *texture = nullptr;
        uint32_t width = 0, height = 0;
        std::string title;
    };
    std::map<uint32_t, View> views;
    bool welcomed = false, running = true;
    int frames = 0;
    Uint64 start = SDL_GetTicks();
    auto cleanup = [&]() {
        for (auto &[id, v] : views) {
            SDL_DestroyTexture(v.texture);
            SDL_DestroyRenderer(v.renderer);
            SDL_DestroyWindow(v.window);
        }
    };
    try {
        while (running && !channel.closed) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT) {
                    running = false;
                    break;
                }
                SDL_WindowID id = 0;
                uint32_t type = 0, code = 0, mods = 0, x = 0, y = 0;
                if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) {
                    id = e.key.windowID;
                    type = e.type == SDL_EVENT_KEY_DOWN ? KeyPress : KeyRelease;
                    code = e.key.scancode;
                    mods = e.key.mod;
                    if (!code)
                        continue;
                } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                    id = e.button.windowID;
                    type = ButtonPress;
                    code = e.button.button;
                } else if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
                    id = e.window.windowID;
                    type = 101;
                } else if (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                    id = e.window.windowID;
                    type = 100;
                } else
                    continue;
                for (auto &[wid, v] : views)
                    if (SDL_GetWindowID(v.window) == id) {
                        if (type == 100 && v.title == "XEvil") {
                            running = false;
                            break;
                        }
                        if (type == ButtonPress) {
                            float fx, fy;
                            SDL_RenderCoordinatesFromWindow(v.renderer, e.button.x, e.button.y, &fx,
                                                            &fy);
                            x = std::clamp(static_cast<int>(fx), 0, static_cast<int>(v.width));
                            y = std::clamp(static_cast<int>(fy), 0, static_cast<int>(v.height));
                        }
                        Bytes b;
                        u32(b, wid);
                        u32(b, type);
                        u32(b, code);
                        u32(b, mods);
                        u32(b, x);
                        u32(b, y);
                        channel.queue(Input, b);
                        break;
                    }
            }
            channel.pump([&](uint32_t kind, const Bytes &body) {
                if (kind == Welcome) {
                    Reader r{body};
                    require(r.get() == version, "incompatible host version");
                    auto slot = r.get();
                    r.end();
                    welcomed = true;
                    SDL_Log("Paired with host display %u", slot);
                    return;
                }
                require(welcomed && kind == Frame, "unexpected host message");
                auto frame = decode_frame(body);
                if (frame.destroyed) {
                    auto it = views.find(frame.id);
                    if (it != views.end()) {
                        SDL_DestroyTexture(it->second.texture);
                        SDL_DestroyRenderer(it->second.renderer);
                        SDL_DestroyWindow(it->second.window);
                        views.erase(it);
                    }
                    return;
                }
                auto &v = views[frame.id];
                if (!v.window) {
                    require(views.size() <= 16, "too many remote windows");
                    require(SDL_CreateWindowAndRenderer(
                                frame.title.c_str(), frame.width, frame.height,
                                SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE, &v.window, &v.renderer),
                            SDL_GetError());
                }
                v.title = frame.title;
                SDL_SetWindowTitle(v.window, frame.title.c_str());
                if (frame.mapped) {
                    if (!v.texture || v.width != frame.width || v.height != frame.height) {
                        SDL_DestroyTexture(v.texture);
                        v.texture = SDL_CreateTexture(v.renderer, SDL_PIXELFORMAT_RGBA32,
                                                      SDL_TEXTUREACCESS_STREAMING, frame.width,
                                                      frame.height);
                        require(v.texture, SDL_GetError());
                        v.width = frame.width;
                        v.height = frame.height;
                        SDL_SetTextureScaleMode(v.texture, SDL_SCALEMODE_NEAREST);
                        SDL_SetRenderLogicalPresentation(v.renderer, v.width, v.height,
                                                         SDL_LOGICAL_PRESENTATION_LETTERBOX);
                    }
                    require(
                        SDL_UpdateTexture(v.texture, nullptr, frame.pixels.data(), frame.width * 4),
                        SDL_GetError());
                    SDL_ShowWindow(v.window);
                    SDL_RenderClear(v.renderer);
                    SDL_RenderTexture(v.renderer, v.texture, nullptr, nullptr);
                    SDL_RenderPresent(v.renderer);
                    ++frames;
                } else
                    SDL_HideWindow(v.window);
            });
            if (frameLimit && frames >= frameLimit)
                running = false;
            if (!welcomed && SDL_GetTicks() - start > 6000)
                throw std::runtime_error("host pairing timeout");
            SDL_Delay(1);
        }
        if (channel.closed)
            throw std::runtime_error(channel.error.empty() ? "host disconnected" : channel.error);
        cleanup();
        return 0;
    } catch (...) {
        cleanup();
        throw;
    }
}
void network_self_test() {
    // Byte-by-byte framing, rejection, compression and backpressure do not need sockets.
    Bytes hello;
    u32(hello, version);
    string(hello, "test-token");
    u32(hello, UINT32_MAX);
    auto data = packet(Hello, hello);
    Channel c;
    int received = 0;
    for (auto byte : data) {
        c.input.push_back(byte);
        c.parse([&](uint32_t kind, const Bytes &b) {
            Reader r{b};
            require(kind == Hello && r.get() == version && r.string() == "test-token",
                    "hello framing mismatch");
            require(r.get() == UINT32_MAX, "requested slot changed");
            r.end();
            ++received;
        });
    }
    require(received == 1 && c.input.empty(), "partial reads failed");
    bool rejected = false;
    try {
        c.input = {0xff, 0xff, 0xff, 0xff};
        c.parse([](uint32_t, const Bytes &) {});
    } catch (...) {
        rejected = true;
    }
    require(rejected, "oversized message accepted");
    auto w = XCreatePixmap(nullptr, nullptr, 13, 7, 32);
    w->serial = 99;
    w->mapped = true;
    w->title = "Fixture";
    SDL_FillSurfaceRect(w->surface, nullptr, 0xff123456);
    auto encoded = encode_frame(w);
    auto f = decode_frame(encoded);
    require(f.id == 99 && f.width == 13 && f.height == 7 && f.pixels.size() == 13 * 7 * 4,
            "frame roundtrip failed");
    require(f.pixels[0] == 0x12 && f.pixels[1] == 0x34 && f.pixels[2] == 0x56 &&
                f.pixels[3] == 0xff,
            "canonical RGBA data changed");
    c.input.clear();
    c.queue(Frame, encoded, 99);
    c.queue(Frame, encoded, 99);
    require(c.output.size() == 1, "obsolete frame not replaced");
    rejected = false;
    try {
        decode_frame(Bytes{0, 0, 0, 1});
    } catch (...) {
        rejected = true;
    }
    require(rejected, "truncated frame accepted");
    auto rejects = [](const std::function<void()> &operation) {
        bool rejected = false;
        try {
            operation();
        } catch (const std::exception &) {
            rejected = true;
        }
        require(rejected, "invalid protocol data accepted");
    };
    require(validate_hello(hello, "test-token") == UINT32_MAX, "automatic slot missing");
    auto explicitSlot = hello;
    explicitSlot.back() = 0;
    explicitSlot[explicitSlot.size() - 2] = 0;
    explicitSlot[explicitSlot.size() - 3] = 0;
    explicitSlot[explicitSlot.size() - 4] = 0;
    require(validate_hello(explicitSlot, "test-token") == 0,
            "explicit reconnection slot not retained");
    rejects([&]() { validate_hello(hello, "wrong-token"); });
    auto wrongVersion = hello;
    wrongVersion[3] = version + 1;
    rejects([&]() { validate_hello(wrongVersion, "test-token"); });
    auto corrupt = encoded;
    corrupt.back() ^= 0xff;
    rejects([&]() { decode_frame(corrupt); });
    auto d1 = XOpenDisplay("remote-fixture-1"), d2 = XOpenDisplay("remote-fixture-2");
    auto first = XCreateSimpleWindow(d1, RootWindowOfScreen(DefaultScreenOfDisplay(d1)), 0, 0, 20,
                                     20, 0, 0, 0);
    auto second = XCreateSimpleWindow(d2, RootWindowOfScreen(DefaultScreenOfDisplay(d2)), 0, 0, 20,
                                      20, 0, 0, 0);
    XSelectInput(d1, first, KeyPressMask);
    XMapWindow(d1, first);
    XMapWindow(d2, second);
    Bytes input;
    u32(input, first->serial);
    u32(input, KeyPress);
    u32(input, SDL_SCANCODE_A);
    u32(input, 0);
    u32(input, 0);
    u32(input, 0);
    deliver_input(d1, input);
    require(XEventsQueued(d1, 0) == 1 && XEventsQueued(d2, 0) == 0,
            "remote display input crossed slots");
    rejects([&]() { deliver_input(d2, input); });
    native_release(d1);
    require(XEventsQueued(d1, 0) > 0, "disconnect did not release input");
    XDestroyWindow(d1, first);
    deliver_input(d1, input); // Obsolete own-window input is safely discarded.
    XFreePixmap(nullptr, w);
    std::cout << "PASS network framing, auth/version rejection, RGBA frames, malformed data, "
                 "backpressure, display isolation and disconnect cleanup\n";
}

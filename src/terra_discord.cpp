/* Rich Presence for Discord, see terra_discord.h. */

#include "terra_discord.h"

#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

extern "C" {
#include "common_rtl.h"
#include "terra_maps.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_star.h"
}

namespace {

const char kApplication[] = "1586318825396113493";

enum { HANDSHAKE, FRAME, CLOSE, PING, PONG };       /* opcodes */
const uint32_t kMostBytes = 64 * 1024;              /* of one message */
const DWORD kPipeWait = 1000;                       /* ms for one read or write */
const auto kTick = std::chrono::milliseconds(250);
const auto kBetween = std::chrono::seconds(5);      /* Discord takes 5 changes in 20 s */
const auto kRetry = std::chrono::seconds(15);       /* no Discord there */
const int64_t kDrift = 5;                           /* s the clock may be off, after a pause */

const int kMaxHp = 0x0657;                          /* 0 until a game is loaded */
enum { MAP_OVERWORLD = 2, MAP_SAVE_SCREEN = 4, MAP_FLIGHT = 5, MAP_ENDING = 38, MAP_THE_END = 503 };

struct Shown {
    std::string details, state;
    int64_t start = 0;                              /* Unix time, 0: no clock */

    bool operator==(const Shown &o) const
    {
        return details == o.details && state == o.state && std::llabs(start - o.start) <= kDrift;
    }
};

/* Never freed: the thread may still look at it while the program ends. */
struct Shared {
    std::mutex lock;
    std::condition_variable wake;
    bool on = false, stop = false;
    Shown want;
};
Shared *s_shared;
std::thread *s_thread;
bool s_log;

int64_t Now()
{
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

/* ---- the pipe ------------------------------------------------------------ */

class Pipe {
public:
    ~Pipe() { Close(); }

    bool Open()
    {
        for (int i = 0; i < 10; i++) {
            const std::string name = "\\\\.\\pipe\\discord-ipc-" + std::to_string(i);
            m_pipe = CreateFileA(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                 FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
            if (m_pipe != INVALID_HANDLE_VALUE)
                return true;
        }
        return false;
    }

    void Close()
    {
        if (m_pipe != INVALID_HANDLE_VALUE)
            CloseHandle(m_pipe);
        m_pipe = INVALID_HANDLE_VALUE;
        m_in.clear();
    }

    bool Send(uint32_t op, const std::string &text)
    {
        const uint32_t head[2] = {op, (uint32_t)text.size()};
        std::string all((const char *)head, sizeof head);
        all += text;
        return Move(true, all.data(), (DWORD)all.size());
    }

    /* 1: a message, 0: none yet, -1: the pipe is broken. */
    int Receive(uint32_t *op, std::string *text)
    {
        DWORD there = 0;
        if (!PeekNamedPipe(m_pipe, nullptr, 0, nullptr, &there, nullptr))
            return -1;
        if (there) {
            std::string more(std::min<DWORD>(there, kMostBytes), '\0');
            if (!Move(false, more.data(), (DWORD)more.size()))
                return -1;
            m_in += more;
        }
        uint32_t head[2];
        if (m_in.size() < sizeof head)
            return 0;
        std::memcpy(head, m_in.data(), sizeof head);
        if (head[1] > kMostBytes)
            return -1;
        if (m_in.size() < sizeof head + head[1])
            return 0;
        *op = head[0];
        *text = m_in.substr(sizeof head, head[1]);
        m_in.erase(0, sizeof head + head[1]);
        return 1;
    }

private:
    bool Move(bool write, const char *data, DWORD size)
    {
        OVERLAPPED o = {};
        o.hEvent = CreateEventA(nullptr, TRUE, FALSE, nullptr);
        if (!o.hEvent)
            return false;
        DWORD moved = 0;
        const BOOL now = write ? WriteFile(m_pipe, data, size, nullptr, &o)
                               : ReadFile(m_pipe, (void *)data, size, nullptr, &o);
        bool ok = now || GetLastError() == ERROR_IO_PENDING;
        if (ok) {
            if (WaitForSingleObject(o.hEvent, kPipeWait) != WAIT_OBJECT_0)
                CancelIoEx(m_pipe, &o);
            ok = GetOverlappedResult(m_pipe, &o, &moved, TRUE) && moved == size;
        }
        CloseHandle(o.hEvent);
        return ok;
    }

    HANDLE m_pipe = INVALID_HANDLE_VALUE;
    std::string m_in;
};

/* ---- the messages -------------------------------------------------------- */

std::string Quoted(const std::string &text)
{
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\')
            out += '\\';
        if ((unsigned char)c >= 0x20)
            out += c;
    }
    return out + '"';
}

#define kPicture "https://cdn.discordapp.com/app-icons/1586318825396113493/ef8c306e5c1edacad97d96bb3140c90a.png"

std::string Activity(const Shown &s)
{
    static unsigned nonce;
    std::string a = "{\"details\":" + Quoted(s.details);
    if (!s.state.empty())
        a += ",\"state\":" + Quoted(s.state);
    if (s.start)
        a += ",\"timestamps\":{\"start\":" + std::to_string(s.start) + "}";
    /* Without a picture of its own Discord shows none in the profile: that of the application. */
    a += ",\"assets\":{\"large_image\":\"" kPicture "\",\"large_text\":\"Terraformer\"}";
    a += ",\"instance\":false}";
    return "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string(GetCurrentProcessId()) +
           ",\"activity\":" + a + "},\"nonce\":\"" + std::to_string(++nonce) + "\"}";
}

void Log(const char *what, const std::string &text = "")
{
    std::fprintf(stderr, "[terra] discord: %s%s\n", what, text.c_str());
    std::fflush(stderr);
}

/* Answers hold the name of the player's account: they never go to the log, which is part
 * of a bug report. Only what Discord says about an error does. */
void LogError(const std::string &answer)
{
    const size_t at = answer.find("\"message\":");
    Log("refused, ", at == std::string::npos ? "no reason given" : answer.substr(at, 200));
}

/* ---- the thread ---------------------------------------------------------- */

/* Keeps the line to Discord: opens its pipe, greets, waits for READY, then sends what the game
 * wants to show whenever that changes. Whatever fails closes the pipe and is tried again after
 * kRetry, so Discord can be started later or end. */
void Work(Shared *shared)
{
    using Clock = std::chrono::steady_clock;
    Pipe pipe;
    enum { AWAY, GREETED, READY } link = AWAY;
    Clock::time_point retry = Clock::now(), next = retry, greeted = retry;
    Shown sent;
    bool any = false;                               /* something is shown */
    const auto leave = [&](Clock::duration wait) {
        pipe.Close();                               /* Discord takes the game away then */
        link = AWAY;
        any = false;
        retry = Clock::now() + wait;
    };
    for (;;) {
        bool on;
        Shown want;
        {
            std::unique_lock<std::mutex> hold(shared->lock);
            shared->wake.wait_for(hold, kTick);
            if (shared->stop)
                return;
            on = shared->on;
            want = shared->want;
        }
        if (!on) {
            if (link != AWAY)
                leave(Clock::duration::zero());
            retry = Clock::now();
            continue;
        }
        if (link == AWAY) {
            if (Clock::now() < retry)
                continue;
            if (!pipe.Open() ||
                !pipe.Send(HANDSHAKE, std::string("{\"v\":1,\"client_id\":\"") + kApplication + "\"}")) {
                leave(kRetry);
                continue;
            }
            link = GREETED;
            greeted = Clock::now();
        }
        uint32_t op;
        std::string text;
        int got;
        while ((got = pipe.Receive(&op, &text)) > 0) {
            if (op == PING && !pipe.Send(PONG, text)) {
                got = -1;
                break;
            }
            if (op == CLOSE) {
                LogError(text);
                got = -1;
                break;
            }
            if (op != FRAME)
                continue;
            if (text.find("\"evt\":\"ERROR\"") != std::string::npos)
                LogError(text);
            else if (link == GREETED && text.find("\"evt\":\"READY\"") != std::string::npos) {
                link = READY;
                Log("connected");
            } else if (s_log)
                Log("accepted");
        }
        if (got < 0 || (link == GREETED && Clock::now() - greeted > kRetry)) {
            leave(kRetry);
            continue;
        }
        if (link != READY || want.details.empty() || Clock::now() < next || (any && want == sent))
            continue;
        const std::string message = Activity(want);
        if (!pipe.Send(FRAME, message)) {
            leave(kRetry);
            continue;
        }
        if (s_log)
            Log("sent ", message);
        sent = want;
        any = true;
        next = Clock::now() + kBetween;
    }
}

/* ---- the game ------------------------------------------------------------ */

/* "Loire" of "Loire - Shop", "Freedom" of "Freedom (Modern) - Inn"; "" if it has no name. */
std::string Area(int map)
{
    if (map == MAP_FLIGHT)
        return "Overworld";
    if (map == MAP_ENDING || map == MAP_THE_END)
        return "Ending";
    std::string name = TerraMapsName(map);
    name.resize(std::min({name.size(), name.find(" ("), name.find("- ")}));
    while (!name.empty() && name.back() == ' ')
        name.pop_back();
    return name.size() < 2 || name.size() > 100 ? "" : name;
}

Shown Look()
{
    static std::string area;
    static int64_t since;                           /* a game without a seed has no clock of its own */
    Shown out;
    const int map = TerraMapsCurrent();
    if (map < MAP_OVERWORLD || map == MAP_SAVE_SCREEN || !g_ram[kMaxHp]) {
        since = 0;
        area.clear();
        out.details = "Title screen";
        return out;
    }
    const std::string now = Area(map);
    if (!now.empty())                               /* else where he was before */
        area = now;
    out.details = area.empty() ? "Exploring" : area;
    if (!since)
        since = Now();
    if (!TerraSeedActive()) {
        out.state = "Normal game";
        out.start = since;
        return out;
    }
    const int stars = TerraSeedStars();
    out.state = stars ? "Starstones: " + std::to_string(std::min(TerraStarCount(), stars)) + "/" + std::to_string(stars)
                      : "Randomizer";
    out.start = Now() - TerraRunGet()->frames / 60;
    return out;
}

bool Allowed()
{
    const char *own = std::getenv("TERRA_DISCORD");
    if (own && own[0])
        return own[0] == '1';
    const char *hidden = std::getenv("SNESRECOMP_WINDOW_HIDDEN");
    return !std::getenv("TERRA_TEST_LOAD") && !(hidden && hidden[0] && hidden[0] != '0');
}

}  // namespace

extern "C" void TerraDiscordSetEnabled(bool on)
{
    if (!s_shared) {
        if (!on || !Allowed())
            return;
        const char *own = std::getenv("TERRA_DISCORD");
        s_log = own && own[0] == '1';
        s_shared = new Shared;
        s_shared->want.details = "Title screen";
        s_thread = new std::thread(Work, s_shared);
    }
    {
        std::lock_guard<std::mutex> hold(s_shared->lock);
        s_shared->on = on;
    }
    s_shared->wake.notify_one();
}

extern "C" void TerraDiscordPoll(void)
{
    static int wait;
    if (!s_shared || ++wait < 30)
        return;
    wait = 0;
    Shown now = Look();
    std::lock_guard<std::mutex> hold(s_shared->lock);
    s_shared->want = std::move(now);
}

extern "C" void TerraDiscordStop(void)
{
    if (!s_thread)
        return;
    {
        std::lock_guard<std::mutex> hold(s_shared->lock);
        s_shared->stop = true;
    }
    s_shared->wake.notify_one();
    s_thread->join();       /* a read or write takes a second at most */
    delete s_thread;
    delete s_shared;
    s_thread = nullptr;
    s_shared = nullptr;
}

#else

extern "C" void TerraDiscordSetEnabled(bool) {}
extern "C" void TerraDiscordPoll(void) {}
extern "C" void TerraDiscordStop(void) {}

#endif

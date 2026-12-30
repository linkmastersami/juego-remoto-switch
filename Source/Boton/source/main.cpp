// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE). Uses libultrahand (ppkantorski) and libtesla (WerWolv); how the
// button stays over the game without taking its controls follows Status Monitor Overlay (masagrator, ppkantorski).
#define TESLA_INIT_IMPL
#include <exception_wrap.hpp>
#include <tesla.hpp>

#include "modulo.hpp"
#include "orden.hpp"
#include "panel.hpp"
#include "ritmo.hpp"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <sys/stat.h>

namespace
{
constexpr const char *ModeName = "juego-remoto";
constexpr const char *Folder = "sdmc:/config/juego-remoto", *PositionFile = "sdmc:/config/juego-remoto/boton.txt";
// The layer is a small window that follows the button: 448x128 of the 1280x720 screen.
constexpr int FrameW = 448, FrameH = 128, Edge = 10;
constexpr u64 Second = 1'000'000'000ULL;
constexpr u64 RoomKeys = HidNpadButton_ZL | HidNpadButton_ZR | HidNpadButton_Minus;
constexpr u64 RemoveKeys = HidNpadButton_ZL | HidNpadButton_ZR | HidNpadButton_Down;
constexpr u64 RemoveHold = 2 * Second; // held still this long, letting go takes the button away
constexpr u64 ChatKeys = HidNpadButton_ZL | HidNpadButton_ZR | HidNpadButton_Plus;

std::atomic<bool> g_run{false}, g_dragging{false};
std::atomic<int> g_x{Edge}, g_y{Edge}, g_w{60}, g_h{44}; // the button, in 1280x720 coordinates
std::atomic<u64> g_wideUntil{0};                         // until when it shows its text
std::mutex g_mutex;
Modulo::Estado g_state;
Orden g_order;
u64 g_answeredAt = 0; // last answer of the module
std::atomic<bool> g_remove{false};     // take the button away, from the screen's own thread
std::atomic<bool> g_removing{false};   // it goes when the finger lets go
std::atomic<bool> g_ask{false};        // a tap: visit the module soon
std::atomic<bool> g_openChat{false};   // the panel is opened from the screen's own thread
std::atomic<int> g_hasChat{-1};        // whether the module has a chat, -1 not known yet
std::atomic<u64> g_noChatUntil{0};
s64 g_seen = -1;                       // the last chat message already shown, -1 = whatever there is counts as shown
std::vector<ChatLinea> g_news;         // to be shown one after the other, with g_mutex
u64 g_newsUntil = 0;
int g_newsTurn = 0;

u64 Now()
{
    return armTicksToNs(armGetSystemTick());
}

bool IsOpen(const Modulo::Estado &state)
{
    return state.encendido && state.sala.state != HostingState_Disabled;
}
int Players(const Modulo::Estado &state)
{
    int count = 0;
    for (const ViewerInfo &viewer : state.jugadores)
        count += viewer.present ? 1 : 0;
    return count;
}

// A tap: opens the room, or closes it.
void Tap()
{
    Orden::Toque what;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        what = g_order.Tocar(Now() / 1'000'000, g_answeredAt && g_state.encendido, IsOpen(g_state), Players(g_state));
    }
    g_wideUntil = Now() + 5 * Second;
    if (what == Orden::Toque::Nada)
        return;
    g_ask = true;
    what == Orden::Toque::Abrir ? triggerOnFeedback() : triggerOffFeedback();
}

bool ReadingNews()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    return !g_news.empty();
}
void AskForChat()
{
    if (g_hasChat == 1)
        g_openChat = true;
    else
        g_noChatUntil = Now() + 5 * Second;
}
// Messages that came since the last visit: ours are not news.
void KeepNews(const Modulo::Charla &chat)
{
    if (!chat.contesta)
        return;
    g_hasChat = chat.existe;
    if (!chat.existe)
        return;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_seen >= 0)
        for (const ChatLinea &line : chat.nuevas)
            if (line.de != CHAT_CONSOLA)
                g_news.push_back(line);
    if (g_news.size() > 4)
        g_news.erase(g_news.begin() + 1, g_news.end() - 3);
    g_seen = chat.nuevas.empty() ? std::max<s64>(g_seen < 0 ? chat.ultimo : g_seen, 0) : chat.nuevas.back().id;
}

void LoadPosition()
{
    int x, y;
    if (FILE *file = std::fopen(PositionFile, "r"))
    {
        if (std::fscanf(file, "%d %d", &x, &y) == 2)
        {
            g_x = std::clamp(x, 0, 1280);
            g_y = std::clamp(y, 0, 720);
        }
        std::fclose(file);
    }
}
void SavePosition()
{
    mkdir("sdmc:/config", 0777);
    mkdir(Folder, 0777);
    if (FILE *file = std::fopen(PositionFile, "w"))
    {
        std::fprintf(file, "%d %d\n", g_x.load(), g_y.load());
        std::fclose(file);
    }
}

// Asks the module once a second and carries it the order to open or close the room.
void ModuleThread(void *)
{
    int players = -1, open = -1;
    while (g_run)
    {
        if (tsl::hlp::waitWhileSleeping(Second))
        {
            svcSleepThread(Second / 10); // never a loop without rest
            continue;
        }
        int order;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            order = g_order.porEnviar;
        }
        Modulo::Charla chat;
        const Modulo::Estado now = Modulo::Visitar(order, g_hasChat != 0, (u32)std::max<s64>(g_seen, 0), chat);
        KeepNews(chat);
        const bool answer = now.contesta || !now.encendido;
        bool busy;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            const u64 ms = Now() / 1'000'000;
            if (order >= 0)
                g_order.Enviada(ms, now.entregada, now.aceptada);
            g_order.Estado(ms, now.contesta, IsOpen(now));
            busy = g_order.meta >= 0;
            if (answer)
            {
                g_state = now;
                g_answeredAt = Now();
            }
        }
        if (answer)
        {
            if (Players(now) != players || IsOpen(now) != open)
                g_wideUntil = Now() + 5 * Second; // someone came in or left, or the room changed
            players = Players(now), open = IsOpen(now);
        }
        Ritmo::Descansa(answer && !busy ? 1000 : 250, g_ask, g_run, [](int ms) { svcSleepThread(ms * 1'000'000LL); });
    }
}

// The button and its keys, read apart from the drawing so that a short tap is never missed. The game keeps getting everything.
void InputThread(void *)
{
    PadState pad;
    padInitialize(&pad, HidNpadIdType_No1, HidNpadIdType_Handheld);
    bool touching = false, mine = false, moved = false, keysDone = false, chatDone = false;
    u64 removeAt = 0;
    u64 downAt = 0, keysAt = 0, chatAt = 0;
    int fromX = 0, fromY = 0, startX = 0, startY = 0;
    while (g_run)
    {
        if (tsl::hlp::waitWhileSleeping(Second))
        {
            svcSleepThread(Second / 10); // never a loop without rest
            continue;
        }
        const u64 now = Now();
        HidTouchScreenState touch = {};
        const bool finger = hidGetTouchScreenStates(&touch, 1) && touch.count == 1;
        if (finger)
        {
            const int x = touch.touches[0].x, y = touch.touches[0].y;
            if (!touching)
            {
                mine = x >= g_x - 10 && x <= g_x + g_w + 10 && y >= g_y - 10 && y <= g_y + g_h + 10;
                moved = false;
                downAt = now;
                fromX = x, fromY = y, startX = g_x, startY = g_y;
            }
            else if (mine)
            {
                // Hold it for half a second and drag to move it.
                if (!moved && now - downAt > Second / 2 && std::abs(x - fromX) + std::abs(y - fromY) > 12)
                    moved = true, g_dragging = true;
                const bool removing = !moved && now - downAt >= RemoveHold;
                if (removing && !g_removing)
                    triggerOffFeedback();
                g_removing = removing;
                if (moved)
                {
                    g_x = std::clamp(startX + x - fromX, Edge, 1280 - Edge - g_w.load());
                    g_y = std::clamp(startY + y - fromY, Edge, 720 - Edge - g_h.load());
                }
            }
        }
        else if (touching && mine)
        {
            if (moved)
                SavePosition();
            else if (touch.count == 0 && now - downAt >= RemoveHold)
                g_remove = true;
            else if (touch.count == 0 && (now - downAt >= Second / 2 || ReadingNews()))
                AskForChat(); // held without moving it, or a tap on a message
            else if (touch.count == 0)
                Tap();
            g_dragging = false, g_removing = false;
        }
        touching = finger;

        padUpdate(&pad);
        if ((padGetButtons(&pad) & RoomKeys) == RoomKeys)
        {
            if (!keysAt)
                keysAt = now;
            if (!keysDone && now - keysAt > 6 * Second / 10)
                keysDone = true, Tap();
        }
        else
            keysAt = 0, keysDone = false;
        if ((padGetButtons(&pad) & RemoveKeys) == RemoveKeys)
        {
            if (!removeAt)
                removeAt = now;
            if (now - removeAt > Second)
                g_remove = true;
        }
        else
            removeAt = 0;
        if ((padGetButtons(&pad) & ChatKeys) == ChatKeys)
        {
            if (!chatAt)
                chatAt = now;
            if (!chatDone && now - chatAt > 6 * Second / 10)
                chatDone = true, AskForChat();
        }
        else
            chatAt = 0, chatDone = false;
        svcSleepThread(25'000'000);
    }
}

// A name cut to a few letters, never through the middle of one.
std::string Short(const std::string &name, size_t letters)
{
    size_t count = 0, at = 0;
    for (; at < name.size(); ++at)
        if ((name[at] & 0xC0) != 0x80 && count++ == letters)
            return name.substr(0, at) + "…";
    return name;
}

const tsl::Color Background(0x1, 0x1, 0x2, 0xD), White(0xF, 0xF, 0xF, 0xF), Green(0x3, 0xE, 0x6, 0xF), Amber(0xF, 0xB, 0x2, 0xF),
    Gray(0x9, 0x9, 0xA, 0xF), Purple(0xA, 0x6, 0xF, 0xF);

class Button : public tsl::elm::Element
{
public:
    void draw(tsl::gfx::Renderer *renderer) override
    {
        Modulo::Estado state;
        Orden order;
        ChatLinea line = {};
        u64 answered;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            // Each message stays ten seconds, or five when there are more waiting.
            if (!g_news.empty() && g_newsUntil && Now() > g_newsUntil - (g_news.size() > 1 ? 5 * Second : 0))
                g_news.erase(g_news.begin()), g_newsUntil = 0;
            if (!g_news.empty())
            {
                if (!g_newsUntil)
                    g_newsUntil = Now() + 10 * Second, ++g_newsTurn;
                line = g_news.front();
            }
            state = g_state, answered = g_answeredAt, order = g_order;
        }
        const u64 now = Now(), ms = now / 1'000'000;
        const bool open = IsOpen(state);
        int count = 0;
        std::string name;
        for (const ViewerInfo &viewer : state.jugadores)
        {
            if (!viewer.present)
                continue;
            std::string who(viewer.name, std::find(viewer.name, viewer.name + sizeof(viewer.name), '\0'));
            who = who.empty() ? "Jugador" : Short(who, 14);
            if (!count++)
                name = who;
        }

        tsl::Color color = Gray;
        std::string text;
        bool alert = false; // stays wide: it is waiting for something
        if (g_removing)
            text = "Suelta para quitarlo", color = Amber, alert = true;
        else if (now < g_noChatUntil)
            text = g_hasChat == 0 ? "Chat: reinicia la consola" : "Chat: espera un momento", color = Amber, alert = true;
        else if (!answered)
            text = "Buscando…";
        else if (!state.encendido)
            text = "Juego remoto apagado";
        else if (order.meta >= 0)
            text = order.meta ? "Abriendo sala…" : "Cerrando sala…", color = Amber, alert = true;
        else if (ms < order.falla)
            text = open ? "No se pudo cerrar" : "No se pudo abrir", color = Amber, alert = true;
        else if (open && count && ms < order.confirma)
            text = "Toca otra vez para cerrar", color = Amber, alert = true;
        else if (!open)
            text = "Sala cerrada";
        else if (count)
            text = count == 1 ? "Jugando: " + name : std::to_string(count) + " jugando", color = Green;
        else if (state.sala.state == HostingState_Error)
            text = "Sala sin conexión", color = Amber;
        else
            text = "Sala abierta", color = Purple;

        const bool wide = alert || g_dragging || now < g_wideUntil;
        constexpr int font = 20, round = 44;
        if (line.id && m_newsTurn != g_newsTurn)
        {
            m_newsTurn = g_newsTurn;
            m_words = Panel::Parte(renderer, std::string(line.texto, Panel::Largo(line.texto, sizeof(line.texto))), font, FrameW - 36, 3);
        }
        const bool news = line.id != 0 && !g_removing;
        if (news)
            text = Short(Panel::Quien(line), 20) + " dice:", color = Purple;
        const int textW = wide || news ? (int)renderer->getTextDimensions(text, false, font).first : 0;
        const int width = news ? FrameW : std::min(wide ? 50 + textW + 18 : round, FrameW);
        const int height = news ? round + 26 * (int)m_words.size() + 4 : round;
        g_w = width, g_h = height;
        // Keep the whole button on the screen even when it grows.
        const int x = std::clamp(g_x.load(), Edge, 1280 - Edge - width), y = std::clamp(g_y.load(), Edge, 720 - Edge - height);
        const int layerX = std::min(x, 1280 - FrameW), layerY = std::min(y, 720 - FrameH);
        if (layerX != m_layerX || layerY != m_layerY || now - m_placedAt > 2 * Second)
        {
            // The layer is placed on a 1920x1080 grid.
            renderer->setLayerPos(std::min<int>(layerX * 3 / 2, tsl::cfg::ScreenWidth - tsl::cfg::LayerWidth),
                                  std::min<int>(layerY * 3 / 2, tsl::cfg::ScreenHeight - tsl::cfg::LayerHeight));
            m_layerX = layerX, m_layerY = layerY, m_placedAt = now;
        }
        const int left = x - layerX, top = y - layerY, cx = left + round / 2, cy = top + round / 2;

        renderer->fillScreen(tsl::Color(0, 0, 0, 0));
        renderer->drawRoundedRectSingleThreaded(left, top, width, height, round / 2 - 1, Background);
        renderer->drawCircle(cx, cy, 14, true, color);
        if (count > 1)
            renderer->drawString(std::to_string(count), false, cx - 5, cy + 7, font, Background);
        else if (count == 0)
            renderer->drawCircle(cx, cy, 8, true, Background);
        if (wide || news)
            renderer->drawString(text, false, left + 50, cy + 7, font, news ? Purple : White);
        for (size_t i = 0; news && i < m_words.size(); ++i)
            renderer->drawString(m_words[i], false, left + 18, top + round + 18 + 26 * (int)i, font, White);
    }
    void layout(u16, u16, u16, u16) override
    {
        this->setBoundaries(0, 0, FrameW, FrameH);
    }
    tsl::elm::Element *requestFocus(tsl::elm::Element *, tsl::FocusDirection) override
    {
        return nullptr;
    }

private:
    int m_layerX = -1, m_layerY = -1;
    u64 m_placedAt = 0;
    int m_newsTurn = 0;
    std::vector<std::string> m_words;
};

class ButtonGui : public tsl::Gui
{
public:
    ButtonGui()
    {
        tsl::hlp::requestForeground(false); // the game keeps its controls
        disableJumpTo = true;
        FullMode = false;
        deactivateOriginalFooter = true;
        TeslaFPS = 15;
        LoadPosition();
        g_wideUntil = Now() + 6 * Second;
        g_run = true;
        m_module = R_SUCCEEDED(threadCreate(&m_moduleThread, ModuleThread, nullptr, nullptr, 0x3000, 0x2C, -2)) && R_SUCCEEDED(threadStart(&m_moduleThread));
        m_input = R_SUCCEEDED(threadCreate(&m_inputThread, InputThread, nullptr, nullptr, 0x3000, 0x2B, -2)) && R_SUCCEEDED(threadStart(&m_inputThread));
    }
    ~ButtonGui() override
    {
        g_run = false;
        if (m_module)
            threadWaitForExit(&m_moduleThread), threadClose(&m_moduleThread);
        if (m_input)
            threadWaitForExit(&m_inputThread), threadClose(&m_inputThread);
        TeslaFPS = 60;
        FullMode = true;
        deactivateOriginalFooter = false;
    }
    tsl::elm::Element *createUI() override
    {
        return new Button();
    }
    void update() override
    {
        if (g_remove.exchange(false))
        {
            // Back to Ultrahand, hidden: opening it from its menu brings the button back.
            isRendering = false;
            leventSignal(&renderingStopEvent);
            ult::setIniFileValue(ult::ULTRAHAND_CONFIG_INI_PATH, ult::ULTRAHAND_PROJECT_NAME, ult::IN_OVERLAY_STR, ult::FALSE_STR);
            tsl::setNextOverlay(returnOverlayPath);
            tsl::Overlay::get()->close(true);
            return;
        }
        if (g_openChat.exchange(false))
        {
            isRendering = false;
            leventSignal(&renderingStopEvent);
            Panel::Relanza("-chat");
            return;
        }
        // The slow, cheap drawing starts after the first frames.
        if (m_frames < 3 && ++m_frames == 3)
        {
            isRendering = true;
            leventClear(&renderingStopEvent);
        }
    }
    // Ultrahand's own keys go back to its menu, which closes the button.
    bool handleInput(u64 keysDown, u64 keysHeld, const HidTouchState &, HidAnalogStickState, HidAnalogStickState) override
    {
        const u64 combo = tsl::cfg::launchCombo;
        if (!combo || !(keysDown & combo) || ((keysDown | keysHeld) & combo) != combo)
            return false;
        isRendering = false;
        leventSignal(&renderingStopEvent);
        ult::setIniFileValue(ult::ULTRAHAND_CONFIG_INI_PATH, ult::ULTRAHAND_PROJECT_NAME, ult::IN_OVERLAY_STR, ult::TRUE_STR);
        tsl::setNextOverlay(returnOverlayPath, "--direct --comboReturn --comboReturnFrom " + lastOverlayFilename);
        launchComboHasTriggered.store(true, std::memory_order_release);
        ult::launchingOverlay.store(true, std::memory_order_release);
        tsl::Overlay::get()->close(true);
        return true;
    }

private:
    Thread m_moduleThread = {}, m_inputThread = {};
    bool m_module = false, m_input = false;
    int m_frames = 0;
};

class ButtonOverlay : public tsl::Overlay
{
public:
    std::unique_ptr<tsl::Gui> loadInitialGui() override
    {
        return initially<ButtonGui>();
    }
};
} // namespace

int main(int argc, char **argv)
{
    ult::currentHeapSize = ult::getCurrentHeapSize();
    ult::expandedMemory = ult::currentHeapSize >= ult::OverlayHeapSize::Size_8MB;
    ult::limitedMemory = ult::currentHeapSize == ult::OverlayHeapSize::Size_4MB;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "-chat")
            return tsl::loop<Panel::Overlay>(argc, argv);
        if (arg == "-visto" && i + 1 < argc)
            g_seen = std::strtoll(argv[i + 1], nullptr, 10);
    }
    ult::DefaultFramebufferWidth = FrameW;
    ult::DefaultFramebufferHeight = FrameH;
    overlayModes.insert(ModeName); // a mode that stays on the screen: the library neither takes the controls nor hides it
    lastMode = ModeName;
    return tsl::loop<ButtonOverlay>(argc, argv);
}

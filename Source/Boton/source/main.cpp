// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE). Uses libultrahand (ppkantorski) and libtesla (WerWolv); how the
// button stays over the game without taking its controls follows Status Monitor Overlay (masagrator, ppkantorski).
#define TESLA_INIT_IMPL
#include <exception_wrap.hpp>
#include <tesla.hpp>

#include "modulo.hpp"
#include "orden.hpp"
#include "ritmo.hpp"
#include <algorithm>
#include <atomic>
#include <cstdio>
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
        const Modulo::Estado now = Modulo::Visitar(order);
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
    bool touching = false, mine = false, moved = false, keysDone = false;
    u64 removeAt = 0;
    u64 downAt = 0, keysAt = 0;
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
            else if (touch.count == 0 && now - downAt < Second / 2)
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
        u64 answered;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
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
        constexpr int font = 20, height = 44;
        const int textW = wide ? (int)renderer->getTextDimensions(text, false, font).first : 0;
        const int width = std::min(wide ? 50 + textW + 18 : height, FrameW);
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
        const int left = x - layerX, top = y - layerY, cx = left + height / 2, cy = top + height / 2;

        renderer->fillScreen(tsl::Color(0, 0, 0, 0));
        renderer->drawRoundedRectSingleThreaded(left, top, width, height, height / 2 - 1, Background);
        renderer->drawCircle(cx, cy, 14, true, color);
        if (count > 1)
            renderer->drawString(std::to_string(count), false, cx - 5, cy + 7, font, Background);
        else if (count == 0)
            renderer->drawCircle(cx, cy, 8, true, Background);
        if (wide)
            renderer->drawString(text, false, left + 50, cy + 7, font, White);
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
    ult::DefaultFramebufferWidth = FrameW;
    ult::DefaultFramebufferHeight = FrameH;
    overlayModes.insert(ModeName); // a mode that stays on the screen: the library neither takes the controls nor hides it
    lastMode = ModeName;
    return tsl::loop<ButtonOverlay>(argc, argv);
}

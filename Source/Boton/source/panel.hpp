// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
// The chat's panel. Unlike the button it does take the game's controls, as every other overlay with a menu: it is opened as a program
// of its own and gives them back when it closes. It closes by itself when nobody touches it.
#include "modulo.hpp"
#include "ritmo.hpp"
#include "teclado.hpp"
#include <atomic>
#include <mutex>
#include <tesla.hpp>

namespace Panel
{
constexpr const char *Programa = "sdmc:/switch/.overlays/Juego-Remoto-LMG.ovl";
constexpr u64 Segundo = 1'000'000'000ULL;

inline u64 Ahora()
{
    return armTicksToNs(armGetSystemTick());
}
// Changes between the button and the panel. The next program is named before anything starts to close.
inline void Relanza(const std::string &args)
{
    tsl::setNextOverlay(Programa, args);
    launchComboHasTriggered.store(true, std::memory_order_release);
    ult::launchingOverlay.store(true, std::memory_order_release);
    tsl::Overlay::get()->close(true);
}
// The text in lines that fit, broken at the spaces when possible.
inline std::vector<std::string> Parte(tsl::gfx::Renderer *r, const std::string &texto, int font, int ancho, size_t maximo)
{
    std::vector<std::string> out;
    std::string linea;
    size_t espacio = std::string::npos;
    for (size_t i = 0; i < texto.size();)
    {
        size_t k = 1;
        while (i + k < texto.size() && ((unsigned char)texto[i + k] & 0xC0) == 0x80)
            ++k;
        const std::string letra = texto.substr(i, k);
        if (!linea.empty() && r->getTextDimensions(linea + letra, false, font).first > ancho)
        {
            std::string resto;
            if (letra != " " && espacio != std::string::npos)
                resto = linea.substr(espacio + 1), linea.resize(espacio);
            out.push_back(linea);
            linea = resto, espacio = std::string::npos;
            if (out.size() == maximo)
            {
                out.back() += "…";
                return out;
            }
            if (letra == " " && linea.empty())
            {
                i += k;
                continue;
            }
        }
        if (letra == " ")
            espacio = linea.size();
        linea += letra;
        i += k;
    }
    if (!linea.empty())
        out.push_back(linea);
    return out;
}
inline size_t Largo(const char *s, size_t maximo)
{
    return (size_t)(std::find(s, s + maximo, '\0') - s);
}
inline std::string Quien(const ChatLinea &l)
{
    const std::string nombre(l.nombre, Largo(l.nombre, sizeof(l.nombre)));
    return l.de == CHAT_CONSOLA ? "Tú" : nombre.empty() ? "Jugador" : nombre;
}

inline std::mutex g_mutex;
inline std::vector<ChatLinea> g_lineas;
inline std::string g_porEnviar;
inline Modulo::Charla g_charla; // the last answer, without its messages
inline u32 g_visto = 0;
inline u64 g_avisoHasta = 0;
inline std::string g_aviso;
inline std::atomic<bool> g_corre{false}, g_prisa{false};
inline std::atomic<int> g_version{0};

inline void Avisa(const std::string &texto) // with g_mutex
{
    g_aviso = texto;
    g_avisoHasta = Ahora() + 3 * Segundo;
}
inline void Hilo(void *)
{
    int intentos = 0;
    while (g_corre)
    {
        if (tsl::hlp::waitWhileSleeping(Segundo))
        {
            svcSleepThread(Segundo / 10); // never a loop without rest
            continue;
        }
        std::string envia;
        u32 visto;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            envia = g_porEnviar, visto = g_visto;
        }
        Modulo::Charla c = Modulo::VisitarChat(visto, envia.empty() ? nullptr : &envia);
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (!envia.empty())
            {
                const bool harto = c.envio == Modulo::Charla::SinEntregar && ++intentos >= 20;
                if (c.envio == Modulo::Charla::SinNadie)
                    Avisa("No hay nadie para leerlo");
                else if (harto)
                    Avisa("No se pudo enviar");
                if (c.envio != Modulo::Charla::SinEntregar || harto)
                    g_porEnviar.clear(), intentos = 0;
            }
            if (c.contesta)
            {
                for (const ChatLinea &l : c.nuevas)
                {
                    g_lineas.push_back(l);
                    g_visto = l.id;
                }
                if (g_lineas.size() > 24)
                    g_lineas.erase(g_lineas.begin(), g_lineas.end() - 24);
                if (!c.nuevas.empty())
                    ++g_version;
                c.nuevas.clear();
                g_charla = c;
            }
        }
        Ritmo::Descansa(envia.empty() ? 500 : 200, g_prisa, g_corre, [](int ms) { svcSleepThread(ms * 1'000'000LL); });
    }
}

inline Teclado g_teclado; // only the screen's thread uses it

constexpr int Ancho = 448, Margen = 20;
constexpr int TecladoX = 14, TecladoY = 424, CeldaW = 42, CeldaH = 44;
constexpr int RapidaY = 420, RapidaH = 29;

class Dibujo : public tsl::elm::Element
{
public:
    void draw(tsl::gfx::Renderer *r) override
    {
        const tsl::Color fondo(0x1, 0x1, 0x2, 0xE), blanco(0xF, 0xF, 0xF, 0xF), gris(0x9, 0x9, 0xA, 0xF), lima(0xD, 0xF, 0x0, 0xF), negro(0x0, 0x0, 0x0, 0xF),
            tecla(0x3, 0x3, 0x4, 0xF), cielo(0x6, 0xC, 0xF, 0xF), ambar(0xF, 0xB, 0x2, 0xF);
        Modulo::Charla charla;
        std::string aviso, enviando;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            charla = g_charla, enviando = g_porEnviar;
            if (Ahora() < g_avisoHasta)
                aviso = g_aviso;
            if (g_version != m_version)
            {
                m_version = g_version;
                m_filas.clear();
                for (const ChatLinea &l : g_lineas)
                {
                    const std::string texto(l.texto, Largo(l.texto, sizeof(l.texto)));
                    m_filas.push_back({Quien(l), l.de == CHAT_CONSOLA ? 1 : 2});
                    for (const std::string &parte : Parte(r, texto, 20, Ancho - 2 * Margen, 5))
                        m_filas.push_back({parte, 0});
                }
            }
        }
        r->fillScreen(fondo);
        r->drawString("Chat", false, Margen, 44, 30, blanco);
        r->drawString("Link Master Games", false, Ancho - Margen - r->getTextDimensions("Link Master Games", false, 15).first, 40, 15, gris);
        const std::string estado = !charla.contesta   ? "Buscando…"
                                   : !charla.existe   ? "Reinicia la consola para usar el chat"
                                   : charla.oyen == 0 ? "No hay nadie conectado"
                                   : charla.oyen == 1 ? "1 persona conectada"
                                                      : std::to_string(charla.oyen) + " personas conectadas";
        r->drawString(estado, false, Margen, 68, 16, charla.existe && charla.oyen ? cielo : gris);
        r->drawRect(Margen, 80, Ancho - 2 * Margen, 1, tecla);

        constexpr size_t caben = 11;
        const size_t desde = m_filas.size() > caben ? m_filas.size() - caben : 0;
        int y = 106;
        for (size_t i = desde; i < m_filas.size(); ++i, y += 24)
            r->drawString(m_filas[i].texto, false, Margen, y, m_filas[i].tipo ? 16 : 20, m_filas[i].tipo == 1 ? lima : m_filas[i].tipo == 2 ? cielo : blanco);
        if (m_filas.empty())
            r->drawString("Todavía no hay mensajes", false, Margen, 106, 18, gris);

        // what is being written: its end is what matters
        r->drawRect(Margen, 368, Ancho - 2 * Margen, 40, tecla);
        std::string texto = !aviso.empty() ? aviso : !enviando.empty() ? "Enviando…" : g_teclado.texto;
        const bool propio = aviso.empty() && enviando.empty();
        if (propio && texto.empty())
            r->drawString(g_teclado.rapidas ? "Elige una respuesta" : "Escribe un mensaje", false, Margen + 10, 395, 20, gris);
        else
        {
            if (propio)
                texto += "|";
            bool corto = false;
            while (r->getTextDimensions((corto ? "…" : "") + texto, false, 20).first > Ancho - 2 * Margen - 20 && texto.size() > 1)
            {
                size_t k = 1;
                while (k < texto.size() && ((unsigned char)texto[k] & 0xC0) == 0x80)
                    ++k;
                texto.erase(0, k), corto = true;
            }
            r->drawString((corto ? "…" : "") + texto, false, Margen + 10, 395, 20, propio ? blanco : ambar);
        }

        const Teclado &t = g_teclado;
        if (t.rapidas)
        {
            const auto &todas = Teclado::Rapidas();
            for (int i = 0; i < (int)todas.size(); ++i)
            {
                const bool si = i == t.fila;
                r->drawRect(Margen, RapidaY + i * RapidaH, Ancho - 2 * Margen, RapidaH - 3, si ? lima : tecla);
                r->drawString(todas[i], false, Margen + 10, RapidaY + i * RapidaH + 19, 18, si ? negro : blanco);
            }
        }
        else
            for (int f = 0; f < Teclado::Filas; ++f)
                for (int c = 0; c < Teclado::Columnas; c += f == Teclado::Filas - 1 ? 2 : 1)
                {
                    static const char *const especiales[] = {"ABC", "#á", "Espacio", "Borrar", "Enviar"};
                    const bool ultima = f == Teclado::Filas - 1, si = f == t.fila && c == t.columna;
                    const int x = TecladoX + c * CeldaW, yy = TecladoY + f * CeldaH, ancho = (ultima ? 2 : 1) * CeldaW - 3;
                    const std::string letra = ultima ? especiales[c / 2] : t.Tecla(f, c);
                    const int font = ultima ? 16 : 22;
                    r->drawRect(x, yy, ancho, CeldaH - 3, si ? lima : tecla);
                    r->drawString(letra, false, x + (ancho - r->getTextDimensions(letra, false, font).first) / 2, yy + 28, font,
                                  si ? negro : ultima && ((c == 0 && t.mayusculas && !t.simbolos) || (c == 2 && t.simbolos)) ? lima : blanco);
                }
        r->drawString(t.rapidas ? "A enviar · L escribir · B volver al juego" : "A letra · B borrar · Y espacio · + enviar", false, Margen, 678, 16, gris);
        r->drawString(t.rapidas ? "" : "X mayúscula · L respuestas · − volver", false, Margen, 700, 16, gris);
    }
    void layout(u16, u16, u16, u16) override
    {
        this->setBoundaries(0, 0, tsl::cfg::FramebufferWidth, tsl::cfg::FramebufferHeight);
    }
    tsl::elm::Element *requestFocus(tsl::elm::Element *, tsl::FocusDirection) override
    {
        return nullptr;
    }

private:
    struct Fila
    {
        std::string texto;
        int tipo; // 0 words, 1 our name, 2 a guest's
    };
    std::vector<Fila> m_filas;
    int m_version = -1;
};

class Gui : public tsl::Gui
{
public:
    Gui()
    {
        disableJumpTo = true;
        deactivateOriginalFooter = true;
        m_uso = Ahora();
        g_corre = true;
        m_hay = R_SUCCEEDED(threadCreate(&m_hilo, Hilo, nullptr, nullptr, 0x4000, 0x2C, -2)) && R_SUCCEEDED(threadStart(&m_hilo));
    }
    ~Gui() override
    {
        g_corre = false;
        if (m_hay)
            threadWaitForExit(&m_hilo), threadClose(&m_hilo);
    }
    tsl::elm::Element *createUI() override
    {
        return new Dibujo();
    }
    void update() override
    {
        if (Ahora() - m_uso > 90 * Segundo) // never keep the game without its controls
            Vuelve();
    }
    bool handleInput(u64 abajo, u64 sostiene, const HidTouchState &dedo, HidAnalogStickState, HidAnalogStickState) override
    {
        Teclado &t = g_teclado;
        const u64 ahora = Ahora();
        if (abajo || sostiene || dedo.x || dedo.y)
            m_uso = ahora;
        Toca(dedo);

        int dx = 0, dy = 0;
        const u64 rumbo = (abajo | sostiene) & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN);
        if (!rumbo)
            m_repite = 0;
        else if (rumbo != m_rumbo || !m_repite || ahora >= m_repite)
        {
            m_repite = ahora + (rumbo != m_rumbo || !m_repite ? 350 : 90) * 1'000'000ULL;
            dx = (rumbo & KEY_RIGHT ? 1 : 0) - (rumbo & KEY_LEFT ? 1 : 0);
            dy = (rumbo & KEY_DOWN ? 1 : 0) - (rumbo & KEY_UP ? 1 : 0);
        }
        m_rumbo = rumbo;
        if (dx || dy)
            t.Mueve(dx, dy);
        else if (abajo & KEY_A)
        {
            if (t.Pulsa())
                Envia();
        }
        else if (abajo & KEY_MINUS)
            Vuelve();
        else if (abajo & KEY_B)
        {
            if (t.rapidas || t.texto.empty())
                Vuelve();
            else
                t.Quita();
        }
        else if (abajo & (KEY_L | KEY_R))
            t.Cambia();
        else if (!t.rapidas && (abajo & KEY_Y))
            t.Escribe(" ");
        else if (!t.rapidas && (abajo & KEY_X))
            t.mayusculas = !t.mayusculas, t.simbolos = false;
        else if (!t.rapidas && (abajo & KEY_PLUS) && t.Listo())
            Envia();
        return abajo != 0;
    }

private:
    void Vuelve()
    {
        if (m_sale)
            return;
        m_sale = true;
        u32 visto;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            visto = g_visto;
        }
        Relanza("-visto " + std::to_string(visto));
    }
    void Envia()
    {
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (!g_porEnviar.empty())
                return; // one at a time
            g_porEnviar = g_teclado.texto;
        }
        g_teclado.Limpia();
        g_prisa = true;
    }
    void Toca(const HidTouchState &dedo)
    {
        const bool hay = dedo.x || dedo.y;
        const bool nuevo = hay && !m_dedo;
        m_dedo = hay;
        if (!nuevo)
            return;
        Teclado &t = g_teclado;
        const int x = (int)dedo.x - (int)ult::layerEdge, y = (int)dedo.y;
        if (x < 0 || x >= Ancho)
            Vuelve(); // the game
        else if (y >= 368 && y < 408)
            t.Cambia();
        else if (t.rapidas)
        {
            const int i = (y - RapidaY) / RapidaH;
            if (y < RapidaY || i >= (int)Teclado::Rapidas().size())
                return;
            t.fila = i;
            if (t.Pulsa())
                Envia();
        }
        else
        {
            const int c = (x - TecladoX) / CeldaW, f = (y - TecladoY) / CeldaH;
            if (x < TecladoX || y < TecladoY || c >= Teclado::Columnas || f >= Teclado::Filas)
                return;
            t.fila = f, t.columna = f == Teclado::Filas - 1 ? c / 2 * 2 : c;
            if (t.Pulsa())
                Envia();
        }
    }
    Thread m_hilo = {};
    bool m_hay = false, m_dedo = true, m_sale = false; // the finger that opened it does not count
    u64 m_uso = 0, m_rumbo = 0, m_repite = 0;
};

class Overlay : public tsl::Overlay
{
public:
    std::unique_ptr<tsl::Gui> loadInitialGui() override
    {
        return initially<Gui>();
    }
};
} // namespace Panel

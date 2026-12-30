// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

// The keyboard of the chat, without drawing it: an overlay cannot open the console's own. Tested on a PC (pruebas/teclado.cpp).
class Teclado
{
public:
    static constexpr int Columnas = 10, Filas = 5; // the last row has five wide keys
    static constexpr size_t Maximo = 120;          // bytes: what fits in a ChatLinea
    enum Especial
    {
        Mayusculas,
        Simbolos,
        Espacio,
        Borra,
        Envia
    };
    static const std::vector<std::string> &Rapidas()
    {
        static const std::vector<std::string> todas = {"¡Va!", "Espérame tantito", "Te toca", "Sígueme", "¡Bien hecho!", "¿Ya estás listo?", "Ahorita regreso", "Ya me voy, ¡gracias!"};
        return todas;
    }

    std::string texto;
    bool rapidas = true; // which half is on: the ready-made answers or the letters
    int fila = 0, columna = 0;
    bool mayusculas = true, simbolos = false;

    std::string Tecla(int f, int c) const
    {
        static const char *const letras[4][Columnas] = {{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
                                                        {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"},
                                                        {"a", "s", "d", "f", "g", "h", "j", "k", "l", "ñ"},
                                                        {"z", "x", "c", "v", "b", "n", "m", ",", ".", "?"}};
        static const char *const signos[4][Columnas] = {{"á", "é", "í", "ó", "ú", "ü", "¿", "¡", "!", "?"},
                                                        {"Á", "É", "Í", "Ó", "Ú", "Ü", ":", ";", "(", ")"},
                                                        {"@", "#", "$", "%", "&", "*", "-", "_", "+", "="},
                                                        {"/", "'", "\"", "<", ">", "[", "]", "{", "}", "~"}};
        if (f < 0 || f >= 4 || c < 0 || c >= Columnas)
            return "";
        std::string t = simbolos ? signos[f][c] : letras[f][c];
        if (!simbolos && mayusculas)
        {
            if (t == "ñ")
                t = "Ñ";
            else if (t[0] >= 'a' && t[0] <= 'z')
                t[0] = (char)(t[0] - 32);
        }
        return t;
    }
    void Cambia()
    {
        rapidas = !rapidas;
        fila = columna = 0;
    }
    void Mueve(int dx, int dy)
    {
        if (rapidas)
        {
            const int n = (int)Rapidas().size();
            fila = (fila + dy + n) % n;
            return;
        }
        fila = (fila + dy + Filas) % Filas;
        if (fila == Filas - 1) // two columns each
            columna = ((columna / 2 + dx + 5) % 5) * 2;
        else
            columna = (columna + dx + Columnas) % Columnas;
    }
    void Escribe(const std::string &t)
    {
        if (texto.size() + t.size() > Maximo)
            return;
        texto += t;
        mayusculas = false;
    }
    void Quita() // one letter, never half of it
    {
        while (!texto.empty() && ((unsigned char)texto.back() & 0xC0) == 0x80)
            texto.pop_back();
        if (!texto.empty())
            texto.pop_back();
        if (texto.empty())
            mayusculas = true;
    }
    // Presses the chosen key. True: `texto` has to be sent.
    bool Pulsa()
    {
        if (rapidas)
        {
            texto = Rapidas()[(size_t)fila];
            return true;
        }
        if (fila < Filas - 1)
        {
            Escribe(Tecla(fila, columna));
            return false;
        }
        switch (columna / 2)
        {
        case Mayusculas:
            mayusculas = !mayusculas, simbolos = false;
            break;
        case Simbolos:
            simbolos = !simbolos;
            break;
        case Espacio:
            Escribe(" ");
            break;
        case Borra:
            Quita();
            break;
        case Envia:
            return Listo();
        }
        return false;
    }
    bool Listo() const
    {
        return texto.find_first_not_of(' ') != std::string::npos;
    }
    void Limpia()
    {
        texto.clear();
        mayusculas = true;
    }
};

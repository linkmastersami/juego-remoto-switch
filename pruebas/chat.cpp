// Lo que el módulo acepta y guarda del chat.
extern "C"
{
#include "../Source/Host/source/modes/ChatCore.h"
}
#include <cstdio>
#include <cstring>
#include <string>
static int fallas = 0;
static void es(bool bien, const char *caso)
{
    std::printf("%s: %s\n", bien ? "bien" : "FALLA", caso);
    fallas += !bien;
}
static std::string limpia(const std::string &s, uint32_t size = CHAT_TEXTO)
{
    char out[CHAT_TEXTO + 8];
    std::memset(out, 'X', sizeof(out));
    const uint32_t n = ChatLimpia(out, size, (const uint8_t *)s.data(), (uint32_t)s.size());
    es(n < size && std::strlen(out) == n && out[size] == 'X', "cabe y termina en cero");
    return out;
}
int main()
{
    es(limpia("Hola, ¿qué tal? 😀") == "Hola, ¿qué tal? 😀", "acentos y emojis pasan igual");
    es(limpia("  \n hola \t\x1f mundo  \r") == "hola    mundo", "los controles se vuelven espacios");
    es(limpia("a\x1f" "b") == "a b", "el separador no se puede falsificar");
    es(limpia("a\xff\xc3(b\xe2\x82") == "a(b", "bytes invalidos fuera");
    es(limpia("a\xe2\x80\xae" "b") == "a b", "sin letras al reves");
    es(limpia(" \n ").empty(), "solo espacios es nada");
    std::string larga;
    for (int i = 0; i < 100; i++) larga += "ñ";
    es(limpia(larga).size() == 122, "corta sin partir letras");
    es(limpia("ññññ", 4) == "ñ", "respeta tamanos chicos");

    ChatLibro l{};
    ChatLinea x;
    es(!ChatSigue(&l, 0, &x) && x.id == 0 && x.ultimo == 0, "vacio");
    es(!ChatAnota(&l, 0, "Ana", (const uint8_t *)"  ", 2) && l.ultimo == 0, "un mensaje vacio no se anota");
    for (int i = 1; i <= 20; i++)
    {
        const std::string t = "m" + std::to_string(i);
        ChatAnota(&l, i % 3, "Ana", (const uint8_t *)t.data(), (uint32_t)t.size());
    }
    uint32_t visto = 0, cuenta = 0, primero = 0;
    bool orden = true;
    while (ChatSigue(&l, visto, &x))
    {
        orden = orden && x.id > visto && std::string(x.texto) == "m" + std::to_string(x.id) && x.ultimo == 20;
        if (!primero) primero = x.id;
        visto = x.id, cuenta++;
    }
    es(orden && cuenta == 16 && primero == 5 && visto == 20, "guarda los ultimos 16 en orden");
    es(ChatSigue(&l, 500, &x) && x.id == 5, "si la consola reinicio empieza de nuevo");
    ChatOlvida(&l);
    es(!ChatSigue(&l, 0, &x) && x.ultimo == 20, "olvidar no repite numeros");
    ChatAnota(&l, CHAT_CONSOLA, "", (const uint8_t *)"va", 2);
    es(ChatSigue(&l, 20, &x) && x.id == 21 && x.de == CHAT_CONSOLA, "sigue contando");
    es(sizeof(ChatLinea) == 172, "la respuesta cabe");
    const std::string peor(35, 'n'), texto(123, 't');
    es(std::snprintf(nullptr, 0, "m,%u,%s\x1f%s", 4294967295u, peor.c_str(), texto.c_str()) <= 176, "el mensaje mas largo cabe en un aviso");
    std::puts(fallas ? "chat: MAL" : "chat: todo bien");
    return fallas;
}

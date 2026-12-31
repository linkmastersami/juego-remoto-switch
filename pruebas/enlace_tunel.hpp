// Stands for Network/Directo.hpp: the guest's end of the same packets, without the search nor the real cipher.
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
namespace Network::Directo
{
using Registro = std::function<void(const std::string &)>;
class Tunel
{
  public:
    explicit Tunel(int s, int puerto) : s(s), puerto(puerto) {}
    ~Tunel();
    using Datagrama = std::function<void(const uint8_t *, size_t)>;
    const std::string &Camino() const { return nombre; }
    bool Bombea(int ms, const Datagrama &llega);
    void MandaEco(const uint8_t *p, size_t n);
    void Manda(uint8_t tipo, const uint8_t *p, size_t n);
    Datagrama alVolver;
    int s, puerto, vueltas = 0;
    uint64_t cuenta = 0;
    bool cerrado = false;
    int64_t latido = 0;
    std::string nombre = "publica";
};
class Invitado
{
  public:
    Invitado(const std::string &, const std::string &, Registro, bool mide = false) : mide(mide) {}
    enum class Respuesta { Nada, Si, Lleno };
    Respuesta Espera(int, const std::atomic<bool> &) { return Respuesta::Si; }
    std::shared_ptr<Tunel> Conecta(const std::atomic<bool> &);
    bool SabeMedir();
    bool mide;
};
} // namespace Network::Directo

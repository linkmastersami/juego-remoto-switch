// Modified by OH! QUÉ BACÁN (https://github.com/ohquebacan) in December 2026 for OQB Remote Play; see CAMBIOS-OQB.md.
// Modified by Link Master Games (https://github.com/linkmastersami) on 29 December 2026; see CAMBIOS-LMG.md.
#include "UpdateCheck.hpp"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <sys/stat.h>
#include <thread>

#include "DirectoRed.hpp"
#include "DnsClient.hpp"
#include "Manifiesto.hpp"
#include <arpa/inet.h>
#include <curl/curl.h>
#include <switch.h>

namespace Network::UpdateCheck
{
namespace
{
std::atomic<State> g_state{State::NotChecked};
std::atomic<bool> g_stop{false}, g_restart{false};
std::atomic<int> g_percent{0};
std::mutex g_mutex;
std::string g_latest, g_app, g_staged; // g_staged: the new app, downloaded and checked
std::thread g_thread;

constexpr const char *UpdateHost = "raw.githubusercontent.com";
constexpr const char *UpdateBase = "/linkmastersami/juego-remoto-switch/publicado/";
// The list of public networks, next to the page (HostProtocol/network_list.h).
constexpr const char *ListHost = "ohquebacan.github.io";
constexpr const char *ListPath = "/NX-Remote-Play/redes.txt";
constexpr const char *Folder = "sdmc:/config/juego-remoto";
constexpr size_t MaxBody = 512 * 1024;

size_t Collect(char *data, size_t size, size_t count, void *user)
{
    auto *body = static_cast<std::string *>(user);
    const size_t bytes = size * count;
    if (body->size() + bytes > MaxBody)
        return 0;
    body->append(data, bytes);
    return bytes;
}

struct Download
{
    FILE *file;
    uint64_t got, total;
};
size_t Save(char *data, size_t size, size_t count, void *user)
{
    auto *down = static_cast<Download *>(user);
    const size_t bytes = size * count;
    if (down->got + bytes > down->total || std::fwrite(data, 1, bytes, down->file) != bytes)
        return 0;
    down->got += bytes;
    g_percent = (int)(down->got * 100 / down->total);
    return bytes;
}

int Abort(void *, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    return g_stop ? 1 : 0;
}

// The NRO resolves names with its own DNS client; curl is handed the address so it never calls the system resolver.
// seconds 0: no limit for the whole transfer, but it stops when almost nothing arrives for 20 seconds.
bool Fetch(const char *host, const std::string &path, curl_write_callback write, void *user, long seconds)
{
    uint32_t ip = 0;
    if (!Network::Dns::ResolveBlocking(host, ip, 3000))
        return false;
    char address[INET_ADDRSTRLEN] = {};
    in_addr in{};
    in.s_addr = ip;
    inet_ntop(AF_INET, &in, address, sizeof(address));
    const std::string resolve = std::string(host) + ":443:" + address, url = std::string("https://") + host + path;

    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        return false;
    bool ok = false;
    if (CURL *curl = curl_easy_init())
    {
        curl_slist *resolveList = curl_slist_append(nullptr, resolve.c_str());
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_RESOLVE, resolveList);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "Juego-Remoto-LMG/" LMG_NOMBRE);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, seconds);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1024L);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 20L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
        curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, Abort);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, user);
        long status = 0;
        if (curl_easy_perform(curl) == CURLE_OK && curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status) == CURLE_OK)
            ok = status == 200;
        curl_slist_free_all(resolveList);
        curl_easy_cleanup(curl);
    }
    curl_global_cleanup();
    return ok;
}

// Whether the file on the SD card is exactly the one of the list.
bool Matches(const std::string &path, const Manifiesto::Archivo &want)
{
    struct stat info;
    if (stat(path.c_str(), &info) != 0 || (uint64_t)info.st_size != want.bytes)
        return false;
    FILE *file = std::fopen(path.c_str(), "rb");
    if (!file)
        return false;
    static u8 buffer[0x8000]; // one check at a time: Start() never runs two threads
    Sha256Context context;
    sha256ContextCreate(&context);
    size_t n;
    while (!g_stop && (n = std::fread(buffer, 1, sizeof(buffer), file)) > 0)
        sha256ContextUpdate(&context, buffer, n);
    const bool ok = !g_stop && !std::ferror(file);
    std::fclose(file);
    u8 hash[SHA256_HASH_SIZE];
    sha256ContextGetHash(&context, hash);
    char text[2 * SHA256_HASH_SIZE + 1];
    for (int i = 0; i < SHA256_HASH_SIZE; ++i)
        std::snprintf(text + 2 * i, 3, "%02x", hash[i]);
    return ok && want.sha == text;
}

bool Get(const Manifiesto::Archivo &want, const std::string &temporary)
{
    if (Matches(temporary, want)) // left from a time the app could not finish
        return true;
    std::remove(temporary.c_str());
    FILE *file = std::fopen(temporary.c_str(), "wb");
    if (!file)
        return false;
    Download down{file, 0, want.bytes};
    g_percent = 0;
    bool ok = Fetch(UpdateHost, UpdateBase + want.remoto, Save, &down, 0L);
    ok = std::fclose(file) == 0 && ok && down.got == want.bytes && Matches(temporary, want);
    if (!ok)
        std::remove(temporary.c_str());
    return ok;
}

void Folders(const std::string &path)
{
    for (size_t at = path.find('/', 6); at != std::string::npos; at = path.find('/', at + 1))
        mkdir(path.substr(0, at).c_str(), 0777);
}

State Update()
{
    std::string text;
    Manifiesto::Lista list;
    if (!Fetch(UpdateHost, std::string(UpdateBase) + "version.txt", Collect, &text, 12L) || !Manifiesto::Leer(text, list))
        return State::Failed;
    if (list.numero < LMG_NUMERO) // a list older than this app
        return State::UpToDate;
    const std::string app = AppPath();
    mkdir("sdmc:/config", 0777);
    mkdir(Folder, 0777);
    // The other files first. With the same version this also puts back one that is missing or damaged.
    const Manifiesto::Archivo *self = nullptr;
    for (const auto &file : list.archivos)
    {
        if (file.destino.empty())
        {
            self = &file;
            continue;
        }
        const std::string target = "sdmc:/" + file.destino, temporary = std::string(Folder) + "/archivo.nuevo";
        if (Matches(target, file))
            continue;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_latest = list.nombre;
        }
        g_state = State::Downloading;
        Folders(target);
        if (g_stop || !Get(file, temporary) || !Manifiesto::Colocar(temporary, target))
            return State::Failed; // the app is not renewed either: the pieces go together
        if (file.reiniciar)
            g_restart = true;
    }
    if (list.numero == LMG_NUMERO || !self)
        return State::UpToDate;
    if (app.empty())
        return State::Failed;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_latest = list.nombre;
    }
    g_state = State::Downloading;
    const std::string staged = std::string(Folder) + "/app.nuevo";
    if (g_stop || !Get(*self, staged))
        return State::Failed;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_staged = staged;
    return State::Ready;
}

void Run()
{
    g_state = Update();
    std::string list;
    if (!g_stop && Fetch(ListHost, ListPath, Collect, &list, 12L))
        Network::Directo::GuardaLista(list);
}
} // namespace

std::string FullVersion()
{
    return LMG_NOMBRE;
}

void SetApp(const char *path)
{
    std::string app = path ? path : "";
    if (!app.empty() && app[0] == '/')
        app = "sdmc:" + app;
    if (app.rfind("sdmc:/", 0) != 0 || app.size() < 11 || app.compare(app.size() - 4, 4, ".nro") != 0 || app.find('"') != std::string::npos ||
        !Manifiesto::Existe(app))
        app.clear();
    std::lock_guard<std::mutex> lock(g_mutex);
    g_app = app;
}

std::string AppPath()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_app;
}

void Start()
{
    const State now = g_state;
    if (now == State::Checking || now == State::Downloading || now == State::Ready)
        return;
    if (g_thread.joinable())
        g_thread.join();
    g_state = State::Checking;
    g_thread = std::thread(Run);
}

void Join()
{
    g_stop = true;
    if (g_thread.joinable())
        g_thread.join();
}

bool Aplicar()
{
    if (g_staged.empty() || g_app.empty())
        return false;
    const bool ok = Manifiesto::Colocar(g_staged, g_app);
    g_staged.clear();
    return ok;
}

State Current()
{
    return g_state;
}

std::string Latest()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_latest;
}

int Percent()
{
    return g_percent;
}

void ModuleIsOld()
{
    g_restart = true;
}
bool NeedsConsoleRestart()
{
    return g_restart;
}
} // namespace Network::UpdateCheck

#pragma once
// Build 67: teleporte no espirito do PC (Mago dos Bosses nas 5
// cidades seguras, common/boss_rush_ui.h): 5 cidades gratis + 10
// chefes com o custo exato do PC, so de cidade segura, confirmacao
// em 2 toques na tela TELEPORTE. Nucleo puro do Codex (Maestro);
// execucao/cobranca no runtime pelo Map_loadData original.
#include "destinia_pixel_font.h"
#include <climits>
#include <cstdio>
#include <string>

namespace destinia_teleport {
enum class Kind { city, boss };
struct Destination {
    const char *name;
    int area, map, entry, cost;
    Kind kind;
};
inline constexpr Destination destinations[] = {
    {"ACAMPAMENTO DA RESISTENCIA",0,61,1,0,Kind::city},
    {"BERGHEIM",0,62,1,0,Kind::city},
    {"ACAMPAMENTO DOS REFUGIADOS",0,63,1,0,Kind::city},
    {"FERMION",0,64,1,0,Kind::city},
    {"LAGRANT",0,65,1,0,Kind::city},
    {"GUARDIAO DA MASMORRA",1,5,1,500,Kind::boss},
    {"DEFCAN",1,16,1,1000,Kind::boss},
    {"SALAS",2,10,1,2500,Kind::boss},
    {"DEFCAN DESPERTO",1,21,1,5000,Kind::boss},
    {"SILETH",1,31,1,7500,Kind::boss},
    {"BERSERK TAMUR",1,41,1,10000,Kind::boss},
    {"IMPERADOR KAISER",2,28,1,15000,Kind::boss},
    {"BARAMOS",2,16,1,25000,Kind::boss},
    {"DIABLO",1,51,1,35000,Kind::boss},
    {"GUARDIAO DE LAVA",2,48,1,50000,Kind::boss}
};
inline constexpr int count = sizeof(destinations)/sizeof(destinations[0]);
constexpr const Destination *destinationAt(int i) {
    return i >= 0 && i < count ? &destinations[i] : nullptr;
}
constexpr bool isSafeCity(int area, int map) {
    return area == 0 && map >= 61 && map <= 65;
}
struct State {
    int area = -1, map = -1;
    int64_t gold = 0;
    bool available = false;
};
enum class Reason { ok, outsideCity, alreadyHere, insufficientGold, invalidIndex, unavailable };
constexpr Reason canTeleport(State s, int i) {
    auto d = destinationAt(i);
    if (!d) return Reason::invalidIndex;
    if (!s.available || s.gold < 0) return Reason::unavailable;
    if (!isSafeCity(s.area,s.map)) return Reason::outsideCity;
    if (s.area == d->area && s.map == d->map) return Reason::alreadyHere;
    return s.gold < d->cost ? Reason::insufficientGold : Reason::ok;
}
inline const char *reasonText(Reason r) {
    switch (r) {
        case Reason::ok: return "";
        case Reason::outsideCity: return "SO EM CIDADE SEGURA";
        case Reason::alreadyHere: return "VOCE JA ESTA AQUI";
        case Reason::insufficientGold: return "OURO INSUFICIENTE";
        case Reason::invalidIndex: return "DESTINO INVALIDO";
        case Reason::unavailable: return "TELEPORTE INDISPONIVEL";
    }
    return "TELEPORTE INDISPONIVEL";
}
inline std::string formatCost(const Destination &d) {
    return d.cost ? std::to_string(d.cost) + " G" : "GRATIS";
}
struct Notice {
    int index = -1;
    bool success = false;
    int frames = 0;
    std::string text; // vazio = "TELEPORTE: <nome>"/"FALHA: <nome>"
    void start(int i, bool arrived) {
        index = i;
        success = arrived;
        text.clear();
        frames = destinationAt(i) ? 90 : 0;
    }
    void startText(const char *message, bool arrived) {
        index = -1;
        success = arrived;
        text = message ? message : "";
        frames = text.empty() ? 0 : 90;
    }
    void tick() { if (frames > 0) --frames; }
};
// Frame RGB565 compacto. O runtime pinta e depois avanca um quadro.
inline bool paintNotice(uint8_t *pixels, size_t bytes, int width, int height,
                        const Notice &n) {
    auto d = destinationAt(n.index);
    if (!pixels || (!d && n.text.empty()) || n.frames <= 0 ||
        width <= 0 || height < 18 ||
        width > INT_MAX / 2 / height ||
        bytes < static_cast<size_t>(width)*height*2) return false;
    char message[64];
    if (!n.text.empty())
        std::snprintf(message,sizeof(message),"%s",n.text.c_str());
    else
        std::snprintf(message,sizeof(message),"%s%s",
                      n.success ? "TELEPORTE: " : "FALHA: ",d->name);
    const int w = destinia_pixel::textWidth(message) + 9;
    if (width < w + 4) return false;
    const int x = (width-w)/2, y = height-18;
    destinia_pixel::paintBox565(pixels,width,height,x,y,w,15,0xe567);
    destinia_pixel::paintText565(pixels,width,height,x+4,y+3,message,
                                 n.success ? 0xffff : 0xf986);
    return true;
}
} // namespace destinia_teleport

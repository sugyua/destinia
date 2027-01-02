#pragma once
// Modelo das configuracoes nativas (Fase 5). C++ puro, testavel sem UIKit.
//
// Os volumes de musica e efeitos seguem a mesma escala do jogo (0-5).
// Build 73: o gerenciador de som (DestiniaSound) le/grava as mesmas
// chaves do NSUserDefaults abaixo e os controles da tela de ajustes
// estao LIGADOS como reserva; o menu do proprio jogo manda de verdade
// (setSoundVolume(canal, nivel, maximo)) e tambem grava aqui, entao os
// sliders mostram o nivel atual.
//
// Nenhum numero do jogo muda aqui: volume nao e dano, drop, XP ou missao.
namespace destinia {

// Chaves no NSUserDefaults (a tela usa NSString com o mesmo texto).
// Mantidas aqui para a Fase 2 ler exatamente as mesmas chaves.
inline constexpr const char *kMusicVolumeKey = "destinia.settings.musicVolume";
inline constexpr const char *kEffectsVolumeKey = "destinia.settings.effectsVolume";
inline constexpr const char *kNativeScreensKey = "destinia.screens.native";

struct DestiniaSettings {
    static constexpr int kMinVolume = 0;
    static constexpr int kMaxVolume = 5;
    // Padrao confortavel (build 73): 3 de 5, nao o maximo (o Marcio
    // achou o som muito alto). O nivel salvo do jogo, quando ele manda
    // na abertura/menu, continua soberano.
    static constexpr int kDefaultMusicVolume = 3;
    static constexpr int kDefaultEffectsVolume = 3;

    static int clampVolume(int value) {
        if (value < kMinVolume) return kMinVolume;
        if (value > kMaxVolume) return kMaxVolume;
        return value;
    }

    int musicVolume = kDefaultMusicVolume;
    int effectsVolume = kDefaultEffectsVolume;
    // Som nativo integrado desde a Fase 2; controles ligados (build 73).
    bool soundAvailable = true;
};

} // namespace destinia

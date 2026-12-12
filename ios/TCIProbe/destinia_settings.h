#pragma once
// Modelo das configuracoes nativas (Fase 5). C++ puro, testavel sem UIKit.
//
// Os volumes de musica e efeitos seguem a mesma escala do jogo (0-5, igual
// ao `setSoundVolume` do host Windows). Eles SO passam a ter efeito quando
// o gerenciador de som da Fase 2 (DestiniaSound) for integrado; neste ramo
// ele nao existe, por isso a tela de ajustes mostra os controles
// DESLIGADOS e `soundAvailable` e false. Quando a Fase 2 chegar, o
// gerenciador le as mesmas chaves do NSUserDefaults abaixo na inicializacao.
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
    // Padrao: som cheio. Quando a Fase 2 ligar o som, ele toca no volume
    // maximo ate o Marcio baixar na tela de ajustes.
    static constexpr int kDefaultMusicVolume = 5;
    static constexpr int kDefaultEffectsVolume = 5;

    static int clampVolume(int value) {
        if (value < kMinVolume) return kMinVolume;
        if (value > kMaxVolume) return kMaxVolume;
        return value;
    }

    int musicVolume = kDefaultMusicVolume;
    int effectsVolume = kDefaultEffectsVolume;
    // False ate a integracao da Fase 2: os controles ficam desligados.
    bool soundAvailable = false;
};

} // namespace destinia

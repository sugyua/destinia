#pragma once
// Som nativo iOS - Fase 2 do roteiro 100% nativo.
//
// O jogo ARM32 pede som pelo JNI (CallStaticVoidMethod): playSound(id) e
// setSoundVolume(ch, level). No iOS essas chamadas eram ignoradas
// (arm_import_runtime.cpp, indice 141). Agora elas chegam aqui.
//
// Mapa id -> arquivo: igual ao host Windows (host/main.cpp, soundFile),
// com uma diferenca: os efeitos sao .m4a (AAC), nao .ogg.
// Motivo (build 43): o AVAudioPlayer nao decodifica OGG Vorbis, e os
// 27 efeitos eram .ogg — por isso estavam mudos desde o build 37.
// O workflow converte os eff*.ogg para .m4a (AAC 96k) em build, num
// diretorio de staging, sem apagar os .ogg originais do repo.
//   id < 100  -> effXX.m4a (efeito)
//   id >= 100 -> bgXXX.mp3 (musica, em loop)
// Arquivos reais em game/res/raw/: eff00..eff25 e eff50 (27 efeitos .ogg)
// e bg100..bg107 (8 musicas .mp3), 3,4 MB no total. No IPA entram os
// .m4a convertidos (282 KB) e os bg*.mp3 intactos.
//
// Regras:
// - Nada de carregar/decodificar na thread do quadro: playSound() so
//   enfileira o pedido; o carregamento e preguicoso (lazy) e com cache,
//   numa fila propria de audio. O ritmo de 16 FPS nao muda.
// - Volumes separados de musica e efeitos (nivel nativo 0..5, igual ao
//   host Windows: canal 1 = musica, resto = efeitos).
// - Categoria de audio "Ambient": respeita o modo silencioso do iPhone
//   e mistura com o audio de outros apps.
// - Pausa quando o app vai para o fundo; retoma a musica ao voltar.
// - Sem a pasta de sons no IPA o gerenciador fica mudo sem erro e sem
//   travar o jogo. A pasta entra no IPA pelo workflow (staging com os
//   efeitos convertidos para .m4a + cp -R do staging para $APP/res/raw).
// - Chave de reserva: setEnabled(false) (ou compilar com
//   -DDESTINIA_NATIVE_SOUND=0) volta ao comportamento antigo.
#include <cstdio>
#include <string>

namespace destinia {
// Efeito (id < 100) ou musica (id >= 100). Igual ao host Windows.
inline bool destiniaSoundIsMusic(int id) { return id>=100; }

// Nome do arquivo de um id, sem a pasta. Ex.: 1 -> "eff01.m4a",
// 50 -> "eff50.m4a", 100 -> "bg100.mp3".
inline std::string destiniaSoundFileName(int id) {
    char name[32];
    if (id<100) std::snprintf(name,sizeof name,"eff%02d.m4a",id);
    else std::snprintf(name,sizeof name,"bg%03d.mp3",id);
    return std::string(name);
}

// Nivel nativo 0..5 -> volume 0.0..1.0 (fora da faixa, prende nos limites).
inline float destiniaSoundLevelToVolume(int level) {
    if (level<0) level=0;
    if (level>5) level=5;
    return static_cast<float>(level)/5.0f;
}

class SoundManager {
public:
    static SoundManager &shared();

    // Pasta com os sons (ex.: <App>.app/res/raw). Pode ser chamada
    // varias vezes. Sem ela, o som fica mudo e playSound() so ignora.
    void setSoundsRoot(const std::string &root);

    // Chave de reserva: false volta ao comportamento antigo (som ignorado).
    void setEnabled(bool enabled);
    bool enabled() const;

    // Chamado a partir do dispatch JNI, dentro do quadro ARM32: so
    // enfileira o pedido, nunca carrega/decodifica aqui.
    void playSound(int id);

    // ch==1 musica, resto efeitos; level 0..5 (igual ao host Windows).
    void setVolume(int channel,int level);

    // Pausa tudo / retoma a musica (app em background / primeiro plano).
    void pauseAll();
    void resumeAll();
    void setBackgrounded(bool backgrounded);

    int currentMusicId() const;
private:
    SoundManager() = default;
    SoundManager(const SoundManager &) = delete;
    SoundManager &operator=(const SoundManager &) = delete;
};
} // namespace destinia

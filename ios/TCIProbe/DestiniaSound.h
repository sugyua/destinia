#pragma once
// Som nativo iOS - Fase 2 do roteiro 100% nativo.
//
// O jogo ARM32 pede som pelo JNI (CallStaticVoidMethod): playSound(id) e
// setSoundVolume(ch, level, maxLevel). No iOS essas chamadas eram ignoradas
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
// - Volumes separados de musica e efeitos (canal 1 = musica, resto =
//   efeitos). Build 73: o nivel e o argumento do MEIO e o terceiro e o
//   maximo (constante 5 no Sound_setVolume da .so, 0xe528: str r6,[sp] e
//   movs r5,#5 / str r5,[sp,#4]). Ate a build 72 o dispatch lia o
//   terceiro argumento, sempre 5, entao o volume ficava sempre no
//   maximo e o menu do jogo nao mudava nada (bug relatado pelo Marcio).
// - Padrao confortavel 3/5 (nao maximo) ate o jogo mandar o nivel dele
//   (ele manda na abertura, MMain_create, e ao mexer no menu); o nivel
//   aplicado persiste nas mesmas chaves dos ajustes do host.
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

// Nivel padrao confortavel (build 73): 3 de 5, nao o maximo. Vale ate
// o jogo mandar o nivel salvo dele ou o Marcio mexer nos ajustes.
inline constexpr int kDefaultSoundLevel = 3;
inline constexpr int kMaxSoundLevel = 5;

// Nivel do jogo -> volume 0.0..1.0, normalizado pelo maximo que o
// proprio jogo manda (terceiro argumento, 5). Maximo invalido (<=0)
// cai p/ 5; nivel fora da faixa prende nos limites.
inline float destiniaSoundLevelToVolume(int level,int maxLevel) {
    if (maxLevel<=0) maxLevel=kMaxSoundLevel;
    if (level<0) level=0;
    if (level>maxLevel) level=maxLevel;
    return static_cast<float>(level)/static_cast<float>(maxLevel);
}
inline float destiniaSoundLevelToVolume(int level) {
    return destiniaSoundLevelToVolume(level,kMaxSoundLevel);
}
// Nivel normalizado p/ a escala 0..5 dos ajustes/persistencia.
inline int destiniaSoundLevelToScale5(int level,int maxLevel) {
    if (maxLevel<=0) maxLevel=kMaxSoundLevel;
    if (level<0) level=0;
    if (level>maxLevel) level=maxLevel;
    return (level*kMaxSoundLevel+maxLevel/2)/maxLevel;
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

    // ch==1 musica, resto efeitos; level na escala 0..maxLevel que o
    // jogo manda (maxLevel=5). Aplica na hora nos players e persiste
    // (escala 0..5) nas chaves dos ajustes do host.
    void setVolume(int channel,int level,int maxLevel=kMaxSoundLevel);

    // Niveis atuais na escala 0..5 (padrao 3/3, persistidos).
    int musicLevel() const;
    int effectsLevel() const;

    // Ultima chamada de volume vinda do jogo, p/ o log da ponte
    // (build 73: evidencia dos argumentos reais). sequence sobe a
    // cada chamada; quem le compara com a ultima vista.
    struct GameVolumeCall {
        unsigned sequence=0;
        int channel=0;
        int level=0;
        int maxLevel=0;
    };
    GameVolumeCall lastGameVolumeCall() const;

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

// Teste do mapa de som (Fase 2). So usa a parte C++ pura de
// DestiniaSound.h (nomes de arquivo, classificacao e volumes); o
// AVAudioPlayer so existe no iPhone e nao e testado aqui.
// Roda no Mac/PC com:
// clang++ -std=c++17 -O2 -Wall -Wextra -Werror ios/TCIProbe/destinia_sound_test.cpp -o /tmp/destinia-sound-test && /tmp/destinia-sound-test
#include "DestiniaSound.h"
#include <cassert>
#include <cmath>

int main() {
    using namespace destinia;
    // Mapa id -> arquivo, igual ao host Windows (host/main.cpp, soundFile).
    assert(destiniaSoundFileName(0)=="eff00.m4a");
    assert(destiniaSoundFileName(1)=="eff01.m4a");
    assert(destiniaSoundFileName(9)=="eff09.m4a");
    assert(destiniaSoundFileName(25)=="eff25.m4a");
    assert(destiniaSoundFileName(50)=="eff50.m4a");
    assert(destiniaSoundFileName(99)=="eff99.m4a");
    assert(destiniaSoundFileName(100)=="bg100.mp3");
    assert(destiniaSoundFileName(107)=="bg107.mp3");
    // Efeito (< 100) ou musica (>= 100).
    assert(!destiniaSoundIsMusic(0));
    assert(!destiniaSoundIsMusic(50));
    assert(!destiniaSoundIsMusic(99));
    assert(destiniaSoundIsMusic(100));
    assert(destiniaSoundIsMusic(107));
    // Nivel nativo 0..5 -> volume 0.0..1.0, com limites.
    assert(destiniaSoundLevelToVolume(0)==0.0f);
    assert(destiniaSoundLevelToVolume(5)==1.0f);
    assert(std::fabs(destiniaSoundLevelToVolume(1)-0.2f)<0.001f);
    assert(std::fabs(destiniaSoundLevelToVolume(3)-0.6f)<0.001f);
    assert(destiniaSoundLevelToVolume(-3)==0.0f);
    assert(destiniaSoundLevelToVolume(99)==1.0f);
    // Build 73: setSoundVolume(canal, nivel, maximo) — o nivel e o
    // argumento do meio e o terceiro e o maximo (constante 5 na .so).
    // Normalizar pelo maximo, nunca ler o maximo como nivel.
    assert(destiniaSoundLevelToVolume(0,5)==0.0f);
    assert(std::fabs(destiniaSoundLevelToVolume(1,5)-0.2f)<0.001f);
    assert(std::fabs(destiniaSoundLevelToVolume(3,5)-0.6f)<0.001f);
    assert(destiniaSoundLevelToVolume(5,5)==1.0f);
    assert(destiniaSoundLevelToVolume(9,5)==1.0f);
    assert(destiniaSoundLevelToVolume(-1,5)==0.0f);
    assert(std::fabs(destiniaSoundLevelToVolume(5,10)-0.5f)<0.001f);
    assert(std::fabs(destiniaSoundLevelToVolume(3,0)-0.6f)<0.001f);
    assert(destiniaSoundLevelToScale5(3,5)==3);
    assert(destiniaSoundLevelToScale5(5,10)==3);
    assert(destiniaSoundLevelToScale5(0,5)==0);
    assert(destiniaSoundLevelToScale5(99,5)==5);
    assert(kDefaultSoundLevel==3);
    return 0;
}

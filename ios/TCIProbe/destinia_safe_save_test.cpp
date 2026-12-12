// Teste do gerenciador de save seguro (Fase 3). Usa so a parte C++
// pura de DestiniaSafeSave.h/.cpp, com diretorios temporarios e COPIAS
// de saves sinteticos — nunca um save verdadeiro.
// O save sintetico imita o formato original no que foi confirmado por
// desmontagem de libdestinia_jni.so: saveN.dat comeca com saveVer = 9
// (16 bits) dentro de um buffer de 4096 bytes. O resto do conteudo e
// arbitrario; o CRC interno do jogo NAO e reproduzido aqui porque o
// algoritmo exato nao foi determinado — o teste nao depende dele.
// Roda no Mac/PC com:
// clang++ -std=c++17 -O2 -Wall -Wextra -Werror
//   ios/TCIProbe/destinia_safe_save_test.cpp
//   ios/TCIProbe/DestiniaSafeSave.cpp
//   -o /tmp/destinia-safe-save-test && /tmp/destinia-safe-save-test
#include "DestiniaSafeSave.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#if defined(__APPLE__) || defined(__linux__)
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using namespace destinia;

namespace {

// Diretorio temporario unico por execucao.
fs::path testDir() {
    static const fs::path dir =
        fs::temp_directory_path() /
        ("destinia-safe-save-test-" +
         std::to_string(
             static_cast<unsigned long long>(::getpid())));
    return dir;
}

void writeFile(const fs::path &path, const std::vector<uint8_t> &data) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    assert(out);
    out.write(reinterpret_cast<const char *>(data.data()),
              static_cast<std::streamsize>(data.size()));
    assert(out);
}

std::vector<uint8_t> readFile(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    assert(in);
    return {std::istreambuf_iterator<char>(in),
            std::istreambuf_iterator<char>()};
}

// Save sintetico no formato do slot: 4096 bytes, saveVer = 9 nos 2
// primeiros bytes, resto com padrao deterministico.
std::vector<uint8_t> syntheticSlotSave(uint8_t seed) {
    std::vector<uint8_t> data(4096, 0);
    data[0] = 9;
    data[1] = 0;
    for (size_t i = 2; i < data.size(); ++i) {
        data[i] = static_cast<uint8_t>((i * 7 + seed) & 0xff);
    }
    return data;
}

void openWriteClose(SafeSaveManager &manager, const fs::path &live,
                    const std::vector<uint8_t> &data) {
    // Imita o que o runtime faz: beginWrite -> fopen -> fwrite ->
    // finishWrite (que fecha o FILE*).
    std::string host;
    const bool managed = manager.beginWrite(live, "wb", host);
    assert(managed);
    assert(host != live.string());
    std::FILE *file = std::fopen(host.c_str(), "wb");
    assert(file);
    assert(std::fwrite(data.data(), 1, data.size(), file) == data.size());
    assert(manager.finishWrite(file, live));
}

} // namespace

int main() {
    const fs::path dir = testDir();
    fs::remove_all(dir);
    fs::create_directories(dir);

    // 1. Nomes gerenciados: so os saves do jogo.
    assert(destiniaIsSaveFileName("msave.dat"));
    assert(destiniaIsSaveFileName("save0.dat"));
    assert(destiniaIsSaveFileName("save12.dat"));
    assert(!destiniaIsSaveFileName("arm32-ci-smoke.bin"));
    assert(!destiniaIsSaveFileName("config.txt"));
    assert(!destiniaIsSaveFileName("save.dat"));
    assert(!destiniaIsSaveFileName("saveX.dat"));
    assert(!destiniaIsSaveFileName("../msave.dat"));

    SafeSaveManager manager;
    manager.configure(dir);
    assert(manager.enabled());
    assert(manager.isManaged("msave.dat"));
    assert(!manager.isManaged("outro.bin"));
    assert(manager.backupCount("msave.dat") == 0);

    // 2. Primeira escrita: nao ha vivo, entao nao ha backup; o vivo
    // aparece com o conteudo exato e o registro de integridade e criado.
    const fs::path live = dir / "save0.dat";
    const auto first = syntheticSlotSave(1);
    openWriteClose(manager, live, first);
    assert(readFile(live) == first);
    assert(manager.backupCount("save0.dat") == 0);
    assert(manager.prepareRead(live)); // leitura valida nao restaura
    assert(manager.restores() == 0);

    // 3. Segunda escrita: o vivo anterior vira backup .1; o vivo novo
    // e o conteudo novo.
    const auto second = syntheticSlotSave(2);
    openWriteClose(manager, live, second);
    assert(readFile(live) == second);
    assert(manager.backupCount("save0.dat") == 1);
    assert(readFile(dir / ".destinia-backups" / "save0.dat.1.bak") ==
           first);

    // 4. Rotacao: depois de mais 3 escritas, ficam os 3 ultimos
    // backups, na ordem certa, e nada alem disso.
    const auto third = syntheticSlotSave(3);
    const auto fourth = syntheticSlotSave(4);
    const auto fifth = syntheticSlotSave(5);
    openWriteClose(manager, live, third);
    openWriteClose(manager, live, fourth);
    openWriteClose(manager, live, fifth);
    assert(readFile(live) == fifth);
    assert(manager.backupCount("save0.dat") == 3);
    assert(readFile(dir / ".destinia-backups" / "save0.dat.1.bak") ==
           fourth);
    assert(readFile(dir / ".destinia-backups" / "save0.dat.2.bak") ==
           third);
    assert(readFile(dir / ".destinia-backups" / "save0.dat.3.bak") ==
           second);
    assert(!fs::exists(dir / ".destinia-backups" / "save0.dat.4.bak"));
    // O primeiro save ja saiu da rotacao — e o preco de guardar 3.

    // 5. Corrupcao detectada e restaurada: estraga o vivo (lixo no
    // meio, sem mudar o tamanho) e a proxima leitura restaura o
    // backup mais recente e avisa por evento.
    auto broken = fifth;
    broken[100] ^= 0xff;
    broken[2000] ^= 0x01;
    writeFile(live, broken);
    assert(manager.prepareRead(live));
    assert(readFile(live) == fourth); // backup .1 restaurado
    assert(manager.restores() == 1);
    std::string event;
    assert(manager.takePendingEvent(event));
    assert(event.find("restaurado do backup 1") != std::string::npos);
    assert(!manager.takePendingEvent(event)); // evento e unico

    // 6. Arquivo vazio tambem e restaurado. O backup .1 continua
    // sendo o fourth (restaurar nao gira a rotacao; so a escrita gira).
    writeFile(live, {});
    assert(manager.prepareRead(live));
    assert(readFile(live) == fourth);
    assert(manager.restores() == 2);

    // 7. saveVer errado em saveN.dat e restaurado mesmo com o
    // registro de integridade ausente (apaga o registro e corrompe
    // so o cabecalho).
    fs::remove(dir / ".destinia-backups" / "save0.dat.integrity");
    auto badVersion = readFile(live);
    badVersion[0] = 8; // saveVer 8, o jogo grava 9
    badVersion[1] = 0;
    writeFile(live, badVersion);
    assert(manager.prepareRead(live));
    assert(readFile(live) == fourth); // .1 ainda e o fourth
    assert(manager.restores() == 3);

    // 8. msave.dat: sem checagem de cabecalho (formato nao
    // determinado), mas com registro de integridade a corrupcao e
    // detectada e restaurada do mesmo jeito.
    const fs::path mainLive = dir / "msave.dat";
    std::vector<uint8_t> mainData(2048, 0x5a);
    mainData[0] = 0; // cabecalho desconhecido: nao e checado
    mainData[1] = 0;
    openWriteClose(manager, mainLive, mainData);
    std::vector<uint8_t> mainData2(2048, 0xa5);
    openWriteClose(manager, mainLive, mainData2);
    auto mainBroken = mainData2;
    mainBroken[500] ^= 0xff;
    writeFile(mainLive, mainBroken);
    assert(manager.prepareRead(mainLive));
    assert(readFile(mainLive) == mainData);
    assert(manager.restores() == 4);

    // 9. Sem backup e sem registro: arquivo estragado nao some — e
    // mantido e o evento avisa. Nada e apagado em silencio.
    SafeSaveManager fresh;
    fresh.configure(dir / "vazio");
    fs::create_directories(dir / "vazio");
    const fs::path lonely = dir / "vazio" / "save1.dat";
    writeFile(lonely, syntheticSlotSave(9));
    // Sem registro, a primeira leitura confia e registra a base.
    assert(fresh.prepareRead(lonely));
    assert(fresh.restores() == 0);
    // Agora estraga sem haver backup: mantem e avisa.
    auto lonelyBroken = syntheticSlotSave(9);
    lonelyBroken[50] ^= 0xff;
    writeFile(lonely, lonelyBroken);
    assert(fresh.prepareRead(lonely));
    assert(readFile(lonely) == lonelyBroken); // mantido
    assert(fresh.restores() == 0);
    assert(fresh.takePendingEvent(event));
    assert(event.find("nao ha backup") != std::string::npos);

    // 10. Escrita vazia com vivo existente: o vivo e mantido, o
    // temporario descartado.
    const auto before = readFile(live);
    {
        std::string host;
        assert(manager.beginWrite(live, "wb", host));
        std::FILE *file = std::fopen(host.c_str(), "wb");
        assert(file);
        // Nenhum fwrite: fecha vazio.
        assert(!manager.finishWrite(file, live));
    }
    assert(readFile(live) == before);
    assert(manager.takePendingEvent(event)); // "escrita vazia"

    // 11. Modo "r+b" (atualizacao parcial): o temporario comeca com
    // o conteudo vivo e a leitura posterior ve o conteudo alterado.
    {
        std::string host;
        assert(manager.beginWrite(live, "r+b", host));
        std::FILE *file = std::fopen(host.c_str(), "r+b");
        assert(file);
        assert(std::fseek(file, 100, SEEK_SET) == 0);
        const uint8_t patch[4] = {0xde, 0xad, 0xbe, 0xef};
        assert(std::fwrite(patch, 1, sizeof(patch), file) ==
               sizeof(patch));
        assert(manager.finishWrite(file, live));
    }
    const auto patched = readFile(live);
    assert(patched[100] == 0xde && patched[101] == 0xad);
    assert(patched.size() == before.size());

    // 12. Desligado: tudo passa direto (rollback).
    SafeSaveManager off;
    off.configure(dir / "off");
    off.setEnabled(false);
    assert(!off.enabled());
    assert(!off.isManaged("msave.dat"));
    std::string host;
    assert(!off.beginWrite(dir / "off" / "msave.dat", "wb", host));

    // 13. Status de uma linha para o relatorio.
    const std::string status = manager.statusText();
    assert(status.find("Save seguro: ativo") != std::string::npos);
    assert(status.find("restauracoes=4") != std::string::npos);

    fs::remove_all(dir);
    std::cout << "destinia_safe_save_test: todos os testes passaram\n";
    return 0;
}

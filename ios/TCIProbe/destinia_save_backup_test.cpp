// Teste do backup/exportar/importar save (build 64). Roda sem UIKit:
//   clang++ -std=c++17 destinia_save_backup_test.cpp DestiniaSafeSave.cpp
#include "destinia_save_backup.h"

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;
using namespace destinia::savebackup;

static int failures = 0;
#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            std::cerr << "FALHOU linha " << __LINE__ << ": " #cond "\n";   \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static void writeRaw(const fs::path &path, const std::vector<uint8_t> &data) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char *>(data.data()),
              static_cast<std::streamsize>(data.size()));
}

static std::vector<uint8_t> readRaw(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(in),
                                std::istreambuf_iterator<char>());
}

static std::vector<uint8_t> slotSave(uint8_t fill, size_t size = 4096) {
    std::vector<uint8_t> data(size, fill);
    data[0] = 9; // saveVer
    data[1] = 0;
    return data;
}

int main() {
    const fs::path root = fs::temp_directory_path() / "destinia-savebk-test";
    fs::remove_all(root);
    const fs::path saveDir = root / "Destinia";
    fs::create_directories(saveDir);
    writeRaw(saveDir / "msave.dat", std::vector<uint8_t>(512, 0x11));
    writeRaw(saveDir / "save0.dat", slotSave(0x22));
    writeRaw(saveDir / "save1.dat", slotSave(0x33));
    writeRaw(saveDir / "config.txt", {'x'}); // fora da lista: ignorado

    std::string error;
    // Coleta + empacota + valida (ida e volta).
    std::vector<SaveFileEntry> files;
    CHECK(collectLiveSaveFiles(saveDir, files, error));
    CHECK(files.size() == 3);
    CHECK(files[0].name == "msave.dat");
    std::vector<uint8_t> packed;
    CHECK(packArchive(files, 1767225600, 64, packed, error));
    ParsedArchive parsed;
    CHECK(parseArchive(packed, parsed, error));
    CHECK(parsed.build == 64);
    CHECK(parsed.files.size() == 3);
    CHECK(parsed.files[1].data == slotSave(0x22));

    // Arquivo adulterado: hash nao confere.
    {
        std::vector<uint8_t> bad = packed;
        bad.back() ^= 0xFF;
        ParsedArchive out;
        CHECK(!parseArchive(bad, out, error));
    }
    // Truncado e com sobra.
    {
        ParsedArchive out;
        std::vector<uint8_t> bad(packed.begin(), packed.end() - 10);
        CHECK(!parseArchive(bad, out, error));
        bad = packed;
        bad.push_back(0);
        CHECK(!parseArchive(bad, out, error));
    }
    // Nome fora da lista branca / caminho.
    {
        std::vector<SaveFileEntry> evil = {{"../save0.dat", slotSave(1)}};
        std::vector<uint8_t> bytes;
        CHECK(!packArchive(evil, 0, 64, bytes, error));
    }
    // saveVer errado.
    {
        std::vector<uint8_t> data = slotSave(0x44);
        data[0] = 7;
        std::vector<SaveFileEntry> bad = {{"save0.dat", data}};
        std::vector<uint8_t> bytes;
        CHECK(!packArchive(bad, 0, 64, bytes, error));
    }

    // Snapshot manual + rotacao (ultimos 5).
    for (int i = 1; i <= 7; ++i) {
        fs::path out;
        char stamp[32];
        std::snprintf(stamp, sizeof(stamp), "2027010%d-120000", i);
        CHECK(createSnapshot(saveDir, stamp, "manual", 1767225600 + i, 64,
                             out, error));
    }
    auto snapshots = listSnapshots(saveDir);
    CHECK(snapshots.size() == 5);
    CHECK(snapshots.front().filename == "20270107-120000-manual.destinia-save");

    // Automatico: nao e hora logo depois; e hora 7 h depois.
    {
        bool created = true;
        CHECK(autoSnapshotIfDue(saveDir, "20270107-130000", 1767225607 + 60,
                                64, created, error));
        CHECK(!created);
        CHECK(autoSnapshotIfDue(saveDir, "20270107-200000",
                                1767225607 + 7 * 3600, 64, created, error));
        CHECK(created);
    }

    // Exportar e importar em outra pasta (outro aparelho).
    const fs::path exported = root / "Destinia-save-20270101-1200.destinia-save";
    CHECK(exportArchive(saveDir, exported, 1767225600, 64, error));
    const fs::path otherDir = root / "Outro";
    fs::create_directories(otherDir);
    writeRaw(otherDir / "msave.dat", std::vector<uint8_t>(512, 0x99));
    writeRaw(otherDir / "save9.dat", slotSave(0x77)); // fora do conjunto
    ParsedArchive imported;
    CHECK(parseArchive(readRaw(exported), imported, error));
    CHECK(applyArchive(otherDir, imported, "20270102-090000", 1767312000,
                       64, error));
    CHECK(readRaw(otherDir / "save0.dat") == slotSave(0x22));
    CHECK(readRaw(otherDir / "msave.dat") ==
          std::vector<uint8_t>(512, 0x11));
    CHECK(!fs::exists(otherDir / "save9.dat")); // conjunto trocado
    // Save anterior guardado: snapshot antes-de-restaurar + backup girado.
    bool hasPreRestore = false;
    for (const auto &snap : listSnapshots(otherDir)) {
        if (snap.filename.find("antes-de-restaurar") != std::string::npos) {
            hasPreRestore = true;
        }
    }
    CHECK(hasPreRestore);
    CHECK(fs::exists(otherDir / ".destinia-backups" / "msave.dat.1.bak"));
    CHECK(readRaw(otherDir / ".destinia-backups" / "msave.dat.1.bak") ==
          std::vector<uint8_t>(512, 0x99));
    // Integridade atualizada p/ a Fase 3 nao desfazer a restauracao.
    {
        std::ifstream in(otherDir / ".destinia-backups" /
                         "save0.dat.integrity");
        uint64_t size = 0;
        std::string hashHex;
        in >> size >> hashHex;
        CHECK(size == 4096);
        CHECK(std::stoull(hashHex, nullptr, 16) ==
              destinia::destiniaSaveFingerprint(slotSave(0x22).data(), 4096));
    }
    // Restaurar o snapshot de volta traz o save9.dat.
    {
        const auto snaps = listSnapshots(otherDir);
        ParsedArchive back;
        CHECK(parseArchive(readRaw(snaps.front().path), back, error));
        CHECK(applyArchive(otherDir, back, "20270103-090000", 1767398400,
                           64, error));
        CHECK(readRaw(otherDir / "save9.dat") == slotSave(0x77));
        CHECK(!fs::exists(otherDir / "save0.dat"));
    }
    // Pasta sem save: coleta falha sem criar nada.
    {
        const fs::path empty = root / "Vazia";
        fs::create_directories(empty);
        std::vector<SaveFileEntry> none;
        CHECK(!collectLiveSaveFiles(empty, none, error));
    }

    fs::remove_all(root);
    if (failures == 0) std::cout << "destinia_save_backup_test: OK\n";
    return failures == 0 ? 0 : 1;
}

// Backup/exportar/importar save (build 64). C++ puro, testavel sem UIKit.
//
// Por cima do save seguro da Fase 3 (DestiniaSafeSave), sem mudar o
// formato binario do jogo: os arquivos vivos continuam msave.dat e
// saveN.dat em Documents/Destinia, e a rotacao automatica de 3 backups
// por arquivo continua igual. O que entra aqui:
//
//   * snapshot manual/automatico: um arquivo unico com TODOS os saves
//     vivos, guardado em .destinia-backups/manual/ (ultimos 5, rotativo);
//   * exportacao: o mesmo arquivo unico, compartilhavel (share sheet);
//   * importacao/restauracao: valida o arquivo inteiro ANTES de tocar
//     em qualquer save, guarda snapshot do save atual, gira os backups
//     da Fase 3, escreve cada arquivo por temporario + rename atomico,
//     atualiza o registro de integridade e confere o resultado. Se algo
//     falhar no meio, tenta voltar ao save anterior (que tambem ficou
//     no snapshot). Nunca apaga o save vivo sem backup valido.
//
// Formato do arquivo (.destinia-save), cabecalho texto + dados crus:
//   DESTINIA-SAVE-1\n
//   created <unix>\n
//   build <n>\n
//   files <count>\n
//   file <nome> <tamanho> <fnv1a64-hex>\n   (uma linha por arquivo)
//   data\n
//   <bytes crus, na ordem das linhas file>
//
// Validacao na leitura (tudo ou nada): magic exato, 1..16 arquivos,
// nomes so da lista branca do jogo (msave.dat / saveN.dat, sem caminho),
// tamanho 1..1 MiB por arquivo, hash confere, tamanho total exato (sem
// sobra no fim), sem duplicados e saveVer == 9 nos 2 primeiros bytes de
// cada saveN.dat (mesma checagem da Fase 3; msave.dat nao tem cabecalho
// conhecido, entao nao tem essa checagem).
//
// Restaurar troca o CONJUNTO inteiro: arquivo vivo que nao esta no
// backup sai (com backup girado + snapshot guardando ele). A exportacao
// sempre empacota todos os vivos, entao o conjunto e completo por
// construcao. Quem chama a restauracao e a tela, com o jogo pausado e
// confirmacao explicita; depois de restaurar o app fecha para o jogo
// carregar o save restaurado do zero (senao o estado em memoria
// sobrescreveria o arquivo no proximo save automatico).
#pragma once

#include "DestiniaSafeSave.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#if defined(__APPLE__) || defined(__linux__)
#include <unistd.h>
#endif

namespace destinia {
namespace savebackup {

inline constexpr int kMaxSnapshots = 5;
inline constexpr size_t kMaxFiles = 16;
inline constexpr uint64_t kMaxFileBytes = 1024ull * 1024ull;
inline constexpr const char *kArchiveExtension = ".destinia-save";
// Snapshot automatico: no maximo um a cada 6 h (na abertura do app).
inline constexpr int64_t kAutoSnapshotIntervalSeconds = 6 * 3600;

struct SaveFileEntry {
    std::string name;
    std::vector<uint8_t> data;
};

struct ParsedArchive {
    int64_t createdUnix = 0;
    int build = 0;
    std::vector<SaveFileEntry> files;
};

struct SnapshotInfo {
    std::filesystem::path path;
    std::string filename;
    uint64_t size = 0;
    int64_t modifiedUnix = 0;
};

namespace detail {

inline bool readWholeFile(const std::filesystem::path &path,
                          std::vector<uint8_t> &out) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) return false;
    const uint64_t size =
        static_cast<uint64_t>(std::filesystem::file_size(path, ec));
    if (ec || size > 64ull * 1024 * 1024) return false;
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out.resize(static_cast<size_t>(size));
    if (size > 0 &&
        !in.read(reinterpret_cast<char *>(out.data()),
                 static_cast<std::streamsize>(size))) {
        return false;
    }
    return true;
}

// Temporario no mesmo diretorio + fflush/fsync + rename atomico, igual
// ao save seguro. O temporario usa o padrao .destinia-*.tmp que a
// limpeza da Fase 3 ja remove na abertura se sobrar algum.
inline bool writeFileAtomic(const std::filesystem::path &target,
                            const uint8_t *data, size_t size,
                            std::string &error) {
    std::error_code ec;
    std::filesystem::create_directories(target.parent_path(), ec);
    const auto temp = target.parent_path() /
        (".destinia-savebk-" + target.filename().string() + ".tmp");
    {
        std::FILE *file = std::fopen(temp.string().c_str(), "wb");
        if (!file) {
            error = "nao foi possivel criar o temporario de " +
                    target.filename().string();
            return false;
        }
        bool ok = size == 0 ||
                  std::fwrite(data, 1, size, file) == size;
        if (ok && std::fflush(file) != 0) ok = false;
#if defined(__APPLE__) || defined(__linux__)
        if (ok && ::fsync(::fileno(file)) != 0) ok = false;
#endif
        if (std::fclose(file) != 0) ok = false;
        if (!ok) {
            std::filesystem::remove(temp, ec);
            error = "falha ao gravar " + target.filename().string();
            return false;
        }
    }
    std::filesystem::rename(temp, target, ec);
    if (ec) {
        std::filesystem::remove(temp, ec);
        error = "falha ao publicar " + target.filename().string();
        return false;
    }
    return true;
}

inline bool writeFileAtomic(const std::filesystem::path &target,
                            const std::vector<uint8_t> &bytes,
                            std::string &error) {
    return writeFileAtomic(target, bytes.data(), bytes.size(), error);
}

inline std::string hexHash(uint64_t hash) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%llx",
                  static_cast<unsigned long long>(hash));
    return buffer;
}

inline bool isSlotSaveName(const std::string &name) {
    return name != "msave.dat" && destiniaIsSaveFileName(name);
}

inline bool validEntry(const SaveFileEntry &entry, std::string &error) {
    if (!destiniaIsSaveFileName(entry.name)) {
        error = "arquivo fora da lista de saves: " + entry.name;
        return false;
    }
    if (entry.data.empty() || entry.data.size() > kMaxFileBytes) {
        error = "tamanho invalido em " + entry.name;
        return false;
    }
    if (isSlotSaveName(entry.name)) {
        if (entry.data.size() < 2) {
            error = "save curto demais: " + entry.name;
            return false;
        }
        const uint16_t version = static_cast<uint16_t>(entry.data[0]) |
            static_cast<uint16_t>(static_cast<uint16_t>(entry.data[1]) << 8);
        if (version != SafeSaveManager::kSlotSaveVersion) {
            error = "versao de save nao reconhecida em " + entry.name;
            return false;
        }
    }
    return true;
}

inline std::filesystem::path backupsDir(
    const std::filesystem::path &saveDir) {
    return saveDir / ".destinia-backups";
}

inline std::filesystem::path manualDir(
    const std::filesystem::path &saveDir) {
    return backupsDir(saveDir) / "manual";
}

// Gira os backups da Fase 3 (<nome>.1.bak e o mais recente) guardando o
// arquivo vivo atual, igual ao rotateBackup do save seguro.
inline bool rotatePhase3Backup(const std::filesystem::path &saveDir,
                               const std::string &name,
                               std::string &error) {
    std::error_code ec;
    const auto live = saveDir / name;
    if (!std::filesystem::is_regular_file(live, ec)) return true;
    const uint64_t size =
        static_cast<uint64_t>(std::filesystem::file_size(live, ec));
    if (ec || size == 0 || size > kMaxFileBytes) return true;
    const auto dir = backupsDir(saveDir);
    std::filesystem::create_directories(dir, ec);
    auto backupPath = [&](int index) {
        return dir / (name + "." + std::to_string(index) + ".bak");
    };
    std::filesystem::remove(backupPath(SafeSaveManager::kMaxBackups), ec);
    for (int i = SafeSaveManager::kMaxBackups - 1; i >= 1; --i) {
        if (std::filesystem::exists(backupPath(i), ec)) {
            std::filesystem::rename(backupPath(i), backupPath(i + 1), ec);
            if (ec) {
                error = "falha ao girar backup de " + name;
                return false;
            }
        }
    }
    std::vector<uint8_t> bytes;
    if (!readWholeFile(live, bytes)) {
        error = "nao foi possivel ler " + name + " para backup";
        return false;
    }
    return writeFileAtomic(backupPath(1), bytes, error);
}

// Registro de integridade da Fase 3: "<tamanho> <hash-hex>\n". Sem
// atualizar, a proxima leitura veria divergencia e restauraria o backup
// antigo por cima do save restaurado.
inline bool writeIntegrityRecord(const std::filesystem::path &saveDir,
                                 const SaveFileEntry &entry,
                                 std::string &error) {
    const uint64_t hash =
        destiniaSaveFingerprint(entry.data.data(), entry.data.size());
    char line[64];
    std::snprintf(line, sizeof(line), "%llu %llx\n",
                  static_cast<unsigned long long>(entry.data.size()),
                  static_cast<unsigned long long>(hash));
    const auto target =
        backupsDir(saveDir) / (entry.name + ".integrity");
    return writeFileAtomic(
        target, reinterpret_cast<const uint8_t *>(line),
        std::strlen(line), error);
}

inline std::string sanitizeLabel(const std::string &label) {
    std::string out;
    for (char c : label) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (std::islower(u) || std::isdigit(u) || c == '-') out += c;
        else if (std::isupper(u)) out += static_cast<char>(std::tolower(u));
    }
    return out.empty() ? std::string("manual") : out;
}

} // namespace detail

// Le todos os saves vivos (lista branca) da pasta. Ordem estavel:
// msave.dat primeiro, depois saveN.dat em ordem de nome.
inline bool collectLiveSaveFiles(const std::filesystem::path &saveDir,
                                 std::vector<SaveFileEntry> &out,
                                 std::string &error) {
    out.clear();
    std::error_code ec;
    if (!std::filesystem::is_directory(saveDir, ec)) {
        error = "pasta de saves nao existe ainda";
        return false;
    }
    std::vector<std::string> names;
    for (const auto &entry :
         std::filesystem::directory_iterator(saveDir, ec)) {
        if (ec) break;
        const std::string name = entry.path().filename().string();
        if (destiniaIsSaveFileName(name) && entry.is_regular_file(ec)) {
            names.push_back(name);
        }
    }
    std::sort(names.begin(), names.end(),
              [](const std::string &a, const std::string &b) {
                  if (a == "msave.dat") return true;
                  if (b == "msave.dat") return false;
                  return a < b;
              });
    if (names.empty()) {
        error = "nenhum save encontrado para guardar";
        return false;
    }
    if (names.size() > kMaxFiles) {
        error = "saves demais na pasta";
        return false;
    }
    for (const std::string &name : names) {
        SaveFileEntry entry;
        entry.name = name;
        if (!detail::readWholeFile(saveDir / name, entry.data)) {
            error = "nao foi possivel ler " + name;
            return false;
        }
        if (!detail::validEntry(entry, error)) return false;
        out.push_back(std::move(entry));
    }
    return true;
}

inline bool packArchive(const std::vector<SaveFileEntry> &files,
                        int64_t createdUnix, int build,
                        std::vector<uint8_t> &out, std::string &error) {
    if (files.empty() || files.size() > kMaxFiles) {
        error = "quantidade de arquivos invalida";
        return false;
    }
    std::string header = "DESTINIA-SAVE-1\n";
    header += "created " + std::to_string(createdUnix) + "\n";
    header += "build " + std::to_string(build) + "\n";
    header += "files " + std::to_string(files.size()) + "\n";
    for (const SaveFileEntry &entry : files) {
        if (!detail::validEntry(entry, error)) return false;
        const uint64_t hash =
            destiniaSaveFingerprint(entry.data.data(), entry.data.size());
        header += "file " + entry.name + " " +
                  std::to_string(entry.data.size()) + " " +
                  detail::hexHash(hash) + "\n";
    }
    header += "data\n";
    out.assign(header.begin(), header.end());
    for (const SaveFileEntry &entry : files) {
        out.insert(out.end(), entry.data.begin(), entry.data.end());
    }
    return true;
}

// Valida o arquivo inteiro sem tocar em nada. So devolve true com o
// conjunto completo e integro na memoria.
inline bool parseArchive(const std::vector<uint8_t> &bytes,
                         ParsedArchive &out, std::string &error) {
    out = ParsedArchive{};
    const std::string text(reinterpret_cast<const char *>(bytes.data()),
                           bytes.size());
    size_t pos = 0;
    auto nextLine = [&](std::string &line) -> bool {
        const size_t end = text.find('\n', pos);
        if (end == std::string::npos) return false;
        line = text.substr(pos, end - pos);
        pos = end + 1;
        return true;
    };
    std::string line;
    if (!nextLine(line) || line != "DESTINIA-SAVE-1") {
        error = "arquivo nao e um backup de save do Destinia";
        return false;
    }
    auto parseField = [&](const char *key, int64_t &value) -> bool {
        if (!nextLine(line)) return false;
        const std::string prefix = std::string(key) + " ";
        if (line.compare(0, prefix.size(), prefix) != 0) return false;
        const std::string rest = line.substr(prefix.size());
        if (rest.empty() || rest.size() > 18) return false;
        for (char c : rest) {
            if (!std::isdigit(static_cast<unsigned char>(c)) && c != '-') {
                return false;
            }
        }
        try {
            value = std::stoll(rest);
        } catch (...) {
            return false;
        }
        return true;
    };
    int64_t filesCount = 0;
    int64_t build = 0;
    if (!parseField("created", out.createdUnix) ||
        !parseField("build", build) ||
        !parseField("files", filesCount)) {
        error = "cabecalho do backup invalido";
        return false;
    }
    out.build = static_cast<int>(build);
    if (filesCount < 1 || filesCount > static_cast<int64_t>(kMaxFiles)) {
        error = "quantidade de arquivos invalida no backup";
        return false;
    }
    struct Pending {
        std::string name;
        uint64_t size;
        uint64_t hash;
    };
    std::vector<Pending> pending;
    uint64_t totalData = 0;
    for (int64_t i = 0; i < filesCount; ++i) {
        if (!nextLine(line) || line.compare(0, 5, "file ") != 0) {
            error = "lista de arquivos do backup invalida";
            return false;
        }
        const size_t sp1 = line.find(' ', 5);
        const size_t sp2 =
            sp1 == std::string::npos ? sp1 : line.find(' ', sp1 + 1);
        if (sp1 == std::string::npos || sp2 == std::string::npos ||
            line.find(' ', sp2 + 1) != std::string::npos) {
            error = "linha de arquivo invalida no backup";
            return false;
        }
        Pending item;
        item.name = line.substr(5, sp1 - 5);
        try {
            item.size = std::stoull(line.substr(sp1 + 1, sp2 - sp1 - 1));
            item.hash = std::stoull(line.substr(sp2 + 1), nullptr, 16);
        } catch (...) {
            error = "tamanho/hash invalido no backup";
            return false;
        }
        if (!destiniaIsSaveFileName(item.name)) {
            error = "arquivo fora da lista de saves: " + item.name;
            return false;
        }
        if (item.size < 1 || item.size > kMaxFileBytes) {
            error = "tamanho invalido em " + item.name;
            return false;
        }
        for (const Pending &seen : pending) {
            if (seen.name == item.name) {
                error = "arquivo repetido no backup: " + item.name;
                return false;
            }
        }
        totalData += item.size;
        pending.push_back(item);
    }
    if (!nextLine(line) || line != "data") {
        error = "backup sem a secao de dados";
        return false;
    }
    if (bytes.size() - pos != totalData) {
        error = "backup truncado ou com sobra no fim";
        return false;
    }
    for (const Pending &item : pending) {
        SaveFileEntry entry;
        entry.name = item.name;
        entry.data.assign(bytes.begin() + static_cast<ptrdiff_t>(pos),
                          bytes.begin() +
                              static_cast<ptrdiff_t>(pos + item.size));
        pos += static_cast<size_t>(item.size);
        if (destiniaSaveFingerprint(entry.data.data(), entry.data.size()) !=
            item.hash) {
            error = "conteudo nao confere (hash) em " + item.name;
            return false;
        }
        if (!detail::validEntry(entry, error)) return false;
        out.files.push_back(std::move(entry));
    }
    return true;
}

inline std::vector<SnapshotInfo> listSnapshots(
    const std::filesystem::path &saveDir) {
    std::vector<SnapshotInfo> out;
    std::error_code ec;
    const auto dir = detail::manualDir(saveDir);
    if (!std::filesystem::is_directory(dir, ec)) return out;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) break;
        const std::string name = entry.path().filename().string();
        const std::string ext = kArchiveExtension;
        if (name.size() <= ext.size() ||
            name.compare(name.size() - ext.size(), ext.size(), ext) != 0 ||
            !entry.is_regular_file(ec)) {
            continue;
        }
        SnapshotInfo info;
        info.path = entry.path();
        info.filename = name;
        info.size =
            static_cast<uint64_t>(std::filesystem::file_size(entry.path(), ec));
        const auto mtime = std::filesystem::last_write_time(entry.path(), ec);
        if (!ec) {
            info.modifiedUnix = static_cast<int64_t>(
                std::chrono::duration_cast<std::chrono::seconds>(
                    mtime.time_since_epoch())
                    .count());
        }
        out.push_back(info);
    }
    // Nome comeca com o carimbo AAAAMMDD-HHMMSS: ordem de nome = ordem
    // de tempo. Mais recente primeiro.
    std::sort(out.begin(), out.end(),
              [](const SnapshotInfo &a, const SnapshotInfo &b) {
                  return a.filename > b.filename;
              });
    return out;
}

// Guarda um snapshot do save atual e gira os antigos (ultimos 5).
// `stamp` vem de quem chama no formato AAAAMMDD-HHMMSS (deterministico
// para teste); `label`: manual, auto, antes-de-restaurar...
inline bool createSnapshot(const std::filesystem::path &saveDir,
                           const std::string &stamp,
                           const std::string &label, int64_t createdUnix,
                           int build, std::filesystem::path &outPath,
                           std::string &error) {
    std::vector<SaveFileEntry> files;
    if (!collectLiveSaveFiles(saveDir, files, error)) return false;
    std::vector<uint8_t> bytes;
    if (!packArchive(files, createdUnix, build, bytes, error)) return false;
    const std::string filename = stamp + "-" +
        detail::sanitizeLabel(label) + kArchiveExtension;
    outPath = detail::manualDir(saveDir) / filename;
    if (!detail::writeFileAtomic(outPath, bytes, error)) return false;
    // Marcador do ultimo snapshot (unix), para o automatico saber se ja
    // e hora sem depender do relogio do sistema de arquivos.
    {
        const std::string marker = std::to_string(createdUnix) + "\n";
        std::string markerError;
        detail::writeFileAtomic(
            detail::manualDir(saveDir) / ".last-snapshot",
            reinterpret_cast<const uint8_t *>(marker.data()),
            marker.size(), markerError);
    }
    // Rotacao: mantem os kMaxSnapshots mais recentes (o novo e o mais
    // recente; nunca gira ele mesmo para fora).
    const auto snapshots = listSnapshots(saveDir);
    std::error_code ec;
    for (size_t i = static_cast<size_t>(kMaxSnapshots);
         i < snapshots.size(); ++i) {
        if (snapshots[i].path != outPath) {
            std::filesystem::remove(snapshots[i].path, ec);
        }
    }
    return true;
}

// Exportacao: empacota o save atual num arquivo compartilhavel no
// destino pedido (temporario do share sheet). Nao mexe nos vivos.
inline bool exportArchive(const std::filesystem::path &saveDir,
                          const std::filesystem::path &destination,
                          int64_t createdUnix, int build,
                          std::string &error) {
    std::vector<SaveFileEntry> files;
    if (!collectLiveSaveFiles(saveDir, files, error)) return false;
    std::vector<uint8_t> bytes;
    if (!packArchive(files, createdUnix, build, bytes, error)) return false;
    return detail::writeFileAtomic(destination, bytes, error);
}

// Aplica um backup ja validado. Antes de qualquer escrita: snapshot do
// save atual (se houver save vivo e o snapshot falhar, aborta sem tocar
// em nada). Depois gira os backups da Fase 3, escreve cada arquivo por
// temporario + rename, atualiza integridade e confere relendo. Arquivo
// vivo fora do conjunto sai (guardado no snapshot e no backup girado).
// Falha no meio: tenta voltar ao conjunto anterior guardado em memoria.
inline bool applyArchive(const std::filesystem::path &saveDir,
                         const ParsedArchive &archive,
                         const std::string &stamp, int64_t nowUnix,
                         int build, std::string &error) {
    if (archive.files.empty()) {
        error = "backup vazio";
        return false;
    }
    for (const SaveFileEntry &entry : archive.files) {
        if (!detail::validEntry(entry, error)) return false;
    }
    // Conjunto anterior em memoria (para rollback) + snapshot em disco.
    std::vector<SaveFileEntry> previous;
    std::string collectError;
    const bool hadLive =
        collectLiveSaveFiles(saveDir, previous, collectError);
    if (hadLive) {
        std::filesystem::path snapshotPath;
        if (!createSnapshot(saveDir, stamp, "antes-de-restaurar", nowUnix,
                            build, snapshotPath, error)) {
            error = "nao foi possivel guardar o save atual antes de "
                    "restaurar (" + error + "); nada foi alterado";
            return false;
        }
    }
    auto applySet = [&](const std::vector<SaveFileEntry> &files,
                        std::string &applyError) -> bool {
        // Gira backup de tudo que vai mudar ou sair.
        std::vector<std::string> touched;
        for (const SaveFileEntry &entry : files) touched.push_back(entry.name);
        std::error_code ec;
        for (const auto &dirEntry :
             std::filesystem::directory_iterator(saveDir, ec)) {
            const std::string name = dirEntry.path().filename().string();
            if (destiniaIsSaveFileName(name) &&
                std::find(touched.begin(), touched.end(), name) ==
                    touched.end()) {
                touched.push_back(name);
            }
        }
        for (const std::string &name : touched) {
            if (!detail::rotatePhase3Backup(saveDir, name, applyError)) {
                return false;
            }
        }
        for (const SaveFileEntry &entry : files) {
            if (!detail::writeFileAtomic(saveDir / entry.name, entry.data,
                                         applyError)) {
                return false;
            }
            if (!detail::writeIntegrityRecord(saveDir, entry, applyError)) {
                return false;
            }
        }
        // Remove vivos fora do conjunto (ja guardados acima).
        for (const std::string &name : touched) {
            bool inSet = false;
            for (const SaveFileEntry &entry : files) {
                if (entry.name == name) inSet = true;
            }
            if (!inSet) {
                std::filesystem::remove(saveDir / name, ec);
                std::filesystem::remove(
                    detail::backupsDir(saveDir) / (name + ".integrity"), ec);
            }
        }
        // Conferencia final: reler cada arquivo e comparar o hash.
        for (const SaveFileEntry &entry : files) {
            std::vector<uint8_t> back;
            if (!detail::readWholeFile(saveDir / entry.name, back) ||
                back != entry.data) {
                applyError = "conferencia falhou em " + entry.name;
                return false;
            }
        }
        return true;
    };
    std::string applyError;
    if (applySet(archive.files, applyError)) return true;
    error = applyError;
    if (hadLive) {
        std::string rollbackError;
        if (applySet(previous, rollbackError)) {
            error += "; save anterior restaurado de volta";
        } else {
            error += "; rollback falhou (" + rollbackError +
                     ") — o save anterior esta no snapshot "
                     "antes-de-restaurar";
        }
    }
    return false;
}

// Snapshot automatico na abertura: so se o mais recente (qualquer
// rotulo) tiver mais de 6 h, ou nao houver nenhum. Falha aqui nunca
// bloqueia o jogo: quem chama so registra no log.
inline bool autoSnapshotIfDue(const std::filesystem::path &saveDir,
                              const std::string &stamp, int64_t nowUnix,
                              int build, bool &created,
                              std::string &error) {
    created = false;
    std::vector<uint8_t> marker;
    if (detail::readWholeFile(detail::manualDir(saveDir) / ".last-snapshot",
                              marker) &&
        !marker.empty()) {
        try {
            const int64_t last = std::stoll(
                std::string(marker.begin(), marker.end()));
            if (nowUnix - last < kAutoSnapshotIntervalSeconds) {
                return true; // ainda nao e hora
            }
        } catch (...) {
            // Marcador ilegivel: faz o snapshot (guardar a mais nao
            // machuca; a rotacao mantem so os ultimos 5).
        }
    }
    std::filesystem::path outPath;
    if (!createSnapshot(saveDir, stamp, "auto", nowUnix, build, outPath,
                        error)) {
        return false;
    }
    created = true;
    return true;
}

} // namespace savebackup
} // namespace destinia

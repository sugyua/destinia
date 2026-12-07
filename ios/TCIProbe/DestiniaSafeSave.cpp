// Gerenciador de save seguro nativo (Fase 3). Ver DestiniaSafeSave.h.
//
// Regras de seguranca que este arquivo respeita:
//   * nunca apagar o arquivo vivo sem ter um substituto valido (o
//     temporario publicado ou um backup);
//   * nunca bloquear o jogo por falha de backup: se o backup falhar,
//     a escrita segue direta e o erro vira evento visivel;
//   * validacao conservadora na leitura: so restaura quando ha prova
//     de corrupcao (registro de integridade divergente, arquivo vazio
//     ou saveVer errado em saveN.dat). Sem registro, confia no arquivo
//     e registra a linha de base — um save antigo do build 34/35 nao
//     tem registro, e nao ha como saber se esta bom sem o formato
//     interno completo, que nao foi determinado.
#include "DestiniaSafeSave.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <system_error>

#if defined(__APPLE__) || defined(__linux__)
#include <unistd.h>
#endif

namespace destinia {
namespace {

bool isSlotSave(const std::string &name) {
    // save + 1 ou mais digitos + .dat  (ex. save0.dat, save12.dat)
    if (name.size() < 9) return false; // "save0.dat" tem 9
    if (name.compare(0, 4, "save") != 0) return false;
    if (name.compare(name.size() - 4, 4, ".dat") != 0) return false;
    for (size_t i = 4; i + 4 < name.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(name[i]))) return false;
    }
    return name.size() > 8;
}

bool fileSize(const std::filesystem::path &path, uint64_t &size) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) return false;
    const auto value = std::filesystem::file_size(path, ec);
    if (ec) return false;
    size = static_cast<uint64_t>(value);
    return true;
}

bool flushAndSync(std::FILE *file) {
    if (std::fflush(file) != 0) return false;
#if defined(__APPLE__) || defined(__linux__)
    const int fd = ::fileno(file);
    if (fd < 0) return false;
    // fsync garante que o conteudo chegou ao disco antes do rename.
    // Em iOS, F_FULLFSYNC seria mais forte, mas fsync basta aqui: o
    // rename atomico ja protege contra queda no meio da troca, e o
    // backup protege contra conteudo errado.
    return ::fsync(fd) == 0;
#else
    return true;
#endif
}

} // namespace

bool destiniaIsSaveFileName(const std::string &relativeName) {
    if (relativeName == "msave.dat") return true;
    return isSlotSave(relativeName);
}

uint64_t destiniaSaveFingerprint(const uint8_t *data, size_t size) {
    // FNV-1a 64 bits. Barato para ~4 KB e suficiente para perceber
    // qualquer mudanca de conteudo.
    uint64_t hash = 14695981039346656037ull;
    for (size_t i = 0; i < size; ++i) {
        hash ^= static_cast<uint64_t>(data[i]);
        hash *= 1099511628211ull;
    }
    return hash;
}

void SafeSaveManager::configure(
    const std::filesystem::path &saveDirectory) {
    std::lock_guard<std::mutex> guard(mutex_);
    saveDir_ = saveDirectory;
    backupsDir_ = saveDir_ / ".destinia-backups";
    configured_ = false;
    if (const char *env = std::getenv("DESTINIA_SAFE_SAVE")) {
        if (std::string(env) == "0") enabled_ = false;
    }
    std::error_code ec;
    std::filesystem::create_directories(backupsDir_, ec);
    if (ec) {
        lastError_ = "Save seguro: nao foi possivel criar a pasta de "
                     "backups; save direto.";
        enabled_ = false;
        return;
    }
    // Limpa temporarios restos de uma execucao interrompida. So os
    // nossos nomes (.destinia-*.tmp): nunca apaga arquivo de jogo.
    for (const auto &entry :
         std::filesystem::directory_iterator(saveDir_, ec)) {
        if (ec) break;
        const std::string name = entry.path().filename().string();
        if (name.rfind(".destinia-", 0) == 0 &&
            name.size() > 4 &&
            name.compare(name.size() - 4, 4, ".tmp") == 0) {
            std::filesystem::remove(entry.path(), ec);
        }
    }
    configured_ = true;
}

void SafeSaveManager::setEnabled(bool enabled) {
    std::lock_guard<std::mutex> guard(mutex_);
    enabled_ = enabled;
}

bool SafeSaveManager::enabled() const {
    std::lock_guard<std::mutex> guard(mutex_);
    return enabled_;
}

bool SafeSaveManager::isManaged(const std::string &relativeName) const {
    std::lock_guard<std::mutex> guard(mutex_);
    return enabled_ && configured_ && destiniaIsSaveFileName(relativeName);
}

std::filesystem::path SafeSaveManager::backupPath(const std::string &name,
                                                  int index) const {
    return backupsDir_ / (name + "." + std::to_string(index) + ".bak");
}

std::filesystem::path SafeSaveManager::integrityPath(
    const std::string &name) const {
    return backupsDir_ / (name + ".integrity");
}

std::filesystem::path SafeSaveManager::tempPath(
    const std::string &name) const {
    return saveDir_ / (".destinia-" + name + ".tmp");
}

bool SafeSaveManager::copyFileChecked(const std::filesystem::path &from,
                                      const std::filesystem::path &to) const {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(from, ec)) return false;
    std::filesystem::copy_file(
        from, to, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) return false;
    uint64_t fromSize = 0, toSize = 0;
    if (!fileSize(from, fromSize) || !fileSize(to, toSize)) return false;
    if (fromSize != toSize) {
        std::filesystem::remove(to, ec);
        return false;
    }
    // Confere o conteudo (mesma ideia do safe_save.h do Windows:
    // copia so vale se for identica a origem).
    uint64_t fromHash = 0, toHash = 0;
    if (!fingerprintFile(from, fromSize, fromHash) ||
        !fingerprintFile(to, toSize, toHash)) {
        return false;
    }
    if (fromHash != toHash) {
        std::filesystem::remove(to, ec);
        return false;
    }
    return true;
}

bool SafeSaveManager::fingerprintFile(const std::filesystem::path &path,
                                      uint64_t &size, uint64_t &hash) const {
    if (!fileSize(path, size)) return false;
    if (size > kMaxManagedBytes) return false;
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    uint64_t value = 14695981039346656037ull;
    std::array<char, 8192> buffer{};
    while (in) {
        in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize got = in.gcount();
        for (std::streamsize i = 0; i < got; ++i) {
            value ^= static_cast<uint64_t>(
                static_cast<unsigned char>(buffer[static_cast<size_t>(i)]));
            value *= 1099511628211ull;
        }
    }
    if (in.bad()) return false;
    hash = value;
    return true;
}

bool SafeSaveManager::readIntegrity(const std::string &name, uint64_t &size,
                                    uint64_t &hash) const {
    std::ifstream in(integrityPath(name));
    if (!in) return false;
    std::string text;
    if (!std::getline(in, text)) return false;
    // Formato: "<tamanho> <hash-hex>\n"
    const size_t space = text.find(' ');
    if (space == std::string::npos) return false;
    try {
        size = std::stoull(text.substr(0, space));
        hash = std::stoull(text.substr(space + 1), nullptr, 16);
    } catch (...) {
        return false;
    }
    return true;
}

bool SafeSaveManager::writeIntegrity(const std::string &name, uint64_t size,
                                     uint64_t hash) {
    // Grava em temporario e renomeia, para o registro nunca ficar
    // pela metade.
    const auto target = integrityPath(name);
    const auto temp = backupsDir_ / (name + ".integrity.tmp");
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        char line[64];
        std::snprintf(line, sizeof(line), "%llu %llx\n",
                      static_cast<unsigned long long>(size),
                      static_cast<unsigned long long>(hash));
        out << line;
        out.flush();
        if (!out) return false;
    }
    std::error_code ec;
    std::filesystem::rename(temp, target, ec);
    return !ec;
}

bool SafeSaveManager::rotateBackup(const std::filesystem::path &livePath,
                                   const std::string &name) {
    std::error_code ec;
    uint64_t liveSize = 0;
    if (!fileSize(livePath, liveSize)) return true; // nada para guardar
    if (liveSize == 0 || liveSize > kMaxManagedBytes) return true;
    // 3 -> apaga, 2 -> 3, 1 -> 2, vivo -> 1. So renomeia arquivos que
    // existem; falha em um passo nao apaga os anteriores.
    if (std::filesystem::exists(backupPath(name, kMaxBackups), ec)) {
        std::filesystem::remove(backupPath(name, kMaxBackups), ec);
    }
    for (int i = kMaxBackups - 1; i >= 1; --i) {
        if (std::filesystem::exists(backupPath(name, i), ec)) {
            std::filesystem::rename(backupPath(name, i),
                                    backupPath(name, i + 1), ec);
            if (ec) return false;
        }
    }
    return copyFileChecked(livePath, backupPath(name, 1));
}

bool SafeSaveManager::beginWrite(const std::filesystem::path &livePath,
                                 const std::string &mode,
                                 std::string &hostPath) {
    std::lock_guard<std::mutex> guard(mutex_);
    const std::string name = livePath.filename().string();
    if (!enabled_ || !configured_ || !destiniaIsSaveFileName(name)) {
        return false;
    }
    const bool truncating =
        mode.find('w') != std::string::npos; // "w", "wb", "w+b", ...
    // Guarda o vivo antes de qualquer mudanca.
    if (!rotateBackup(livePath, name)) {
        lastError_ = "Save seguro: backup de " + name +
                     " falhou; escrita segue direta.";
        pushEvent(lastError_);
        return false; // chamador abre o vivo direto
    }
    const auto temp = tempPath(name);
    std::error_code ec;
    if (truncating) {
        std::filesystem::remove(temp, ec);
    } else {
        // "r+", "a": o temporario comeca com o conteudo atual, para
        // leituras e escritas parciais verem o save inteiro.
        std::error_code ec2;
        if (std::filesystem::exists(livePath, ec2)) {
            if (!copyFileChecked(livePath, temp)) {
                lastError_ = "Save seguro: nao foi possivel preparar "
                             "escrita de " +
                             name + "; escrita segue direta.";
                pushEvent(lastError_);
                return false;
            }
        } else {
            std::filesystem::remove(temp, ec);
        }
    }
    // "a"/"ab": o temporario ja comeca com o conteudo vivo, e abrir
    // o temporario com o mesmo modo acrescenta no fim — exatamente o
    // comportamento direto.
    hostPath = temp.string();
    return true;
}

bool SafeSaveManager::prepareRead(const std::filesystem::path &livePath) {
    std::lock_guard<std::mutex> guard(mutex_);
    const std::string name = livePath.filename().string();
    if (!enabled_ || !configured_ || !destiniaIsSaveFileName(name)) {
        return false;
    }
    std::error_code ec;
    if (!std::filesystem::exists(livePath, ec)) return true; // sem save
    uint64_t size = 0, hash = 0;
    if (!fingerprintFile(livePath, size, hash)) {
        // Grande demais ou ilegivel: nao da para validar; deixa o jogo
        // decidir (ele tem o proprio CRC) e avisa no relatorio.
        lastError_ = "Save seguro: " + name +
                     " grande demais para validar; jogo decide.";
        pushEvent(lastError_);
        return true;
    }
    const bool slot = isSlotSave(name);
    bool corrupt = false;
    std::string reason;
    if (size == 0) {
        corrupt = true;
        reason = "vazio";
    } else if (slot) {
        // Primeiros 2 bytes = saveVer. O jogo grava 9.
        std::ifstream in(livePath, std::ios::binary);
        uint16_t version = 0;
        if (!in || !in.read(reinterpret_cast<char *>(&version),
                            sizeof(version))) {
            corrupt = true;
            reason = "nao foi possivel ler o cabecalho";
        } else if (version != kSlotSaveVersion) {
            corrupt = true;
            reason = "saveVer inesperado";
        }
    }
    uint64_t knownSize = 0, knownHash = 0;
    if (!corrupt && readIntegrity(name, knownSize, knownHash)) {
        if (knownSize != size || knownHash != hash) {
            corrupt = true;
            reason = "conteudo diferente da ultima escrita";
        }
    }
    if (!corrupt) {
        if (!readIntegrity(name, knownSize, knownHash)) {
            // Primeiro save visto por este build (ex. veio do build
            // 34/35): confia e registra a linha de base. Sem isso,
            // nunca haveria como detectar corrupcao dele.
            writeIntegrity(name, size, hash);
        }
        return true;
    }
    // Corrompido: tenta restaurar o backup mais recente, do mais novo
    // para o mais antigo, conferindo a copia.
    for (int i = 1; i <= kMaxBackups; ++i) {
        const auto backup = backupPath(name, i);
        if (!std::filesystem::exists(backup, ec)) continue;
        if (!copyFileChecked(backup, livePath)) continue;
        uint64_t restoredSize = 0, restoredHash = 0;
        if (!fingerprintFile(livePath, restoredSize, restoredHash)) continue;
        writeIntegrity(name, restoredSize, restoredHash);
        ++restores_;
        pushEvent("Save " + name + " estava estragado (" + reason +
                  "); restaurado do backup " + std::to_string(i) + ".");
        return true;
    }
    // Sem backup valido: deixa o arquivo como esta e avisa. O jogo
    // decide (provavelmente comeca partida nova); nada e apagado aqui.
    pushEvent("Save " + name + " parece estragado (" + reason +
              ") e nao ha backup. Nada foi apagado.");
    return true;
}

bool SafeSaveManager::finishWrite(std::FILE *file,
                                  const std::filesystem::path &livePath) {
    std::lock_guard<std::mutex> guard(mutex_);
    const std::string name = livePath.filename().string();
    if (!enabled_ || !configured_ || !destiniaIsSaveFileName(name)) {
        if (file) std::fclose(file);
        return true;
    }
    const auto temp = tempPath(name);
    if (!file) return false;
    const bool flushed = flushAndSync(file);
    const bool closedOk = std::fclose(file) == 0;
    if (!flushed || !closedOk) {
        lastError_ = "Save seguro: falha ao fechar escrita de " + name +
                     "; vivo mantido.";
        pushEvent(lastError_);
        std::error_code ec;
        std::filesystem::remove(temp, ec);
        return false;
    }
    uint64_t tempSize = 0;
    if (!fileSize(temp, tempSize)) {
        lastError_ = "Save seguro: temporario de " + name + " sumiu.";
        pushEvent(lastError_);
        return false;
    }
    std::error_code ec;
    if (tempSize == 0 && std::filesystem::exists(livePath, ec)) {
        // Escrita vazia: o jogo abriu para escrever e nao escreveu
        // nada. Publicar um arquivo vazio destruiria o save; descarta.
        std::filesystem::remove(temp, ec);
        lastError_ = "Save seguro: escrita vazia de " + name +
                     " descartada; vivo mantido.";
        pushEvent(lastError_);
        return false;
    }
    // Publicacao atomica: rename no mesmo diretorio.
    std::filesystem::rename(temp, livePath, ec);
    if (ec) {
        lastError_ = "Save seguro: nao foi possivel publicar " + name +
                     "; vivo mantido.";
        pushEvent(lastError_);
        return false;
    }
    ++writes_;
    uint64_t size = 0, hash = 0;
    if (fingerprintFile(livePath, size, hash)) {
        writeIntegrity(name, size, hash);
    }
    return true;
}

bool SafeSaveManager::prepareRemove(const std::filesystem::path &livePath) {
    std::lock_guard<std::mutex> guard(mutex_);
    const std::string name = livePath.filename().string();
    if (!enabled_ || !configured_ || !destiniaIsSaveFileName(name)) {
        return false;
    }
    // Guarda uma copia antes de apagar (melhor esforco: se falhar, a
    // exclusao pedida pelo jogo ainda acontece).
    rotateBackup(livePath, name);
    return true;
}

int SafeSaveManager::backupCount(const std::string &relativeName) const {
    std::lock_guard<std::mutex> guard(mutex_);
    return backupCountLocked(relativeName);
}

int SafeSaveManager::backupCountLocked(const std::string &relativeName) const {
    // So chamar com o mutex ja travado (statusText faz isso).
    int count = 0;
    std::error_code ec;
    for (int i = 1; i <= kMaxBackups; ++i) {
        if (std::filesystem::exists(backupPath(relativeName, i), ec)) {
            ++count;
        }
    }
    return count;
}

uint64_t SafeSaveManager::restores() const {
    std::lock_guard<std::mutex> guard(mutex_);
    return restores_;
}

std::string SafeSaveManager::statusText() const {
    std::lock_guard<std::mutex> guard(mutex_);
    if (!enabled_) return "Save seguro: desligado (fopen/fwrite direto).";
    if (!configured_) return "Save seguro: nao configurado.";
    std::string text = "Save seguro: ativo, backups msave=" +
                       std::to_string(backupCountLocked("msave.dat")) +
                       " save0=" +
                       std::to_string(backupCountLocked("save0.dat")) +
                       " escritas=" + std::to_string(writes_) +
                       " restauracoes=" + std::to_string(restores_);
    if (!lastError_.empty()) text += " | ultimo erro: " + lastError_;
    return text;
}

std::string SafeSaveManager::lastError() const {
    std::lock_guard<std::mutex> guard(mutex_);
    return lastError_;
}

bool SafeSaveManager::takePendingEvent(std::string &event) {
    std::lock_guard<std::mutex> guard(mutex_);
    if (!hasPendingEvent_) return false;
    event = pendingEvent_;
    pendingEvent_.clear();
    hasPendingEvent_ = false;
    return true;
}

void SafeSaveManager::pushEvent(const std::string &event) {
    // Chamado com o mutex ja travado. Guarda so o evento mais recente
    // para nao inundar a tela; o relatorio tem o status completo.
    pendingEvent_ = event;
    hasPendingEvent_ = true;
}

} // namespace destinia

// Gerenciador de save seguro nativo (Fase 3).
//
// Por cima do formato binario original do jogo, sem muda-lo: o jogo
// continua lendo e escrevendo os mesmos arquivos (msave.dat e saveN.dat)
// em Documents/Destinia. O gerenciador so intercepta a abertura desses
// arquivos no runtime ARM32:
//
//   * antes de cada escrita, o arquivo atual vai para a rotacao de
//     backups (ultimos 3) — nunca se apaga o original sem backup valido;
//   * a escrita vai para um temporario no mesmo diretorio e so vira o
//     arquivo vivo com rename atomico, depois de fflush + fsync;
//   * ao carregar, o arquivo e conferido contra um registro de
//     integridade (tamanho + hash) gravado na ultima escrita boa; se
//     divergir ou estiver vazio, o backup mais recente e restaurado e
//     um evento visivel e registrado (tela + relatorio de diagnostico);
//   * para saveN.dat, confere ainda os 2 primeiros bytes: o jogo grava
//     saveVer = 9 ali (verificado por desmontagem de libdestinia_jni.so,
//     rotina de save em 0x12bfc). O cabecalho de msave.dat NAO foi
//     determinado — por isso ele nao tem essa checagem.
//
// Adaptacao de common/safe_save.h (Windows), nao copia: la o journal
// transacional cobre lotes de varios arquivos interrompidos no meio da
// substituicao. Aqui cada save e publicado de forma atomica (temp +
// rename) e a rotacao de backups cobre a recuperacao; nao ha journal.
//
// Chave de reserva (rollback): compilar com DESTINIA_NATIVE_SAFE_SAVE=0
// volta ao fopen/fwrite direto, e em runtime a variavel de ambiente
// DESTINIA_SAFE_SAVE=0 desliga o gerenciador. Nada de I/O pesado na
// thread do quadro: saves tem ~4 KB (o buffer do slot-save tem 4096
// bytes); arquivos acima de 1 MiB nao passam pelo gerenciador.
//
// Formato dos arquivos de apoio (pasta .destinia-backups, dentro de
// Documents/Destinia; o jogo nunca lista o diretorio, so abre os nomes
// que conhece, entao esses arquivos nao interferem no jogo):
//   <nome>.1.bak / .2.bak / .3.bak   backups, 1 = mais recente
//   <nome>.integrity                "<tamanho> <hash-hex>\n" do ultimo
//                                   conteudo bom conhecido
//   .destinia-<nome>.tmp            temporario de escrita (mesma pasta
//                                   do arquivo vivo, para o rename ser
//                                   atomico); restos sao limpos ao iniciar.
#pragma once

#ifndef DESTINIA_NATIVE_SAFE_SAVE
#define DESTINIA_NATIVE_SAFE_SAVE 1
#endif

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>

namespace destinia {

// Arquivos que o jogo original escreve (confirmado nas strings e na
// desmontagem de libdestinia_jni.so, build 35):
//   msave.dat      — save principal (MMain_SaveData)
//   save%d.dat     — slots (getSaveFileName -> sprintf "save%d.dat")
bool destiniaIsSaveFileName(const std::string &relativeName);

// Hash FNV-1a 64 bits do conteudo. Nao e o CRC interno do jogo (o
// algoritmo SAVE_CRC/CRC_MULTIPLIER nao foi determinado com seguranca);
// serve so para o gerenciador perceber que o arquivo mudou fora de
// uma escrita observada.
uint64_t destiniaSaveFingerprint(const uint8_t *data, size_t size);

class SafeSaveManager {
public:
    // Quantos backups guardar por arquivo de save.
    static constexpr int kMaxBackups = 3;
    // Acima disso o arquivo nao passa pelo gerenciador (protecao da
    // thread do quadro; saves reais tem ~4 KB).
    static constexpr uint64_t kMaxManagedBytes = 1024ull * 1024ull;
    // saveVer gravado pelo jogo no inicio de cada saveN.dat.
    static constexpr uint16_t kSlotSaveVersion = 9;

    SafeSaveManager() = default;
    SafeSaveManager(const SafeSaveManager &) = delete;
    SafeSaveManager &operator=(const SafeSaveManager &) = delete;

    // Prepara diretorios (save + .destinia-backups) e limpa temporarios
    // restos de uma execucao interrompida. Nunca lanca excecao: em caso
    // de falha o gerenciador fica desligado e lastError() explica.
    void configure(const std::filesystem::path &saveDirectory);

    // Liga/desliga em runtime. Desligado, todos os metodos abaixo se
    // comportam como se o arquivo nao fosse gerenciado (fopen direto).
    void setEnabled(bool enabled);
    bool enabled() const;

    // O arquivo com esse nome relativo (ex. "msave.dat") e gerenciado?
    bool isManaged(const std::string &relativeName) const;

    // Abertura para escrita: devolve em hostPath o caminho que o
    // chamador deve abrir com fopen. Para escrita, e um temporario
    // (o vivo so e tocado no finishWrite); para leitura, e o proprio
    // arquivo vivo, depois de validado (e restaurado, se preciso).
    // Devolve false so quando o gerenciador esta desligado ou o arquivo
    // nao e gerenciado — nesse caso o chamador usa o caminho vivo.
    bool beginWrite(const std::filesystem::path &livePath,
                    const std::string &mode, std::string &hostPath);
    bool prepareRead(const std::filesystem::path &livePath);

    // Fechamento de uma escrita gerenciada: descarrega, sincroniza,
    // publica por rename atomico e atualiza o registro de integridade.
    // O FILE* ja vem fechado pelo chamador? Nao: recebe o FILE* aberto
    // e o fecha aqui. Devolve true se o vivo foi publicado (ou se nao
    // havia nada para publicar). Nunca apaga o vivo sem substituto
    // valido: se o temporario estiver vazio e existir um vivo, o vivo
    // e mantido e o temporario descartado.
    bool finishWrite(std::FILE *file, const std::filesystem::path &livePath);

    // Exclusao pedida pelo jogo: guarda backup antes de apagar.
    // Devolve false so se o arquivo nao for gerenciado.
    bool prepareRemove(const std::filesystem::path &livePath);

    // Quantos backups existem para esse save (0..3).
    int backupCount(const std::string &relativeName) const;
    // Quantas restauracoes automaticas ja aconteceram nesta execucao.
    uint64_t restores() const;
    // Resumo de uma linha para o relatorio de diagnostico.
    std::string statusText() const;
    // Ultimo erro (ou string vazia). Nao limpa sozinho.
    std::string lastError() const;
    // Retira o proximo evento pendente (restauracao, aviso ou erro)
    // para mostrar na tela e no log. Devolve false se nao ha evento.
    bool takePendingEvent(std::string &event);

private:
    std::filesystem::path backupsDir() const { return backupsDir_; }
    std::filesystem::path backupPath(const std::string &name, int index) const;
    std::filesystem::path integrityPath(const std::string &name) const;
    std::filesystem::path tempPath(const std::string &name) const;
    bool rotateBackup(const std::filesystem::path &livePath,
                      const std::string &name);
    bool readIntegrity(const std::string &name, uint64_t &size,
                       uint64_t &hash) const;
    bool writeIntegrity(const std::string &name, uint64_t size,
                        uint64_t hash);
    bool fingerprintFile(const std::filesystem::path &path, uint64_t &size,
                         uint64_t &hash) const;
    int backupCountLocked(const std::string &relativeName) const;
    bool copyFileChecked(const std::filesystem::path &from,
                         const std::filesystem::path &to) const;
    void pushEvent(const std::string &event);

    mutable std::mutex mutex_;
    std::filesystem::path saveDir_;
    std::filesystem::path backupsDir_;
    bool configured_ = false;
    bool enabled_ = true;
    uint64_t restores_ = 0;
    uint64_t writes_ = 0;
    std::string lastError_;
    std::string pendingEvent_;
    bool hasPendingEvent_ = false;
};

} // namespace destinia

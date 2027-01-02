// Teste puro do nucleo das bounties diarias (build 71), sem
// framework: geracao/rotacao, recompensa por nivel, contagem,
// resgate, rastreador e sidecar estrito com checksum.
#include "destinia_bounty.h"

#include <cassert>
#include <cstdio>
#include <cstring>

using namespace destinia_bounty;

int main() {
    // Ancora do PC no nivel 50: 15.000 / 35.000 / 25.000 G.
    assert(rewardCommon(50, 15) == 15000);
    assert(rewardBoss(50) == 35000);
    assert(rewardEpic(50) == 25000);
    // Proporcional ao nivel e limitado.
    assert(rewardBoss(1) < rewardBoss(50));
    assert(rewardBoss(50) < rewardBoss(99));
    assert(rewardBoss(0) == rewardBoss(1));
    assert(rewardBoss(5000) == rewardBoss(999));
    assert(rewardCommon(50, 10) < rewardCommon(50, 15));
    assert(rewardCommon(50, 15) < rewardCommon(50, 20));

    // Geracao deterministica e rotacao diaria do chefe.
    DayState a = generateDay(2027, 1, 2, 50);
    DayState b = generateDay(2027, 1, 2, 50);
    assert(a.dateKey == 20270102);
    for (int i = 0; i < kContracts; ++i) {
        assert(a.contracts[i].id == i + 1);
        assert(a.contracts[i].species == b.contracts[i].species);
        assert(a.contracts[i].target == b.contracts[i].target);
        assert(a.contracts[i].rewardGold == b.contracts[i].rewardGold);
        assert(a.contracts[i].progress == 0);
        assert(!a.contracts[i].claimed);
    }
    assert(a.contracts[0].species == 61);
    assert(a.contracts[0].target == 10 || a.contracts[0].target == 15 ||
           a.contracts[0].target == 20);
    assert(a.contracts[1].species >= 100 && a.contracts[1].species <= 109);
    assert(a.contracts[2].species >= 100 && a.contracts[2].species <= 109);
    assert(a.contracts[1].species != a.contracts[2].species);
    // 10 dias seguidos cobrem os 10 chefes sem repetir.
    bool seenBoss[10] = {};
    for (int d = 2; d <= 11; ++d) {
        DayState day = generateDay(2027, 1, d, 10);
        const int idx = day.contracts[1].species - 100;
        assert(!seenBoss[idx]);
        seenBoss[idx] = true;
    }
    // Virada de mes/ano nao quebra a rotacao.
    DayState jan31 = generateDay(2027, 1, 31, 10);
    DayState feb1 = generateDay(2027, 2, 1, 10);
    assert(feb1.contracts[1].species ==
           100 + (jan31.contracts[1].species - 100 + 1) % 10);

    // Contagem: comum aceita 61-63, chefe so a especie do dia,
    // fora do alvo nao conta, completo/resgatado nao conta mais.
    DayState day = generateDay(2027, 1, 2, 20);
    assert(!onKill(day, 1));
    assert(!onKill(day, 64));
    assert(onKill(day, 61));
    assert(onKill(day, 62));
    assert(onKill(day, 63));
    assert(day.contracts[0].progress == 3);
    const int boss = day.contracts[1].species;
    const int epic = day.contracts[2].species;
    assert(!onKill(day, boss == 100 ? 101 : 100) ||
           epic == (boss == 100 ? 101 : 100));
    assert(onKill(day, boss));
    assert(day.contracts[1].complete());
    assert(!onKill(day, boss)); // completo nao conta de novo
    assert(onKill(day, epic));
    assert(day.contracts[2].complete());
    while (!day.contracts[0].complete()) onKill(day, 61);
    assert(day.contracts[0].progress == day.contracts[0].target);
    assert(!onKill(day, 61));

    // Resgate: so completo e nao resgatado.
    State s;
    s.available = true;
    s.level = 20;
    s.contracts = day.contracts;
    assert(canClaim(s, 0) == nullptr);
    assert(canClaim(s, 1) == nullptr);
    assert(canClaim(s, 3) != nullptr);
    assert(canClaim(s, -1) != nullptr);
    s.contracts[0].claimed = true;
    assert(canClaim(s, 0) != nullptr);
    s.contracts[1].progress = 0;
    assert(canClaim(s, 1) != nullptr); // incompleto
    State off;
    assert(canClaim(off, 0) != nullptr);

    // Rastreador: prioritario incompleto, depois resgate pendente,
    // nada quando tudo resgatado.
    std::string title, objective;
    DayState fresh = generateDay(2027, 1, 2, 20);
    assert(trackerLines(fresh, title, objective));
    assert(title == "CONTRATO DIARIO");
    assert(objective.find("0/") != std::string::npos);
    DayState done = fresh;
    for (Contract &c : done.contracts) c.progress = c.target;
    assert(trackerLines(done, title, objective));
    assert(objective == "RESGATE NO MURAL DE CONTRATOS");
    for (Contract &c : done.contracts) c.claimed = true;
    assert(!trackerLines(done, title, objective));

    // Sidecar: ida/volta sem perda, parse estrito.
    Book book;
    book.present[0] = true;
    book.days[0] = day;
    book.days[0].contracts[0].claimed = true;
    book.present[9] = true;
    book.days[9] = generateDay(2026, 12, 31, 99);
    const std::string text = serialize(book);
    Book back;
    std::string error;
    assert(parse(text, back, error));
    assert(back.present[0] && back.present[9] && !back.present[1]);
    assert(back.days[0].dateKey == day.dateKey);
    for (int i = 0; i < kContracts; ++i) {
        assert(back.days[0].contracts[i].species ==
               day.contracts[i].species);
        assert(back.days[0].contracts[i].progress ==
               day.contracts[i].progress);
        assert(back.days[0].contracts[i].rewardGold ==
               day.contracts[i].rewardGold);
    }
    assert(back.days[0].contracts[0].claimed);
    // Livro vazio tambem faz ida/volta.
    Book empty, emptyBack;
    assert(parse(serialize(empty), emptyBack, error));
    // Adulterado/truncado/invalido: recusa sem tocar a saida.
    Book sentinel;
    sentinel.present[3] = true;
    sentinel.days[3] = fresh;
    Book out = sentinel;
    std::string tampered = text;
    tampered[tampered.find("bounty")] = 'x';
    assert(!parse(tampered, out, error));
    assert(out.present[3] && !out.present[0]);
    assert(!parse(text.substr(0, text.size() / 2), out, error));
    assert(!parse("", out, error));
    assert(!parse("DESTINIA_BOUNTIES_1\n", out, error));
    // Progresso acima do alvo com checksum certo: recusa.
    Book bad = book;
    bad.days[0].contracts[0].progress =
        bad.days[0].contracts[0].target + 1;
    assert(!parse(serialize(bad), out, error));
    // Especie errada p/ o tipo: recusa.
    Book bad2 = book;
    bad2.days[0].contracts[1].species = 61;
    assert(!parse(serialize(bad2), out, error));
    // Data invalida: recusa.
    Book bad3 = book;
    bad3.days[0].dateKey = 20271340;
    assert(!parse(serialize(bad3), out, error));

    assert(validDateKey(20270102));
    assert(!validDateKey(20271301));
    assert(!validDateKey(0));
    assert(std::strcmp(bossName(108), "DIABLO") == 0);
    std::puts("BOUNTY_CORE_OK");
    return 0;
}

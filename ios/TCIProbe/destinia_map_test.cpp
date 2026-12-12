// Teste do mapa / NPCs / missoes nativos (Update 5).
// Le test_vectors_map.txt (gerado por u5-work/ref_model_map.py, o modelo
// Python transliterado da desmontagem) e confere que o C++ da os mesmos
// resultados que o modelo: parse do .mpd (geometria e full load),
// mapCheck/colisao, setMapView, tabelas de tile, parse de quest.gdt,
// conclusao de missao (todos os tipos), passos de monstro/item,
// titulos do endupQuest, parse do npc.gdt, createOneNPC e flags.
// Uso: ./destinia_map_test [test_vectors_map.txt]
// Sem argumento roda os vetores embutidos. Com o arquivo, roda tambem
// o diferencial completo (474 casos). Sai 0 se tudo passar; imprime os
// casos divergentes e sai 1.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "destinia_map.h"

using namespace destinia;

static int failures = 0;
static int checks = 0;
static int cases = 0;

static void check(bool ok, const std::string &what) {
    ++checks;
    if (!ok) {
        ++failures;
        std::cout << "FALHA: " << what << "\n";
    }
}

static int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static std::vector<uint8_t> hexBytes(const std::string &s) {
    std::vector<uint8_t> out;
    if (s == "-") return out;
    for (size_t i = 0; i + 1 < s.size(); i += 2) {
        const int hi = hexVal(s[i]);
        const int lo = hexVal(s[i + 1]);
        if (hi < 0 || lo < 0) break;
        out.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    return out;
}

static std::vector<int> csvInts(const std::string &s) {
    std::vector<int> out;
    if (s == "-") return out;
    std::stringstream ss(s);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        if (!tok.empty()) out.push_back(std::stoi(tok));
    }
    return out;
}

// Grupos separados por ';', cada um com ints separados por ','.
static std::vector<std::vector<int>> semiCsv(const std::string &s) {
    std::vector<std::vector<int>> out;
    if (s == "-") return out;
    std::stringstream ss(s);
    std::string grp;
    while (std::getline(ss, grp, ';')) {
        out.push_back(csvInts(grp));
    }
    return out;
}

static QuestRecord makeQuest(int kind, int required, int targetId,
                             uint32_t progress) {
    QuestRecord q;
    q.raw.fill(0);
    q.raw[0x04] = static_cast<uint8_t>(kind & 0xFF);
    q.raw[0x05] = static_cast<uint8_t>((kind >> 8) & 0xFF);
    q.raw[0x06] = static_cast<uint8_t>(required & 0xFF);
    q.raw[0x07] = static_cast<uint8_t>((required >> 8) & 0xFF);
    q.raw[0x08] = static_cast<uint8_t>(targetId & 0xFF);
    q.raw[0x09] = static_cast<uint8_t>((targetId >> 8) & 0xFF);
    q.progress = progress;
    return q;
}

static void runLine(const std::string &line, int lineno) {
    std::istringstream in(line);
    std::string kw;
    if (!(in >> kw)) return;
    ++cases;
    const std::string tag = "linha " + std::to_string(lineno) + " (" + kw + ")";
    if (kw == "MAPCHECK") {
        int w = 0, h = 0, x = 0, y = 0, exp = 0;
        std::string hex;
        in >> w >> h >> hex >> x >> y >> exp;
        MapData m;
        m.width = static_cast<int16_t>(w);
        m.height = static_cast<int16_t>(h);
        m.total = static_cast<int16_t>(w * h);
        m.layers[3] = hexBytes(hex);
        check(mapCheck(m, x, y) == exp,
              tag + ": mapCheck(" + std::to_string(x) + "," +
                  std::to_string(y) + ") esperava " + std::to_string(exp));
    } else if (kw == "SETVIEW") {
        int x = 0, y = 0, sw = 0, sh = 0, mw = 0, mh = 0, ex = 0, ey = 0;
        in >> x >> y >> sw >> sh >> mw >> mh >> ex >> ey;
        int32_t cx = 0, cy = 0;
        setMapView(x, y, sw, sh, mw, mh, cx, cy);
        check(cx == ex && cy == ey,
              tag + ": setMapView deu (" + std::to_string(cx) + "," +
                  std::to_string(cy) + "), esperava (" +
                  std::to_string(ex) + "," + std::to_string(ey) + ")");
    } else if (kw == "TILETAB") {
        std::string dimstr, exChip, exSy, exSx;
        int total = 0;
        in >> dimstr >> total >> exChip >> exSy >> exSx;
        std::vector<TileSetDim> dims;
        for (const std::string &p : [&] {
                 std::vector<std::string> v;
                 std::stringstream ss(dimstr);
                 std::string t;
                 while (std::getline(ss, t, ',')) v.push_back(t);
                 return v;
             }()) {
            const size_t colon = p.find(':');
            TileSetDim d;
            d.widthPx = static_cast<uint16_t>(std::stoi(p.substr(0, colon)));
            d.heightPx =
                static_cast<uint16_t>(std::stoi(p.substr(colon + 1)));
            dims.push_back(d);
        }
        uint8_t chip[256] = {}, sy[256] = {}, sx[256] = {};
        const int32_t got = fillTileTables(dims.data(), dims.size(), chip,
                                           sy, sx);
        check(got == total,
              tag + ": total " + std::to_string(got) + ", esperava " +
                  std::to_string(total));
        const std::vector<uint8_t> eChip = hexBytes(exChip);
        const std::vector<uint8_t> eSy = hexBytes(exSy);
        const std::vector<uint8_t> eSx = hexBytes(exSx);
        bool ok = got == total &&
                  static_cast<int>(eChip.size()) == total &&
                  static_cast<int>(eSy.size()) == total &&
                  static_cast<int>(eSx.size()) == total;
        for (int i = 0; ok && i < total; ++i) {
            ok = chip[i] == eChip[i] && sy[i] == eSy[i] && sx[i] == eSx[i];
        }
        check(ok, tag + ": tabelas de tile divergentes");
    } else if (kw == "MPD") {
        std::string hex, randstr, priorstr;
        int full = 0, limit = 0, game4884 = 0;
        in >> hex >> full >> limit >> game4884 >> randstr >> priorstr;
        std::string toks[24];
        for (int i = 0; i < 24; ++i) in >> toks[i];
        const std::vector<uint8_t> data = hexBytes(hex);
        const std::vector<int> rands = csvInts(randstr);
        std::vector<uint16_t> r16;
        for (int v : rands) r16.push_back(static_cast<uint16_t>(v));
        const std::vector<uint8_t> prior = hexBytes(priorstr);
        MapData m;
        const bool ok = parseMpd(
            data.data(), data.size(), full != 0,
            static_cast<uint16_t>(limit), static_cast<uint16_t>(game4884),
            r16.empty() ? nullptr : r16.data(), r16.size(),
            prior.empty() ? nullptr : prior.data(), m);
        check(ok, tag + ": parseMpd falhou");
        if (!ok) return;
        bool same = true;
        same = same && m.width == std::stoi(toks[0]);
        same = same && m.height == std::stoi(toks[1]);
        same = same && m.total == std::stoi(toks[2]);
        same = same && m.countA == std::stoi(toks[3]);
        same = same && m.countB == std::stoi(toks[4]);
        same = same && m.listA == hexBytes(toks[5]);
        same = same && m.listB == hexBytes(toks[6]);
        for (int l = 0; l < 4; ++l) {
            same = same && m.layers[l] == hexBytes(toks[7 + l]);
        }
        same = same && m.warpCount == std::stoi(toks[11]);
        same = same && m.warpBytes == hexBytes(toks[12]);
        same = same && m.byte2ca == std::stoi(toks[13]);
        same = same && m.byte2cb == std::stoi(toks[14]);
        same = same && m.countD == std::stoi(toks[15]);
        {
            const std::vector<std::vector<int>> d = semiCsv(toks[16]);
            same = same && d.size() == m.entriesD.size();
            for (size_t i = 0; same && i < d.size(); ++i) {
                const MapEntryD &e = m.entriesD[i];
                same = d[i].size() == 7 && d[i][0] == e.b0 &&
                       d[i][1] == e.b1 && d[i][2] == e.b2 &&
                       d[i][3] == e.b3 && d[i][4] == e.v45 &&
                       d[i][5] == e.b6 && d[i][6] == e.b7;
            }
        }
        same = same && m.countE == std::stoi(toks[17]);
        {
            const std::vector<std::vector<int>> e = semiCsv(toks[18]);
            same = same && e.size() == m.entriesE.size();
            for (size_t i = 0; same && i < e.size(); ++i) {
                same = e[i].size() == 5;
                for (int k = 0; same && k < 5; ++k) {
                    same = e[i][k] == m.entriesE[i][k];
                }
            }
        }
        same = same && m.npcCount == static_cast<uint32_t>(std::stoi(toks[19]));
        {
            const std::vector<std::vector<int>> npc = semiCsv(toks[20]);
            same = same && npc.size() == m.npcSpawns.size();
            for (size_t i = 0; same && i < npc.size(); ++i) {
                same = npc[i].size() == 4 &&
                       npc[i][0] == m.npcSpawns[i].gdtIndex &&
                       npc[i][1] == m.npcSpawns[i].posX &&
                       npc[i][2] == m.npcSpawns[i].posY &&
                       npc[i][3] == m.npcSpawns[i].typeByte;
            }
        }
        {
            const std::vector<int> soa = csvInts(toks[21]);
            same = same && soa.size() == 12;
            for (int i = 0; same && i < 12; ++i) {
                same = soa[i] == m.soa[i / 4][i % 4];
            }
        }
        same = same && m.monsterCount == static_cast<uint32_t>(std::stoi(toks[22]));
        {
            const std::vector<std::vector<int>> mon = semiCsv(toks[23]);
            same = same && mon.size() == m.monsterSpawns.size();
            for (size_t i = 0; same && i < mon.size(); ++i) {
                const MonsterSpawn &s = m.monsterSpawns[i];
                same = mon[i].size() == 6 && mon[i][0] == s.field8 &&
                       mon[i][1] == s.fieldA && mon[i][2] == s.field10 &&
                       mon[i][3] == s.fieldE && mon[i][4] == s.posX &&
                       mon[i][5] == s.posY;
            }
        }
        check(same, tag + ": MapData divergente do modelo");
    } else if (kw == "MPDTRUNC") {
        std::string hex;
        int exp = 0;
        in >> hex >> exp;
        const std::vector<uint8_t> data = hexBytes(hex);
        MapData m;
        const bool ok = parseMpd(data.data(), data.size(), false, 10, 0,
                                 nullptr, 0, nullptr, m);
        check((ok ? 1 : 0) == exp,
              tag + ": parse truncado devia " +
                  std::string(exp ? "passar" : "falhar"));
    } else if (kw == "QUEST") {
        std::string hex;
        int hdr = 0, qid = 0;
        uint32_t uid = 0, exp = 0;
        int kind = 0, req = 0, tgt = 0, gold = 0, rew = 0;
        in >> hex >> hdr >> qid >> uid >> kind >> req >> tgt >> exp >>
            gold >> rew;
        const std::vector<uint8_t> fb = hexBytes(hex);
        QuestRecord q;
        const bool ok = parseQuestRecord(fb.data(), fb.size(),
                                         static_cast<uint32_t>(hdr),
                                         static_cast<uint16_t>(qid), q);
        check(ok, tag + ": parseQuestRecord falhou");
        if (!ok) return;
        check(q.uid() == uid && q.kind() == kind &&
                  q.required() == req && q.targetId() == tgt &&
                  q.expReward() == exp && q.goldBonus() == gold &&
                  q.rewardItemIdx() == rew && q.progress == 0,
              tag + ": campos do registro divergentes");
    } else if (kw == "QUESTBAD") {
        std::string hex;
        int hdr = 0, qid = 0, exp = 0;
        in >> hex >> hdr >> qid >> exp;
        const std::vector<uint8_t> fb = hexBytes(hex);
        QuestRecord q;
        const bool ok = parseQuestRecord(fb.data(), fb.size(),
                                         static_cast<uint32_t>(hdr),
                                         static_cast<uint16_t>(qid), q);
        check((ok ? 1 : 0) == exp,
              tag + ": parse fora da faixa devia falhar");
    } else if (kw == "QCOMPLETE") {
        int kind = 0, req = 0, prog = 0, pa = 0, pc = 0, bag = 0, ret = 0;
        uint32_t eprog = 0;
        in >> kind >> req >> prog >> pa >> pc >> bag >> ret >> eprog;
        QuestRecord q = makeQuest(kind, req, 7, static_cast<uint32_t>(prog));
        const int got = checkQuestComplete(q, pa, pc,
                                           static_cast<uint32_t>(bag));
        check(got == ret && q.progress == eprog,
              tag + ": checkQuestComplete deu " + std::to_string(got) +
                  "/progresso " + std::to_string(q.progress) +
                  ", esperava " + std::to_string(ret) + "/" +
                  std::to_string(eprog));
    } else if (kw == "QMONSTER") {
        int kind = 0, req = 0, prog = 0, tgt = 0, mon = 0, em = 0, et = 0,
            ec = 0;
        uint32_t eprog = 0;
        in >> kind >> req >> prog >> tgt >> mon >> em >> et >> ec >> eprog;
        QuestRecord q = makeQuest(kind, req, tgt, static_cast<uint32_t>(prog));
        const QuestStepOutcome o = checkQuestMonsterStep(
            q, static_cast<int16_t>(mon));
        check((o.matched ? 1 : 0) == em &&
                  (o.showTaskMsg ? 1 : 0) == et &&
                  (o.showCompleteMsg ? 1 : 0) == ec &&
                  q.progress == eprog,
              tag + ": passo de monstro divergente");
    } else if (kw == "QITEM") {
        int kind = 0, req = 0, prog = 0, tgt = 0, item = 0, bag = 0, em = 0,
            et = 0, ec = 0;
        uint32_t eprog = 0;
        in >> kind >> req >> prog >> tgt >> item >> bag >> em >> et >>
            ec >> eprog;
        QuestRecord q = makeQuest(kind, req, tgt, static_cast<uint32_t>(prog));
        const QuestStepOutcome o = checkQuestItemStep(
            q, static_cast<uint16_t>(item), static_cast<uint32_t>(bag));
        check((o.matched ? 1 : 0) == em &&
                  (o.showTaskMsg ? 1 : 0) == et &&
                  (o.showCompleteMsg ? 1 : 0) == ec &&
                  q.progress == eprog,
              tag + ": passo de item divergente");
    } else if (kw == "QTITLES") {
        uint32_t total = 0;
        std::string flags, awards;
        in >> total >> flags >> awards;
        std::array<uint32_t, 7> fl{};
        const std::vector<int> f = csvInts(flags);
        for (size_t i = 0; i < f.size() && i < 7; ++i) {
            fl[i] = static_cast<uint32_t>(f[i]);
        }
        const std::array<bool, 7> got = endupQuestTitleAwards(total, fl);
        const std::vector<int> exp = csvInts(awards);
        bool ok = exp.size() == 7;
        for (size_t i = 0; ok && i < 7; ++i) {
            ok = (got[i] ? 1 : 0) == exp[i];
        }
        check(ok, tag + ": titulos do endupQuest divergentes");
    } else if (kw == "NPCDATA") {
        std::string hex, dlg;
        int hdr = 0, gidx = 0, npcId = 0, cnt = 0;
        in >> hex >> hdr >> gidx >> npcId >> cnt >> dlg;
        const std::vector<uint8_t> gdt = hexBytes(hex);
        NpcDef def;
        def.gdtIndex = static_cast<uint16_t>(gidx);
        const bool ok = loadNpcData(gdt.data(), gdt.size(),
                                    static_cast<uint32_t>(hdr), def);
        check(ok, tag + ": loadNpcData falhou");
        if (!ok) return;
        const std::vector<uint8_t> eDlg = hexBytes(dlg);
        bool same = def.npcId == npcId && def.dialogCount == cnt &&
                    eDlg.size() == static_cast<size_t>(cnt) * 10;
        for (int i = 0; same && i < cnt; ++i) {
            for (int k = 0; k < 10; ++k) {
                same = def.dialog[i][k] == eDlg[i * 10 + k];
            }
        }
        check(same, tag + ": registro do npc.gdt divergente");
    } else if (kw == "NPCONE") {
        uint32_t agd = 0, state = 0, eagd = 0, estate = 0;
        int dir = 0, edir = 0, ef74 = 0;
        in >> agd >> state >> dir >> eagd >> estate >> edir >> ef74;
        NpcDef def;
        createOneNpcLink(def, agd, state, static_cast<uint16_t>(dir));
        check(def.agdSlot == eagd && def.stateSlot == estate &&
                  def.direction == edir &&
                  def.field74 == static_cast<uint32_t>(ef74),
              tag + ": createOneNPC divergente");
    } else if (kw == "NPCFLAG") {
        int tb = 0, exp = 0;
        in >> tb >> exp;
        check(npcInteractionFlag(static_cast<uint8_t>(tb)) ==
                  static_cast<uint32_t>(exp),
              tag + ": flag de NPC divergente");
    } else if (kw == "QFILE") {
        int hard = 0, kor = 0;
        std::string exp;
        in >> hard >> kor >> exp;
        check(std::string(questFileName(hard != 0, kor != 0)) == exp,
              tag + ": nome do arquivo de missao divergente");
    } else {
        check(false, tag + ": tipo de vetor desconhecido");
    }
}

// Vetores fixos embutidos (primeiras linhas de test_vectors_map.txt,
// geradas por ref_model_map.py): o teste roda sozinho sem o arquivo;
// com o arquivo como argumento, roda tambem os 474 casos.
static const char *kEmbedded[] = {
    "MAPCHECK 3 2 000000000000 0 0 1",
    "MAPCHECK 3 2 000000000000 16 0 1",
    "MAPCHECK 3 2 000000000000 0 16 0",
    "MAPCHECK 3 2 000100000000 0 0 0",
    "MAPCHECK 3 2 010000000000 16 0 1",
    "MAPCHECK 3 2 000000000001 16 0 0",
    "MAPCHECK 3 2 000000000000 -1 0 0",
    "MAPCHECK 3 2 000000000000 32 0 0",
    "SETVIEW 100 100 240 320 20 20 0 0",
    "SETVIEW 0 0 240 320 20 20 0 0",
    "TILETAB 16:16,32:16 3 000101 000000 000001",
    "TILETAB 0:0,48:32 6 010101010101 000000010101 000102000102",
    "MPD 05010301010302003fb560e8657bdacea0de53bd8f614e60db861de8018b3c9eb005 0 10 0 - - 5 1 5 3 1 010302 00 3fb560e865 7bdacea0de 53bd8f614e 60db861de8 1 8b3c9e 176 5 0 - 0 - 0 - 0,0,0,0,0,0,0,0,0,0,0,0 0 -",
    "MPD 04010000141455c2a1872c5b2edc02744602ff3f031367cb14bde85c12df9d27022461bd6b6b4f14fb49c747c939ad011605c0ec4c020e0a0a0f0bb7050907091461b7632f2b7ba896712a5957c200 1 50 2 - - 4 1 4 0 0 - - 141455c2 a1872c5b 2edc0274 4602ff3f 3 1367cb14bde85c12df 157 39 2 36,97,189,0,27499,79,20;251,73,199,0,51527,57,173 1 22,5,192,236,76 0 - 183,43,150,89,99,123,113,87,47,168,42,194 0 -",
    "MPDTRUNC 04040101020300000000000000000000 0",
    "QUEST 49000000010000006400b1ea0b0300000e01010058002759e025f55ffa438ac74f5adc9c3e3edb676ebb790455690b1c65af39bcc443458d8e85de534d4d4daa46344683a68392965981dffca6d2a5e71e4da963e4f9b7420bed5baf506681c720ef74a16412af0df78c79c999dcc75ed3d036af653ea6328951b2b2b24a9a0045d53c5ff3ef2159e3c67d88a675a0a1fc17592d6ebc74c6188e1371d4d6d16614472683b08a1ce349e32013ee0100000000030001004904a41400000f0100005800e32591c25b612e79f35a15cd925ff8cff04f02dd080ac3351460aa9f02fbfae9ee04eb96272049669ee7406a27e8dfa3e28f0adc5f2eb9aa370dde9f9586cdb375c03b65f1479d9be5a5ef13753f593733ba3b21eb52472b34bbb460e5a700daeb811a15eb6515087432c195462c46dcf3a26a85063f43605840a47ebafefca1988004e424d7de308ff626207326a04a042fa77c34a11a010000030003002a00a2f7c6160000b30005005800c6000afa1a0abdf939d5258ac78651d2432ae2672852c69c7856f1d3008ff9010b567af0b52125398d80c7af0236ef922ca3be1731f0432a728ef12526769324929b50eb0d0d706a71a235428805d316c848b4fbbef46a8063498ecd29869ad5c5bc729040ec2fe1f726b8edf7792b5b6ffadd6c07e6a14b2f842f5cce46a16e0c41987065cb63322da8d46659ede06d48fd3a2f4494 0 0 73 1 0 100 779 270 1",
    "QUESTBAD 49000000010000006400b1ea0b0300000e01010058002759e025f55ffa438ac74f5adc9c3e3edb676ebb790455690b1c65af39bcc443458d8e85de534d4d4daa46344683a68392965981dffca6d2a5e71e4da963e4f9b7420bed5baf506681c720ef74a16412af0df78c79c999dcc75ed3d036af653ea6328951b2b2b24a9a0045d53c5ff3ef2159e3c67d88a675a0a1fc17592d6ebc74c6188e1371d4d6d16614472683b08a1ce349e32013ee0100000000030001004904a41400000f0100005800e32591c25b612e79f35a15cd925ff8cff04f02dd080ac3351460aa9f02fbfae9ee04eb96272049669ee7406a27e8dfa3e28f0adc5f2eb9aa370dde9f9586cdb375c03b65f1479d9be5a5ef13753f593733ba3b21eb52472b34bbb460e5a700daeb811a15eb6515087432c195462c46dcf3a26a85063f43605840a47ebafefca1988004e424d7de308ff626207326a04a042fa77c34a11a010000030003002a00a2f7c6160000b30005005800c6000afa1a0abdf939d5258ac78651d2432ae2672852c69c7856f1d3008ff9010b567af0b52125398d80c7af0236ef922ca3be1731f0432a728ef12526769324929b50eb0d0d706a71a235428805d316c848b4fbbef46a8063498ecd29869ad5c5bc729040ec2fe1f726b8edf7792b5b6ffadd6c07e6a14b2f842f5cce46a16e0c41987065cb63322da8d46659ede06d48fd3a2f4494 0 3 0",
    "QCOMPLETE 0 5 0 -1 3 0 0 0",
    "QCOMPLETE 1 5 10 0 0 10 1 10",
    "QCOMPLETE 3 5 10 0 0 10 1 5",
    "QCOMPLETE 5 5 10 0 0 10 1 10",
    "QMONSTER 0 3 0 7 7 0 0 0 0",
    "QMONSTER 2 3 2 7 8 0 0 0 2",
    "QITEM 0 3 0 7 7 0 0 0 0 0",
    "QITEM 0 3 2 7 8 3 0 0 0 2",
    "QTITLES 0 0,1,1,0,1,0,1 0,0,0,0,0,0,0",
    "QTITLES 29 1,0,0,0,0,0,0 0,1,1,0,0,0,0",
    "NPCDATA 597312654160091be80002003f27f1822c6b0e4389c58dd5d896bda336d4ccbe2e80e94f46654958b914aca1a7b0a333de6fc92150f4a09d88374db0c7c42e57f743e63596059f441d392633506a38a4c92952dd82917f3b60dc6c1b07000200725c286c3597749e4b128f71c6729a932728bf676ca1fefd35cb809f27a503fd7245194b291b021356eaa95ecd925240730e0e4e30cd1592fe9f1ecb68d5159533b70c778d4bcb1b3ece31cc516a0d888700020027a3724fff4fa3d198471febb29ad632f13469148e989636892a371a78114542c0f9ce9c58fb08446eebd4da050cad42ca0f4adf084f037812405aade2d14a6bace95f769f6f26f50a321f63c22f6dbf 8 0 232 2 3f27f1822c6b0e4389c58dd5d896bda336d4ccbe",
    "NPCONE 491456 492160 0 491456 492160 0 1",
    "NPCFLAG 1 1",
    "NPCFLAG 19 0",
    "QFILE 0 0 quest_en.gdt",
    "QFILE 0 1 quest.gdt",
    "QFILE 1 0 quest_hard_en.gdt",
    "QFILE 1 1 quest_hard.gdt",
};

int main(int argc, char **argv) {
    if (argc >= 2) {
        std::ifstream in(argv[1]);
        if (!in) {
            std::cout << "nao abriu " << argv[1] << "\n";
            return 1;
        }
        std::string line;
        int lineno = 0;
        while (std::getline(in, line)) {
            ++lineno;
            if (!line.empty()) runLine(line, lineno);
        }
    } else {
        int lineno = 0;
        for (const char *line : kEmbedded) {
            runLine(line, ++lineno);
        }
    }
    if (cases == 0) {
        std::cerr << "nenhum caso executado\n";
        return 2;
    }
    std::cout << "casos: " << cases << ", verificacoes: " << checks
              << ", falhas: " << failures << "\n";
    if (failures == 0) std::cout << "tudo certo\n";
    return failures == 0 ? 0 : 1;
}

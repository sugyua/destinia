#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace destinia_catalog {
struct Item {
  int id, level, classe, categoria;
  const char *nome, *tipo;
};
struct Line {
  std::string text;
  uint16_t color = 0xffff;
};
struct Rarity {
  const char *nome;
  uint16_t cor;
};
inline constexpr Rarity raridades[] = {{"COMUM", 0xffff},
                                       {"MAGICO", 0x07e0},
                                       {"RARO", 0x041f},
                                       {"EPICO", 0xbb9f},
                                       {"LENDARIO", 0xfc08}};
inline constexpr const char *classes[] = {"", "GUERREIRO", "ATIRADOR",
                                          "LADINO"};
inline constexpr Item itens[] = {
    {1001, 1, 1, 0, "ESPADA DE MADEIRA", "ESPADA CURTA"},
    {1002, 10, 1, 0, "ESPADA DE FERRO", "ESPADA LONGA"},
    {1003, 20, 1, 0, "ESPADA LARGA", "MONTANTE"},
    {1004, 35, 1, 0, "LAMINA BASTARDA", "ESPADA PESADA"},
    {1005, 50, 1, 0, "GLADIO DE ACO", "GLADIO"},
    {1006, 65, 1, 0, "MONTANTE REAL", "MONTANTE"},
    {1007, 80, 1, 0, "DESTRUIDORA DRACONICA", "LAMINA SAGRADA"},
    {1008, 100, 1, 0, "LAMINA DO DESTINO", "ARMA LENDARIA"},
    {2001, 1, 2, 0, "PISTOLA DE TREINO", "PISTOLA"},
    {2002, 10, 2, 0, "REVOLVER DE ACO", "REVOLVER"},
    {2003, 20, 2, 0, "PISTOLAS DUPLAS", "ARMA DUPLA"},
    {2004, 35, 2, 0, "CARABINA DE CACA", "CARABINA"},
    {2005, 50, 2, 0, "FUZIL DE PRECISAO", "FUZIL SNIPER"},
    {2006, 65, 2, 0, "CANHAO PORTATIL", "CANHAO PESADO"},
    {2007, 80, 2, 0, "CANHAO DO TROVAO", "ARMA ELETRICA"},
    {2008, 100, 2, 0, "JUIZO FINAL", "ARMA LENDARIA"},
    {3001, 1, 3, 0, "ADAGA GASTA", "ADAGA BASICA"},
    {3002, 10, 3, 0, "ADAGA DE ACO", "ADAGA AFIADA"},
    {3003, 20, 3, 0, "ESTILETE VELOZ", "ESTILETE"},
    {3004, 35, 3, 0, "GARRAS SOMBRIAS", "GARRAS DUPLAS"},
    {3005, 50, 3, 0, "LAMINAS GEMEAS", "ADAGAS GEMEAS"},
    {3006, 65, 3, 0, "ADAGA ESPECTRAL", "LAMINA ESPIRITUAL"},
    {3007, 80, 3, 0, "PRESA DA NOITE", "ADAGA TOXICA"},
    {3008, 100, 3, 0, "BEIJO DA MORTE", "ARMA LENDARIA"},
    {1101, 1, 1, 1, "TUNICA DE RECRUTA", "ARMADURA LEVE"},
    {1102, 10, 1, 1, "COTA DE FERRO", "ARMADURA DE MALHA"},
    {1103, 20, 1, 1, "PEITORAL DE ACO", "PLACAS DE ACO"},
    {1104, 35, 1, 1, "ARMADURA DE INFANTARIA", "PLACAS REFORCADAS"},
    {1105, 50, 1, 1, "PLACAS DO COMANDANTE", "ARMADURA PESADA"},
    {1106, 65, 1, 1, "ARMADURA REAL", "ARMADURA GUARDIANA"},
    {1107, 80, 1, 1, "CARAPACA DRACONICA", "ESCAMAS DRACONICAS"},
    {1108, 100, 1, 1, "ARMADURA DO DESTINO", "ARMADURA LENDARIA"},
    {2101, 1, 2, 1, "TRAJE DE CACADOR", "COURO BASICO"},
    {2102, 10, 2, 1, "GIBAO DE COURO", "COURO TRATADO"},
    {2103, 20, 2, 1, "COLETE DO ATIRADOR", "COURO REFORCADO"},
    {2104, 35, 2, 1, "JAQUETA BALISTICA", "COURO PESADO"},
    {2105, 50, 2, 1, "COLETE DO RANGER", "CAMUFLAGEM TATICA"},
    {2106, 65, 2, 1, "ARMADURA DE CACA REAL", "VESTIMENTA NOBRE"},
    {2107, 80, 2, 1, "MANTO DO TROVAO", "COURO ELEMENTAL"},
    {2108, 100, 2, 1, "CARAPACA DO JUIZO", "TRAJE LENDARIO"},
    {3101, 1, 3, 1, "ROUPAS VELHAS", "TECIDO GASTO"},
    {3102, 10, 3, 1, "TUNICA DE COURO", "COURO LEVE"},
    {3103, 20, 3, 1, "TRAJE SOMBRIO", "TECIDO SOMBRIO"},
    {3104, 35, 3, 1, "COLETE DO ESPIAO", "COURO FURTIVO"},
    {3105, 50, 3, 1, "MANTO DO ASSASSINO", "VESTES NOTURNAS"},
    {3106, 65, 3, 1, "TUNICA ESPECTRAL", "TECIDO ESPIRITUAL"},
    {3107, 80, 3, 1, "VESTES DO VAZIO", "SOMBRA TOXICA"},
    {3108, 100, 3, 1, "MANTO DA MORTE", "VESTIMENTA LENDARIA"},
};
inline constexpr int count() { return sizeof(itens) / sizeof(Item) * 5; }
inline const Item *itemAt(int index) {
  return index >= 0 && index < 48 ? &itens[index] : nullptr;
}
inline std::vector<int> filter(int classe, int categoria) {
  std::vector<int> result;
  for (int i = 0; i < 48; ++i)
    if (itens[i].classe == classe && itens[i].categoria == categoria)
      result.push_back(i);
  return result;
}
inline std::vector<Line> detail(int index) {
  auto item = itemAt(index);
  if (!item)
    return {};
  std::vector<Line> lines = {{item->nome, 0xfc08},
                             {item->tipo},
                             {classes[item->classe]},
                             {"NV MINIMO " + std::to_string(item->level)}};
  for (auto r : raridades)
    lines.push_back({r.nome, r.cor});
  for (auto text : {"DROP DE MONSTROS NO NIVEL DO ITEM",
                    "ELITE E CHEFE: SO RARO OU SUPERIOR",
                    "RARIDADE SOBE COM O NIVEL DO MONSTRO",
                    "VEJA O CODEX P/ MONSTRO E LOCAL"})
    lines.push_back({text});
  return lines;
}
struct BossDrop {
  int species;
  const char *nome, *descricao;
};
inline constexpr BossDrop chefes[] = {
    {100, "CORACAO DE PEDRA ANCESTRAL",
     "RELIQUIA FOSSILIZADA; REFORCA DEFESA E VITALIDADE."},
    {101, "MANTO DAS SOMBRAS DE DEFCAN",
     "MANTO ETEREO QUE AMPLIA AGILIDADE E EVASAO."},
    {102, "PRESA VENENOSA DE SALAS",
     "PRESA VENENOSA QUE AMPLIA DANO E CHANCE CRITICA."},
    {103, "OLHO DO VAZIO DE DEFCAN",
     "FRAGMENTO DIMENSIONAL QUE AMPLIA PODER MAGICO."},
    {104, "LAMINA ESPECTRAL DE SILETH",
     "LAMINA ESPECTRAL QUE AMPLIA DANO CRITICO."},
    {105, "NUCLEO DE FURIA DE TAMUR",
     "NUCLEO DE TAMUR QUE CONVERTE DANO EM VITALIDADE."},
    {106, "COROA IMPERIAL DE KAISER",
     "COROA DE KAISER QUE FORTALECE TODOS OS ATRIBUTOS."},
    {107, "CHIFRE DEMONIACO DE BARAMOS",
     "CHIFRE DE BARAMOS FORJADO NO INFERNO."},
    {108, "ALMA ARDENTE DE DIABLO",
     "CHAMA DE DIABLO: PODER DESTRUTIVO INIGUALAVEL."},
    {109, "MAGMA PRIMORDIAL DO GUARDIAO",
     "MAGMA DO GUARDIAO: FORTALECE DEFESA E VITALIDADE."},
};
inline const BossDrop *findBossDrop(int species) {
  for (auto &drop : chefes)
    if (drop.species == species)
      return &drop;
  return nullptr;
}
} // namespace destinia_catalog

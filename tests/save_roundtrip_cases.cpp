// DES-11: round-trip completo de save com fixture sintetica (<100 KB).
// Processo "write" grava pela mesma camada que o host usa (SaveTransaction
// para os saveN.dat opacos do ARM + stores dos sidecars) e encerra;
// processo "read" reabre a pasta, recupera o journal e compara byte a byte
// e campo a campo com o estado esperado da geracao. Nenhum save real.
#include "../common/progression_store.h"
#include "../common/survival_store.h"
#include "../common/loot_economy_store.h"
#include "../common/inventory_protection_store.h"
#include <cassert>
#include <iostream>
using namespace destinia;

static std::string nativeBytes(int slot, int generation) {
  const size_t size = slot == 0 ? 8192 : 4096;
  std::string data(size, '\0');
  uint32_t state = 0x9e3779b9u ^ uint32_t(slot * 131 + generation * 17);
  for (size_t i = 0; i < size; ++i) {
    state = state * 1664525u + 1013904223u;
    data[i] = char((state >> 24) & 0xff);
  }
  data[0] = '\0'; data[1] = char(0xff); data[size - 1] = char(generation);
  return data;
}
static progression::Ledger progressionFor(int generation) {
  progression::Ledger ledger;
  ledger.mode = progression::Mode::Expanded;
  ledger.characters.emplace(3, progression::Character{
      progression::xpToReachLevel(120) + 4567,
      uint32_t(generation), progression::Difficulty::Abissal});
  ledger.characters.emplace(0, progression::Character{
      progression::xpToReachLevel(42), 0, progression::Difficulty::Normal});
  return ledger;
}
static survival::Ledger survivalFor(int generation) {
  survival::Ledger ledger;
  auto& slot = ledger.slots[3];
  slot.bestWave = generation == 1 ? 25 : 31;
  slot.completions = 1; slot.totalKills = generation == 1 ? 640 : 902;
  slot.bestTimeSeconds = 754; slot.survivalScore = 48210;
  slot.pendingGold = 1200; slot.pendingCrystals = 3; slot.titleUnlocked = true;
  return ledger;
}
static LootEconomyState lootFor(int generation) {
  LootEconomyState state;
  state.lastTimestamp = 1700000000 + generation;
  state.totalOfflineCashAwarded = 350;
  state.totalMissionCashAwarded = generation == 1 ? 200 : 450;
  state.recordBossKill(3, 104);
  if (generation == 2) state.recordBossKill(3, 104);
  state.completedMissions.insert({3, "missao-sintetica-1"});
  if (generation == 2) state.completedMissions.insert({3, "missao-sintetica-2"});
  return state;
}
static InventoryProtection protectionFor(int generation) {
  InventoryProtection protection;
  protection.select(3);
  std::array<uint8_t, 20> first{}; first.fill(0xab);
  assert(protection.toggle(7, first));
  if (generation == 2) {
    std::array<uint8_t, 20> second{}; second.fill(0xcd);
    assert(protection.toggle(9, second));
  }
  return protection;
}
static void writeNative(SaveTransaction& tx, const fs::path& path,
                        const std::string& data) {
  FILE* file = tx.open(path, "wb");
  assert(file);
  assert(std::fwrite(data.data(), 1, data.size(), file) == data.size());
  assert(tx.close(file) == 0);
}
static std::string readNative(SaveTransaction& tx, const fs::path& path) {
  FILE* file = tx.open(path, "rb");
  assert(file);
  std::string data;
  char buffer[1024];
  size_t count;
  while ((count = std::fread(buffer, 1, sizeof(buffer), file)) > 0)
    data.append(buffer, count);
  assert(std::ferror(file) == 0);
  assert(tx.close(file) == 0);
  return data;
}
int main(int argc, char** argv) {
  assert(argc == 4);
  const std::string mode = argv[1];
  const fs::path dir = argv[2];
  const int generation = std::stoi(argv[3]);
  assert(generation == 1 || generation == 2);
  fs::create_directories(dir);
  SaveTransaction tx;
  tx.configure(dir);
  tx.recover();
  if (mode == "write") {
    tx.begin();
    writeNative(tx, dir / "save0.dat", nativeBytes(0, generation));
    writeNative(tx, dir / "save1.dat", nativeBytes(1, generation));
    tx.finish(true);
    const std::optional<std::string> previousProgression =
        generation == 1 ? std::nullopt : progression::readText(dir);
    progression::save(dir, progressionFor(generation), AtomicSaveOps{},
                      previousProgression);
    const std::optional<std::string> previousSurvival =
        generation == 1 ? std::nullopt : survival::readText(dir);
    survival::save(dir, survivalFor(generation), AtomicSaveOps{},
                   previousSurvival);
    saveLootEconomy(dir, lootFor(generation));
    saveInventoryProtection(dir, protectionFor(generation));
    std::cout << "SAVE_ROUNDTRIP_WRITE_OK " << generation << "\n";
    return 0;
  }
  assert(mode == "read");
  assert(readNative(tx, dir / "save0.dat") == nativeBytes(0, generation));
  assert(readNative(tx, dir / "save1.dat") == nativeBytes(1, generation));
  const auto progression = progression::load(dir, progression::Mode::Expanded);
  assert(progression);
  assert(progression::encode(*progression) ==
         progression::encode(progressionFor(generation)));
  assert(progression->characters.at(3).ngCycle == uint32_t(generation));
  const auto survival = survival::load(dir);
  assert(survival);
  assert(survival::encode(*survival) ==
         survival::encode(survivalFor(generation)));
  LootEconomyState loot;
  loadLootEconomy(dir, loot);
  assert(loot.encode() == lootFor(generation).encode());
  assert(loot.getBossKillCount(3, 104) == generation);
  InventoryProtection protection;
  loadInventoryProtection(dir, protection);
  assert(protection.encode() == protectionFor(generation).encode());
  std::cout << "SAVE_ROUNDTRIP_READ_OK " << generation << "\n";
  return 0;
}

"""DES-11: salvar -> fechar o processo -> carregar -> comparar.

Fixture 100% sintetica gerada pelo caso C++ (save0/save1.dat opacos +
sidecars de progressao, survival, economia e protecao de inventario),
gravada pela mesma camada do host (SaveTransaction + stores). Nenhum
save real e lido. Total da pasta precisa ficar abaixo de 100 KB.
"""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
EXPECTED_FILES = {
    "save0.dat", "save1.dat", "progression-v1.txt", "survival-v1.txt",
    "economy-v1.txt", "inventory-protect-v1.txt",
}
ALLOWED_EXTRA = {"progression-v1.lock", "survival-v1.lock"}


class SaveRoundtripTests(unittest.TestCase):
    def test_save_close_load_compare_two_generations(self):
        self.assertIsNotNone(shutil.which("g++"), "g++ must be on PATH")
        with tempfile.TemporaryDirectory(prefix="destinia-roundtrip-") as temp:
            base = Path(temp)
            binary = base / ("cases.exe" if os.name == "nt" else "cases")
            built = subprocess.run(
                ["g++", "-std=c++17", "-O2", "-Wall", "-Wextra",
                 str(ROOT / "tests/save_roundtrip_cases.cpp"), "-o", str(binary)],
                capture_output=True, text=True, timeout=120)
            self.assertEqual(built.returncode, 0, built.stderr)
            save = base / "partida"
            for generation in (1, 2):
                # Cada etapa e um processo separado: gravar, fechar,
                # reabrir e comparar com o estado esperado da geracao.
                for mode, marker in (("write", "SAVE_ROUNDTRIP_WRITE_OK"),
                                     ("read", "SAVE_ROUNDTRIP_READ_OK")):
                    run = subprocess.run(
                        [str(binary), mode, str(save), str(generation)],
                        capture_output=True, text=True, timeout=60)
                    self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
                    self.assertIn(f"{marker} {generation}", run.stdout)
                self.assertFalse((base / "partida.transaction").exists(),
                                 "journal nao pode sobrar apos o round-trip")
                names = {p.name for p in save.iterdir() if p.is_file()}
                self.assertTrue(EXPECTED_FILES <= names, names)
                self.assertTrue(names <= EXPECTED_FILES | ALLOWED_EXTRA, names)
                total = sum(p.stat().st_size for p in save.iterdir() if p.is_file())
                self.assertLess(total, 100_000, f"fixture com {total} bytes")


if __name__ == "__main__":
    unittest.main()

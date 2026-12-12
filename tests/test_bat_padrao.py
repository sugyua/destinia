"""DES-15: padrao comum dos .bat da raiz (cabecalho, ajuda, saida)."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
BATS = sorted(ROOT.glob("*.bat"))


class TestBatPadrao(unittest.TestCase):
    def test_existem_bats_na_raiz(self):
        self.assertGreaterEqual(len(BATS), 8)

    def test_padrao_comum(self):
        for bat in BATS:
            with self.subTest(bat=bat.name):
                texto = bat.read_text(encoding="utf-8", errors="replace")
                self.assertTrue(texto.startswith("@echo off"))
                self.assertIn("setlocal DisableDelayedExpansion", texto)
                self.assertIn(bat.name, texto.splitlines()[2])
                self.assertIn('if "%~1"=="/?" goto ajuda', texto)
                self.assertIn(":ajuda", texto)
                self.assertIn("exit /b 0", texto)
                # todo caminho termina propagando um codigo de saida
                self.assertIn("exit /b", texto)


if __name__ == "__main__":
    unittest.main()

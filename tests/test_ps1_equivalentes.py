"""DES-16: equivalentes .ps1 de Compilar/Testar espelham os .bat (DES-15)."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
PARES = ["Compilar Destinia", "Testar Destinia"]


class TestPs1Equivalentes(unittest.TestCase):
    def test_ps1_existem_com_cabecalho_e_ajuda(self):
        for nome in PARES:
            with self.subTest(nome=nome):
                ps1 = ROOT / (nome + ".ps1")
                self.assertTrue(ps1.is_file(), ps1)
                texto = ps1.read_text(encoding="utf-8")
                self.assertIn(nome + ".ps1", texto.splitlines()[1])
                for ajuda in ("'/?'", "'-h'", "'--help'"):
                    self.assertIn(ajuda, texto)
                self.assertIn("exit 0", texto)
                self.assertIn("exit 1", texto)
                self.assertIn("exit $Result", texto)

    def test_mensagens_e_alvos_iguais_aos_bat(self):
        for nome in PARES:
            with self.subTest(nome=nome):
                bat = (ROOT / (nome + ".bat")).read_text(encoding="utf-8", errors="replace")
                ps1 = (ROOT / (nome + ".ps1")).read_text(encoding="utf-8")
                # toda linha 'echo <texto>' do .bat (sem variaveis) aparece no .ps1
                for linha in bat.splitlines():
                    linha = linha.strip()
                    if linha.startswith("echo ") and "%" not in linha and linha != "echo.":
                        self.assertIn(linha[5:], ps1, linha)

    def test_compilar_chama_o_mesmo_script_e_alvos(self):
        ps1 = (ROOT / "Compilar Destinia.ps1").read_text(encoding="utf-8")
        for trecho in ("compile_windows.sh", "DESTINIA_MSYS2_ROOT", "UCRT64",
                       "'host_zoom'", "'host'", "'ambos'", "exit 2"):
            self.assertIn(trecho, ps1)

    def test_testar_repassa_argumentos_ao_test_suite(self):
        ps1 = (ROOT / "Testar Destinia.ps1").read_text(encoding="utf-8")
        for trecho in ("diagnostico\\test_suite.ps1", "scripts\\shared_saves.ps1",
                       "-Mode Camera", "@args", "exit 2"):
            self.assertIn(trecho, ps1)


if __name__ == "__main__":
    unittest.main()

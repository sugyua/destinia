# Teste IPA no Windows: OpenFruit x NXNativeWindows

Data: 2026-12-07
PC: PC, usuário pc\sugya, IP Tailscale 100.108.92.19
SSH: funcionou, teste `hostname; whoami` devolveu PC e pc\sugya.
Pasta de teste no PC: C:\Users\sugya\test-ipa

## O que foi testado

### 1. Ligação com o PC

- Comando: teste SSH com `hostname; whoami`.
- Resultado: passou. PC respondeu PC e pc\sugya.
- Tailscale: Connected, PC visível na rede.

### 2. Clone dos 2 repositórios

- Comando: criar C:\Users\sugya\test-ipa e clonar os 2 repos públicos.
- Resultado: passou.
  - `openfruit` — https://github.com/ssilvestri15/openfruit.git — clonado.
  - `nxnativewindows` — https://github.com/zenvyzenshiro/NXNativeWindows.git — clonado, 2166 arquivos.
- Pastas no PC: C:\Users\sugya\test-ipa\openfruit e C:\Users\sugya\test-ipa\nxnativewindows.

## Teste retomado com permissão fresca — 2026-12-07 03:05

Marcio disse "Sim, entendi o risco e pode rodar" em 2026-12-07 03:05, depois do aviso em palavras simples de que rodar esses scripts pode executar código no PC dele. Com esse sim, o agente principal rodou os passos abaixo direto, sem subagente. Nada foi mexido no Destinia, nada publicado no GitHub, nenhum Apple ID, senha, certificado ou pagamento usado, nenhum dinheiro gasto.

### OpenFruit — build.ps1

- Comando: `cd C:\Users\sugya\test-ipa\openfruit; .\openfruit\windows\build.ps1 -WithTests`
- Resultado: falhou rápido. Mensagem: "clang-cl.exe is required to build the native engine."
- Ou seja: o OpenFruit não está pronto para rodar no PC como está. Falta o compilador C++ da Microsoft / LLVM. No PC tem Git e Python 3.11, mas não tem cmake nem clang-cl no PATH. Tem pasta Visual Studio com Installer/Shared/18, mas o build não achou o clang-cl.
- Não rodei `bootstrap`, `doctor` nem `--version`, porque sem o build o executável `openfruit.exe` ainda não existe.

### NXNativeWindows — doctor.py

- Comando: `cd C:\Users\sugya\test-ipa\nxnativewindows; python win\doctor.py`
- Resultado: rodou e devolveu a lista. Passou: Windows, Python 3.11.9, capstone, .NET SDK 10.0.401, DLL de shader, fonte Arial.
- Faltam 10 itens obrigatórios:
  - módulos Python: lz4, fontTools, pillow (opcional), backports.zstd
  - LLVM clang 20+ e ld64.lld (linker Mach-O)
  - iPhoneOS SDK 26+ (vem do Xcode.xip, download da Apple com Apple ID)
  - Metal compiler para iphoneos e macosx (Metal Developer Tools for Windows, download da Apple)
  - spirv-cross (Vulkan SDK)
  - zstd
  - glslangValidator (opcional, só para jogos OpenGL)
- Ou seja: o NXNative também não está pronto para montar nada no PC como está. Falta instalar o toolchain inteiro e baixar o SDK da Apple, vários GB, com login Apple.

### O que NÃO foi testado ainda

- Nenhum build real de IPA, em nenhum dos dois. Para isso falta instalar as ferramentas acima e baixar o SDK da Apple, com login Apple. Não baixei nem loguei.
- Nenhum build do Destinia com esses tools. O teste foi só de checagem, não de montagem.

## O que dá para comparar só com a leitura pública dos projetos

Isso aqui vem da página pública dos 2 projetos no GitHub, lida pelo navegador, sem rodar nada no PC.

### OpenFruit — ssilvestri15/openfruit

- O que diz ser: ferramenta open-source que traz a compilação de iOS para o Windows, com Swift, Objective-C, SwiftPM, ligação Mach-O e montagem de IPA.
- O que diz que já faz: compila projetos Swift controlados para iOS ARM64, gera binário Mach-O, resolve dependências SwiftPM, produz IPA direto no Windows e instala no iPhone ligado.
- Exemplos que diz ter testado: CampUS (SwiftUI simples), Delta, VLC para iOS, Swiftfin e Nextcloud.
- Requisitos que pede: Windows 10 ou 11 x64, Git, Visual Studio Build Tools com C++ e CMake (só para compilar o OpenFruit do código), app Apple Devices ou iTunes para instalar no iPhone por USB. O Swift e o LLVM são instalados pelo `bootstrap`; o SDK do iOS é baixado da Apple com conta de desenvolvedor da Apple na primeira vez que um build precisar dele.
- Limitações que ele mesmo lista: ainda é experimental, nem produção, apps complexos podem dar problema, algumas ferramentas de macro da Apple ainda não são suportadas, assinatura ainda precisa de validação.
- Tamanho do projeto no GitHub: 26 estrelas, 11 commits, criado em 2026-10-25. Projeto bem novo e pequeno.

### NXNativeWindows — zenvyzenshiro/NXNativeWindows

- O que diz ser: toolchain para NXNative no Windows, para montar IPAs de jogos NXNative no PC com Windows 10/11, sem Mac.
- O que diz ser o NXNative: não é emulador, o código ARM64 do jogo roda direto no chip Apple, e os gráficos de Switch são refeitos em Metal. O projeto original só montava IPA no Mac com Xcode. Esse fork adiciona caminho no Windows.
- O que ele monta: só jogos NXNative de Switch, com arquivos do próprio jogo (NSP / XCI) e prod.keys do usuário. Não é um montador genérico de projeto Xcode.
- Jogos que diz ter montado no Windows e rodado no iPad: Zelda Tears of the Kingdom, Balatro, Mario vs Donkey Kong, Octopath Traveler 0, Megabyte Punch, Portal.
- O que usa no Windows: Metal Developer Tools for Windows, LLVM (clang, ld64.lld) e o SDK do iPhoneOS tirado do Xcode.xip, além de .NET SDK, Vulkan SDK e zstd.
- Tamanho do projeto no GitHub: 98 estrelas, 697 commits (herdados do fork), criado em 2026-10-25.

## Comparação com o Destinia

O Destinia hoje:
- Build 35 é C nativo (TCIProbe, tradutor ARM32) + SwiftUI.
- Montado hoje por GitHub Actions, com workflow customizado.
- IPA de 4,36 MB, sem assinatura.
- Não é um jogo de Switch, não é um projeto Xcode padrão simples.

Pelo que dá para ler sem rodar nada:
- OpenFruit chega mais perto do Destinia, porque ele tenta entender projeto Xcode normal, Swift e C, e montar IPA genérico. Mas é experimental, novo, com poucos testes, e ainda não provou que monta um projeto como o do Destinia, com tradutor ARM32 e workflow customizado.
- NXNativeWindows não chega perto do Destinia como montador. Ele só monta jogos NXNative de Switch. O que pode valer dele é a ideia do toolchain: LLVM + SDK do iPhone + Metal Tools no Windows. Mas usar só essa ideia no Destinia seria adaptar o toolchain, não usar o projeto como ele é.
- Os 2 pedem download grande da Apple: o SDK do iOS vem do Xcode.xip, que tem vários GB. Nenhum dos 2 foi testado aqui sem esse download e sem login da Apple, e eu não baixei nem loguei, como combinado.

## Veredito, em linguagem simples — atualizado 03:05

Depois de rodar a checagem dos dois no PC:

- Nenhum dos dois está pronto para usar hoje. Os dois pedem instalar um monte de ferramenta e baixar o SDK da Apple, vários GB, com login Apple.
- OpenFruit continua valendo mais a pena tentar primeiro, porque é o único que tenta montar um projeto Xcode genérico como o do Destinia. Mas ele travou logo no começo, faltando o clang-cl.
- NXNativeWindows não monta o Destinia. Ele só monta jogos de Switch, e a checagem dele deixou claro o que falta: LLVM, SDK, Metal Tools, Vulkan, zstd. Serve como lista do que instalar, não como montador do Destinia.
- GitHub Actions continua sendo o caminho que funciona hoje para o Destinia, até um teste local provar o contrário.

## O que falta

- Instalar no PC: Visual Studio Build Tools com C++ / CMake e clang-cl para o OpenFruit; LLVM, Vulkan SDK, zstd e módulos Python para o NXNative.
- Baixar da Apple com login Apple: Xcode.xip para tirar o SDK do iPhone, e Metal Developer Tools for Windows. Vários GB, não foi feito aqui.
- Só depois disso dá para tentar um build mínimo, primeiro com um app simples, não com o Destinia direto.

## Comandos que rodaram

- Teste SSH: `hostname; whoami` — passou.
- Criar pasta e clonar os 2 repos — passou, pastas criadas no PC.

## Comandos que NÃO rodaram, por bloqueio

- OpenFruit: build, bootstrap, doctor, --version, build de exemplo.
- NXNativeWindows: leitura e execução de script de checagem, build de teste.
- Motivo: o conteúdo recebido falhou numa checagem de risco de execução. Rodar esses scripts pode executar código no PC. Precisa de aprovação explícita do Marcio para continuar.

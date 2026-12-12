// ============================================================================
// Destinia Telemetria — servidor (Google Apps Script)
// Versão: 1.0 — 07/12/2026 — arquivo local para revisão, NÃO implantado ainda.
// ----------------------------------------------------------------------------
// O que este código faz: recebe os relatórios de desempenho do jogo Destinia
// iOS (build 34) e grava as amostras numa Planilha Google, para o GPT ler.
// Ele NÃO recebe saves, nomes, toques nem dados de conta — só números.
//
// Protocolo exato que o jogo (build 34) espera — lido no arquivo
// ios/TCIProbe/DestiniaCloudTelemetry.h, revisão f79defbd... :
//  - O jogo só faz POST em JSON para a URL terminada em /exec.
//  - O corpo do POST é: { token, version, build, session, batch, samples }
//    * version vem como "0.5.6" e build como 33 mesmo no app 0.5.7 build 34
//      (é um texto desatualizado no jogo). O servidor ACEITA qualquer versão
//      e só grava o que veio — nunca recusa por causa da versão.
//    * session e batch são códigos únicos (UUID) criados pelo jogo.
//    * samples é uma lista de amostras. Cada amostra comum (kind "sample",
//      enviada a cada 2 segundos de jogo) tem: frame, fps, ui_fps,
//      identical_frames, arm_avg_ms, arm_peak_ms, prep_ms, frame_avg_ms,
//      frame_peak_ms, timer_late_peak_ms, guest_delay_ms, slow_total,
//      thermal, ram_mib, ui_drops, ui_delay_ms, profiled.
//      Cada amostra de travamento (kind "stall") tem: frame, active_ms,
//      phase, thermal. O jogo ainda acrescenta uptime_s e low_power.
//  - O teste "Testar e ativar" do iPhone manda o mesmo POST, mas com uma
//    única amostra: { kind: "sample", phase: -1, uptime_s: ... }.
//    É só um teste de conexão — não precisa ser gravado na planilha.
//  - Para o jogo considerar o envio um sucesso, o servidor tem que
//    responder HTTP 200 com um JSON {"ok": true}. Qualquer outra resposta
//    (página HTML, erro, {"ok": false}) faz o jogo tentar de novo depois.
//    Por isso este código SEMPRE responde JSON, até quando dá erro.
// ----------------------------------------------------------------------------
// SEGURANÇA — leia antes de implantar:
//  - O token NUNCA fica escrito neste código. Ele fica nas Propriedades do
//    Script (engrenagem -> Configurações do projeto -> Propriedades do
//    script), na chave TELEMETRY_TOKEN. O mesmo vale para o ID da planilha
//    (chave SHEET_ID). Quem olhar este código não vê nenhuma senha.
//  - O token tem que ter de 32 a 512 caracteres (o jogo recusa outro tamanho).
//  - Nunca cole o token aqui, nunca mande o token por chat ou e-mail.
// ============================================================================

// Nome das chaves nas Propriedades do Script. Não mude sem mudar lá também.
var CHAVE_TOKEN = 'TELEMETRY_TOKEN';
var CHAVE_PLANILHA = 'SHEET_ID';

// Nome das abas dentro da planilha.
var ABA_AMOSTRAS = 'Amostras';
var ABA_TRAVAMENTOS = 'Travamentos';

// Colunas da aba "Amostras" — na mesma ordem em que o jogo manda os dados.
var COLUNAS_AMOSTRAS = [
  'recebido_em', 'session', 'batch', 'version', 'build',
  'frame', 'fps', 'ui_fps', 'identical_frames',
  'arm_avg_ms', 'arm_peak_ms', 'prep_ms',
  'frame_avg_ms', 'frame_peak_ms', 'timer_late_peak_ms',
  'guest_delay_ms', 'slow_total', 'thermal', 'ram_mib',
  'ui_drops', 'ui_delay_ms', 'profiled', 'uptime_s', 'low_power'
];

// Colunas da aba "Travamentos" (amostras kind "stall").
var COLUNAS_TRAVAMENTOS = [
  'recebido_em', 'session', 'batch', 'version', 'build',
  'frame', 'active_ms', 'phase', 'thermal', 'uptime_s', 'low_power'
];

// ----------------------------------------------------------------------------
// doGet — teste rápido no navegador.
// Abrir a URL /exec no navegador tem que mostrar {"ok":true,...}.
// Se aparecer a tela de login do Google, a implantação NÃO está pública:
// volte em Implantar e deixe o acesso como "Qualquer pessoa".
// O jogo nunca usa o GET; isto é só para conferir que o servidor está no ar.
// ----------------------------------------------------------------------------
function doGet(e) {
  return responderJson({
    ok: true,
    servico: 'destinia-telemetria',
    mensagem: 'Servidor no ar. O jogo envia os relatorios por POST.'
  });
}

// ----------------------------------------------------------------------------
// doPost — é aqui que os relatórios do jogo chegam.
// ----------------------------------------------------------------------------
function doPost(e) {
  try {
    // 1) Ler o corpo do POST como JSON. Se não for JSON, responder JSON de
    //    erro (nunca deixar o Google devolver uma página HTML de erro, que
    //    é exatamente o "Resposta inesperada (nao JSON)" que o jogo mostrou).
    var corpo = (e && e.postData && e.postData.contents) || '';
    var dados;
    try {
      dados = JSON.parse(corpo);
    } catch (erroJson) {
      return responderJson({ ok: false, error: 'json_invalido' });
    }
    if (!dados || typeof dados !== 'object' || !Array.isArray(dados.samples)) {
      return responderJson({ ok: false, error: 'formato_invalido' });
    }

    // 2) Conferir o token. O token certo está nas Propriedades do Script.
    //    Se não houver token configurado lá, recusar com erro claro.
    var tokenCerto = lerPropriedade(CHAVE_TOKEN);
    if (!tokenCerto) {
      return responderJson({ ok: false, error: 'token_nao_configurado' });
    }
    if (!dados.token || dados.token !== tokenCerto) {
      // No iPhone isto aparece como "Servidor recusou o teste".
      return responderJson({ ok: false, error: 'token_invalido' });
    }

    // 3) Teste de conexão ("Testar e ativar"): uma única amostra com
    //    phase -1. Não grava nada — só prova que a URL e o token estão
    //    certos. O jogo só salva a configuração se receber {"ok": true}.
    if (dados.samples.length === 1 && dados.samples[0].phase === -1) {
      return responderJson({ ok: true, test: true });
    }
    if (dados.samples.length === 0) {
      return responderJson({ ok: false, error: 'sem_amostras' });
    }

    // 4) Lote de verdade: precisa da planilha. Sem SHEET_ID configurado,
    //    recusar (e o jogo guarda as amostras e tenta de novo depois) em
    //    vez de aceitar e perder os dados em silêncio.
    var idPlanilha = lerPropriedade(CHAVE_PLANILHA);
    if (!idPlanilha) {
      return responderJson({ ok: false, error: 'planilha_nao_configurada' });
    }

    // Trava curta para dois envios não escreverem ao mesmo tempo.
    var trava = LockService.getScriptLock();
    var travou = false;
    try {
      travou = trava.tryLock(15000);
      var gravadas = gravarAmostras(idPlanilha, dados);
      return responderJson({ ok: true, saved: gravadas });
    } finally {
      if (travou) trava.releaseLock();
    }
  } catch (erro) {
    // Qualquer erro inesperado também vira JSON — nunca HTML.
    Logger.log('Erro no doPost: ' + erro);
    return responderJson({ ok: false, error: 'erro_interno' });
  }
}

// ----------------------------------------------------------------------------
// Grava as amostras na planilha. Separa amostras comuns (kind "sample") das
// de travamento (kind "stall"), cada uma na sua aba. Cria as abas e o
// cabeçalho sozinho na primeira vez. Amostras sem "kind" vão para "Amostras".
// Devolve quantas linhas foram gravadas.
// ----------------------------------------------------------------------------
function gravarAmostras(idPlanilha, dados) {
  var planilha = SpreadsheetApp.openById(idPlanilha);
  var agora = new Date();
  var comuns = [];
  var travamentos = [];

  for (var i = 0; i < dados.samples.length; i++) {
    var a = dados.samples[i] || {};
    if (a.kind === 'stall') {
      travamentos.push([
        agora, dados.session || '', dados.batch || '',
        dados.version || '', dados.build || '',
        campo(a, 'frame'), campo(a, 'active_ms'), campo(a, 'phase'),
        campo(a, 'thermal'), campo(a, 'uptime_s'), campo(a, 'low_power')
      ]);
    } else {
      comuns.push([
        agora, dados.session || '', dados.batch || '',
        dados.version || '', dados.build || '',
        campo(a, 'frame'), campo(a, 'fps'), campo(a, 'ui_fps'),
        campo(a, 'identical_frames'),
        campo(a, 'arm_avg_ms'), campo(a, 'arm_peak_ms'), campo(a, 'prep_ms'),
        campo(a, 'frame_avg_ms'), campo(a, 'frame_peak_ms'),
        campo(a, 'timer_late_peak_ms'),
        campo(a, 'guest_delay_ms'), campo(a, 'slow_total'),
        campo(a, 'thermal'), campo(a, 'ram_mib'),
        campo(a, 'ui_drops'), campo(a, 'ui_delay_ms'),
        campo(a, 'profiled'), campo(a, 'uptime_s'), campo(a, 'low_power')
      ]);
    }
  }

  var total = 0;
  if (comuns.length > 0) {
    total += anexarLinhas(planilha, ABA_AMOSTRAS, COLUNAS_AMOSTRAS, comuns);
  }
  if (travamentos.length > 0) {
    total += anexarLinhas(planilha, ABA_TRAVAMENTOS, COLUNAS_TRAVAMENTOS, travamentos);
  }
  return total;
}

// Anexa linhas no fim de uma aba, criando a aba e o cabeçalho se não existir.
function anexarLinhas(planilha, nomeAba, colunas, linhas) {
  var aba = planilha.getSheetByName(nomeAba);
  if (!aba) {
    aba = planilha.insertSheet(nomeAba);
  }
  if (aba.getLastRow() === 0) {
    aba.appendRow(colunas);
  }
  var primeiraLinha = aba.getLastRow() + 1;
  aba.getRange(primeiraLinha, 1, linhas.length, colunas.length).setValues(linhas);
  return linhas.length;
}

// Lê um campo da amostra; se não existir, devolve vazio (não quebra a linha).
function campo(amostra, nome) {
  var valor = amostra[nome];
  return (valor === undefined || valor === null) ? '' : valor;
}

// Lê uma chave das Propriedades do Script (onde ficam token e planilha).
function lerPropriedade(chave) {
  var valor = PropertiesService.getScriptProperties().getProperty(chave);
  return valor ? String(valor).trim() : '';
}

// Monta sempre uma resposta JSON válida (é isto que o jogo sabe ler).
function responderJson(objeto) {
  return ContentService
    .createTextOutput(JSON.stringify(objeto))
    .setMimeType(ContentService.MimeType.JSON);
}

// ----------------------------------------------------------------------------
// gerarToken() — OPCIONAL, só para criar o token da primeira vez.
// Como usar: clique na função aqui no editor, aperte Executar, autorize se
// pedir, e copie o token que aparece no "Registro de execução" (menu
// Ver -> Registros, ou Ctrl+Enter depois de executar). Depois:
//  1) salve esse token nas Propriedades do Script, chave TELEMETRY_TOKEN;
//  2) digite o MESMO token no iPhone, na janela "Telemetria privada".
// Gere um token novo só se o antigo vazar ou se quiser trocar; trocar o
// token exige trocar nos dois lugares (Script e iPhone) no mesmo dia.
// ----------------------------------------------------------------------------
function gerarToken() {
  var letras = 'ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnpqrstuvwxyz23456789';
  var token = '';
  for (var i = 0; i < 48; i++) {
    token += letras.charAt(Math.floor(Math.random() * letras.length));
  }
  Logger.log('TOKEN NOVO (copie e guarde com cuidado, ele não aparece de novo): ' + token);
  return token;
}

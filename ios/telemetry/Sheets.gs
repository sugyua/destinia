// ============================================================================
// Destinia Telemetria — servidor (Google Apps Script)
// Versão 50 — corrige a gravação na planilha real (grade 1000x26, aba
// Amostras com 631 linhas): a coluna sample_id (29) ficava fora da grade
// e a leitura dela derrubava o lote inteiro com erro_interno; a grade de
// linhas também não crescia. Agora a grade expande antes de ler/escrever
// e a deduplicação é só por sample_id (nunca por lote: no dreno parcial
// o cliente reusa o id do lote com menos amostras, e recusar por lote
// perderia dados). Para valer, o Marcio cola este código no Apps Script
// e edita a implantação EXISTENTE (a URL não muda; ver
// docs/TELEMETRIA-FILA-REENVIO.md).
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
var ABA_QUADROS_LENTOS = 'Quadros lentos';

// Colunas da aba "Amostras" — na mesma ordem em que o jogo manda os dados.
var COLUNAS_AMOSTRAS = [
  'recebido_em', 'session', 'batch', 'version', 'build',
  'frame', 'fps', 'ui_fps', 'identical_frames',
  'arm_avg_ms', 'arm_peak_ms', 'prep_ms',
  'frame_avg_ms', 'frame_peak_ms', 'timer_late_peak_ms',
  'guest_delay_ms', 'slow_total', 'thermal', 'ram_mib',
  'ui_drops', 'ui_delay_ms', 'profiled', 'uptime_s', 'low_power',
  'profiled_frames', 'measured_frames', 'work_over_budget_frames', 'prep_peak_ms',
  'sample_id',
  // Build 50: tempo atribuido por regiao do jogo (ms na janela da amostra)
  // e chamadas. Ficam DEPOIS do sample_id para nao mover a coluna dele.
  'ms_proc_new_action', 'calls_proc_new_action',
  'ms_proc_skill', 'calls_proc_skill',
  'ms_move_monster', 'calls_move_monster',
  'ms_proc_monster', 'calls_proc_monster',
  'ms_map_check', 'calls_map_check',
  'ms_m_paint', 'calls_m_paint',
  'ms_draw_buff', 'calls_draw_buff'
];

// Colunas da aba "Travamentos" (amostras kind "stall").
var COLUNAS_TRAVAMENTOS = [
  'recebido_em', 'session', 'batch', 'version', 'build',
  'frame', 'active_ms', 'phase', 'thermal', 'uptime_s', 'low_power',
  'severity', 'checkpoint_pc', 'previous_guest_delay_ms', 'sample_id'
];

var COLUNAS_QUADROS_LENTOS = [
  'recebido_em', 'session', 'batch', 'version', 'build',
  'frame', 'measured_arm_ms', 'measured_prep_ms', 'previous_gap_ms',
  'timer_late_ms', 'checkpoint_pc', 'previous_guest_delay_ms',
  'profiled', 'uptime_s', 'low_power', 'sample_id'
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
      return responderJson({ ok: true, test: true, diagnostics_schema: 2 });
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
      if (!travou) return responderJson({ ok: false, error: 'ocupado' });
      var resultado = gravarAmostras(idPlanilha, dados);
      return responderJson({ ok: true, saved: resultado.gravadas,
        duplicate: resultado.duplicado, diagnostics_schema: 2 });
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
  var grupos = [
    {nome: ABA_AMOSTRAS, colunas: COLUNAS_AMOSTRAS, linhas: []},
    {nome: ABA_TRAVAMENTOS, colunas: COLUNAS_TRAVAMENTOS, linhas: []},
    {nome: ABA_QUADROS_LENTOS, colunas: COLUNAS_QUADROS_LENTOS, linhas: []}
  ];

  // Reenvio sem duplicar e SO por sample_id (build 50). Nada de recusar
  // por lote: no dreno parcial o cliente reusa o id do lote com menos
  // amostras (25 -> 12); se o servidor respondesse "duplicado" sem
  // gravar, o cliente apagaria as restantes como confirmadas e os dados
  // se perderiam. Amostra ja gravada e pulada uma a uma; as novas gravam.
  var prefixo = [agora, dados.session || '', dados.batch || '',
    dados.version ? String(dados.version) : '', dados.build || ''];
  var idsExistentes = {};
  grupos.forEach(function(grupo) {
    idsExistentes[grupo.nome] = sampleIdsExistentes(planilha, grupo);
  });
  dados.samples.forEach(function(amostra) {
    if (!amostra || typeof amostra !== 'object') return;
    var grupo = grupos[amostra.kind === 'stall' ? 1 : amostra.kind === 'slow_frame' ? 2 : 0];
    // Amostra repetida (reenvio parcial) tambem nao grava de novo.
    if (amostra.sample_id && idsExistentes[grupo.nome][amostra.sample_id]) return;
    if (amostra.sample_id) idsExistentes[grupo.nome][amostra.sample_id] = true;
    grupo.linhas.push(prefixo.concat(grupo.colunas.slice(5).map(function(coluna) {
      return campo(amostra, coluna);
    })));
  });
  var gravadas = grupos.reduce(function(total, grupo) {
    return total + (grupo.linhas.length ? anexarLinhas(planilha, grupo.nome, grupo.colunas, grupo.linhas) : 0);
  }, 0);
  return {gravadas: gravadas, duplicado: false};
}

// Conjunto dos sample_id ja gravados numa aba. A coluna e procurada pelo
// nome (nao e necessariamente a ultima). Se a coluna ainda nao existe na
// grade (planilha antiga com 26 colunas e sample_id na 29), nao ha nada
// gravado nela: devolve vazio em vez de ler fora da grade e derrubar o
// lote inteiro com erro_interno (era o defeito que travava a fila).
function sampleIdsExistentes(planilha, grupo) {
  var ids = {};
  var aba = planilha.getSheetByName(grupo.nome);
  if (!aba || aba.getLastRow() < 2) return ids;
  var coluna = grupo.colunas.indexOf('sample_id') + 1;
  if (coluna < 1 || coluna > aba.getMaxColumns()) return ids;
  var valores = aba.getRange(2, coluna, aba.getLastRow() - 1, 1).getValues();
  valores.forEach(function(linha) {
    if (linha[0]) ids[String(linha[0])] = true;
  });
  return ids;
}

// Anexa linhas no fim de uma aba, criando a aba e o cabeçalho se não existir.
function anexarLinhas(planilha, nomeAba, colunas, linhas) {
  var aba = planilha.getSheetByName(nomeAba);
  if (!aba) {
    aba = planilha.insertSheet(nomeAba);
  }
  var largura = aba.getMaxColumns();
  if (largura < colunas.length) aba.insertColumnsAfter(largura, colunas.length - largura);
  var cabecalho = aba.getRange(1, 1, 1, colunas.length);
  var atual = cabecalho.getValues()[0];
  colunas.forEach(function(coluna, i) {
    if (atual[i] && atual[i] !== coluna) throw new Error('Cabecalho inesperado em ' + nomeAba);
  });
  if (atual.some(function(valor, i) { return valor !== colunas[i]; })) cabecalho.setValues([colunas]);
  var primeiraLinha = aba.getLastRow() + 1;
  // Expande a grade de linhas ANTES de escrever: sem isto, quando a aba
  // enche (Amostras tinha 631 de 1000 linhas e a fila guardava ~240), o
  // setValues fora da grade derruba o lote com erro_interno.
  var ultimaNecessaria = primeiraLinha + linhas.length - 1;
  var maxLinhas = aba.getMaxRows();
  if (ultimaNecessaria > maxLinhas) {
    aba.insertRowsAfter(maxLinhas, ultimaNecessaria - maxLinhas);
  }
  // Versao como texto: sem o formato '@', a planilha interpreta "0.5.7"
  // como numero/data e grava outra coisa (ex.: 2000.5.7).
  var colunaVersao = colunas.indexOf('version') + 1;
  if (colunaVersao > 0) {
    aba.getRange(primeiraLinha, colunaVersao, linhas.length, 1)
      .setNumberFormat('@');
  }
  aba.getRange(primeiraLinha, 1, linhas.length, colunas.length).setValues(linhas);
  return linhas.length;
}

// Lê um campo da amostra; se não existir, devolve vazio (não quebra a linha).
function campo(amostra, nome) {
  var valor = amostra[nome];
  if (nome === 'sample_id') {
    return typeof valor === 'string' && /^[a-fA-F0-9-]{36}$/.test(valor) ? valor : '';
  }
  return typeof valor === 'boolean' || (typeof valor === 'number' && isFinite(valor)) ? valor : '';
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

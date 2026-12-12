// Teste local do servidor de telemetria (Sheets.gs) com mock fiel da
// planilha real em 2026-12-12: grade 1000x26, aba Amostras com 631 linhas
// (cabecalho + 630), Travamentos com 128, sem aba "Quadros lentos".
// NAO colar este arquivo no Apps Script — la vai so o Sheets.gs.
// Roda com: node ios/telemetry/sheets_test.js
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');

let failures = 0;
function check(cond, msg) {
  if (!cond) { console.log('FALHOU: ' + msg); ++failures; }
}

// --- Mock fiel o bastante do Apps Script / Sheets -------------------------
// getRange fora da grade lanca erro (e assim que o erro_interno nascia).
class Range {
  constructor(sheet, row, col, numRows, numCols) {
    if (row < 1 || col < 1 || numRows < 1 || numCols < 1 ||
        row + numRows - 1 > sheet.maxRows ||
        col + numCols - 1 > sheet.maxCols) {
      throw new Error('Range fora da grade: linha ' + row + '+' + numRows +
        ' coluna ' + col + '+' + numCols + ' grade ' +
        sheet.maxRows + 'x' + sheet.maxCols);
    }
    this.sheet = sheet; this.row = row; this.col = col;
    this.numRows = numRows; this.numCols = numCols;
  }
  getValues() {
    const out = [];
    for (let r = 0; r < this.numRows; ++r) {
      const line = [];
      for (let c = 0; c < this.numCols; ++c) {
        const v = this.sheet.cells[this.row - 1 + r][this.col - 1 + c];
        line.push(v === undefined ? '' : v);
      }
      out.push(line);
    }
    return out;
  }
  setValues(values) {
    for (let r = 0; r < this.numRows; ++r) {
      for (let c = 0; c < this.numCols; ++c) {
        let v = values[r][c];
        // Planilha interpreta texto numerico/data sem formato de texto.
        const fmt = this.sheet.formats[this.row - 1 + r][this.col - 1 + c];
        if (typeof v === 'string' && fmt !== '@' && /^\d+\.\d+\.\d+$/.test(v)) {
          v = '2000.' + v; // o "0.5.7" virando data/numero
        }
        this.sheet.cells[this.row - 1 + r][this.col - 1 + c] = v;
      }
    }
  }
  setNumberFormat(fmt) {
    for (let r = 0; r < this.numRows; ++r)
      for (let c = 0; c < this.numCols; ++c)
        this.sheet.formats[this.row - 1 + r][this.col - 1 + c] = fmt;
  }
}
class Sheet {
  constructor(name, maxRows, maxCols) {
    this.name = name; this.maxRows = maxRows; this.maxCols = maxCols;
    this.cells = Array.from({length: maxRows}, () => Array(maxCols).fill(''));
    this.formats = Array.from({length: maxRows}, () => Array(maxCols).fill(''));
  }
  getRange(row, col, numRows, numCols) {
    return new Range(this, row, col, numRows || 1, numCols || 1);
  }
  getLastRow() {
    for (let r = this.maxRows - 1; r >= 0; --r)
      if (this.cells[r].some(v => v !== '')) return r + 1;
    return 0;
  }
  getMaxRows() { return this.maxRows; }
  getMaxColumns() { return this.maxCols; }
  insertColumnsAfter(after, howMany) {
    for (let r = 0; r < this.maxRows; ++r) {
      this.cells[r].splice(after, 0, ...Array(howMany).fill(''));
      this.formats[r].splice(after, 0, ...Array(howMany).fill(''));
    }
    this.maxCols += howMany;
  }
  insertRowsAfter(after, howMany) {
    for (let i = 0; i < howMany; ++i) {
      this.cells.splice(after, 0, Array(this.maxCols).fill(''));
      this.formats.splice(after, 0, Array(this.maxCols).fill(''));
    }
    this.maxRows += howMany;
  }
}
class Spreadsheet {
  constructor() { this.sheets = {}; }
  getSheetByName(name) { return this.sheets[name] || null; }
  insertSheet(name) {
    const s = new Sheet(name, 1000, 26);
    this.sheets[name] = s; return s;
  }
}

const HEADER_AMOSTRAS_ANTIGO = [
  'recebido_em', 'session', 'batch', 'version', 'build',
  'frame', 'fps', 'ui_fps', 'identical_frames',
  'arm_avg_ms', 'arm_peak_ms', 'prep_ms',
  'frame_avg_ms', 'frame_peak_ms', 'timer_late_peak_ms',
  'guest_delay_ms', 'slow_total', 'thermal', 'ram_mib',
  'ui_drops', 'ui_delay_ms', 'profiled', 'uptime_s', 'low_power',
  'profiled_frames', 'measured_frames'];
const HEADER_TRAV_ANTIGO = [
  'recebido_em', 'session', 'batch', 'version', 'build',
  'frame', 'active_ms', 'phase', 'thermal', 'uptime_s', 'low_power'];

function planilhaReal() {
  const ss = new Spreadsheet();
  const a = ss.insertSheet('Amostras');
  HEADER_AMOSTRAS_ANTIGO.forEach((h, i) => { a.cells[0][i] = h; });
  for (let r = 1; r < 631; ++r) { a.cells[r][0] = new Date(); a.cells[r][5] = r; }
  const t = ss.insertSheet('Travamentos');
  HEADER_TRAV_ANTIGO.forEach((h, i) => { t.cells[0][i] = h; });
  for (let r = 1; r < 128; ++r) { t.cells[r][0] = new Date(); t.cells[r][5] = r; }
  return ss;
}

function carregarServidor(ss) {
  const props = {TELEMETRY_TOKEN: 'token-de-teste-com-mais-de-32-caracteres',
                 SHEET_ID: 'planilha-teste'};
  const sandbox = {
    console,
    PropertiesService: {getScriptProperties: () => ({
      getProperty: k => props[k] || null})},
    LockService: {getScriptLock: () => ({
      tryLock: () => true, releaseLock: () => {}})},
    ContentService: {
      MimeType: {JSON: 'JSON'},
      createTextOutput: text => ({
        setMimeType() { return this; }, getContent: () => text})},
    SpreadsheetApp: {openById: () => ss},
    Logger: {log: () => {}},
  };
  vm.createContext(sandbox);
  vm.runInContext(fs.readFileSync(path.join(__dirname, 'Sheets.gs'), 'utf8'),
                  sandbox);
  return sandbox;
}

function post(srv, payload) {
  const out = srv.doPost({postData: {contents: JSON.stringify(payload)}});
  return JSON.parse(out.getContent());
}
let seq = 0;
function uuid() {
  ++seq;
  return '00000000-0000-4000-8000-' + String(seq).padStart(12, '0');
}
function amostra(kind) {
  return {kind: kind || 'sample', frame: 1000 + seq, fps: 10.4,
          arm_avg_ms: 94.9, prep_ms: 0.06, phase: 1, active_ms: 900,
          measured_arm_ms: 120.5, sample_id: uuid(),
          ms_proc_monster: 12.5, calls_proc_monster: 40};
}
function lote(samples, batch) {
  return {token: 'token-de-teste-com-mais-de-32-caracteres',
          version: '0.5.7', build: 50, session: uuid(),
          batch: batch || uuid(), samples};
}

// 1) Lote real grava na grade atual (o caso que dava erro_interno).
{
  const ss = planilhaReal();
  const srv = carregarServidor(ss);
  const samples = Array.from({length: 25}, () => amostra());
  samples.push(amostra('stall'), amostra('slow_frame'));
  const r = post(srv, lote(samples));
  check(r.ok === true && r.diagnostics_schema === 2,
        'lote real aceito: ' + JSON.stringify(r));
  check(r.saved === 27, 'gravou 27, gravou ' + r.saved);
  check(ss.sheets['Amostras'].getLastRow() === 631 + 25,
        'Amostras 656 linhas, tem ' + ss.sheets['Amostras'].getLastRow());
  check(ss.sheets['Travamentos'].getLastRow() === 128 + 1,
        'Travamentos 129 linhas');
  check(!!ss.sheets['Quadros lentos'], 'aba Quadros lentos criada');
  check(ss.sheets['Amostras'].cells[631][3] === '0.5.7',
        'version gravada como texto, veio ' +
        ss.sheets['Amostras'].cells[631][3]);
  const hdr = ss.sheets['Amostras'].cells[0];
  check(hdr[28] === 'sample_id', 'sample_id na coluna 29');
  check(hdr[hdr.indexOf('ms_proc_monster')] === 'ms_proc_monster',
        'colunas de regiao no cabecalho');
  check(ss.sheets['Amostras'].cells[631][hdr.indexOf('ms_proc_monster')] === 12.5,
        'ms_proc_monster gravado');

  // 2) Reenvio do mesmo lote: nada duplica.
  const r2 = post(srv, lote(samples));
  check(r2.ok === true && r2.saved === 0,
        'reenvio sem duplicar: ' + JSON.stringify(r2));
  check(ss.sheets['Amostras'].getLastRow() === 656, 'sem linhas novas');
}

// 3) Dreno parcial 25 -> 12 com o MESMO id de lote nao perde dados:
//    primeiro gravam 12, depois o lote inteiro (12 velhas + 13 novas)
//    com o mesmo batch grava so as 13 novas.
{
  const ss = planilhaReal();
  const srv = carregarServidor(ss);
  const batch = uuid();
  const samples = Array.from({length: 25}, () => amostra());
  const r1 = post(srv, lote(samples.slice(0, 12), batch));
  check(r1.saved === 12, 'parcial gravou 12: ' + JSON.stringify(r1));
  const r2 = post(srv, lote(samples, batch));
  check(r2.ok === true && r2.saved === 13,
        'dreno parcial grava as 13 restantes: ' + JSON.stringify(r2));
  check(ss.sheets['Amostras'].getLastRow() === 631 + 25,
        'total 25 gravadas sem perda nem duplicacao');
  // E o inverso: lote menor reusando o id depois do maior.
  const r3 = post(srv, lote(samples.slice(0, 12), batch));
  check(r3.saved === 0, 'lote menor repetido nao duplica');
}

// 4) Estouro de linhas expande a grade (fila de ~240 sobre 631 linhas,
//    e alem de 1000).
{
  const ss = planilhaReal();
  const srv = carregarServidor(ss);
  let total = 0;
  for (let i = 0; i < 16; ++i) {  // 16 x 25 = 400 -> 631+400 = 1031 > 1000
    const r = post(srv, lote(Array.from({length: 25}, () => amostra())));
    check(r.ok === true, 'lote ' + i + ' ok: ' + JSON.stringify(r));
    total += r.saved;
  }
  check(total === 400, 'gravou 400, gravou ' + total);
  check(ss.sheets['Amostras'].getLastRow() === 1031, '1031 linhas');
  check(ss.sheets['Amostras'].getMaxRows() >= 1031, 'grade expandiu');
}

// 5) Teste de conexao continua respondendo schema 2 sem gravar.
{
  const ss = planilhaReal();
  const srv = carregarServidor(ss);
  const r = post(srv, lote([{kind: 'sample', phase: -1, uptime_s: 1}]));
  check(r.ok === true && r.test === true && r.diagnostics_schema === 2,
        'teste ok: ' + JSON.stringify(r));
  check(ss.sheets['Amostras'].getLastRow() === 631, 'teste nao grava');
}

if (failures === 0) console.log('sheets_test: OK');
process.exit(failures === 0 ? 0 : 1);

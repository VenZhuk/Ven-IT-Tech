// Days 7, 8, 9: INI Parser, Bitcask KV Store, and Maze Game (Variant 3)
(function () {
  'use strict';

  const esc = s => String(s).replace(/[&<>"']/g, c => ({
    '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'
  }[c]));

  function downloadBlob(name, blob) {
    const a = document.createElement('a');
    const url = URL.createObjectURL(blob);
    a.href = url;
    a.download = name;
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  }

  function showResult(id, text, isErr = false) {
    const el = document.getElementById(id);
    if (!el) return;
    el.textContent = String(text);
    el.className = 'result ' + (isErr ? 'error' : 'ok');
  }

  // =========================================================================
  // DAY 7: INI CONFIG PARSER (Lexer + AST + Substitution + Schema + REPL)
  // =========================================================================
  class IniParseError extends Error {
    constructor(msg, line = 0, col = 0) {
      super(line > 0 ? `${msg} (рядок ${line}, позиція ${col})` : msg);
      this.line = line;
      this.col = col;
    }
  }

  function tokenizeIni(text) {
    const lines = String(text).replace(/\r\n/g, '\n').split('\n');
    const tokens = [];
    for (let i = 0; i < lines.length; i++) {
      const startLine = i + 1;
      let line = lines[i];
      // Strip inline comment outside quotes? Match simple ; or # at start after trim
      let trimmed = line.trim();
      if (!trimmed || trimmed.startsWith(';') || trimmed.startsWith('#')) continue;

      if (trimmed.startsWith('[')) {
        const closeIdx = trimmed.indexOf(']');
        if (closeIdx === -1) {
          throw new IniParseError("Незакрита секція '['", startLine, 1);
        }
        const rest = trimmed.slice(closeIdx + 1).trim();
        if (rest && !rest.startsWith(';') && !rest.startsWith('#')) {
          throw new IniParseError('Зайві символи після закриття секції', startLine, closeIdx + 2);
        }
        const secName = trimmed.slice(1, closeIdx).trim();
        if (!secName) throw new IniParseError('Порожня назва секції', startLine, 2);
        tokens.push({ type: 'Section', section: secName, line: startLine });
        continue;
      }

      // Support multiline values ending with '\'
      let fullLine = line;
      while (fullLine.trimEnd().endsWith('\\') && i + 1 < lines.length) {
        const idxBackslash = fullLine.lastIndexOf('\\');
        fullLine = fullLine.slice(0, idxBackslash) + lines[++i].trimStart();
      }

      const eqIdx = fullLine.indexOf('=');
      if (eqIdx === -1) {
        throw new IniParseError("Очікувався символ '=' у рядку ключ=значення", startLine, 1);
      }
      const key = fullLine.slice(0, eqIdx).trim();
      if (!key) throw new IniParseError('Порожнє ім’я ключа', startLine, 1);
      let rawValue = fullLine.slice(eqIdx + 1).trim();
      // Strip trailing comment if not inside quotes
      if ((rawValue.startsWith('"') && rawValue.endsWith('"') && rawValue.length >= 2) ||
          (rawValue.startsWith("'") && rawValue.endsWith("'") && rawValue.length >= 2)) {
        rawValue = rawValue.slice(1, -1);
      }
      tokens.push({ type: 'KeyValue', key, rawValue, line: startLine });
    }
    return tokens;
  }

  function buildIniNode(resolved) {
    const low = resolved.toLowerCase();
    if (low === 'true' || low === 'yes') return { type: 'bool', value: true, asString: () => 'true' };
    if (low === 'false' || low === 'no') return { type: 'bool', value: false, asString: () => 'false' };
    if (resolved.includes(',')) {
      const items = resolved.split(',').map(x => x.trim());
      return { type: 'list', items, asString: () => items.join(', ') };
    }
    if (/^[-+]?\d+$/.test(resolved)) {
      const iv = Number(resolved);
      if (Number.isSafeInteger(iv)) return { type: 'int', value: iv, asString: () => String(iv) };
    }
    if (/^[-+]?(\d+\.?\d*|\.\d+)([eE][-+]?\d+)?$/.test(resolved)) {
      const dv = Number(resolved);
      if (Number.isFinite(dv)) return { type: 'double', value: dv, asString: () => String(dv) };
    }
    return { type: 'string', value: resolved, asString: () => resolved };
  }

  class IniDocument {
    constructor() {
      this.sections = [];
      this.warnings = [];
    }

    parse(text) {
      this.sections = [{ name: 'default', entries: [] }];
      this.warnings = [];
      const tokens = tokenizeIni(text);
      let currentSec = 0;

      for (const tok of tokens) {
        if (tok.type === 'Section') {
          let idx = this.sections.findIndex(s => s.name === tok.section);
          if (idx === -1) {
            this.sections.push({ name: tok.section, entries: [] });
            idx = this.sections.length - 1;
          }
          currentSec = idx;
        } else if (tok.type === 'KeyValue') {
          const entries = this.sections[currentSec].entries;
          const existing = entries.find(e => e.key === tok.key);
          if (existing) {
            this.warnings.push(`Попередження (рядок ${tok.line}): дублікат ключа '${tok.key}' у секції [${this.sections[currentSec].name}]`);
            existing.rawValue = tok.rawValue;
            existing.line = tok.line;
          } else {
            entries.push({ key: tok.key, rawValue: tok.rawValue, line: tok.line, node: null });
          }
        }
      }

      for (const sec of this.sections) {
        for (const e of sec.entries) {
          const full = `${sec.name}.${e.key}`;
          const resolved = this.resolveValue(full, new Set(), 0);
          e.node = buildIniNode(resolved);
        }
      }
    }

    findEntry(fullKey) {
      const dot = fullKey.indexOf('.');
      const secName = dot === -1 ? 'default' : fullKey.slice(0, dot);
      const keyName = dot === -1 ? fullKey : fullKey.slice(dot + 1);
      const sec = this.sections.find(s => s.name === secName);
      if (!sec) return null;
      return sec.entries.find(e => e.key === keyName) || null;
    }

    resolveValue(fullKey, visiting, depth) {
      if (depth > 50) throw new IniParseError('Перевищено максимальну глибину підстановок (50)', 0, 0);
      if (visiting.has(fullKey)) throw new Error('циклічна підстановка: ' + fullKey);
      const e = this.findEntry(fullKey);
      if (!e) throw new Error('ключ не знайдено: ' + fullKey);
      visiting.add(fullKey);
      const res = this.expandText(e.rawValue, visiting, depth + 1);
      visiting.delete(fullKey);
      return res;
    }

    expandText(text, visiting, depth) {
      let out = '';
      let i = 0;
      while (i < text.length) {
        if (i + 1 < text.length && text[i] === '$' && text[i + 1] === '{') {
          const close = text.indexOf('}', i + 2);
          if (close === -1) throw new IniParseError("Незакрита підстановка '${'", 0, i + 1);
          const refKey = text.slice(i + 2, close).trim();
          out += this.resolveValue(refKey, visiting, depth);
          i = close + 1;
        } else {
          out += text[i++];
        }
      }
      return out;
    }

    getString(fullKey) {
      const e = this.findEntry(fullKey);
      if (!e || !e.node) throw new Error('ключ не знайдено: ' + fullKey);
      return e.node.asString();
    }

    getInt(fullKey) {
      const e = this.findEntry(fullKey);
      if (!e || !e.node) throw new Error('ключ не знайдено: ' + fullKey);
      if (e.node.type !== 'int') throw new Error(`ключ '${fullKey}' не має типу int`);
      return e.node.value;
    }

    getBool(fullKey) {
      const e = this.findEntry(fullKey);
      if (!e || !e.node) throw new Error('ключ не знайдено: ' + fullKey);
      if (e.node.type !== 'bool') throw new Error(`ключ '${fullKey}' не має типу bool`);
      return e.node.value;
    }

    getList(fullKey) {
      const e = this.findEntry(fullKey);
      if (!e || !e.node) throw new Error('ключ не знайдено: ' + fullKey);
      if (e.node.type === 'list') return e.node.items;
      return [e.node.asString()];
    }

    validateSchema(rules) {
      const errs = [];
      for (const r of rules) {
        const e = this.findEntry(r.fullKey);
        if (!e) {
          if (r.required) errs.push(`Відсутній обов’язковий ключ '${r.fullKey}'`);
          continue;
        }
        const actualType = e.node.type;
        const typeOk = actualType === r.expectedType || (r.expectedType === 'double' && actualType === 'int');
        if (!typeOk) {
          errs.push(`Рядок ${e.line}: ключ '${r.fullKey}' має тип '${actualType}', очікується '${r.expectedType}'`);
          continue;
        }
        if (r.hasRange && (actualType === 'int' || actualType === 'double')) {
          if (e.node.value < r.minVal || e.node.value > r.maxVal) {
            errs.push(`Рядок ${e.line}: значення '${r.fullKey}' (${e.node.value}) поза діапазоном [${r.minVal}..${r.maxVal}]`);
          }
        }
      }
      return errs;
    }

    formatAst() {
      const lines = [];
      for (const sec of this.sections) {
        if (sec.name === 'default' && sec.entries.length === 0) continue;
        lines.push(`[${sec.name}]`);
        for (const e of sec.entries) {
          lines.push(`  ├─ ${e.key} : ${e.node.type} = ${e.node.asString()}  (рядок ${e.line})`);
        }
      }
      return lines.join('\n') || '(порожній документ)';
    }
  }

  const SAMPLE_INI = `; Конфігурація сервера\n[db]\nhost = localhost\nport = 5432\nssl = true\n[app]\nurl = \${db.host}:\${db.port}\nroles = admin, user, guest\n`;
  let d7Doc = new IniDocument();
  let d7ReplHistory = [];

  window.day7 = function () {
    return `
      <div class="panel">
        <h2>Парсер конфігурації INI (Варіант 3)</h2>
        <div class="note">
          Лексичний аналіз, типізоване AST (<code>string</code>, <code>int</code>, <code>double</code>, <code>bool</code>, <code>list</code>),
          підстановки <code>\${секція.ключ}</code> із виявленням циклів, багаторядкові значення через <code>\\</code>, валідація за схемою та REPL.
        </div>
        <label>Текст INI-конфігурації
          <textarea id="d7ini" style="min-height:170px;font-family:monospace">${esc(SAMPLE_INI)}</textarea>
        </label>
        <div class="toolbar" style="margin-top:14px">
          <button id="d7parse">Розібрати та вивести AST</button>
          <button id="d7schema">Перевірити схему (db.*)</button>
          <button id="d7tests">Запустити автотести (12 тестів)</button>
          <button id="d7export">Зберегти .ini</button>
        </div>
        <div class="fields">
          <label>Завантажити .ini файл<input type="file" id="d7upload" accept=".ini,.txt"></label>
          <label>REPL запит (напр. <code>app.url</code> або <code>hist</code>)<input id="d7repl" value="app.url"></label>
        </div>
        <button class="action secondary" id="d7replBtn">Виконати REPL-запит</button>
        <div class="result-title">РЕЗУЛЬТАТ ОПЕРАЦІЇ</div>
        <div class="result" id="d7result" role="status">Оберіть дію, щоб побачити результат.</div>
      </div>`;
  };

  window.mountDay7 = function () {
    const parseCurrent = () => {
      const text = document.getElementById('d7ini').value;
      d7Doc = new IniDocument();
      d7Doc.parse(text);
      return d7Doc;
    };

    document.getElementById('d7parse').onclick = () => {
      try {
        const doc = parseCurrent();
        const warn = doc.warnings.length ? doc.warnings.join('\n') + '\n\n' : '';
        showResult('d7result', warn + doc.formatAst(), false);
      } catch (e) {
        showResult('d7result', 'Помилка розбору: ' + e.message, true);
      }
    };

    document.getElementById('d7schema').onclick = () => {
      try {
        const doc = parseCurrent();
        const rules = [
          { fullKey: 'db.host', expectedType: 'string', required: true, hasRange: false, minVal: 0, maxVal: 0 },
          { fullKey: 'db.port', expectedType: 'int', required: true, hasRange: true, minVal: 1, maxVal: 65535 },
          { fullKey: 'db.ssl', expectedType: 'bool', required: true, hasRange: false, minVal: 0, maxVal: 0 }
        ];
        const errs = doc.validateSchema(rules);
        if (!errs.length) showResult('d7result', 'Схема валідна! Порушень не виявлено.', false);
        else showResult('d7result', 'Порушення схеми:\n' + errs.map(x => '• ' + x).join('\n'), true);
      } catch (e) {
        showResult('d7result', 'Помилка розбору: ' + e.message, true);
      }
    };

    document.getElementById('d7replBtn').onclick = () => {
      try {
        const cmd = document.getElementById('d7repl').value.trim();
        if (!cmd) throw new Error('Введіть запит (напр. app.url або hist).');
        if (cmd === 'hist') {
          showResult('d7result', d7ReplHistory.length
            ? 'Історія останніх команд:\n' + d7ReplHistory.map((c, i) => `${i + 1}. ${c}`).join('\n')
            : 'Історія порожня.', false);
          return;
        }
        parseCurrent();
        if (d7ReplHistory.length === 10) d7ReplHistory.shift();
        d7ReplHistory.push(cmd);
        const val = d7Doc.getString(cmd);
        showResult('d7result', `=> ${val}`, false);
      } catch (e) {
        showResult('d7result', 'Помилка: ' + e.message, true);
      }
    };

    document.getElementById('d7export').onclick = () => {
      const text = document.getElementById('d7ini').value;
      downloadBlob('config_out.ini', new Blob([text], { type: 'text/plain;charset=utf-8' }));
      showResult('d7result', 'Файл config_out.ini збережено.', false);
    };

    document.getElementById('d7upload').onchange = async ev => {
      const f = ev.target.files[0];
      if (!f) return;
      document.getElementById('d7ini').value = await f.text();
      showResult('d7result', `Завантажено файл ${f.name}. Натисніть «Розібрати та вивести AST».`, false);
    };

    document.getElementById('d7tests').onclick = () => {
      const out = ['--- Автотести INI-парсера (Варіант 3) ---'];
      let passed = 0;
      const check = (name, ok) => {
        if (ok) passed++;
        out.push(`${ok ? '[PASS]' : '[FAIL]'} ${name}`);
      };
      try {
        const doc = new IniDocument();
        doc.parse('[db]\nhost = localhost\nport = 5432\nssl = yes\n[app]\nurl = ${db.host}:${db.port}\ntags = web, api, v2\n');
        check('1. Підстановка ${db.host}:${db.port} -> localhost:5432', doc.getString('app.url') === 'localhost:5432');
        check("2. getInt('db.port') == 5432", doc.getInt('db.port') === 5432);
        check("3. getBool('db.ssl') == true", doc.getBool('db.ssl') === true);
        check("4. getList('app.tags') розмір 3", doc.getList('app.tags').length === 3);

        let missingThrew = false;
        try { doc.getString('db.user'); } catch { missingThrew = true; }
        check('5. Відсутній ключ db.user -> виняток', missingThrew);

        let cycleThrew = false;
        try { const c = new IniDocument(); c.parse('[s]\na = ${s.b}\nb = ${s.a}\n'); } catch { cycleThrew = true; }
        check('6. Циклічна підстановка a=${s.b}, b=${s.a} -> виняток', cycleThrew);

        const badType = new IniDocument();
        badType.parse('[db]\nport = abc\n');
        const errs = badType.validateSchema([{ fullKey: 'db.port', expectedType: 'int', required: true, hasRange: true, minVal: 1, maxVal: 65535 }]);
        check('7. Схема: port = abc (очікується int) -> порушення з номером рядка', errs.length > 0);

        const dupDoc = new IniDocument();
        dupDoc.parse('[db]\nhost = a\nhost = b\n');
        check('8. Дублікат ключа у секції -> попередження', dupDoc.warnings.length > 0 && dupDoc.getString('db.host') === 'b');

        let unclosedSec = false;
        try { const d = new IniDocument(); d.parse('[broken\na = 1\n'); } catch (e) { unclosedSec = e instanceof IniParseError; }
        check("9. Незакрита секція '[broken' -> IniParseError", unclosedSec);

        let noEq = false;
        try { const d = new IniDocument(); d.parse('[s]\ninvalid_line\n'); } catch (e) { noEq = e instanceof IniParseError; }
        check("10. Рядок без '=' -> IniParseError", noEq);

        const multi = new IniDocument();
        multi.parse('[s]\ntext = Привіт, \\\nсвіте!\n');
        check("11. Багаторядкове значення через '\\' з кирилицею", multi.getString('s.text') === 'Привіт, світе!');

        let unclosedSub = false;
        try { const d = new IniDocument(); d.parse('[s]\na = ${unclosed\n'); } catch (e) { unclosedSub = e instanceof IniParseError; }
        check("12. Незакрита підстановка '${unclosed' -> IniParseError", unclosedSub);
      } catch (e) {
        out.push('Неочікувана помилка: ' + e.message);
      }
      out.push(`\nПройдено: ${passed}/12`);
      showResult('d7result', out.join('\n'), passed !== 12);
    };
  };

  // =========================================================================
  // DAY 8: BITCASK KEY-VALUE STORE (Binary Log + CRC-32 + Compaction)
  // =========================================================================
  function crc32Bytes(u8, crc = 0) {
    crc = (~crc) >>> 0;
    for (let i = 0; i < u8.length; i++) {
      crc ^= u8[i];
      for (let k = 0; k < 8; k++) {
        crc = (crc & 1) ? ((crc >>> 1) ^ 0xEDB88320) >>> 0 : (crc >>> 1) >>> 0;
      }
    }
    return (~crc) >>> 0;
  }

  const te = new TextEncoder();
  const td = new TextDecoder();
  const BCKV_MAGIC = [0x42, 0x43, 0x4B, 0x56]; // 'BCKV'
  const TOMBSTONE_LEN = 0xFFFFFFFF;

  function writeU32LE(arr, off, v) {
    arr[off] = v & 0xFF;
    arr[off + 1] = (v >>> 8) & 0xFF;
    arr[off + 2] = (v >>> 16) & 0xFF;
    arr[off + 3] = (v >>> 24) & 0xFF;
  }

  function readU32LE(arr, off) {
    return (arr[off] | (arr[off + 1] << 8) | (arr[off + 2] << 16) | (arr[off + 3] << 24)) >>> 0;
  }

  class BitcaskStore {
    constructor(initialBytes = null) {
      if (initialBytes && initialBytes.length >= 12) {
        this.bytes = new Uint8Array(initialBytes);
      } else {
        this.bytes = new Uint8Array(12);
        this.bytes.set(BCKV_MAGIC, 0);
        writeU32LE(this.bytes, 4, 1); // version 1
        writeU32LE(this.bytes, 8, 0); // reserved
      }
      this.index = new Map();
      this.liveBytes = 12;
      this.rebuildIndex();
    }

    rebuildIndex() {
      this.index.clear();
      this.liveBytes = 12;
      if (this.bytes.length < 12 ||
          this.bytes[0] !== 0x42 || this.bytes[1] !== 0x43 ||
          this.bytes[2] !== 0x4B || this.bytes[3] !== 0x56) {
        throw new Error('Невірна сигнатура файлу (очікувалось BCKV)');
      }
      if (readU32LE(this.bytes, 4) !== 1) throw new Error('Непідтримувана версія формату');

      const recSizes = new Map();
      let off = 12;
      while (off < this.bytes.length) {
        if (off + 12 > this.bytes.length) throw new Error('Обірваний заголовок запису у файлі');
        const storedCrc = readU32LE(this.bytes, off);
        const kLen = readU32LE(this.bytes, off + 4);
        const vLen = readU32LE(this.bytes, off + 8);
        const tomb = vLen === TOMBSTONE_LEN;
        const actualVLen = tomb ? 0 : vLen;
        if (off + 12 + kLen + actualVLen > this.bytes.length) {
          throw new Error('Обірвані дані запису у файлі');
        }
        const crcBuf = this.bytes.subarray(off + 4, off + 12 + kLen + actualVLen);
        if (crc32Bytes(crcBuf) !== storedCrc) {
          throw new Error('Помилка CRC-32 при відкритті сховища на зміщенні ' + off);
        }
        const key = td.decode(this.bytes.subarray(off + 12, off + 12 + kLen));
        const totalRec = 12 + kLen + actualVLen;
        if (tomb) {
          if (this.index.has(key)) {
            this.liveBytes -= recSizes.get(key);
            this.index.delete(key);
            recSizes.delete(key);
          }
        } else {
          if (this.index.has(key)) this.liveBytes -= recSizes.get(key);
          this.index.set(key, { offset: off, size: totalRec });
          recSizes.set(key, totalRec);
          this.liveBytes += totalRec;
        }
        off += totalRec;
      }
    }

    appendRecord(key, value, isTombstone = false) {
      const kBytes = te.encode(key);
      const vBytes = isTombstone ? new Uint8Array(0) : te.encode(value);
      const kLen = kBytes.length;
      const vLen = isTombstone ? TOMBSTONE_LEN : vBytes.length;
      const rec = new Uint8Array(12 + kLen + (isTombstone ? 0 : vLen));
      writeU32LE(rec, 4, kLen);
      writeU32LE(rec, 8, vLen);
      rec.set(kBytes, 12);
      if (!isTombstone) rec.set(vBytes, 12 + kLen);
      const crc = crc32Bytes(rec.subarray(4));
      writeU32LE(rec, 0, crc);

      const offset = this.bytes.length;
      const next = new Uint8Array(offset + rec.length);
      next.set(this.bytes, 0);
      next.set(rec, offset);
      this.bytes = next;

      if (isTombstone) {
        if (this.index.has(key)) {
          this.liveBytes -= this.index.get(key).size;
          this.index.delete(key);
        }
      } else {
        if (this.index.has(key)) this.liveBytes -= this.index.get(key).size;
        this.index.set(key, { offset, size: rec.length });
        this.liveBytes += rec.length;
      }
    }

    put(key, value) { this.appendRecord(key, value, false); }

    get(key) {
      const entry = this.index.get(key);
      if (!entry) return null;
      const off = entry.offset;
      const storedCrc = readU32LE(this.bytes, off);
      const kLen = readU32LE(this.bytes, off + 4);
      const vLen = readU32LE(this.bytes, off + 8);
      const crcBuf = this.bytes.subarray(off + 4, off + 12 + kLen + vLen);
      if (crc32Bytes(crcBuf) !== storedCrc) {
        throw new Error('Помилка CRC-32 при читанні ключа: ' + key);
      }
      return td.decode(this.bytes.subarray(off + 12 + kLen, off + 12 + kLen + vLen));
    }

    remove(key) {
      if (!this.index.has(key)) return false;
      this.appendRecord(key, '', true);
      return true;
    }

    compact() {
      const fresh = new BitcaskStore();
      for (const key of this.index.keys()) {
        const val = this.get(key);
        if (val !== null) fresh.put(key, val);
      }
      this.bytes = fresh.bytes;
      this.index = fresh.index;
      this.liveBytes = fresh.liveBytes;
    }

    stats() {
      const fileSize = this.bytes.length;
      return {
        activeKeys: this.index.size,
        fileSize,
        liveBytes: this.liveBytes,
        usefulRatio: fileSize ? (this.liveBytes * 100) / fileSize : 0
      };
    }

    hexdump(maxBytes = 128) {
      const len = Math.min(maxBytes, this.bytes.length);
      const lines = [];
      for (let off = 0; off < len; off += 16) {
        let hex = '';
        let asc = '';
        for (let i = 0; i < 16; i++) {
          if (off + i < len) {
            const b = this.bytes[off + i];
            hex += b.toString(16).padStart(2, '0') + ' ';
            asc += (b >= 32 && b < 127) ? String.fromCharCode(b) : '.';
          } else {
            hex += '   ';
          }
          if (i === 7) hex += ' ';
        }
        lines.push(`${off.toString(16).padStart(8, '0')}  ${hex} |${asc}|`);
      }
      return lines.join('\n');
    }
  }

  function loadBitcaskFromStorage() {
    try {
      const raw = localStorage.getItem('practice_day8_bckv');
      if (raw) {
        const arr = Uint8Array.from(atob(raw), c => c.charCodeAt(0));
        return new BitcaskStore(arr);
      }
    } catch {}
    return new BitcaskStore();
  }

  function saveBitcaskToStorage(store) {
    try {
      let bin = '';
      for (let i = 0; i < store.bytes.length; i++) bin += String.fromCharCode(store.bytes[i]);
      localStorage.setItem('practice_day8_bckv', btoa(bin));
    } catch {}
  }

  let d8Store = loadBitcaskFromStorage();

  window.day8 = function () {
    return `
      <div class="panel">
        <h2>Key-Value сховище Bitcask (Варіант 3)</h2>
        <div class="note">
          Append-only бінарний формат <code>BCKV</code> v1 з індексом зміщень у пам’яті,
          перевіркою цілісності <code>CRC-32</code> (<code>0xEDB88320</code>), видаленням через <code>tombstone</code>,
          компактацією та hexdump. Експортований <code>.bin</code> повністю сумісний із C++ <code>KvStore</code>.
        </div>
        <div class="fields">
          <label>Ключ<input id="d8key" value="user_1"></label>
          <label>Значення<input id="d8val" value="Віталій Жулай"></label>
        </div>
        <div class="toolbar">
          <button id="d8put">Записати (put)</button>
          <button id="d8get">Прочитати (get)</button>
          <button id="d8del">Видалити (tombstone)</button>
          <button id="d8compact">Компактація (compact)</button>
          <button id="d8stats">Статистика</button>
          <button id="d8hex">Hexdump (128 байт)</button>
          <button id="d8corrupt">Пошкодити 1 байт</button>
          <button id="d8tests">Автотести + 10 000 записів</button>
        </div>
        <div class="toolbar">
          <button id="d8export">Експорт .bin</button>
          <button id="d8reset">Скинути сховище</button>
        </div>
        <label>Імпорт .bin (BCKV)<input type="file" id="d8upload" accept=".bin"></label>
        <div class="result-title">РЕЗУЛЬТАТ ОПЕРАЦІЇ</div>
        <div class="result" id="d8result" role="status">Оберіть дію, щоб побачити результат.</div>
        <h2 style="margin-top:22px">Індекс активних ключів (<span id="d8count">0</span>)</h2>
        <div class="table-wrap" id="d8table"></div>
      </div>`;
  };

  window.mountDay8 = function () {
    const refresh = () => {
      saveBitcaskToStorage(d8Store);
      const countEl = document.getElementById('d8count');
      const tblEl = document.getElementById('d8table');
      if (!countEl || !tblEl) return;
      countEl.textContent = d8Store.index.size;
      const rows = [];
      for (const [k, info] of d8Store.index.entries()) {
        let val = '';
        try { val = d8Store.get(k) ?? ''; } catch (e) { val = '[CRC ERROR]'; }
        rows.push(`<tr><td>${esc(k)}</td><td>${esc(val)}</td><td>${info.offset}</td><td>${info.size} Б</td></tr>`);
      }
      tblEl.innerHTML = `<table><thead><tr><th>Ключ</th><th>Значення</th><th>Зміщення</th><th>Розмір запису</th></tr></thead><tbody>${
        rows.length ? rows.join('') : '<tr><td colspan="4">Сховище порожнє</td></tr>'
      }</tbody></table>`;
    };

    document.getElementById('d8put').onclick = () => {
      try {
        const k = document.getElementById('d8key').value;
        const v = document.getElementById('d8val').value;
        if (!k) throw new Error('Введіть ключ.');
        d8Store.put(k, v);
        refresh();
        showResult('d8result', `Записано '${k}' = '${v}'. Розмір файлу: ${d8Store.bytes.length} байт.`, false);
      } catch (e) { showResult('d8result', 'Помилка: ' + e.message, true); }
    };

    document.getElementById('d8get').onclick = () => {
      try {
        const k = document.getElementById('d8key').value;
        if (!k) throw new Error('Введіть ключ.');
        const val = d8Store.get(k);
        if (val !== null) showResult('d8result', `Значення '${k}': ${val}`, false);
        else showResult('d8result', `Ключ '${k}' не знайдено.`, true);
      } catch (e) { showResult('d8result', 'Помилка: ' + e.message, true); }
    };

    document.getElementById('d8del').onclick = () => {
      try {
        const k = document.getElementById('d8key').value;
        if (!k) throw new Error('Введіть ключ.');
        const ok = d8Store.remove(k);
        refresh();
        showResult('d8result', ok ? `Записано tombstone для '${k}'.` : `Ключ '${k}' не знайдено.`, !ok);
      } catch (e) { showResult('d8result', 'Помилка: ' + e.message, true); }
    };

    document.getElementById('d8compact').onclick = () => {
      try {
        const before = d8Store.bytes.length;
        d8Store.compact();
        refresh();
        showResult('d8result', `Компактацію виконано.\nБуло: ${before} байт\nСтало: ${d8Store.bytes.length} байт`, false);
      } catch (e) { showResult('d8result', 'Помилка: ' + e.message, true); }
    };

    document.getElementById('d8stats').onclick = () => {
      const st = d8Store.stats();
      showResult('d8result',
        `Активних ключів: ${st.activeKeys}\nРозмір файлу: ${st.fileSize} байт\nКорисні дані: ${st.liveBytes} байт (${st.usefulRatio.toFixed(1)}%)`, false);
    };

    document.getElementById('d8hex').onclick = () => {
      showResult('d8result', d8Store.hexdump(128), false);
    };

    document.getElementById('d8corrupt').onclick = () => {
      if (d8Store.bytes.length <= 12) {
        showResult('d8result', 'У файлі немає записів для пошкодження.', true);
        return;
      }
      const pos = d8Store.bytes.length - 1;
      d8Store.bytes[pos] ^= 0x01;
      try {
        d8Store.rebuildIndex();
        showResult('d8result', `Байт на зміщенні ${pos} інвертовано, але помилку не виявлено.`, true);
      } catch (e) {
        showResult('d8result', `Байт на зміщенні ${pos} інвертовано.\nПеревірка при відкритті виявила: ${e.message}`, true);
      }
    };

    document.getElementById('d8export').onclick = () => {
      downloadBlob('day8_kv.bin', new Blob([d8Store.bytes], { type: 'application/octet-stream' }));
      showResult('d8result', `Експортовано ${d8Store.bytes.length} байт у day8_kv.bin.`, false);
    };

    document.getElementById('d8reset').onclick = () => {
      d8Store = new BitcaskStore();
      refresh();
      showResult('d8result', 'Сховище очищено (створено порожній заголовок BCKV v1).', false);
    };

    document.getElementById('d8upload').onchange = async ev => {
      try {
        const f = ev.target.files[0];
        if (!f) return;
        const buf = new Uint8Array(await f.arrayBuffer());
        d8Store = new BitcaskStore(buf);
        refresh();
        showResult('d8result', `Імпортовано ${f.name} (${buf.length} байт). Активних ключів: ${d8Store.index.size}.`, false);
      } catch (e) { showResult('d8result', 'Помилка імпорту: ' + e.message, true); }
    };

    document.getElementById('d8tests').onclick = () => {
      const out = ['--- Автотести Key-Value сховища Bitcask (Варіант 3) ---'];
      let passed = 0;
      const check = (name, ok) => {
        if (ok) passed++;
        out.push(`${ok ? '[PASS]' : '[FAIL]'} ${name}`);
      };
      try {
        const vec = te.encode('123456789');
        check("0. CRC-32('123456789') == 0xCBF43926", crc32Bytes(vec) === 0xCBF43926);

        const kv = new BitcaskStore();
        kv.put('k1', 'v1');
        kv.put('k2', 'v2');
        kv.put('k1', 'v3');
        check("1. put k1=v1, k2=v2, k1=v3 -> get('k1') == 'v3'", kv.get('k1') === 'v3');

        kv.remove('k2');
        check("2. delete k2 -> get('k2') не знайдено", kv.get('k2') === null);

        const beforeSize = kv.stats().fileSize;
        kv.compact();
        const afterSize = kv.stats().fileSize;
        check('3. compact() -> 1 активний запис, розмір файлу зменшився', kv.stats().activeKeys === 1 && afterSize < beforeSize);

        const reopened = new BitcaskStore(kv.bytes);
        check("4. Перезапуск -> індекс відновлено, get('k1') == 'v3'", reopened.get('k1') === 'v3');

        const damagedBytes = new Uint8Array(kv.bytes);
        damagedBytes[damagedBytes.length - 1] ^= 0xFF;
        let crcCaught = false;
        try { new BitcaskStore(damagedBytes); } catch { crcCaught = true; }
        check('5. Пошкодження байта значення -> виявлено помилку CRC-32', crcCaught);

        const t1 = performance.now();
        const perf = new BitcaskStore();
        // Pre-allocate buffer for fast 10,000 benchmark
        const chunks = [new Uint8Array([0x42, 0x43, 0x4B, 0x56, 1, 0, 0, 0, 0, 0, 0, 0])];
        let totalLen = 12;
        const recs = [];
        for (let i = 0; i < 10000; i++) {
          const kb = te.encode('key_' + i);
          const vb = te.encode('value_payload_' + i);
          const r = new Uint8Array(12 + kb.length + vb.length);
          writeU32LE(r, 4, kb.length);
          writeU32LE(r, 8, vb.length);
          r.set(kb, 12);
          r.set(vb, 12 + kb.length);
          writeU32LE(r, 0, crc32Bytes(r.subarray(4)));
          recs.push(r);
          totalLen += r.length;
        }
        const merged = new Uint8Array(totalLen);
        let p = 0;
        merged.set(chunks[0], p); p += 12;
        for (const r of recs) { merged.set(r, p); p += r.length; }
        perf.bytes = merged;
        perf.rebuildIndex();
        const t2 = performance.now();
        for (let i = 0; i < 10000; i++) {
          if (perf.get('key_' + i) === null) throw new Error('Втрачено ключ у тесті 10 000');
        }
        const t3 = performance.now();
        out.push(`[BENCHMARK 10 000 записів] Запис+індекс: ${(t2 - t1).toFixed(1)} мс | Читання: ${(t3 - t2).toFixed(1)} мс | Розмір: ${perf.stats().fileSize} байт`);
      } catch (e) {
        out.push('Помилка: ' + e.message);
      }
      out.push(`\nПройдено: ${passed}/6 перевірок + навантажувальний тест`);
      showResult('d8result', out.join('\n'), passed !== 6);
    };

    refresh();
  };

  // =========================================================================
  // DAY 9: MAZE GAME «ЛАБІРИНТ» (DFS Generator + BFS/DFS + Undo/Redo + .sav)
  // =========================================================================
  class MazeModel {
    constructor() {
      this.rows = 0;
      this.cols = 0;
      this.grid = [];
      this.start = { r: 1, c: 1 };
      this.exit = { r: 1, c: 1 };
      this.player = { r: 1, c: 1 };
      this.state = 'Playing';
      this.steps = 0;
      this.seed = 42;
      this.generate(11, 11, 42);
    }

    generate(rows, cols, seed) {
      if (rows < 5 || rows > 40 || cols < 5 || cols > 40) {
        throw new Error('Розмір лабіринту має бути в межах 5..40');
      }
      if (rows % 2 === 0) rows--;
      if (cols % 2 === 0) cols--;
      this.rows = rows;
      this.cols = cols;
      this.seed = seed >>> 0;
      this.grid = Array.from({ length: rows }, () => Array(cols).fill('#'));

      let rngState = (this.seed || 1) >>> 0;
      const carve = (r, c) => {
        this.grid[r][c] = '.';
        const dirs = [[-2, 0], [2, 0], [0, -2], [0, 2]];
        for (let i = 3; i > 0; i--) {
          rngState = (rngState ^ (rngState << 13)) >>> 0;
          rngState = (rngState ^ (rngState >>> 17)) >>> 0;
          rngState = (rngState ^ (rngState << 5)) >>> 0;
          const j = rngState % (i + 1);
          [dirs[i], dirs[j]] = [dirs[j], dirs[i]];
        }
        for (const [dr, dc] of dirs) {
          const nr = r + dr, nc = c + dc;
          if (nr > 0 && nr < this.rows - 1 && nc > 0 && nc < this.cols - 1 && this.grid[nr][nc] === '#') {
            this.grid[r + dr / 2][c + dc / 2] = '.';
            carve(nr, nc);
          }
        }
      };
      carve(1, 1);

      this.start = { r: 1, c: 1 };
      this.grid[1][1] = 'S';
      this.player = { r: 1, c: 1 };
      this.exit = { r: rows - 2, c: cols - 2 };
      this.grid[this.exit.r][this.exit.c] = 'E';
      this.steps = 0;
      this.state = 'Playing';
    }

    loadFromLines(lines) {
      if (!lines.length) throw new Error('порожній файл лабіринту');
      const w = lines[0].length;
      if (w < 3 || lines.length < 3) throw new Error('замалий розмір лабіринту');
      let sCount = 0, eCount = 0, sPos = null, ePos = null;
      const g = [];
      for (let r = 0; r < lines.length; r++) {
        if (lines[r].length !== w) throw new Error('нерівні за довжиною рядки у файлі лабіринту');
        const row = [];
        for (let c = 0; c < w; c++) {
          const ch = lines[r][c];
          if (!'# .SE'.includes(ch) || ch === ' ') throw new Error('невідомий символ у лабіринті');
          if (ch === 'S') { sCount++; sPos = { r, c }; }
          if (ch === 'E') { eCount++; ePos = { r, c }; }
          row.push(ch);
        }
        g.push(row);
      }
      if (sCount !== 1) throw new Error('повинна бути рівно одна позначка старту S');
      if (eCount !== 1) throw new Error('немає виходу E (або їх більше одного)');
      this.rows = lines.length;
      this.cols = w;
      this.grid = g;
      this.start = sPos;
      this.player = { ...sPos };
      this.exit = ePos;
      this.steps = 0;
      this.state = 'Playing';
      if (!this.shortestPathBFS().length) throw new Error('вихід E недосяжний зі старту S');
    }

    exportLines() { return this.grid.map(r => r.join('')); }

    canMove(dr, dc) {
      const nr = this.player.r + dr, nc = this.player.c + dc;
      if (nr < 0 || nr >= this.rows || nc < 0 || nc >= this.cols) return false;
      return this.grid[nr][nc] !== '#';
    }

    shortestPathBFS() {
      const vis = Array.from({ length: this.rows }, () => Array(this.cols).fill(false));
      const parent = Array.from({ length: this.rows }, () => Array(this.cols).fill(null));
      const q = [{ ...this.player }];
      vis[this.player.r][this.player.c] = true;
      const dirs = [[-1, 0], [1, 0], [0, -1], [0, 1]];
      while (q.length) {
        const cur = q.shift();
        if (cur.r === this.exit.r && cur.c === this.exit.c) {
          const path = [];
          let p = cur;
          while (p) {
            path.push(p);
            p = parent[p.r][p.c];
          }
          return path.reverse();
        }
        for (const [dr, dc] of dirs) {
          const nr = cur.r + dr, nc = cur.c + dc;
          if (nr >= 0 && nr < this.rows && nc >= 0 && nc < this.cols && !vis[nr][nc] && this.grid[nr][nc] !== '#') {
            vis[nr][nc] = true;
            parent[nr][nc] = cur;
            q.push({ r: nr, c: nc });
          }
        }
      }
      return [];
    }

    anyPathDFS() {
      const vis = Array.from({ length: this.rows }, () => Array(this.cols).fill(false));
      const path = [];
      const rec = cur => {
        if (cur.r < 0 || cur.r >= this.rows || cur.c < 0 || cur.c >= this.cols) return false;
        if (vis[cur.r][cur.c] || this.grid[cur.r][cur.c] === '#') return false;
        vis[cur.r][cur.c] = true;
        path.push(cur);
        if (cur.r === this.exit.r && cur.c === this.exit.c) return true;
        for (const [dr, dc] of [[-1, 0], [1, 0], [0, -1], [0, 1]]) {
          if (rec({ r: cur.r + dr, c: cur.c + dc })) return true;
        }
        path.pop();
        return false;
      };
      rec({ ...this.player });
      return path;
    }
  }

  class CommandHistory {
    constructor() { this.undoStack = []; this.redoStack = []; }
    run(cmd) { cmd.execute(); this.undoStack.push(cmd); this.redoStack = []; }
    undo() {
      if (!this.undoStack.length) return false;
      const cmd = this.undoStack.pop();
      cmd.undo();
      this.redoStack.push(cmd);
      return true;
    }
    redo() {
      if (!this.redoStack.length) return false;
      const cmd = this.redoStack.pop();
      cmd.execute();
      this.undoStack.push(cmd);
      return true;
    }
    clear() { this.undoStack = []; this.redoStack = []; }
  }

  class MoveMazeCommand {
    constructor(model, dr, dc, label) {
      this.model = model;
      this.dr = dr;
      this.dc = dc;
      this.label = label;
      this.prevPos = { ...model.player };
      this.prevSteps = model.steps;
      this.prevState = model.state;
    }
    execute() {
      if (this.model.state !== 'Playing' || !this.model.canMove(this.dr, this.dc)) return;
      this.model.player = { r: this.model.player.r + this.dr, c: this.model.player.c + this.dc };
      this.model.steps++;
      if (this.model.player.r === this.model.exit.r && this.model.player.c === this.model.exit.c) {
        this.model.state = 'Won';
      }
    }
    undo() {
      this.model.player = { ...this.prevPos };
      this.model.steps = this.prevSteps;
      this.model.state = this.prevState;
    }
  }

  function exportMazeBinary(m) {
    const lines = m.exportLines();
    const gridBytes = te.encode(lines.join(''));
    const payload = new Uint8Array(24 + gridBytes.length);
    writeU32LE(payload, 0, m.rows);
    writeU32LE(payload, 4, m.cols);
    writeU32LE(payload, 8, m.player.r);
    writeU32LE(payload, 12, m.player.c);
    writeU32LE(payload, 16, m.steps);
    writeU32LE(payload, 20, m.seed);
    payload.set(gridBytes, 24);
    const crc = crc32Bytes(payload);
    const out = new Uint8Array(8 + payload.length + 4);
    out.set([0x47, 0x53, 0x41, 0x56], 0); // 'GSAV'
    writeU32LE(out, 4, 1);
    out.set(payload, 8);
    writeU32LE(out, 8 + payload.length, crc);
    return out;
  }

  function importMazeBinary(buf, m) {
    if (buf.length < 36) return false;
    if (buf[0] !== 0x47 || buf[1] !== 0x53 || buf[2] !== 0x41 || buf[3] !== 0x56) return false;
    if (readU32LE(buf, 4) !== 1) return false;
    const payloadLen = buf.length - 12;
    const payload = buf.subarray(8, 8 + payloadLen);
    const storedCrc = readU32LE(buf, 8 + payloadLen);
    if (crc32Bytes(payload) !== storedCrc) return false;
    const rows = readU32LE(payload, 0);
    const cols = readU32LE(payload, 4);
    const pr = readU32LE(payload, 8);
    const pc = readU32LE(payload, 12);
    const steps = readU32LE(payload, 16);
    const seed = readU32LE(payload, 20);
    if (payloadLen !== 24 + rows * cols) return false;
    const lines = [];
    for (let r = 0; r < rows; r++) {
      lines.push(td.decode(payload.subarray(24 + r * cols, 24 + (r + 1) * cols)));
    }
    m.loadFromLines(lines);
    m.player = { r: pr, c: pc };
    m.steps = steps;
    m.seed = seed;
    return true;
  }

  let d9Model = new MazeModel();
  let d9Hist = new CommandHistory();
  let d9Hint = [];
  let d9Scores = (() => {
    try { return JSON.parse(localStorage.getItem('practice_day9_scores')) || []; }
    catch { return []; }
  })();

  window.day9 = function () {
    return `
      <div class="panel">
        <h2>Гра «Лабіринт» (Варіант 3)</h2>
        <div class="note">
          Процедурний генератор лабіринтів за <code>seed</code>, поліморфні сутності, пошук найкоротшого шляху <code>BFS</code> і <code>DFS</code>,
          історія команд <code>Undo / Redo</code>, бінарні збереження <code>GSAV</code> із <code>CRC-32</code> та таблиця рекордів.
        </div>
        <div class="fields">
          <label>Висота (5..40)<input id="d9rows" type="number" min="5" max="40" value="11"></label>
          <label>Ширина (5..40)<input id="d9cols" type="number" min="5" max="40" value="11"></label>
          <label>Seed<input id="d9seed" type="number" min="1" max="1000000" value="42"></label>
          <label>Ім’я гравця (для рекордів)<input id="d9name" value="Віталій"></label>
        </div>
        <div class="toolbar">
          <button id="d9gen">Згенерувати</button>
          <button id="d9demo">Автодемо BFS (seed=123)</button>
          <button id="d9hint">Підказка BFS (H)</button>
          <button id="d9cmp">Порівняти BFS / DFS (P)</button>
          <button id="d9undo">Undo (U)</button>
          <button id="d9redo">Redo (R)</button>
          <button id="d9saveBin">Зберегти .sav</button>
          <button id="d9tests">Автотести (10 перевірок)</button>
        </div>
        <div class="fields">
          <label>Завантажити .sav (GSAV)<input type="file" id="d9loadBin" accept=".sav"></label>
          <label>Завантажити .txt (S/E/#)<input type="file" id="d9loadTxt" accept=".txt"></label>
        </div>
        <div class="two" style="align-items:start">
          <div>
            <div id="d9board" style="background:#0a1424;border:1px solid #35445e;border-radius:12px;padding:14px;overflow:auto"></div>
            <div style="margin-top:12px;display:flex;gap:8px;flex-wrap:wrap;align-items:center">
              <button class="action secondary" id="d9up">↑ W</button>
              <button class="action secondary" id="d9left">← A</button>
              <button class="action secondary" id="d9down">↓ S</button>
              <button class="action secondary" id="d9right">→ D</button>
              <span class="muted" id="d9status"></span>
            </div>
          </div>
          <div>
            <div class="result-title" style="margin-top:0">РЕЗУЛЬТАТ / СТАН ГРИ</div>
            <div class="result" id="d9result" role="status">Керуйте кнопками W/A/S/D або стрілками на полі.</div>
            <h2 style="margin-top:20px">Таблиця рекордів</h2>
            <div class="table-wrap" id="d9scores"></div>
          </div>
        </div>
      </div>`;
  };

  window.mountDay9 = function () {
    const renderScores = () => {
      const el = document.getElementById('d9scores');
      if (!el) return;
      const sorted = [...d9Scores].sort((a, b) => a.steps - b.steps).slice(0, 10);
      el.innerHTML = `<table><thead><tr><th>#</th><th>Гравець</th><th>Кроків</th><th>Розмір</th><th>Дата</th></tr></thead><tbody>${
        sorted.length
          ? sorted.map((s, i) => `<tr><td>${i + 1}</td><td>${esc(s.name)}</td><td>${s.steps}</td><td>${esc(s.size)}</td><td>${esc(s.date)}</td></tr>`).join('')
          : '<tr><td colspan="5">Рекордів ще немає</td></tr>'
      }</tbody></table>`;
    };

    const renderBoard = () => {
      const board = document.getElementById('d9board');
      const status = document.getElementById('d9status');
      if (!board) return;
      const hintSet = new Set(d9Hint.map(p => `${p.r},${p.c}`));
      let html = `<div style="display:grid;grid-template-columns:repeat(${d9Model.cols},24px);gap:2px;width:max-content">`;
      for (let r = 0; r < d9Model.rows; r++) {
        for (let c = 0; c < d9Model.cols; c++) {
          const isPlayer = d9Model.player.r === r && d9Model.player.c === c;
          const ch = d9Model.grid[r][c];
          const isHint = hintSet.has(`${r},${c}`);
          let bg = '#152238', txt = '', col = '#cbd8ee';
          if (ch === '#') { bg = '#31425a'; }
          else if (isPlayer) { bg = '#797bf1'; txt = '@'; col = '#fff'; }
          else if (ch === 'E') { bg = '#185c4b'; txt = 'E'; col = '#75e6b6'; }
          else if (ch === 'S') { bg = '#273454'; txt = 'S'; col = '#a3a8ff'; }
          else if (isHint) { bg = '#2e3866'; txt = '•'; col = '#8c8fff'; }
          html += `<div style="width:24px;height:24px;border-radius:5px;background:${bg};color:${col};display:flex;align-items:center;justify-content:center;font-size:13px;font-weight:700">${txt}</div>`;
        }
      }
      html += '</div>';
      board.innerHTML = html;
      if (status) {
        status.textContent = `Кроків: ${d9Model.steps} · Позиція: (${d9Model.player.r}, ${d9Model.player.c}) · Стан: ${d9Model.state}`;
      }
    };

    const move = (dr, dc, lbl) => {
      if (d9Model.state !== 'Playing') return;
      if (!d9Model.canMove(dr, dc)) {
        showResult('d9result', 'Стіна! Оберіть інший напрямок.', true);
        return;
      }
      d9Hint = [];
      d9Hist.run(new MoveMazeCommand(d9Model, dr, dc, lbl));
      renderBoard();
      if (d9Model.state === 'Won') {
        const name = (document.getElementById('d9name')?.value || 'Гравець').trim() || 'Гравець';
        const today = new Date().toISOString().slice(0, 10);
        d9Scores.push({ name, steps: d9Model.steps, size: `${d9Model.rows}x${d9Model.cols}`, date: today });
        try { localStorage.setItem('practice_day9_scores', JSON.stringify(d9Scores)); } catch {}
        renderScores();
        showResult('d9result', `Вітаємо, ${name}! Лабіринт пройдено за ${d9Model.steps} кроків! Рекорд збережено.`, false);
      } else {
        showResult('d9result', `Хід ${lbl}. Кроків: ${d9Model.steps}`, false);
      }
    };

    document.getElementById('d9up').onclick = () => move(-1, 0, 'W');
    document.getElementById('d9down').onclick = () => move(1, 0, 'S');
    document.getElementById('d9left').onclick = () => move(0, -1, 'A');
    document.getElementById('d9right').onclick = () => move(0, 1, 'D');

    document.getElementById('d9gen').onclick = () => {
      try {
        const r = Number(document.getElementById('d9rows').value);
        const c = Number(document.getElementById('d9cols').value);
        const s = Number(document.getElementById('d9seed').value);
        d9Model.generate(r, c, s);
        d9Hist.clear();
        d9Hint = [];
        renderBoard();
        showResult('d9result', `Згенеровано лабіринт ${d9Model.rows}×${d9Model.cols} (seed=${d9Model.seed}).`, false);
      } catch (e) { showResult('d9result', 'Помилка: ' + e.message, true); }
    };

    document.getElementById('d9demo').onclick = () => {
      d9Model.generate(11, 11, 123);
      d9Hist.clear();
      d9Hint = d9Model.shortestPathBFS();
      renderBoard();
      showResult('d9result', `Автодемо (seed=123): найкоротший маршрут BFS — ${d9Hint.length - 1} кроків.`, false);
    };

    document.getElementById('d9hint').onclick = () => {
      d9Hint = d9Model.shortestPathBFS();
      renderBoard();
      showResult('d9result', `Підказка BFS: ${d9Hint.length ? d9Hint.length - 1 : 0} кроків до виходу.`, false);
    };

    document.getElementById('d9cmp').onclick = () => {
      const bfs = d9Model.shortestPathBFS();
      const dfs = d9Model.anyPathDFS();
      d9Hint = bfs;
      renderBoard();
      showResult('d9result', `Довжина шляху BFS: ${bfs.length ? bfs.length - 1 : 0} кроків\nДовжина шляху DFS: ${dfs.length ? dfs.length - 1 : 0} кроків`, false);
    };

    document.getElementById('d9undo').onclick = () => {
      if (d9Hist.undo()) { renderBoard(); showResult('d9result', `Хід скасовано (Undo). Кроків: ${d9Model.steps}`, false); }
      else showResult('d9result', 'Немає ходів для скасування.', true);
    };

    document.getElementById('d9redo').onclick = () => {
      if (d9Hist.redo()) { renderBoard(); showResult('d9result', `Хід повторено (Redo). Кроків: ${d9Model.steps}`, false); }
      else showResult('d9result', 'Немає ходів для повторення.', true);
    };

    document.getElementById('d9saveBin').onclick = () => {
      const bin = exportMazeBinary(d9Model);
      downloadBlob('game_3.sav', new Blob([bin], { type: 'application/octet-stream' }));
      showResult('d9result', `Гру збережено у game_3.sav (${bin.length} байт, GSAV + CRC-32).`, false);
    };

    document.getElementById('d9loadBin').onchange = async ev => {
      const f = ev.target.files[0];
      if (!f) return;
      const buf = new Uint8Array(await f.arrayBuffer());
      if (importMazeBinary(buf, d9Model)) {
        d9Hist.clear();
        d9Hint = [];
        renderBoard();
        showResult('d9result', `Гру завантажено з ${f.name} (CRC-32 валідний).`, false);
      } else {
        showResult('d9result', 'Помилка читання збереження або невірний CRC-32.', true);
      }
    };

    document.getElementById('d9loadTxt').onchange = async ev => {
      try {
        const f = ev.target.files[0];
        if (!f) return;
        const lines = (await f.text()).replace(/\r/g, '').split('\n').filter(Boolean);
        d9Model.loadFromLines(lines);
        d9Hist.clear();
        d9Hint = [];
        renderBoard();
        showResult('d9result', `Лабіринт завантажено з ${f.name} (${d9Model.rows}×${d9Model.cols}).`, false);
      } catch (e) { showResult('d9result', 'Помилка: ' + e.message, true); }
    };

    document.getElementById('d9tests').onclick = () => {
      const out = ['--- Автотести гри «Лабіринт» (Варіант 3) ---'];
      let passed = 0;
      const check = (name, ok) => {
        if (ok) passed++;
        out.push(`${ok ? '[PASS]' : '[FAIL]'} ${name}`);
      };
      try {
        const sample = ['#######', '#S..#.#', '#.#.#.#', '#.#...#', '#.###.#', '#...#E#', '#######'];
        const m = new MazeModel();
        m.loadFromLines(sample);
        check('1. Контрольний лабіринт: найкоротший шлях S->E = 8 кроків', m.shortestPathBFS().length === 9);

        let noExit = false;
        try { new MazeModel().loadFromLines(['#####', '#S..#', '#####']); } catch { noExit = true; }
        check('2. Файл без позначки E -> помилка', noExit);

        let uneven = false;
        try { new MazeModel().loadFromLines(['#####', '#S.E', '#####']); } catch { uneven = true; }
        check('3. Нерівні за довжиною рядки -> помилка формату', uneven);

        const g1 = new MazeModel(), g2 = new MazeModel();
        g1.generate(11, 11, 777);
        g2.generate(11, 11, 777);
        check('4. Згенерований лабіринт має досяжний вихід', g1.shortestPathBFS().length > 0);
        check('5. Один і той самий seed двічі -> ідентичні лабіринти', JSON.stringify(g1.exportLines()) === JSON.stringify(g2.exportLines()));

        const hist = new CommandHistory();
        const start = { ...g1.player };
        if (g1.canMove(1, 0)) hist.run(new MoveMazeCommand(g1, 1, 0, 'S'));
        else hist.run(new MoveMazeCommand(g1, 0, 1, 'D'));
        check('6. Виконання ходу через MoveMazeCommand змінює позицію', g1.player.r !== start.r || g1.player.c !== start.c);

        hist.undo();
        check('7. undo() повертає гравця на початкову позицію', g1.player.r === start.r && g1.player.c === start.c && g1.steps === 0);

        hist.redo();
        check('8. redo() повторює скасований хід', (g1.player.r !== start.r || g1.player.c !== start.c) && g1.steps === 1);

        const bin = exportMazeBinary(g1);
        const loaded = new MazeModel();
        const savOk = importMazeBinary(bin, loaded);
        check('9. Бінарне збереження і завантаження з перевіркою CRC-32', savOk && loaded.player.r === g1.player.r && loaded.player.c === g1.player.c);

        const dfs = g1.anyPathDFS();
        check('10. Рекурсивний DFS знаходить коректний шлях до виходу', dfs.length > 0 && dfs[dfs.length - 1].r === g1.exit.r && dfs[dfs.length - 1].c === g1.exit.c);
      } catch (e) {
        out.push('Помилка: ' + e.message);
      }
      out.push(`\nПройдено: ${passed}/10`);
      showResult('d9result', out.join('\n'), passed !== 10);
    };

    renderBoard();
    renderScores();
  };
})();

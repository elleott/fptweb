// FPToolkit Web IDE — main program : editor, files, terminal, compiler and graphics window.
import { store, validName, uniqueName } from "./store.js";
import { EXAMPLES, TEMPLATE } from "./examples.js";
import { Terminal, locLink } from "./terminal.js";
import { Shell } from "./shell.js";
import { Compiler, formatBytes } from "./compiler.js";
import { Runner } from "./runner.js";
import { FP, fpHint } from "./hints.js";

const $ = (id) => document.getElementById(id);
const LIB = "FPToolkit_sdl3.c";
const SHELL_PROMPT = "student@fptoolkit:~$ ";
window.__ideBooted = true;

// ====================================================================== state
const settings = store.loadSettings();
const layout = store.loadLayout();
const docs = new Map();            // file name -> CodeMirror.Doc
const scrollOf = new Map();        // file name -> scroll position
const builds = new Map();          // program name -> compiled JavaScript
const diagState = new Map();       // file name -> { marks, lines, gutters }
let libText = "";
let active = null;                 // name of the file shown in the editor
let lastC = null;                  // last .c file the user looked at : this is what Run compiles
let compiling = false;
let compilerReady = false;
let saveTimer = 0;
let compiler = new Compiler();
let programDone = null;            // resolves when the running program ends
let fatalShown = false;           // a crash was already reported for the running program
let windowShown = false;          // has the running program opened a graphics window ?

// ====================================================================== small helpers
function toast(msg, kind) {
  const t = document.createElement("div");
  t.className = "toast" + (kind === "err" ? " err" : "");
  t.textContent = msg;
  $("toasts").appendChild(t);
  setTimeout(() => t.remove(), kind === "err" ? 6000 : 2800);
}
function el(tag, cls, text) { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; }
function download(name, data, type) {
  const blob = new Blob([data], { type: type || "text/plain" });
  const a = el("a"); a.href = URL.createObjectURL(blob); a.download = name;
  document.body.appendChild(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}
function askText({ title, label, value = "", ok = "OK", validate }) {
  return new Promise((resolve) => {
    const dlg = $("dlg-text"), form = $("dlg-text-form"), inp = $("dlg-text-input"), err = $("dlg-text-err");
    $("dlg-text-title").textContent = title; $("dlg-text-label").textContent = label; $("dlg-text-ok").textContent = ok;
    inp.value = value; err.hidden = true;
    let done = false;
    const finish = (v) => { if (done) return; done = true; form.removeEventListener("submit", onSubmit); dlg.removeEventListener("close", onClose); $("dlg-text-cancel").onclick = null; if (dlg.open) dlg.close(); resolve(v); };
    const onSubmit = (e) => { e.preventDefault(); const v = inp.value.trim(); const bad = validate ? validate(v) : null; if (bad) { err.textContent = bad; err.hidden = false; inp.focus(); return; } finish(v); };
    const onClose = () => finish(null);
    form.addEventListener("submit", onSubmit); dlg.addEventListener("close", onClose);
    $("dlg-text-cancel").onclick = () => finish(null);
    dlg.showModal(); inp.focus(); inp.select();
  });
}
function confirmBox({ title, msg, ok = "OK" }) {
  return new Promise((resolve) => {
    const dlg = $("dlg-confirm");
    $("dlg-confirm-title").textContent = title; $("dlg-confirm-msg").textContent = msg; $("dlg-confirm-ok").textContent = ok;
    let done = false;
    const finish = (v) => { if (done) return; done = true; dlg.removeEventListener("close", onClose); $("dlg-confirm-ok").onclick = null; $("dlg-confirm-cancel").onclick = null; if (dlg.open) dlg.close(); resolve(v); };
    const onClose = () => finish(false);
    dlg.addEventListener("close", onClose);
    $("dlg-confirm-ok").onclick = (e) => { e.preventDefault(); finish(true); };
    $("dlg-confirm-cancel").onclick = () => finish(false);
    dlg.showModal(); $("dlg-confirm-cancel").focus();
  });
}

// ====================================================================== settings, theme
function effectiveTheme() {
  if (settings.theme === "light" || settings.theme === "dark") return settings.theme;
  return matchMedia("(prefers-color-scheme: dark)").matches ? "dark" : "light";
}
function applySettings() {
  document.documentElement.dataset.theme = settings.theme;
  document.documentElement.style.setProperty("--editor-font", settings.fontSize + "px");
  document.documentElement.style.setProperty("--term-font", (settings.termFontSize || 13) + "px");
  if (cm) cm.refresh();
  const t = document.getElementById("term"); if (t) t.scrollTop = t.scrollHeight;
}
function saveSettings() { store.saveSettings(settings); }

// ====================================================================== project (files)
function loadProject() {
  const p = store.loadProject();
  const files = {};
  if (p && p.files && typeof p.files === "object") for (const [k, v] of Object.entries(p.files)) if (typeof v === "string" && !validName(k)) files[k] = v;
  if (!Object.keys(files).length) files["shapes.c"] = EXAMPLES[0].code;
  return { files, active: p && files[p.active] !== undefined ? p.active : Object.keys(files)[0], lastC: p && p.lastC };
}

const mode = (() => {
  const base = CodeMirror.resolveMode("text/x-csrc");
  const builtin = Object.assign({}, base.builtin || {});
  FP.forEach(([n]) => { builtin[n] = true; });
  ["Gi_events", "G_events", "G_resize_window"].forEach((n) => { builtin[n] = true; });
  CodeMirror.defineMIME("text/x-fptoolkit", Object.assign({}, base, { builtin }));
  return "text/x-fptoolkit";
})();

const project = loadProject();
Object.entries(project.files).forEach(([n, t]) => docs.set(n, CodeMirror.Doc(t, mode)));
active = project.active;
lastC = /\.c$/.test(project.lastC || "") && docs.has(project.lastC) ? project.lastC : (/\.c$/.test(active) ? active : null);

// ====================================================================== editor
const cm = CodeMirror($("editor-host"), {
  value: docs.get(active), mode, theme: "ide", lineNumbers: true, indentUnit: 3, tabSize: 3, indentWithTabs: false, smartIndent: true,
  matchBrackets: true, autoCloseBrackets: true, styleActiveLine: true, lineWrapping: false, foldGutter: { rangeFinder: CodeMirror.fold.brace },
  gutters: ["CodeMirror-linenumbers", "CodeMirror-foldgutter", "lint-gutter"], viewportMargin: 30,
  extraKeys: {
    "Ctrl-Enter": () => runMain(), "Cmd-Enter": () => runMain(),
    "Ctrl-S": () => downloadCurrent(), "Cmd-S": () => downloadCurrent(),
    "Ctrl-/": "toggleComment", "Cmd-/": "toggleComment",
    "Ctrl-Space": (c) => c.showHint({ hint: fpHint, completeSingle: false }),
    "Tab": (c) => { if (c.somethingSelected()) c.indentSelection("add"); else c.replaceSelection(" ".repeat(c.getOption("indentUnit") - (c.getCursor().ch % c.getOption("indentUnit"))), "end"); },
    "Shift-Tab": (c) => c.indentSelection("subtract"),
    "Ctrl-F": "findPersistent", "Cmd-F": "findPersistent", "Ctrl-G": "jumpToLine", "Alt-G": "jumpToLine",
  },
});
cm.on("inputRead", (c, ch) => {
  if (c.state.completionActive || c.getOption("readOnly")) return;
  const cur = c.getCursor(), before = c.getLine(cur.line).slice(0, cur.ch);
  if (/(^|[^\w])G_\w*$/.test(before) && ch.text[0] !== "" ) c.showHint({ hint: fpHint, completeSingle: false });
});
cm.on("cursorActivity", () => { const p = cm.getCursor(); $("es-pos").textContent = "Ln " + (p.line + 1) + ", Col " + (p.ch + 1); });
cm.on("change", () => { if (cm.getOption("readOnly")) return; clearDiagnostics(active); scheduleSave(); });
cm.on("swapDoc", () => { $("es-pos").textContent = "Ln 1, Col 1"; });

function scheduleSave() {
  $("es-save").textContent = "Saving…";
  clearTimeout(saveTimer);
  saveTimer = setTimeout(saveNow, 400);
}
function currentFiles() {
  const f = {};
  for (const [n, d] of docs) if (n !== LIB) f[n] = d.getValue();
  return f;
}
function saveNow() {
  clearTimeout(saveTimer);
  const ok = store.saveProject({ files: currentFiles(), active: active === LIB ? lastC || Object.keys(project.files)[0] : active, lastC });
  $("es-save").textContent = ok ? "Saved in this browser" : "⚠ Not saved (browser storage unavailable) — use Download";
}
addEventListener("beforeunload", saveNow);
document.addEventListener("visibilitychange", () => { if (document.hidden) saveNow(); });

function userFiles() { return [...docs.keys()].filter((n) => n !== LIB); }
function textOf(name) { return name === LIB ? libText : docs.has(name) ? docs.get(name).getValue() : ""; }

// ---- tabs
function renderTabs() {
  const bar = $("tabs");
  bar.textContent = "";
  for (const name of userFiles()) {
    const tab = el("div", "tab"); tab.setAttribute("role", "tab"); tab.tabIndex = 0; tab.dataset.name = name;
    tab.setAttribute("aria-selected", String(name === active));
    const label = el("span", "tab-label", name);
    const x = el("span", "x", "×"); x.title = "Delete " + name; x.setAttribute("aria-label", "Delete " + name);
    tab.append(label, x);
    tab.addEventListener("click", (e) => { if (e.target === x) { deleteFile(name); } else switchTo(name); });
    tab.addEventListener("keydown", (e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); switchTo(name); } else if (e.key === "F2") renameFile(name); });
    label.addEventListener("dblclick", () => renameFile(name));
    label.title = "Double-click to rename";
    bar.appendChild(tab);
  }
  const add = el("button", "tab tab-add", "+"); add.title = "New file (Alt+N)"; add.setAttribute("aria-label", "New file");
  add.addEventListener("click", newFile);
  bar.appendChild(add);
  if (libText) {
    const lib = el("div", "tab lib"); lib.setAttribute("role", "tab"); lib.tabIndex = 0;
    lib.setAttribute("aria-selected", String(active === LIB)); lib.title = "The built-in graphics library (read-only).  Your programs include it with #include \"FPToolkit_sdl3.c\"";
    lib.append(el("span", "lock", "🔒"), el("span", "tab-label", LIB));
    lib.addEventListener("click", () => switchTo(LIB));
    lib.addEventListener("keydown", (e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); switchTo(LIB); } });
    bar.appendChild(lib);
  }
  const sel = bar.querySelector('[aria-selected="true"]');
  if (sel && sel.scrollIntoView) sel.scrollIntoView({ block: "nearest", inline: "nearest" });
  updateRunLabel();
}

function switchTo(name) {
  if (!docs.has(name) || name === active && cm.getDoc() === docs.get(name)) { active = name; renderTabs(); return; }
  scrollOf.set(active, cm.getScrollInfo());
  active = name;
  if (name !== LIB && /\.c$/.test(name)) lastC = name;
  const ro = name === LIB;
  cm.swapDoc(docs.get(name));
  cm.setOption("readOnly", ro);
  cm.getWrapperElement().classList.toggle("cm-readonly", ro);
  const s = scrollOf.get(name); if (s) cm.scrollTo(s.left, s.top);
  $("es-lang").textContent = ro ? "C · built-in library · read-only" : (/\.h$/.test(name) ? "C header" : "C");
  renderTabs(); updateDiagStatus();
  cm.refresh();
  scheduleSave();
}

async function newFile() {
  const name = await askText({
    title: "New file", label: "File name (it should end in .c, or .h for a header)", value: uniqueName(Object.fromEntries(userFiles().map((n) => [n, 1])), "program.c"), ok: "Create",
    validate: (v) => validName(v) || (docs.has(v) ? "A file with that name already exists." : null),
  });
  if (!name) return;
  const final = /\.[A-Za-z]+$/.test(name) ? name : name + ".c";
  docs.set(final, CodeMirror.Doc(/\.h$/.test(final) ? "#ifndef GUARD_H\n#define GUARD_H\n\n\n\n#endif\n" : TEMPLATE, mode));
  switchTo(final); saveNow();
  cm.focus(); cm.setCursor({ line: cm.lineCount(), ch: 0 });
}

async function renameFile(name) {
  const to = await askText({ title: "Rename file", label: "New name for " + name, value: name, ok: "Rename", validate: (v) => v === name ? null : validName(v) || (docs.has(v) ? "A file with that name already exists." : null) });
  if (!to || to === name) return;
  doRename(name, to);
}
function doRename(a, b) {
  const entries = [...docs.entries()].map(([n, d]) => [n === a ? b : n, d]);
  docs.clear(); entries.forEach(([n, d]) => docs.set(n, d));
  if (active === a) active = b; if (lastC === a) lastC = b;
  if (scrollOf.has(a)) { scrollOf.set(b, scrollOf.get(a)); scrollOf.delete(a); }
  if (diagState.has(a)) { diagState.set(b, diagState.get(a)); diagState.delete(a); }
  renderTabs(); saveNow();
}

async function deleteFile(name) {
  const ok = await confirmBox({ title: "Delete " + name + "?", msg: "This removes the file from this browser.  You can not undo it (use Download first if you want a copy).", ok: "Delete" });
  if (!ok) return;
  doRemove(name);
}
function doRemove(name) {
  const names = userFiles(), i = names.indexOf(name);
  docs.delete(name); clearDiagnostics(name); scrollOf.delete(name);
  if (lastC === name) lastC = null;
  if (!userFiles().length) docs.set("main.c", CodeMirror.Doc(TEMPLATE, mode));
  if (active === name) { const rest = userFiles(); active = null; switchTo(rest[Math.min(i, rest.length - 1)]); }
  else renderTabs();
  saveNow();
}

function downloadCurrent() { downloadFile(active); }
function downloadFile(name) { download(name, textOf(name)); toast("Downloaded " + name); }

// ---- uploads (Open… and drag & drop)
async function addFiles(fileList) {
  let last = null;
  for (const f of fileList) {
    let name = f.name.replace(/\s+/g, "_");
    const bad = validName(name);
    if (bad) { toast(f.name + ": " + bad, "err"); continue; }
    if (f.size > 2 * 1024 * 1024) { toast(f.name + " is too large (2 MB limit).", "err"); continue; }
    const text = await f.text();
    if (text.includes("\u0000")) { toast(f.name + " is not a text file.", "err"); continue; }
    if (docs.has(name)) { docs.get(name).setValue(text); toast("Replaced " + name); }
    else docs.set(name, CodeMirror.Doc(text, mode));
    last = name;
  }
  if (last) { switchTo(last); saveNow(); }
}
$("btn-open").addEventListener("click", () => $("file-input").click());
$("file-input").addEventListener("change", async (e) => { await addFiles([...e.target.files]); e.target.value = ""; });
let dragDepth = 0;
addEventListener("dragenter", (e) => { if (e.dataTransfer && [...e.dataTransfer.types].includes("Files")) { dragDepth++; $("drop-overlay").hidden = false; } });
addEventListener("dragleave", () => { dragDepth = Math.max(0, dragDepth - 1); if (!dragDepth) $("drop-overlay").hidden = true; });
addEventListener("dragover", (e) => { if (e.dataTransfer && [...e.dataTransfer.types].includes("Files")) e.preventDefault(); });
addEventListener("drop", (e) => { dragDepth = 0; $("drop-overlay").hidden = true; if (e.dataTransfer && e.dataTransfer.files.length) { e.preventDefault(); addFiles([...e.dataTransfer.files]); } });

// ---- examples menu
function buildExamplesMenu() {
  const pop = $("examples-pop");
  pop.textContent = "";
  const add = (title, desc, fn) => {
    const b = el("button", "menu-item"); b.setAttribute("role", "menuitem");
    b.append(el("b", "", title), el("span", "", desc));
    b.addEventListener("click", () => { closeMenu(); fn(); });
    pop.appendChild(b);
  };
  pop.appendChild(el("h4", "", "Start with"));
  add("Blank program", "A short template with an empty graphics window.", () => openExample({ file: "program.c", code: TEMPLATE }));
  pop.appendChild(el("h4", "", "Examples"));
  EXAMPLES.forEach((ex) => add(ex.title, ex.desc, () => openExample(ex)));
}
function openExample(ex) {
  for (const [n, d] of docs) if (n !== LIB && d.getValue() === ex.code) { switchTo(n); return; }
  const name = uniqueName(Object.fromEntries(userFiles().map((n) => [n, 1])), ex.file);
  docs.set(name, CodeMirror.Doc(ex.code, mode));
  switchTo(name); saveNow();
  toast("Opened " + name + " — press Run");
  setView("editor");
}
function closeMenu() { $("examples-pop").hidden = true; $("btn-examples").setAttribute("aria-expanded", "false"); }
$("btn-examples").addEventListener("click", (e) => {
  e.stopPropagation();
  const pop = $("examples-pop"), open = pop.hidden;
  pop.hidden = !open; $("btn-examples").setAttribute("aria-expanded", String(open));
  if (open) { const first = pop.querySelector(".menu-item"); if (first) first.focus(); }
});
document.addEventListener("click", (e) => { if (!e.target.closest("#menu-examples")) closeMenu(); });
document.addEventListener("keydown", (e) => { if (e.key === "Escape") closeMenu(); });

// ====================================================================== diagnostics (error markers in the editor)
function clearDiagnostics(name) {
  const clear = (n) => {
    const st = diagState.get(n); if (!st) return;
    const d = docs.get(n);
    st.marks.forEach((m) => m.clear());
    if (d) { st.lines.forEach(([l, c]) => { try { d.removeLineClass(l, "background", c); } catch (e) {} }); st.gutters.forEach((l) => { try { d.setGutterMarker(l, "lint-gutter", null); } catch (e) {} }); }
    diagState.delete(n);
  };
  if (name) clear(name); else [...diagState.keys()].forEach(clear);
  updateDiagStatus();
}
function applyDiagnostics(diags) {
  clearDiagnostics();
  for (const d of diags) {
    if (d.sev === "note" || !docs.has(d.file) || d.file === LIB) continue;
    const doc = docs.get(d.file), line = d.line - 1;
    if (line < 0 || line >= doc.lineCount()) continue;
    let st = diagState.get(d.file);
    if (!st) { st = { marks: [], lines: [], gutters: [], sev: {} }; diagState.set(d.file, st); }
    const text = doc.getLine(line), start = Math.max(0, Math.min(d.col - 1, text.length - 1));
    const m = text.slice(start).match(/^[\w#]+|^\S/);
    const end = start + (m ? m[0].length : 1);
    const cls = d.sev === "error" ? "error" : "warning";
    st.marks.push(doc.markText({ line, ch: start }, { line, ch: Math.max(end, start + 1) }, { className: "diag-underline-" + cls, title: d.msg }));
    const prev = st.sev[line];
    if (!prev || (prev === "warning" && cls === "error")) {
      doc.addLineClass(line, "background", "diag-line-" + cls); st.lines.push([line, "diag-line-" + cls]);
      const g = el("span", "lint-mark " + cls, cls === "error" ? "●" : "▲"); g.title = d.msg;
      doc.setGutterMarker(line, "lint-gutter", g); st.gutters.push(line);
      st.sev[line] = cls;
    }
    (st.list || (st.list = [])).push(d);
  }
  updateDiagStatus();
}
function updateDiagStatus() {
  const st = diagState.get(active), e = $("es-diag");
  const errs = st && st.list ? st.list.filter((d) => d.sev === "error").length : 0, warns = st && st.list ? st.list.filter((d) => d.sev === "warning").length : 0;
  e.className = errs ? "has-err" : warns ? "has-warn" : "";
  e.textContent = errs || warns ? [errs ? "● " + errs + (errs === 1 ? " error" : " errors") : "", warns ? "▲ " + warns + (warns === 1 ? " warning" : " warnings") : ""].filter(Boolean).join("  ") : "";
}
function jumpTo(file, line, col) {
  if (file === "fptoolkit/" + LIB) file = LIB;
  if (!docs.has(file)) return;
  setView("editor");
  switchTo(file);
  const pos = { line: Math.max(line - 1, 0), ch: Math.max(col - 1, 0) };
  cm.setCursor(pos);
  cm.scrollIntoView(pos, 140);
  cm.focus();
  const doc = cm.getDoc();
  doc.addLineClass(pos.line, "background", "diag-flash");
  setTimeout(() => { try { doc.removeLineClass(pos.line, "background", "diag-flash"); } catch (e) {} }, 1300);
}

// ====================================================================== terminal + shell
const term = new Terminal($("term"));
const shell = new Shell({
  term,
  files: () => currentFiles(),
  hasFile: (n) => docs.has(n) && n !== LIB,
  getText: textOf,
  setText: (n, t) => { if (docs.has(n)) docs.get(n).setValue(t); else { docs.set(n, CodeMirror.Doc(t, mode)); renderTabs(); } saveNow(); },
  remove: (n) => doRemove(n),
  rename: (a, b) => doRename(a, b),
  open: (n) => { setView("editor"); switchTo(n); cm.focus(); },
  download: (n) => downloadFile(n),
  validName,
  builds: () => builds,
  ready: () => compilerReady,
  running: () => runner.running,
  stop: () => runner.stop(),
  compile: (o) => doCompile(o),
  run: (name) => runProgram(name),
});
term.complete = (w, first, head) => shell.complete(w, first, head);
term.onLine = (line) => {
  if (runner.running) { runner.sendStdin(line); return; }      // typed while a program runs : goes to the program
  term.showInput(false);
  shell.exec(line).finally(() => { if (!runner.running) showShellPrompt(); });
};
term.onInterrupt = () => { if (runner.running) runner.stop(); };
function showShellPrompt() { term.setPrompt(SHELL_PROMPT); term.showInput(true); term.focus(); }

function echoCommand(text) {
  const p = el("span", "prompt", SHELL_PROMPT);
  term.writeNodes([p, text], "cmdline");
}
function printWelcome() {
  term.writeln("FPToolkit Web IDE", "b");
  term.writeln("Your C code is compiled by clang running inside this browser tab; SDL3 draws in the window above.", "dim");
  term.writeln("Press Ctrl+Enter to compile and run, or type  help  here.", "dim");
  term.writeln("");
}

// ====================================================================== compile
function setStatus(state, text) { const s = $("status"); s.dataset.state = state; $("status-text").textContent = text; }
function mainFile() {
  if (active && active !== LIB && /\.c$/.test(active)) return active;
  if (lastC && docs.has(lastC)) return lastC;
  return userFiles().find((n) => /\.c$/.test(n)) || null;
}
function updateRunLabel() {
  if (!compilerReady) return;
  const m = mainFile();
  $("run-label").textContent = m ? "Run " + (m.length > 18 ? m.slice(0, 16) + "…" : m) : "Run";
  $("btn-run").title = m ? "Compile and run " + m + " (Ctrl+Enter)" : "Open or create a .c file first";
}
function mergedSettings(flags) { return Object.assign({}, settings, { extra: ((settings.extra || "") + " " + flags.join(" ")).trim() }); }

async function doCompile({ sources, out, flags = [] }) {
  compiling = true; $("btn-run").disabled = true; setStatus("busy", "Compiling…");
  clearDiagnostics();
  saveNow();
  const line = term.writeNodes([el("span", "dim", "Compiling " + sources.join(" ") + " …")]);
  const t0 = performance.now();
  const tick = setInterval(() => { line.firstChild.textContent = "Compiling " + sources.join(" ") + " … " + ((performance.now() - t0) / 1000).toFixed(0) + " s"; }, 500);
  let res;
  try {
    res = await compiler.build({ files: currentFiles(), sources, out, settings: mergedSettings(flags) });
  } catch (err) {
    clearInterval(tick);
    line.firstChild.textContent = "Compiling " + sources.join(" ") + " … failed";
    term.writeln("The compiler stopped unexpectedly (" + (err && err.message || err) + ").  Restarting it…", "err");
    compiling = false; setStatus("error", "Compiler restarted");
    restartCompiler();
    return { ok: false };
  }
  clearInterval(tick);
  line.firstChild.textContent = "Compiling " + sources.join(" ") + " … " + (res.ok ? "done" : "failed") + " in " + res.seconds.toFixed(1) + " s";
  line.firstChild.className = res.ok ? "ok" : "err";
  renderDiagnostics(res);
  applyDiagnostics(res.diags);
  compiling = false; $("btn-run").disabled = !compilerReady;
  setStatus(res.ok ? "ready" : "error", res.ok ? "Ready" : "Build failed");
  if (res.ok) {
    builds.set(out, res.js);
    term.writeln("Built ./" + out, "dim");
  } else {
    const first = res.diags.find((d) => d.sev === "error" && docs.has(d.file));
    if (first) jumpTo(first.file, first.line, first.col);
    setView("terminal-if-narrow");
  }
  return res;
}

function sevClass(s) { return s === "error" ? "err" : s === "warning" ? "warn" : "note"; }
// Lines from the linker / Emscripten that only confuse a beginner
const NOISE = [/^warning: Link with `-sLLD_REPORT_UNDEFINED`/, /^warning: To disable errors for undefined symbols/, /^warning: _\w+ may need to be added to EXPORTED_FUNCTIONS/,
  /^Error: Aborting compilation due to previous errors/, /^emcc: error: .*compiler\.js .* failed/, /^emcc: error: '.*' failed \(returned \d+\)/, /^Unhandled exception/, /^\s+at /, /^emcc: warning: .*-sASYNCIFY/];
function renderDiagnostics(res) {
  let errs = 0, warns = 0, undef = [];
  for (const it of res.items) {
    if (it.text !== undefined) {
      if (NOISE.some((r) => r.test(it.text))) continue;
      const u = it.text.match(/^(?:wasm-ld: )?error: undefined symbol: (\w+)/);
      if (u) { undef.push(u[1]); term.writeln("error: undefined reference to `" + u[1] + "'", "err"); continue; }
      const cls = /(^|\s)(error|fatal error):/.test(it.text) || /^wasm-ld: error/.test(it.text) ? "err" : /warning:/.test(it.text) ? "warn" : /^\s*>>>/.test(it.text) || /^In file included|^\s*from /.test(it.text) ? "dim" : "";
      term.writeln(it.text, cls);
      continue;
    }
    if (it.sev === "error") errs++; else if (it.sev === "warning") warns++;
    const file = it.file === "fptoolkit/" + LIB ? LIB : it.file;
    const canJump = docs.has(file);
    const loc = file + ":" + it.line + ":" + it.col;
    const nodes = [canJump ? locLink(loc, () => jumpTo(file, it.line, it.col)) : loc, ": ", el("span", sevClass(it.sev) + " b", it.sev), ": ", it.msg];
    term.writeNodes(nodes);
    it.extra.forEach((x) => term.writeln(x, "dim"));
  }
  if (undef.length) { errs += undef.length; term.writeln("(The function" + (undef.length > 1 ? "s are" : " is") + " declared but never defined.  If " + (undef.length > 1 ? "they live" : "it lives") + " in another file, compile both:  gcc main.c other.c -o prog)", "dim"); }
  const bits = [];
  if (errs) bits.push(errs + (errs === 1 ? " error" : " errors"));
  if (warns) bits.push(warns + (warns === 1 ? " warning" : " warnings"));
  if (!res.ok && !errs) { bits.push("build failed"); }
  if (bits.length) term.writeln(bits.join(", "), res.ok ? "warn" : "err");
}

async function restartCompiler() {
  compilerReady = false; $("btn-run").disabled = true; $("run-label").textContent = "Restarting…";
  compiler = new Compiler();
  try {
    await compiler.boot(null, libText);
    compilerReady = true; $("btn-run").disabled = false; updateRunLabel(); setStatus("ready", "Ready");
    term.writeln("Compiler restarted.  Press Run again.", "ok");
  } catch (e) { setStatus("error", "Compiler failed"); term.writeln("Could not restart the compiler: " + (e && e.message || e) + "  — reload the page.", "err"); }
  if (!runner.running) showShellPrompt();
}

// ====================================================================== run
const runner = new Runner($("graphics-host"), {
  onOut: (s, isErr) => { if (isErr && /^Aborted\(/.test(s)) return; term.write(s, isErr ? "perr" : ""); },
  onExit: (code) => finishRun(code),
  onStopped: () => { term.write(term.open ? "\n" : ""); term.writeln("[program stopped]", "dim"); finishRun(null, true); },
  onWindow: () => { windowShown = true; $("graphics-empty").hidden = true; $("idle-note").hidden = true; setView("graphics-if-narrow"); },
  onError: (msg, kind) => {
    msg = String(msg === undefined ? "" : msg);
    if (fatalShown || msg === "unwind" || msg === "undefined" && kind !== "abort") return;
    const fatal = kind === "abort" || /RuntimeError/.test(msg);
    let text;
    if (/memory access out of bounds/.test(msg)) text = "The program crashed: memory access out of bounds.  (A bad array index or pointer: something read or wrote outside its array.)";
    else if (/divide by zero/.test(msg)) text = "The program crashed: integer division by zero.";
    else if (/integer overflow/.test(msg)) text = "The program crashed: integer overflow in a division.";
    else if (/unreachable/.test(msg)) text = "The program crashed: it ran into code that should never run (a missing return, or a failed check).";
    else if (/call stack|stack overflow/i.test(msg)) text = "The program crashed: stack overflow.  (A function probably calls itself forever.)";
    else if (/Aborted/.test(msg) || kind === "abort") text = "The program was aborted (abort() was called, or an assert failed).";
    else if (fatal) text = "The program crashed: " + msg.replace(/^.*?RuntimeError:\s*/, "");
    else text = "JavaScript error: " + msg;
    term.write(term.open ? "\n" : "");
    term.writeln(text, "err");
    if (fatal) { fatalShown = true; runner.running = false; term.writeln("[program crashed]", "err"); finishRun(null, true); }
  },
  onSize: (w, h) => { $("gfx-info").textContent = w + " × " + h + " pixels"; $("btn-gfx-shot").hidden = false; $("btn-gfx-fit").hidden = false; },
  onFocus: (f) => { $("gfx-hint").hidden = f || !runner.running || !windowShown; },
  onWaiting: () => { term.write(term.open ? "" : ""); },
  onShot: (url) => { if (!url) { toast("Could not capture the window.", "err"); return; } const a = el("a"); a.href = url; a.download = "graphics.png"; document.body.appendChild(a); a.click(); a.remove(); },
});

function setRunning(on) {
  $("btn-stop").disabled = !on;
  setStatus(on ? "running" : (compilerReady ? "ready" : "loading"), on ? "Running" : (compilerReady ? "Ready" : "Loading…"));
  if (!runner.hasFrame()) windowShown = false;
  $("graphics-empty").hidden = windowShown;
  $("gfx-hint").hidden = !(on && windowShown);
}
function finishRun(code, stopped) {
  store.setRunning(false);
  if (code !== null && code !== undefined) {
    if (term.open) term.write("\n");
    term.writeln("[program finished" + (code === 0 ? "" : " with exit code " + code) + "]", code === 0 ? "dim" : "err");
  }
  setRunning(false);
  if (code !== null && code !== undefined && !windowShown) { $("idle-note").textContent = "That program did not open a graphics window; its output is in the Terminal."; $("idle-note").hidden = false; }
  if (programDone) { const r = programDone; programDone = null; r(); }
  showShellPrompt();
}
function runProgram(name) {
  const js = builds.get(name);
  const raw = $("stdin-text").value;
  const stdin = raw ? raw.replace(/\n$/, "").split("\n") : [];
  term.setPrompt("");           // while a program runs, what you type is its input
  term.showInput(true);
  $("gfx-info").textContent = ""; $("btn-gfx-shot").hidden = true; $("btn-gfx-fit").hidden = true;
  windowShown = false; fatalShown = false; $("idle-note").hidden = true;
  saveNow(); store.setRunning(true);
  runner.start(js, stdin, fitOn);
  setRunning(true);
  setView("terminal-if-narrow");               // switches to the graphics view as soon as the program opens its window
  return new Promise((resolve) => { programDone = resolve; });
}

async function runMain() {
  if (!compilerReady) { toast("The compiler is still loading…"); return; }
  if (compiling) return;
  const m = mainFile();
  if (!m) { toast("Create or open a .c file first.", "err"); return; }
  if (runner.running) { runner.stop(); await new Promise((r) => setTimeout(r, 30)); }
  if (shell.busy) return;
  shell.busy = true;
  try {
    term.showInput(false);
    const out = m.replace(/\.[^.]*$/, "") || "a.out";
    echoCommand("gcc " + m + " -o " + out);
    const res = await doCompile({ sources: [m], out });
    if (res.ok) { echoCommand("./" + out); await runProgram(out); }
  } finally { shell.busy = false; if (!runner.running) showShellPrompt(); }
}
$("btn-run").addEventListener("click", runMain);
$("btn-stop").addEventListener("click", () => runner.stop());
$("btn-gfx-shot").addEventListener("click", () => runner.screenshot());
let fitOn = layout.fit !== false;
$("btn-gfx-fit").setAttribute("aria-pressed", String(fitOn));
$("btn-gfx-fit").addEventListener("click", () => { fitOn = !fitOn; layout.fit = fitOn; store.saveLayout(layout); $("btn-gfx-fit").setAttribute("aria-pressed", String(fitOn)); runner.setFit(fitOn); });

// ====================================================================== compiler start-up
function setLoader(frac, detail) {
  const bar = $("loader-bar");
  if (frac === null) { bar.parentElement.classList.add("indeterminate"); }
  else { bar.parentElement.classList.remove("indeterminate"); bar.style.width = Math.round(frac * 100) + "%"; }
  if (detail !== undefined) $("loader-detail").textContent = detail;
}
async function bootCompiler() {
  setStatus("loading", "Loading compiler…");
  $("run-label").textContent = "Loading…";
  $("loader").hidden = false; $("idle").hidden = true; $("graphics-empty").hidden = false;
  document.querySelectorAll("#graphics-empty .fail").forEach((n) => n.remove());
  setLoader(null, "Starting…");
  try {
    await compiler.boot((p) => {
      if (p.phase === "download") {
        const f = p.total ? p.loaded / p.total : 0;
        setLoader(0.03 + f * 0.8, "Downloading " + formatBytes(p.loaded) + " of " + formatBytes(p.total));
        setStatus("loading", "Loading compiler " + Math.round(f * 80) + "%");
      } else if (p.phase === "start") { setLoader(0.86, "Starting the compiler…"); setStatus("loading", "Starting compiler…"); }
      else if (p.phase === "sdl") { setLoader(0.93, "Installing SDL3…"); }
      else if (p.phase === "lib") { setLoader(0.97, "Installing the FPToolkit library…"); }
    }, libText);
    compilerReady = true;
    $("loader").hidden = true; $("idle").hidden = false;
    $("graphics-empty").hidden = runner.hasFrame();
    $("btn-run").disabled = false; updateRunLabel();
    setStatus("ready", "Ready");
    term.writeln("Compiler ready  (Emscripten 3.1.24, " + (compiler.sdlVersion || "SDL3") + ").", "ok");
    term.writeln("");
    showShellPrompt();
  } catch (e) {
    console.error(e);
    setStatus("error", "Compiler failed");
    $("loader").hidden = true;
    const card = el("div", "card fail");
    card.append(el("h2", "", "The compiler could not start"));
    const msg = String(e && e.message || e);
    card.append(el("pre", "", msg));
    const tips = el("div"); tips.innerHTML = "<p>Things to check:</p><ul><li>Open the IDE through a web address (<code>http://localhost:8000</code> or your web host), not by double-clicking <code>index.html</code>.</li><li>Use a recent Chrome, Edge, Firefox or Safari, and stay online for the first start.</li><li>Private windows with blocked storage can fail: try a normal window.</li></ul>";
    const retry = el("button", "btn primary", "Try again"); retry.style.marginTop = "10px";
    retry.addEventListener("click", () => { compiler = new Compiler(); bootCompiler(); });
    card.append(tips, retry);
    $("graphics-empty").append(card);
    $("graphics-empty").hidden = false;
    $("run-label").textContent = "Run";
    showShellPrompt();
  }
}

// ====================================================================== layout : splitters, mobile views
function setView(v) {
  const narrow = matchMedia("(max-width: 900px)").matches;
  if (v === "graphics-if-narrow") v = narrow ? "graphics" : null;
  if (v === "terminal-if-narrow") v = narrow ? "terminal" : null;
  if (!v) return;
  document.body.dataset.view = v;
  document.querySelectorAll("#mobile-nav button").forEach((b) => b.classList.toggle("on", b.dataset.view === v));
  if (v === "editor") cm.refresh();
}
document.querySelectorAll("#mobile-nav button").forEach((b) => b.addEventListener("click", () => setView(b.dataset.view)));

function initSplitter(handle, { axis, container, varName, min, max, key }) {
  const apply = (pct) => { pct = Math.min(max, Math.max(min, pct)); $(container).style.setProperty(varName, pct + "%"); layout[key] = pct; return pct; };
  if (layout[key]) apply(layout[key]);
  let cur = layout[key] || (axis === "x" ? 50 : 58);
  let raf = 0;
  const refresh = () => { if (!raf) raf = requestAnimationFrame(() => { raf = 0; cm.refresh(); }); };
  handle.addEventListener("pointerdown", (e) => {
    e.preventDefault(); handle.setPointerCapture(e.pointerId); handle.classList.add("drag"); document.body.classList.add("dragging");
    const rect = $(container).getBoundingClientRect();
    const move = (ev) => {
      const pct = axis === "x" ? ((ev.clientX - rect.left - 8) / (rect.width - 16)) * 100 : ((ev.clientY - rect.top) / rect.height) * 100;
      cur = apply(pct); refresh();
    };
    const up = () => { handle.removeEventListener("pointermove", move); handle.removeEventListener("pointerup", up); handle.removeEventListener("pointercancel", up); handle.classList.remove("drag"); document.body.classList.remove("dragging"); store.saveLayout(layout); };
    handle.addEventListener("pointermove", move); handle.addEventListener("pointerup", up); handle.addEventListener("pointercancel", up);
  });
  handle.addEventListener("keydown", (e) => {
    const dec = axis === "x" ? "ArrowLeft" : "ArrowUp", inc = axis === "x" ? "ArrowRight" : "ArrowDown";
    if (e.key !== dec && e.key !== inc) return;
    e.preventDefault(); cur = apply(cur + (e.key === inc ? 2 : -2)); refresh(); store.saveLayout(layout);
  });
  handle.addEventListener("dblclick", () => { cur = apply(axis === "x" ? 50 : 58); refresh(); store.saveLayout(layout); });
}
initSplitter($("split-v"), { axis: "x", container: "workspace", varName: "--col-left", min: 20, max: 80, key: "col" });
initSplitter($("split-h"), { axis: "y", container: "right-col", varName: "--row-top", min: 20, max: 85, key: "row" });
addEventListener("resize", () => cm.refresh());

// ====================================================================== dialogs, buttons, shortcuts
$("btn-new").addEventListener("click", newFile);
$("btn-save").addEventListener("click", downloadCurrent);
$("btn-clear").addEventListener("click", () => { term.clear(); term.focus(); });
$("btn-stdin").addEventListener("click", () => {
  const box = $("stdin-box"), on = box.hidden;
  box.hidden = !on; $("btn-stdin").setAttribute("aria-pressed", String(on));
  if (on) $("stdin-text").focus();
});
$("btn-theme").addEventListener("click", () => { settings.theme = effectiveTheme() === "dark" ? "light" : "dark"; saveSettings(); applySettings(); $("set-theme").value = settings.theme; });

function syncSettingsForm() {
  $("set-theme").value = settings.theme; $("set-font").value = String(settings.fontSize); $("set-tfont").value = String(settings.termFontSize || 13); $("set-opt").value = settings.opt;
  $("set-warn").value = settings.warn; $("set-std").value = settings.std; $("set-extra").value = settings.extra;
}
$("btn-settings").addEventListener("click", () => { syncSettingsForm(); $("dlg-settings").showModal(); });
const bindSetting = (id, key, conv) => $(id).addEventListener("change", (e) => { settings[key] = conv ? conv(e.target.value) : e.target.value; saveSettings(); applySettings(); });
bindSetting("set-theme", "theme"); bindSetting("set-font", "fontSize", Number); bindSetting("set-tfont", "termFontSize", Number); bindSetting("set-opt", "opt"); bindSetting("set-warn", "warn"); bindSetting("set-std", "std"); bindSetting("set-extra", "extra");
$("btn-reset").addEventListener("click", async () => {
  const ok = await confirmBox({ title: "Delete all saved files?", msg: "All files you made in this IDE are removed from this browser and the examples come back.  This can not be undone.", ok: "Delete everything" });
  if (!ok) return;
  store.clearProject(); addEventListener("beforeunload", (e) => e.stopImmediatePropagation(), true); location.reload();
});

$("help-body").innerHTML = `
<h4>Quick start</h4>
<ol>
  <li>Write or paste a C program in the <b>editor</b> (left). Use <b>Examples</b> for starters.</li>
  <li>Press <b>Run</b> (<kbd>Ctrl</kbd>+<kbd>Enter</kbd>). Your code is compiled right here in the browser, then it starts.</li>
  <li>Graphics appear in the <b>graphics window</b>; <code>printf</code> text appears in the <b>terminal</b>. Click in the graphics window to give it the mouse and keyboard.</li>
  <li>Compile errors show up in the terminal; click a <a href="#" onclick="return false">file:line:col</a> link to jump to the spot in your code.</li>
</ol>
<h4>Your files</h4>
<ul>
  <li>Files are saved automatically in <em>this browser</em> on <em>this computer</em>. Use <b>Download</b> to keep a copy, <b>Open…</b> (or drag and drop) to bring files in.</li>
  <li>Programs say <code>#include "FPToolkit_sdl3.c"</code> exactly as on your own computer. The library is built in (see the locked tab at the right of the tabs). <code>#include "FPToolkit.c"</code> works too.</li>
  <li><b>Double-click</b> a tab to rename it. The × on a tab deletes the file.</li>
</ul>
<h4>Terminal</h4>
<p>Type <code>help</code>. You can compile by hand, for example <code>gcc shapes.c -o shapes</code> and then <code>./shapes</code>. Lines you type while a program runs are given to the program as input.</p>
<h4>Keyboard</h4>
<table>
  <tr><td><kbd>Ctrl</kbd>+<kbd>Enter</kbd></td><td>Compile and run</td></tr>
  <tr><td><kbd>Ctrl</kbd>+<kbd>S</kbd></td><td>Download the current file</td></tr>
  <tr><td><kbd>Ctrl</kbd>+<kbd>Space</kbd></td><td>Suggest names (also appears when you type <code>G_</code>)</td></tr>
  <tr><td><kbd>Ctrl</kbd>+<kbd>/</kbd></td><td>Comment or uncomment the selected lines</td></tr>
  <tr><td><kbd>Ctrl</kbd>+<kbd>F</kbd> · <kbd>Ctrl</kbd>+<kbd>G</kbd></td><td>Find · go to line</td></tr>
  <tr><td><kbd>Alt</kbd>+<kbd>N</kbd></td><td>New file</td></tr>
  <tr><td><kbd>Ctrl</kbd>+<kbd>C</kbd> in terminal</td><td>Stop the running program</td></tr>
  <tr><td><kbd>Ctrl</kbd>+<kbd>L</kbd> in terminal</td><td>Clear the terminal</td></tr>
  <tr><td><kbd>F1</kbd></td><td>This help</td></tr>
</table>
<h4>Good to know</h4>
<div class="note">
  <ul>
    <li>This is not a remote Linux server: the "terminal" is a small imitation, and everything runs inside your browser tab, on your computer.</li>
    <li>A program that loops forever <em>without drawing, waiting, or calling <code>usleep</code></em> freezes the tab. Your code is saved automatically, so just reload the page. Loops that call <code>G_display_image()</code>, a <code>G_wait_...</code> function or <code>usleep()</code> are fine.</li>
    <li><code>scanf</code>/<code>fgets</code> read from <b>Program input</b> (button above the terminal), and when that is empty the browser asks you for the text.</li>
    <li>Files your program writes (for example with <code>G_save_to_bmp_file</code>) are downloaded by the browser.</li>
    <li>The first start downloads the compiler (about 40&nbsp;MB); later visits use the browser's cache.</li>
  </ul>
</div>`;
$("btn-help").addEventListener("click", () => $("dlg-help").showModal());

document.addEventListener("keydown", (e) => {
  const mod = e.ctrlKey || e.metaKey;
  if (mod && e.key === "Enter") { e.preventDefault(); runMain(); }
  else if (mod && (e.key === "s" || e.key === "S")) { e.preventDefault(); downloadCurrent(); }
  else if (e.altKey && (e.key === "n" || e.key === "N")) { e.preventDefault(); newFile(); }
  else if (e.key === "F1") { e.preventDefault(); $("dlg-help").showModal(); }
  else if (mod && e.key === "`") { e.preventDefault(); if (document.activeElement && document.activeElement.classList.contains("cmd")) cm.focus(); else term.focus(); }
});

// ====================================================================== go
applySettings();
buildExamplesMenu();
renderTabs();
cm.setOption("readOnly", false);
$("es-lang").textContent = "C";
printWelcome();
if (store.wasRunning()) {
  store.setRunning(false);
  term.writeln("Last time, this page closed while a program was running (a program stuck in a loop can freeze the tab).", "warn");
  term.writeln("Your code was saved.  A loop that never ends needs something in it that gives the browser a turn: G_display_image(), usleep(), or a G_wait_... call.", "dim");
  term.writeln("");
}
term.showInput(false);
try { cm.focus(); } catch (e) {}

(async () => {
  try {
    const r = await fetch(LIB);
    if (r.ok) { libText = await r.text(); docs.set(LIB, CodeMirror.Doc(libText, mode)); renderTabs(); }
  } catch (e) { /* the library tab is optional */ }
  bootCompiler();
})();

// Handy for testing the page from outside (and for curious people with the console open).
window.__ide = { cm, docs, builds, term, runner, get compilerReady() { return compilerReady; }, runMain, switchTo, settings };

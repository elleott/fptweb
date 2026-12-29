// The terminal's command interpreter.  It is a small imitation of a shell : enough to list and edit files and
// to compile with  gcc / cc / emcc  and run with  ./a.out.  Real compiling is done by the in-browser clang.
const LIB = "FPToolkit_sdl3.c";

export function tokenize(line) {
  const out = []; let cur = "", q = null, has = false;
  for (const ch of line) {
    if (q) { if (ch === q) q = null; else cur += ch; }
    else if (ch === '"' || ch === "'") { q = ch; has = true; }
    else if (/\s/.test(ch)) { if (cur || has) out.push(cur); cur = ""; has = false; }
    else cur += ch;
  }
  if (cur || has) out.push(cur);
  return out;
}

const HELP = [
  ["ls [-l]", "list your files"],
  ["cat FILE", "show a file"],
  ["edit FILE", "open (or create) a file in the editor"],
  ["rm FILE · mv A B · cp A B · touch FILE", "delete, rename, copy, create files"],
  ["gcc FILE.c [-o NAME]", "compile (cc, clang and emcc work too).  -lm, -lX11 are accepted and ignored"],
  ["./NAME", "run a program you compiled (default name: a.out)"],
  ["run [NAME]", "same as ./NAME"],
  ["download FILE", "save a copy of a file on your computer"],
  ["wc FILE · echo · pwd · date · whoami · uname", "the usual small things"],
  ["clear", "clear the screen (or press Ctrl+L)"],
  ["Ctrl+C", "stop the running program"],
  ["↑ ↓  Tab", "command history, file name completion"],
];
const COMMANDS = ["help", "ls", "cat", "edit", "nano", "vim", "vi", "code", "open", "rm", "mv", "cp", "touch", "gcc", "cc", "clang", "emcc",
  "run", "download", "wc", "echo", "pwd", "date", "whoami", "uname", "clear", "history", "stop", "exit", "man", "which", "head", "tail"];

export class Shell {
  // ctx : { term, files(), hasFile(n), getText(n), setText(n,t), remove(n), rename(a,b), open(n), download(n), validName(n),
  //         compile({sources,out,flags}) -> Promise<{ok}>, run(name), builds(), running(), stop(), ready() }
  constructor(ctx) { this.c = ctx; this.busy = false; }

  names() { return [...Object.keys(this.c.files()), LIB]; }
  complete(word, isFirst, head) {
    if (isFirst && !word.startsWith(".")) return COMMANDS.filter((x) => x.startsWith(word));
    const pool = this.names().concat([...this.c.builds().keys()].map((n) => (word.startsWith("./") ? "./" + n : n)));
    if (word.startsWith("./")) return [...this.c.builds().keys()].map((n) => "./" + n).concat(this.names().map((n) => "./" + n)).filter((x) => x.startsWith(word));
    return [...new Set(pool)].filter((x) => x.startsWith(word));
  }

  async exec(line) {
    const t = this.c.term;
    const args = tokenize(line.trim());
    if (!args.length) return;
    const cmd = args.shift();
    if (this.busy) { t.writeln("(busy: wait for the current command to finish)", "dim"); return; }
    this.busy = true;
    try { await this._run(cmd, args); }
    catch (e) { t.writeln("error: " + (e && e.message || e), "err"); }
    finally { this.busy = false; }
  }

  async _run(cmd, args) {
    const t = this.c.term, c = this.c;
    const need = (n, usage) => { if (args.length < n) { t.writeln(cmd + ": missing file operand" + (usage ? "   (usage: " + usage + ")" : ""), "err"); return false; } return true; };
    const known = (n) => n === LIB || c.hasFile(n);
    switch (cmd) {
      case "help": case "?": {
        t.writeln("This terminal is a small imitation of a shell, running in your browser.", "dim");
        t.writeln("Commands:", "b");
        for (const [a, b] of HELP) { t.write("  " + a.padEnd(40), "note"); t.writeln(b); }
        t.writeln("");
        t.writeln("Tip: the green ▶ Run button does  gcc FILE.c -o NAME  and  ./NAME  for you.", "dim");
        return;
      }
      case "clear": t.clear(); return;
      case "pwd": t.writeln("/home/student/project"); return;
      case "whoami": t.writeln("student"); return;
      case "date": t.writeln(new Date().toString()); return;
      case "echo": t.writeln(args.join(" ")); return;
      case "uname": t.writeln(args.includes("-a") ? "Emscripten fptoolkit-web 3.1.24 wasm32 (in-browser sandbox, not a real Linux machine)" : "Emscripten"); return;
      case "history": t.history.forEach((h, i) => t.writeln(String(i + 1).padStart(4) + "  " + h)); return;
      case "exit": case "logout": t.writeln("This is a browser tab, there is nothing to log out of.  Just close it when you are done.", "dim"); return;
      case "sudo": case "apt": case "apt-get": t.writeln("Nothing to install: the C compiler, SDL3 and FPToolkit are already built in.", "dim"); return;
      case "man": t.writeln("There are no manual pages here.  Type  help  for the list of commands.", "dim"); return;
      case "which": args.forEach((a) => { if (["gcc", "cc", "clang", "emcc"].includes(a)) t.writeln("/usr/bin/" + a + "  (clang running as WebAssembly)"); else t.writeln(a + " not found"); }); return;
      case "stop": if (c.running()) c.stop(); else t.writeln("No program is running.", "dim"); return;

      case "ls": {
        const long = args.some((a) => /^-.*l/.test(a));
        const files = Object.keys(c.files());
        const items = files.map((n) => ({ n, size: new Blob([c.getText(n)]).size, cls: "" }));
        items.push({ n: LIB, size: new Blob([c.getText(LIB)]).size, cls: "dim" });
        for (const n of c.builds().keys()) if (!files.includes(n)) items.push({ n, size: 0, cls: "exe" });
        items.sort((a, b) => a.n.localeCompare(b.n));
        if (long) {
          items.forEach((it) => t.writeNodes([(it.cls === "exe" ? "-rwxr-xr-x " : "-rw-r--r-- ") + String(it.size || "").padStart(8) + "  ", span(it.n, it.cls)]));
        } else {
          const box = document.createElement("div"); box.className = "ls";
          items.forEach((it) => box.appendChild(span(it.n, it.cls)));
          t.writeNodes([box]);
        }
        return;
      }
      case "cat": {
        if (!need(1, "cat FILE")) return;
        for (const n of args) { if (!known(n)) t.writeln("cat: " + n + ": No such file", "err"); else t.writeln(c.getText(n).replace(/\n$/, "")); }
        return;
      }
      case "head": case "tail": {
        let n = 10; const rest = [];
        for (let i = 0; i < args.length; i++) { if (args[i] === "-n") n = +args[++i] || 10; else if (/^-\d+$/.test(args[i])) n = +args[i].slice(1); else rest.push(args[i]); }
        if (!rest.length) { t.writeln(cmd + ": missing file operand", "err"); return; }
        for (const f of rest) { if (!known(f)) { t.writeln(cmd + ": " + f + ": No such file", "err"); continue; } const ls = c.getText(f).replace(/\n$/, "").split("\n"); t.writeln((cmd === "head" ? ls.slice(0, n) : ls.slice(-n)).join("\n")); }
        return;
      }
      case "wc": {
        if (!need(1, "wc FILE")) return;
        for (const n of args) { if (!known(n)) { t.writeln("wc: " + n + ": No such file", "err"); continue; } const s = c.getText(n); t.writeln(`${String(s.split("\n").length - (s.endsWith("\n") ? 1 : 0)).padStart(7)} ${String((s.match(/\S+/g) || []).length).padStart(7)} ${String(new Blob([s]).size).padStart(7)} ${n}`); }
        return;
      }
      case "edit": case "nano": case "vim": case "vi": case "code": case "open": {
        if (!need(1, "edit FILE")) return;
        const n = args[0];
        if (n !== LIB && !c.hasFile(n)) { const bad = c.validName(n); if (bad) { t.writeln(cmd + ": " + bad, "err"); return; } c.setText(n, ""); t.writeln("Created " + n, "dim"); }
        c.open(n); t.writeln("Opened " + n + " in the editor.", "dim");
        return;
      }
      case "touch": {
        if (!need(1, "touch FILE")) return;
        for (const n of args) { if (known(n)) continue; const bad = c.validName(n); if (bad) { t.writeln("touch: " + n + ": " + bad, "err"); continue; } c.setText(n, ""); }
        return;
      }
      case "rm": {
        const names = args.filter((a) => !a.startsWith("-")), force = args.some((a) => /^-.*f/.test(a));
        if (!names.length) { t.writeln("rm: missing operand", "err"); return; }
        for (const n of names) {
          if (n === LIB) t.writeln("rm: cannot remove '" + n + "': it is the built-in graphics library", "err");
          else if (c.hasFile(n)) c.remove(n);
          else if (c.builds().has(n)) c.builds().delete(n);
          else if (!force) t.writeln("rm: cannot remove '" + n + "': No such file", "err");
        }
        return;
      }
      case "mv": case "cp": {
        if (args.length !== 2) { t.writeln(cmd + ": usage: " + cmd + " OLD NEW", "err"); return; }
        const [a, b] = args;
        if (!known(a)) { t.writeln(cmd + ": cannot stat '" + a + "': No such file", "err"); return; }
        if (a === LIB && cmd === "mv") { t.writeln("mv: the built-in graphics library can not be moved (copy it instead)", "err"); return; }
        const bad = c.validName(b); if (bad) { t.writeln(cmd + ": " + bad, "err"); return; }
        if (cmd === "mv") c.rename(a, b); else c.setText(b, c.getText(a));
        return;
      }
      case "download": {
        if (!need(1, "download FILE")) return;
        for (const n of args) { if (known(n)) c.download(n); else t.writeln("download: " + n + ": No such file", "err"); }
        return;
      }
      case "gcc": case "cc": case "clang": case "emcc": case "g++": case "c99": {
        const sources = [], flags = []; let out = "a.out", ignored = [];
        for (let i = 0; i < args.length; i++) {
          const a = args[i];
          if (a === "-o") { out = args[++i] || out; }
          else if (/^-l(m|X11|SDL3|Xext|pthread|c)$/.test(a) || a === "-lm") { if (a !== "-lm") ignored.push(a); }
          else if (a.startsWith("-")) flags.push(a);
          else sources.push(a);
        }
        if (!sources.length) { t.writeln(cmd + ": fatal error: no input files", "err"); return; }
        for (const s of sources) { if (!c.hasFile(s)) { t.writeln(cmd + ": error: no such file: " + s, "err"); return; } }
        if (sources.some((s) => !/\.c$/.test(s))) { t.writeln(cmd + ": only .c source files can be compiled here", "err"); return; }
        if (!c.ready()) { t.writeln("The compiler is still loading, try again in a moment.", "warn"); return; }
        if (ignored.length) t.writeln("(" + ignored.join(" ") + " is not needed here, SDL3 and the math library are linked automatically)", "dim");
        await c.compile({ sources, out, flags });
        return;
      }
      case "run": {
        await this._runProgram(args[0] || "a.out");
        return;
      }
      default:
        if (cmd.startsWith("./")) { await this._runProgram(cmd.slice(2)); return; }
        t.writeln("bash: " + cmd + ": command not found.   Type  help  to see what is available.", "err");
    }
  }

  async _runProgram(name) {
    const c = this.c, t = c.term;
    if (!c.builds().has(name)) {
      if (c.hasFile(name) || name === LIB) t.writeln("bash: ./" + name + ": cannot execute: it is a source file.  Compile it first:  gcc " + name + " -o prog", "err");
      else t.writeln("bash: ./" + name + ": No such file.  Compile first, for example:  gcc main.c -o " + name, "err");
      return;
    }
    await c.run(name);
  }
}

function span(text, cls) { const s = document.createElement("span"); s.textContent = text; if (cls === "dim") s.className = "dim"; else if (cls === "exe") s.className = "exe"; return s; }

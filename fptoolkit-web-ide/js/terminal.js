// A small terminal widget : scrolling output, a command line with history and Tab completion,
// clickable error locations.  It is only the front end ; the commands live in shell.js.
export class Terminal {
  constructor(root) {
    this.root = root;
    this.out = document.createElement("div");
    root.appendChild(this.out);
    this.open = null;                   // output line that has no newline yet
    this.history = []; this.hpos = 0;
    this.onLine = () => {};             // (text, echoedIntoOpenLine)
    this.onInterrupt = () => {};
    this.complete = () => [];           // (word, isFirstWord) -> [candidates]
    this.promptText = "student@fptoolkit:~$ ";
    this.maxLines = 3000;

    const row = document.createElement("div");
    row.className = "inputline";
    this.promptEl = document.createElement("span");
    this.promptEl.className = "prompt";
    this.input = document.createElement("input");
    this.input.className = "cmd"; this.input.type = "text"; this.input.spellcheck = false;
    this.input.autocomplete = "off"; this.input.setAttribute("autocapitalize", "off");
    this.input.setAttribute("aria-label", "Terminal command line");
    row.append(this.promptEl, this.input);
    this.row = row;
    root.appendChild(row);
    this.setPrompt(this.promptText);
    this.input.addEventListener("keydown", (e) => this._key(e));
    root.addEventListener("mouseup", () => { if (String(getSelection()).length === 0) this.focus(); });
  }

  // ----- output -----
  _scroll() { this.root.scrollTop = this.root.scrollHeight; }
  _newLine(cls) {
    const d = document.createElement("div");
    d.className = "tl" + (cls ? " " + cls : "");
    this.out.appendChild(d);
    while (this.out.childElementCount > this.maxLines) this.out.firstElementChild.remove();
    return d;
  }
  // Appends text ; "\n" ends the line.  Text without a newline stays "open", so that
  // printf("Enter n: ") is visible before the program waits for input.
  write(text, cls) {
    const parts = String(text).split("\n");
    parts.forEach((part, i) => {
      if (part) {
        if (!this.open) this.open = this._newLine();
        const s = document.createElement("span");
        if (cls) s.className = cls;
        s.textContent = part;
        this.open.appendChild(s);
      } else if (i < parts.length - 1 && !this.open) {
        this._newLine();                // an empty line
      }
      if (i < parts.length - 1) this.open = null;
    });
    this._scroll();
  }
  writeln(text, cls) { this.write((text === undefined ? "" : text) + "\n", cls); }
  // a whole line built from DOM nodes (links, buttons)
  writeNodes(nodes, lineCls) {
    this.open = null;
    const d = this._newLine(lineCls);
    nodes.forEach((n) => d.appendChild(typeof n === "string" ? document.createTextNode(n) : n));
    this._scroll();
    return d;
  }
  clear() { this.out.textContent = ""; this.open = null; }

  // ----- command line -----
  setPrompt(text) { this.promptText = text; this.promptEl.textContent = text; }
  showInput(show) { this.row.hidden = !show; if (show) { this._scroll(); } }
  focus() { if (!this.row.hidden) this.input.focus({ preventScroll: true }); }

  _promptSpan() { const s = document.createElement("span"); s.className = "prompt"; s.textContent = this.promptText; return s; }

  _key(e) {
    const inp = this.input;
    if (e.key === "Enter") {
      e.preventDefault();
      const line = inp.value; inp.value = "";
      if (line.trim() && this.history[this.history.length - 1] !== line) this.history.push(line);
      this.hpos = this.history.length;
      if (this.open) { this.open.appendChild(document.createTextNode(line)); this.open = null; }   // answer to a printf("...") prompt
      else this.writeNodes([this._promptSpan(), line], "cmdline");
      this.onLine(line);
    } else if (e.key === "ArrowUp") {
      e.preventDefault(); if (this.hpos > 0) inp.value = this.history[--this.hpos] || ""; this._toEnd();
    } else if (e.key === "ArrowDown") {
      e.preventDefault(); if (this.hpos < this.history.length) { this.hpos++; inp.value = this.history[this.hpos] || ""; } this._toEnd();
    } else if (e.key === "Tab") {
      e.preventDefault(); this._tab();
    } else if (e.ctrlKey && !e.altKey && !e.metaKey && (e.key === "c" || e.key === "C") && inp.selectionStart === inp.selectionEnd) {
      e.preventDefault(); this.write("^C\n", "dim"); inp.value = ""; this.onInterrupt();
    } else if (e.ctrlKey && (e.key === "l" || e.key === "L")) {
      e.preventDefault(); this.clear();
    } else if (e.ctrlKey && (e.key === "u" || e.key === "U")) {
      e.preventDefault(); inp.value = inp.value.slice(inp.selectionStart);
    }
  }
  _toEnd() { const n = this.input.value.length; setTimeout(() => this.input.setSelectionRange(n, n)); }
  _tab() {
    const inp = this.input, pos = inp.selectionStart, before = inp.value.slice(0, pos), after = inp.value.slice(pos);
    const word = before.match(/(\S*)$/)[1];
    const head = before.slice(0, before.length - word.length);
    const cands = this.complete(word, head.trim() === "", head) || [];
    if (!cands.length) return;
    let common = cands[0];
    for (const c of cands) { let i = 0; while (i < common.length && i < c.length && common[i] === c[i]) i++; common = common.slice(0, i); }
    if (common.length > word.length || cands.length === 1) {
      const add = cands.length === 1 && !/\/$/.test(common) ? " " : "";
      inp.value = head + common + add + after;
      const p = head.length + common.length + add.length;
      inp.setSelectionRange(p, p);
    } else {
      this.writeNodes([this._promptSpan(), inp.value], "cmdline");
      this.writeln(cands.join("   "), "dim");
    }
  }
}

// An error location (  main.c:12:5  ) that jumps to that place in the editor when clicked.
export function locLink(text, onClick) {
  const a = document.createElement("a");
  a.className = "loc"; a.href = "#"; a.textContent = text; a.title = "Show this place in the editor";
  a.addEventListener("click", (e) => { e.preventDefault(); onClick(); });
  return a;
}

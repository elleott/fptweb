// Names offered by the editor's autocompletion (Ctrl+Space, and automatically after typing "G_").
export const FP = [
  ["G_init_graphics", "(w, h)", "open a window w pixels wide and h tall"],
  ["G_rgb", "(r, g, b)", "set the pen color, each from 0 to 1"],
  ["G_hsl", "(h, s, l)", "set the pen color by hue (0-360), saturation (0-100), lightness (0-100)"],
  ["G_clear", "()", "fill the whole window with the pen color"],
  ["G_point", "(x, y)", "one pixel"],
  ["G_line", "(x1, y1, x2, y2)", "a line"],
  ["G_rectangle", "(x, y, w, h)", "outline of a rectangle (x, y = lower left)"],
  ["G_fill_rectangle", "(x, y, w, h)", "filled rectangle"],
  ["G_triangle", "(x1, y1, x2, y2, x3, y3)", "outline of a triangle"],
  ["G_fill_triangle", "(x1, y1, x2, y2, x3, y3)", "filled triangle"],
  ["G_circle", "(x, y, r)", "outline of a circle"],
  ["G_fill_circle", "(x, y, r)", "filled circle"],
  ["G_polygon", "(xs, ys, n)", "outline of a polygon"],
  ["G_fill_polygon", "(xs, ys, n)", "filled polygon"],
  ["G_sector", "(x, y, r, start_rad, end_rad)", "outline of a pie slice"],
  ["G_fill_sector", "(x, y, r, start_rad, end_rad)", "filled pie slice"],
  ["G_draw_string", "(text, x, y)", "one line of text, lower left corner at x, y"],
  ["G_wait_click", "(p)", "wait for a mouse click ; p[0] = x, p[1] = y"],
  ["G_wait_key", "()", "wait for a key press, returns the key"],
  ["G_no_wait_key", "()", "does not wait : returns the key if one was pressed, otherwise a negative number"],
  ["G_wait_mouse", "()", "wait for a mouse event"],
  ["G_x_mouse", "()", "x of the last mouse event"],
  ["G_y_mouse", "()", "y of the last mouse event"],
  ["G_display_image", "()", "show what has been drawn so far"],
  ["G_get_pixel", "(x, y)", "color of a pixel"],
  ["G_save_to_bmp_file", "(\"name.bmp\")", "save the window as a .bmp (the browser downloads it)"],
  ["G_display_bmp_file", "(\"name.bmp\", x, y)", "show a .bmp file"],
  ["G_get_time", "(hms)", "fill in hours, minutes, seconds"],
  ["G_close", "()", "close the window"],
];
const C = ["printf", "scanf", "fgets", "fopen", "fclose", "fprintf", "fscanf", "puts", "putchar", "getchar", "sprintf", "snprintf",
  "malloc", "calloc", "realloc", "free", "rand", "srand", "atoi", "atof", "exit", "abs", "qsort",
  "strlen", "strcpy", "strncpy", "strcmp", "strcat", "memcpy", "memset",
  "sin", "cos", "tan", "atan", "atan2", "sqrt", "pow", "fabs", "floor", "ceil", "exp", "log", "fmod",
  "time", "clock", "usleep", "sleep"];
const KW = ["int", "double", "float", "char", "long", "short", "unsigned", "void", "struct", "typedef", "enum", "const", "static",
  "if", "else", "for", "while", "do", "switch", "case", "default", "break", "continue", "return", "sizeof",
  "#include", "#define"];

const ALL = [
  ...FP.map(([n, s, d]) => ({ name: n, sig: s, doc: d, fn: true, rank: 0 })),
  ...C.map((n) => ({ name: n, sig: "()", doc: "", fn: true, rank: 1 })),
  ...KW.map((n) => ({ name: n, sig: "", doc: "", fn: false, rank: 2 })),
];

export function fpHint(cm) {
  const cur = cm.getCursor();
  const before = cm.getLine(cur.line).slice(0, cur.ch);
  const m = before.match(/[#\w]+$/);
  const word = m ? m[0] : "";
  if (!word) return null;
  const list = ALL.filter((e) => e.name.startsWith(word) && e.name !== word).sort((a, b) => a.rank - b.rank || a.name.localeCompare(b.name));
  if (!list.length) return null;
  return {
    from: { line: cur.line, ch: cur.ch - word.length }, to: cur,
    list: list.map((e) => ({
      text: e.name,
      render(el) {
        const a = document.createElement("span"); a.textContent = e.name;
        el.appendChild(a);
        if (e.sig) { const s = document.createElement("span"); s.className = "hint-sig"; s.textContent = e.sig; el.appendChild(s); }
        if (e.doc) el.title = e.doc;
      },
      hint(cmm, data, comp) {
        const after = cmm.getLine(data.to.line).slice(data.to.ch);
        const addParens = e.fn && !after.startsWith("(");
        cmm.replaceRange(e.name + (addParens ? "()" : ""), data.from, data.to);
        if (addParens) { const p = cmm.getCursor(); cmm.setCursor({ line: p.line, ch: p.ch - 1 }); }
      },
    })),
  };
}

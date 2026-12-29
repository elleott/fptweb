// Saves the user's files and settings in this browser (localStorage).  Everything is wrapped in
// try/catch : private windows or blocked site data must not break the IDE, they only mean "not saved".
const KEY_PROJECT = "fpide.project.v1";
const KEY_SETTINGS = "fpide.settings.v1";
const KEY_LAYOUT = "fpide.layout.v1";
const KEY_HISTORY = "fpide.history.v1";

function read(key, fallback) {
  try { const s = localStorage.getItem(key); return s ? JSON.parse(s) : fallback; } catch (e) { return fallback; }
}
function write(key, value) {
  try { localStorage.setItem(key, JSON.stringify(value)); return true; } catch (e) { return false; }
}

export const DEFAULT_SETTINGS = { theme: "auto", fontSize: 14, termFontSize: 13, opt: "-O1", warn: "-Wall", std: "", extra: "" };

// "A program was running" marker : if the page is gone while it is set, the program probably froze the tab.
const KEY_RUNNING = "fpide.running";
export const store = {
  setRunning(on) { try { if (on) localStorage.setItem(KEY_RUNNING, String(Date.now())); else localStorage.removeItem(KEY_RUNNING); } catch (e) {} },
  wasRunning() { try { return !!localStorage.getItem(KEY_RUNNING); } catch (e) { return false; } },
  loadProject: () => read(KEY_PROJECT, null),
  saveProject: (p) => write(KEY_PROJECT, p),
  clearProject() { try { localStorage.removeItem(KEY_PROJECT); localStorage.removeItem(KEY_HISTORY); } catch (e) {} },
  loadSettings: () => Object.assign({}, DEFAULT_SETTINGS, read(KEY_SETTINGS, {})),
  saveSettings: (s) => write(KEY_SETTINGS, s),
  loadLayout: () => read(KEY_LAYOUT, {}),
  saveLayout: (l) => write(KEY_LAYOUT, l),
  loadHistory: () => read(KEY_HISTORY, []),
  saveHistory: (h) => write(KEY_HISTORY, h.slice(-100)),
};

// File names : letters, digits, _ . - ; no folders (keeps  #include "x.h"  simple).
export function validName(name) {
  if (!/^[A-Za-z0-9_][A-Za-z0-9_.\-]{0,63}$/.test(name)) return "Use letters, digits, _ . - only (no spaces or folders), up to 64 characters.";
  if (name === "FPToolkit_sdl3.c" || name === "FPToolkit.c") return "That name is reserved for the built-in graphics library.";
  return null;
}
export function uniqueName(files, wanted) {
  if (!(wanted in files)) return wanted;
  const m = wanted.match(/^(.*?)(\.[^.]*)?$/);
  const base = m[1], ext = m[2] || "";
  for (let i = 2; i < 1000; i++) if (!((base + "_" + i + ext) in files)) return base + "_" + i + ext;
  return wanted;
}

// Small text helpers. None of them formats a value: display strings for values come from the core (R-P3).

/** Shortens `s` in the middle with `…` when it is longer than `max` characters (code points). */
export function middleEllipsis(s: string, max = 40): string {
  const chars = [...s];
  if (chars.length <= max) return s;
  const keep = max - 1;
  const head = Math.ceil(keep / 2);
  const tail = keep - head;
  return chars.slice(0, head).join('') + '…' + chars.slice(chars.length - tail).join('');
}

/** The file name without its directory (§5.4 ‹file name›). */
export function baseName(path: string): string {
  const i = Math.max(path.lastIndexOf('/'), path.lastIndexOf('\\'));
  return i >= 0 ? path.slice(i + 1) : path;
}

/**
 * The `<v>` part of a core display string `<legend> <v> = <engine value>` (R-P3), used to prefill typed entry.
 * Returns '' if the string does not have that shape.
 */
export function displayValuePart(display: string, legend: string): string {
  if (!display.startsWith(legend + ' ')) return '';
  const rest = display.slice(legend.length + 1);
  const eq = rest.indexOf(' = ');
  return eq >= 0 ? rest.slice(0, eq) : rest;
}

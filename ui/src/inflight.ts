// Values a control has sent but the core has not echoed yet. Wheel notches and key presses that arrive faster than
// the core's echo stack on the last sent value instead of the stale store value. The store itself is never written
// by a control (R-S3).

export interface ValueSource {
  values: Record<string, number>;
  onValue(id: string, fn: (v: number) => void): () => void;
}

export class InFlight {
  private readonly pending = new Map<string, number[]>();
  private readonly unsub: (() => void)[] = [];

  constructor(
    private readonly source: ValueSource,
    ids: readonly string[],
  ) {
    for (const id of ids) this.unsub.push(source.onValue(id, (v) => this.observed(id, v)));
  }

  /** The value the next relative change starts from. */
  base(id: string): number {
    const p = this.pending.get(id);
    return p && p.length > 0 ? p[p.length - 1] : this.source.values[id];
  }

  /** Records a value sent to the core. */
  sent(id: string, v: number): void {
    let p = this.pending.get(id);
    if (!p) {
      p = [];
      this.pending.set(id, p);
    }
    p.push(v);
  }

  /** A value arrived from the core: retire it and everything sent before it; anything else is external and wins. */
  private observed(id: string, v: number): void {
    const p = this.pending.get(id);
    if (!p || p.length === 0) return;
    const i = p.indexOf(v);
    if (i >= 0) p.splice(0, i + 1);
    else p.length = 0;
  }

  dispose(): void {
    for (const u of this.unsub) u();
  }
}

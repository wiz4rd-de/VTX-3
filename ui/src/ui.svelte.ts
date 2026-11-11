// UI-only state (§4.7: never saved): which overlay is open, the manager's selected row, hover, the current scale.

export type OverlayId = 'manager' | 'settings' | 'service';

export interface Hover {
  /** Panel control key (layout.ts) or bar key. */
  key: string;
  /** Anchor in logical px: centre x and top y of the control. */
  x: number;
  y: number;
}

export class UiState {
  overlay = $state<OverlayId | null>(null);
  /** Manager selected row, 1–64. Initially the current slot when the manager opens (§5.4). */
  selectedRow = $state(1);
  hover = $state<Hover | null>(null);
  /** The hovered control is being dragged: the tooltip stays and shows at once. */
  dragging = $state<string | null>(null);
  /** Current canvas scale (logical px → CSS px). */
  scale = $state(1);
  /** Key of the knob or drawbar whose typed-entry field is open. */
  typing = $state<string | null>(null);

  open(id: OverlayId, currentSlot: number): void {
    if (id === 'manager' && this.overlay !== 'manager') this.selectedRow = currentSlot;
    this.overlay = id; // opening an overlay closes any other (§5.3)
    this.typing = null;
  }

  close(): void {
    this.overlay = null;
  }
}

// Which display string a panel control's tooltip shows (R-P3). The strings themselves come from the core.

import type { PanelControl } from './layout';

/**
 * Key into Store.displays: the parameter ID for knobs, drawbars and toggles; `<param>#<choice>` for a selector
 * button, whose string (`II: selected`) depends on the button, not only on the parameter.
 */
export function tooltipKey(c: Pick<PanelControl, 'kind' | 'param' | 'choice'>): string {
  return c.kind === 'radio' ? `${c.param}#${c.choice}` : c.param;
}

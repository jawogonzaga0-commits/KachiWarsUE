// Single source for the controls list: F1 overlay, HUD "?" button and the lobby "How to play" panel.
import './controls.css';

export const KEYS = [
  ['Right-click ground', 'Move'],
  ['Right-click enemy / creep', 'Attack it (chases)'],
  ['Left-click unit', 'Select: show its HP & stats'],
  ['A + left-click', 'Attack-move (fight anything on the way)'],
  ['S', 'Stop'],
  ['H', 'Hold position'],
  ['Q W E R', 'Skills: aim, left-click to cast'],
  ['Right-click / Esc', 'Cancel aiming'],
  ['D', 'Awaken (level 10)'],
  ['F', 'Secret Super Ultimate (??? until level 16)'],
  ['T', 'Root Admin: teleport to base'],
  ['L', 'Show/hide creep leash circles'],
  ['1 - 6', 'Use item (or click its icon)'],
  ['Click a shop NPC', 'Walk to it and open its shop (buy/sell within 6 m)'],
  ['B', 'Open the vendor you stand next to (else: hint + minimap ping)'],
  ['Right-click item', 'Sell (near a vendor) / Drop'],
  ['Shop ☆', 'Pin up to 2 target builds (cyan / violet)'],
  ['Alt + 1-6 / Alt+click item', 'Drop item'],
  ['Right-click dropped item', 'Walk + pick it up'],
  ['Space or F1', 'Centre camera on your hero (or click your portrait)'],
  ['Arrows / screen edge / wheel', 'Pan / zoom camera'],
  ['Tab (hold)', 'Scoreboard'],
  ['Enter / Shift+Enter', 'All chat / team chat'],
  ['F10 or ?', 'This help'],
];

const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
export const keysHtml = () => `<table class="ka-keys">${KEYS.map(([k, v]) =>
  `<tr><td>${k.split(' / ').map((p) => `<kbd>${esc(p)}</kbd>`).join(' / ')}</td><td>${esc(v)}</td></tr>`).join('')}</table>`;

export const howToPlayHtml = () => `<details class="ka-howto"><summary>How to play</summary>
  <p>Kill enemy heroes, farm creeps and bosses for gold, build PC parts into items. Quick cast can be turned on in-game (F1).</p>${keysHtml()}</details>`;

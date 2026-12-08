// Protocol contract (JSON over ws). Do not rename types.
export const C2S = {
  HELLO: 'hello', CREATE_ROOM: 'createRoom', JOIN_ROOM: 'joinRoom',
  PICK_HERO: 'pickHero', PICK_TEAM: 'pickTeam', READY: 'ready',
  MOVE: 'move', CAST: 'cast', STOP: 'stop',
  BUY: 'buy', RESUME: 'resume', SESSION: 'session', SURRENDER: 'surrender',
  CHAT: 'chat', SET_SETTINGS: 'setSettings', TELEPORT: 'teleport',
  ATTACK: 'attack', ATTACK_MOVE: 'attackMove', HOLD: 'hold', USE_ITEM: 'useItem',
  LEVEL_SKILL: 'levelSkill', // { slot: 'Q'|'W'|'E'|'R'|'STATS' }
  SELL: 'sell', DROP_ITEM: 'dropItem', PICKUP: 'pickup', BUYBACK: 'buyback', // items v3 / economy (docs/ECONOMY.md)
};
export const S2C = {
  WELCOME: 'welcome', ROOM: 'room', START: 'start', SNAP: 'snap', END: 'end', ERROR: 'error', CHAT: 'chat',
};
export const ROOM_STATES = ['lobby', 'game', 'end'];
export const SLOTS = ['Q', 'W', 'E', 'R', 'D', 'F']; // D = Awakening (lvl 10), F = secret Super Ultimate (lvl 16)

// Host room settings (see docs/MODES.md). Room msg carries `settings` + `hostId`.
export const MODES = ['kills', 'score'];
export const KILL_TARGETS = [20, 30, 50, 100];
export const PICK_MODES = ['normal', 'random', 'select'];
export const DEFAULT_SETTINGS = { mode: 'kills', killTarget: 30, duels: false, pick: 'normal', noCd: false, rpg: false };
const bool = (v) => v === undefined || typeof v === 'boolean';
export const validSettings = (s) => !!s && typeof s === 'object' &&
  (s.mode === undefined || MODES.includes(s.mode)) && (s.killTarget === undefined || KILL_TARGETS.includes(s.killTarget)) &&
  (s.pick === undefined || PICK_MODES.includes(s.pick)) && bool(s.duels) && bool(s.noCd) && bool(s.rpg);

export const encode = (msg) => JSON.stringify(msg);
export function decode(raw) {
  try {
    const m = JSON.parse(typeof raw === 'string' ? raw : raw.toString());
    return m && typeof m === 'object' && typeof m.t === 'string' ? m : null;
  } catch { return null; }
}

const num = (v) => typeof v === 'number' && Number.isFinite(v);
const str = (v, max = 64) => typeof v === 'string' && v.length > 0 && v.length <= max;

// Validators for client->server messages. Return true if well-formed.
export const validators = {
  hello: (m) => str(m.name, 24),
  createRoom: () => true,
  ping: (m) => typeof m.c === 'number', // F3 latency counter
  joinRoom: (m) => str(m.code, 8),
  pickHero: (m) => str(m.heroId, 32),
  pickTeam: (m) => m.team === 'A' || m.team === 'B',
  ready: () => true,
  move: (m) => num(m.x) && num(m.z),
  cast: (m) => SLOTS.includes(m.slot) && num(m.x) && num(m.z) &&
    (m.targetId === undefined || m.targetId === null || typeof m.targetId === 'string' || num(m.targetId)),
  stop: () => true,
  levelSkill: (m) => ['Q', 'W', 'E', 'R', 'STATS'].includes(m.slot),
  buy: (m) => str(m.itemId, 40) && (m.shopId === undefined || str(m.shopId, 24)),
  sell: (m) => Number.isInteger(m.slot) && m.slot >= 0 && m.slot < 6 && (m.shopId === undefined || str(m.shopId, 24)),
  dropItem: (m) => Number.isInteger(m.slot) && m.slot >= 0 && m.slot < 6,
  pickup: (m) => Number.isInteger(m.gid) && m.gid > 0,
  buyback: () => true,
  resume: (m) => str(m.token, 64),
  session: (m) => str(m.token, 64),
  surrender: (m) => m.token === undefined || str(m.token, 64),
  chat: (m) => str(m.text, 140) && (m.team === undefined || typeof m.team === 'boolean'),
  setSettings: (m) => validSettings(m.settings),
  attack: (m) => str(m.targetId, 64) || num(m.targetId),
  attackMove: (m) => num(m.x) && num(m.z),
  hold: () => true,
  useItem: (m) => Number.isInteger(m.slot) && m.slot >= 0 && m.slot < 6 && num(m.x) && num(m.z) &&
    (m.targetId === undefined || m.targetId === null || str(m.targetId, 64) || num(m.targetId)),
  teleport: (m) => (m.mode === 'base' && m.targetId == null) || (m.mode === 'ally' && (str(m.targetId, 64) || num(m.targetId))),
};

export function validateClientMsg(m) {
  if (!m || typeof m.t !== 'string') return false;
  const v = validators[m.t];
  return !!v && v(m);
}

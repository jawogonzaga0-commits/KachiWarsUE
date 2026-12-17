export type HeroAttr = 'STR' | 'AGI' | 'INT';
export type HeroRangeType = 'Melee' | 'Ranged';
export type SkillSlot = 'Q' | 'W' | 'E' | 'D' | 'R' | 'F';
export type DamageType = 'Physical' | 'Magical' | 'Pure' | 'Support';

export interface HeroSkill {
  slot: SkillSlot;
  id: string;
  name: string;
  damageType: DamageType;
  element: string;
  mana: number;
  cooldown: number;
  range: number;
  radius: number;
  baseDamage: number;
  perRank: number;
  color: string;
  description: string;
  tags: string[];
}

export interface HeroDef {
  /** Exact KachiWarsUE C++ ClassId from UKWHeroData::GetClasses() */
  id: string;
  /** Short alias if referenced by display slug (e.g. kurogane -> ryuji) */
  aliases: string[];
  name: string;
  shortName: string;
  title: string;
  roleBadge: string;
  attr: HeroAttr;
  rangeType: HeroRangeType;
  color: string;
  accentGlow: string;
  portrait: string;
  tagline: string;
  stats: {
    hp: number;
    mp: number;
    atk: number;
    armor: number;
    moveSpeed: number;
    attackRange: number;
    attackCd: number;
    critPct: number;
    str: number;
    agi: number;
    int: number;
    strGain: number;
    agiGain: number;
    intGain: number;
  };
  ratings: {
    offense: number;
    defense: number;
    control: number;
    mobility: number;
  };
  skills: HeroSkill[];
}

export type PresenceStatus = 'online' | 'in_queue' | 'champ_select' | 'in_game' | 'offline';

export interface PlayerStats {
  wins: number;
  losses: number;
  kills: number;
  deaths: number;
  assists: number;
  gamesPlayed?: number;
}

export interface UserProfile {
  playerId: string;
  username: string;
  level: number;
  mmr: number;
  rank: string;
  coins: number;
  gems?: number;
  ownedSkins: string[];
  friends: string[];
  stats: PlayerStats;
  favoriteHeroId?: string;
  isGuest?: boolean;
}

export interface OnlinePlayerPresence {
  playerId: string;
  username: string;
  status: PresenceStatus;
  rank?: string;
  mmr?: number;
  heroId?: string;
  level?: number;
}

export interface ChatMessage {
  id: string;
  channel: string;
  sender: string;
  senderId?: string;
  rank?: string;
  text: string;
  timestamp: number;
  system?: boolean;
}

export type MapId = 'L_Arena' | 'L_Arena_3Lane' | 'L_Arena_Skybridge' | 'L_Arena_Tropical';

export interface MatchConfig {
  mapName: MapId;
  teamSize: number;
  killLimit: number;
  fillBots: boolean;
}

export interface CustomRoom {
  roomId: string;
  roomName: string;
  mapName: string;
  hostName?: string;
  players: number;
  maxPlayers: number;
  teamSize?: number;
  killLimit?: number;
  status: string;
  connectEndpoint: string;
  wsRelayUrl?: string;
  dedicated?: boolean;
  requireAuthToken?: boolean;
  pingMs?: number;
  /** Room is password-locked; the list leaves connectEndpoint/wsRelayUrl blank and join-token needs the password. */
  hasPassword?: boolean;
}

/** Outcome of a custom room join attempt, so the password dialog can show the server's error. */
export type CustomRoomJoinResult =
  | { ok: true }
  | { ok: false; error: string; code?: string; httpStatus?: number };

export interface ChampSelectPlayer {
  playerId: string;
  playerName: string;
  team: 0 | 1;
  heroId: string;
  locked: boolean;
  isBot?: boolean;
  rank?: string;
}

export interface ChampSelectSession {
  matchId: string;
  mapName: MapId | string;
  team: 0 | 1;
  teamSize: number;
  killLimit: number;
  fillBots: boolean;
  deadlineMs: number;
  players: ChampSelectPlayer[];
  accepted: boolean;
  readyCheckDeadlineMs?: number;
}

export interface MatchHandoffPayload {
  matchId: string;
  matchToken: string;
  connectEndpoint: string;
  mapName: string;
  heroId: string;
  team: number;
  playerId: string;
  playerName: string;
  relayHost: string;
  /** Full WS-to-UDP relay URL including ?to=<host>:<port> so Wasm routes to per-match webhook containers. */
  wsRelayUrl?: string;
  dedicatedAvailable?: boolean;
  /** True when no dedicated server was available and the player is sent to a local practice match. */
  practiceFallback?: boolean;
  teamSize?: number;
  killLimit?: number;
  fillBots?: boolean;
  spectator?: boolean;
  /** Room pass for password-locked custom rooms (from join-token); the game forwards it to the server. */
  roomPass?: string;
}

export interface StoreItem {
  id: string;
  name: string;
  category: 'skin' | 'banner' | 'aura' | 'emote' | 'bundle';
  heroId?: string;
  price: number;
  rarity: 'COMMON' | 'RARE' | 'EPIC' | 'LEGENDARY' | 'MYTHIC';
  description: string;
  accentColor: string;
  previewPortrait?: string;
}

export interface MatchHistoryPlayerRow {
  playerId?: string;
  name: string;
  heroId: string;
  team: number;
  kills: number;
  deaths: number;
  assists: number;
  gold: number;
  damage?: number;
  isMe?: boolean;
}

export interface MatchHistoryEntry {
  matchId: string;
  timestamp: number;
  mapName: string;
  heroId: string;
  team: number;
  won: boolean;
  winningTeam: number;
  reason?: string;
  kills: number;
  deaths: number;
  assists: number;
  gold: number;
  durationSec: number;
  mmrDelta: number;
  coinsEarned: number;
  players?: MatchHistoryPlayerRow[];
}

export interface PostGameSummary {
  matchId: string;
  winningTeam: number;
  myTeam?: number;
  won?: boolean;
  reason?: string;
  mapName?: string;
  durationSec: number;
  mmrDelta?: number;
  coinsEarned?: number;
  heroId?: string;
  players: MatchHistoryPlayerRow[];
}

export interface ServerHealth {
  ok: boolean;
  version: string;
  basePath?: string;
  lobbyReady?: boolean;
  wasmReady?: boolean;
  orchestratorMode?: string;
  onlinePlayers?: number;
  activeRooms?: number;
  arenaAvailable?: boolean;
  arenaActiveRooms?: number;
  latencyMs: number;
}

export type ArenaMode = 'kills' | 'score';
export type ArenaKillTarget = 20 | 30 | 50 | 100;
export type ArenaPickMode = 'normal' | 'random' | 'select';

export interface ArenaRoomSummary {
  code: string;
  state: string;
  players: number;
  maxPlayers: number;
  mode?: string;
  duels?: boolean;
}

export interface ArenaStatus {
  available: boolean;
  activeRooms: number;
  onlinePlayers: number;
  rooms: ArenaRoomSummary[];
}

export interface ArenaConfig {
  mode: ArenaMode;
  killTarget: ArenaKillTarget;
  duels: boolean;
  rpg: boolean;
  noCd: boolean;
  pick: ArenaPickMode;
}

export interface ArenaLaunchOptions extends ArenaConfig {
  name: string;
  autoCreate?: boolean;
  returnUrl?: string;
}

export type PlayEngineMode = 'arena' | 'ue';

export type MainTab = 'play' | 'champions' | 'store' | 'history';

import { FALLBACK_STORE_ITEMS, getHeroById, normalizeHeroId } from '../data/heroes';
import type {
  ArenaLaunchOptions,
  ArenaRoomSummary,
  ArenaStatus,
  CustomRoom,
  MatchConfig,
  MatchHandoffPayload,
  MatchHistoryEntry,
  PostGameSummary,
  ServerHealth,
  StoreItem,
  UserProfile,
} from '../types';

export const API_BASE =
  typeof window !== 'undefined' && window.location.pathname.startsWith('/kachiwar')
    ? '/kachiwar'
    : '';

const STORAGE_TOKEN_KEY = 'kw_auth_token';
const STORAGE_USER_KEY = 'kw_auth_user';
const STORAGE_FAV_HERO_KEY = 'kw_fav_hero';

export function getSavedToken(): string | null {
  try {
    return localStorage.getItem(STORAGE_TOKEN_KEY);
  } catch {
    return null;
  }
}

export function getSavedUser(): UserProfile | null {
  try {
    const raw = localStorage.getItem(STORAGE_USER_KEY);
    if (!raw) return null;
    return normalizeUser(JSON.parse(raw));
  } catch {
    return null;
  }
}

export function saveAuthSession(token: string, user: UserProfile): void {
  try {
    localStorage.setItem(STORAGE_TOKEN_KEY, token);
    localStorage.setItem(STORAGE_USER_KEY, JSON.stringify(user));
  } catch {
    // Ignore storage quota errors
  }
}

export function clearAuthSession(): void {
  try {
    localStorage.removeItem(STORAGE_TOKEN_KEY);
    localStorage.removeItem(STORAGE_USER_KEY);
  } catch {
    // Ignore
  }
}

export function getSavedFavoriteHero(): string {
  try {
    return normalizeHeroId(localStorage.getItem(STORAGE_FAV_HERO_KEY) || 'kachi');
  } catch {
    return 'kachi';
  }
}

export function saveFavoriteHero(heroId: string): void {
  try {
    localStorage.setItem(STORAGE_FAV_HERO_KEY, normalizeHeroId(heroId));
  } catch {
    // Ignore
  }
}

export function normalizeUser(raw: Record<string, unknown>): UserProfile {
  const statsRaw = (raw.stats as Record<string, unknown>) || {};
  const wins = Number(statsRaw.wins ?? raw.wins ?? 0) || 0;
  const losses = Number(statsRaw.losses ?? raw.losses ?? 0) || 0;
  const kills = Number(statsRaw.kills ?? raw.kills ?? 0) || 0;
  const deaths = Number(statsRaw.deaths ?? raw.deaths ?? 0) || 0;
  const assists = Number(statsRaw.assists ?? raw.assists ?? 0) || 0;

  const friendsRaw = Array.isArray(raw.friends) ? raw.friends : [];
  const friends = friendsRaw
    .map((f) => {
      if (typeof f === 'string') return f;
      if (f && typeof f === 'object') {
        const obj = f as Record<string, unknown>;
        return String(obj.username ?? obj.name ?? obj.playerId ?? '').trim();
      }
      return '';
    })
    .filter(Boolean);

  const ownedRaw = Array.isArray(raw.ownedSkins)
    ? raw.ownedSkins
    : Array.isArray(raw.ownedItems)
      ? raw.ownedItems
      : Array.isArray(raw.inventory)
        ? raw.inventory
        : [];
  const ownedSkins = ownedRaw.map((s) => String(s));

  return {
    playerId: String(raw.playerId ?? raw.id ?? `p_${Date.now()}`),
    username: String(raw.username ?? raw.name ?? raw.playerName ?? 'Commander'),
    level: Math.max(1, Number(raw.level ?? 1) || 1),
    mmr: Math.max(0, Number(raw.mmr ?? 1200) || 1200),
    rank: String(raw.rank ?? ''),
    coins: Math.max(0, Number(raw.coins ?? 2500) || 0),
    gems: Number(raw.gems ?? 150) || 0,
    ownedSkins,
    friends,
    stats: {
      wins,
      losses,
      kills,
      deaths,
      assists,
      gamesPlayed: Number(statsRaw.gamesPlayed ?? wins + losses) || wins + losses,
    },
    favoriteHeroId: normalizeHeroId(String(raw.favoriteHeroId ?? getSavedFavoriteHero())),
    isGuest: Boolean(raw.isGuest),
  };
}

/** Error thrown by apiRequest; keeps the HTTP status and the parsed reply body. */
export class ApiError extends Error {
  readonly httpStatus: number;
  readonly data: Record<string, unknown>;
  /** Machine-readable error code from the reply body (e.g. ROOM_PASSWORD), when the server sent one. */
  readonly code?: string;

  constructor(message: string, httpStatus: number, data: Record<string, unknown>) {
    super(message);
    this.name = 'ApiError';
    this.httpStatus = httpStatus;
    this.data = data;
    this.code = typeof data.code === 'string' ? data.code : undefined;
  }
}

async function apiRequest<T>(
  endpoint: string,
  options: {
    method?: string;
    token?: string | null;
    body?: unknown;
    timeoutMs?: number;
  } = {}
): Promise<T> {
  const controller = new AbortController();
  const timeout = window.setTimeout(() => controller.abort(), options.timeoutMs ?? 12000);
  try {
    const headers: Record<string, string> = {
      Accept: 'application/json',
    };
    if (options.body !== undefined) {
      headers['Content-Type'] = 'application/json';
    }
    if (options.token) {
      headers['Authorization'] = `Bearer ${options.token}`;
    }

    const res = await fetch(`${API_BASE}${endpoint}`, {
      method: options.method ?? 'GET',
      headers,
      body: options.body !== undefined ? JSON.stringify(options.body) : undefined,
      signal: controller.signal,
      credentials: 'same-origin',
    });

    const text = await res.text();
    let data: Record<string, unknown> = {};
    if (text) {
      try {
        data = JSON.parse(text) as Record<string, unknown>;
      } catch {
        data = { error: text.slice(0, 180) };
      }
    }

    if (!res.ok || data.ok === false) {
      const msg = String(data.error ?? data.message ?? `Request failed (${res.status})`);
      throw new ApiError(msg, res.status, data);
    }

    return data as T;
  } finally {
    window.clearTimeout(timeout);
  }
}

export interface AuthResponse {
  ok: boolean;
  token: string;
  user: UserProfile;
}

export async function loginAccount(username: string, password: string): Promise<AuthResponse> {
  const res = await apiRequest<Record<string, unknown>>('/api/auth/login', {
    method: 'POST',
    body: { username: username.trim(), password },
  });
  const user = normalizeUser((res.user as Record<string, unknown>) ?? res);
  const token = String(res.token ?? '');
  saveAuthSession(token, user);
  return { ok: true, token, user };
}

export async function registerAccount(username: string, password: string): Promise<AuthResponse> {
  const res = await apiRequest<Record<string, unknown>>('/api/auth/register', {
    method: 'POST',
    body: { username: username.trim(), password },
  });
  const user = normalizeUser((res.user as Record<string, unknown>) ?? res);
  const token = String(res.token ?? '');
  saveAuthSession(token, user);
  return { ok: true, token, user };
}

export async function loginGuest(username: string): Promise<AuthResponse> {
  const cleanName = username.trim() || `Kachi_${Math.floor(1000 + Math.random() * 8999)}`;
  const res = await apiRequest<Record<string, unknown>>('/api/auth/guest', {
    method: 'POST',
    body: { username: cleanName },
  });
  const user = normalizeUser({
    ...((res.user as Record<string, unknown>) ?? res),
    isGuest: true,
  });
  const token = String(res.token ?? '');
  saveAuthSession(token, user);
  return { ok: true, token, user };
}

export async function fetchProfile(token: string): Promise<UserProfile> {
  const res = await apiRequest<Record<string, unknown>>('/api/profile', {
    method: 'GET',
    token,
  });
  const user = normalizeUser((res.user as Record<string, unknown>) ?? res);
  saveAuthSession(token, user);
  return user;
}

export async function fetchHealth(): Promise<ServerHealth> {
  const start = performance.now();
  const res = await apiRequest<Record<string, unknown>>('/api/health', {
    method: 'GET',
    timeoutMs: 5000,
  });
  const latencyMs = Math.max(1, Math.round(performance.now() - start));
  return {
    ok: Boolean(res.ok ?? true),
    version: String(res.version ?? '2.0.0'),
    basePath: typeof res.basePath === 'string' ? res.basePath : API_BASE || '/kachiwar',
    lobbyReady: Boolean(res.lobbyReady ?? true),
    wasmReady: Boolean(res.wasmReady ?? false),
    orchestratorMode: String(res.orchestratorMode ?? 'none'),
    onlinePlayers: Number(res.onlinePlayers ?? res.lobbyClients ?? 0) || 0,
    activeRooms: Number(res.activeRooms ?? res.rooms ?? 0) || 0,
    arenaAvailable: typeof res.arenaAvailable === 'boolean' ? res.arenaAvailable : undefined,
    arenaActiveRooms: typeof res.arenaActiveRooms === 'number' ? res.arenaActiveRooms : undefined,
    latencyMs,
  };
}

export async function fetchArenaStatus(): Promise<ArenaStatus> {
  try {
    const res = await apiRequest<Record<string, unknown>>('/api/arena/rooms', {
      method: 'GET',
      timeoutMs: 5000,
    });
    const rawRooms = Array.isArray(res.rooms) ? res.rooms : [];
    const rooms: ArenaRoomSummary[] = rawRooms.map((item) => {
      const r = item as Record<string, unknown>;
      return {
        code: String(r.code ?? r.roomCode ?? ''),
        state: String(r.state ?? r.status ?? 'lobby'),
        players: Number(r.players ?? r.playerCount ?? 0) || 0,
        maxPlayers: Number(r.maxPlayers ?? 10) || 10,
        mode: typeof r.mode === 'string' ? r.mode : undefined,
        duels: typeof r.duels === 'boolean' ? r.duels : undefined,
      };
    });
    const available = typeof res.available === 'boolean' ? res.available : true;
    const activeRooms =
      typeof res.activeRooms === 'number' ? res.activeRooms : rooms.length;
    const onlinePlayers =
      typeof res.onlinePlayers === 'number'
        ? res.onlinePlayers
        : rooms.reduce((sum, r) => sum + r.players, 0);
    return {
      available,
      activeRooms,
      onlinePlayers,
      rooms,
    };
  } catch {
    return {
      available: true,
      activeRooms: 0,
      onlinePlayers: 0,
      rooms: [],
    };
  }
}

export async function fetchRooms(): Promise<CustomRoom[]> {
  const res = await apiRequest<Record<string, unknown>>('/api/rooms', {
    method: 'GET',
    timeoutMs: 6000,
  });
  const list = Array.isArray(res.rooms) ? res.rooms : Array.isArray(res) ? res : [];
  return list.map((raw) => {
    const r = raw as Record<string, unknown>;
    return {
      roomId: String(r.roomId ?? r.id ?? ''),
      roomName: String(r.roomName ?? r.name ?? 'Kachi Arena Room'),
      mapName: String(r.mapName ?? 'L_Arena'),
      hostName: String(r.hostName ?? r.host ?? 'Dedicated Server'),
      players: Number(r.playerCount ?? r.currentPlayers ?? r.players ?? 0) || 0,
      maxPlayers: Number(r.maxPlayers ?? (Number(r.teamSize ?? 5) * 2 || 10)) || 10,
      teamSize: Number(r.teamSize ?? 5) || 5,
      killLimit: Number(r.killLimit ?? 30) || 30,
      status: String(r.phase ?? r.status ?? 'LOBBY'),
      connectEndpoint: String(r.connectEndpoint ?? r.endpoint ?? ''),
      wsRelayUrl: typeof r.wsRelayUrl === 'string' ? r.wsRelayUrl : undefined,
      dedicated: Boolean(r.isDedicated ?? r.dedicated ?? true),
      requireAuthToken: Boolean(r.requireAuthToken ?? false),
      pingMs: typeof r.pingMs === 'number' ? r.pingMs : undefined,
      hasPassword: r.hasPassword === true,
    };
  });
}

export interface CustomRoomJoinTokenResponse {
  ok: boolean;
  matchId: string;
  matchToken: string;
  tokenExpiresAt?: number | null;
  roomId: string;
  roomName?: string;
  connectEndpoint: string;
  wsRelayUrl?: string;
  mapName: string;
  heroId: string;
  team: number;
  teamSize?: number;
  killLimit?: number;
  fillBots?: boolean;
  dedicatedAvailable?: boolean;
  spectator?: boolean;
  /** Pass for password-locked rooms; goes into the game launch payload as roomPass. */
  roomPass?: string;
}

/**
 * Asks the lobby for a signed join token. For password-locked rooms pass `password`.
 * Errors are thrown as ApiError: 403 code ROOM_PASSWORD (wrong password), 429 code ROOM_PASSWORD_RATE (too many tries).
 */
export async function requestRoomJoinToken(
  token: string | null,
  roomId: string,
  params: {
    playerId: string;
    playerName: string;
    heroId: string;
    spectator?: boolean;
    password?: string;
  }
): Promise<CustomRoomJoinTokenResponse> {
  return apiRequest<CustomRoomJoinTokenResponse>(
    `/api/rooms/${encodeURIComponent(roomId)}/join-token`,
    {
      method: 'POST',
      token,
      body: {
        playerId: params.playerId,
        playerName: params.playerName,
        heroId: normalizeHeroId(params.heroId),
        spectator: Boolean(params.spectator),
        // Only locked rooms send a password; open rooms keep the old body.
        ...(params.password !== undefined ? { password: params.password } : {}),
      },
      timeoutMs: 6000,
    }
  );
}

export async function addFriendRequest(
  token: string,
  username: string
): Promise<{ friends: string[]; user?: UserProfile; message?: string }> {
  const res = await apiRequest<Record<string, unknown>>('/api/friends/add', {
    method: 'POST',
    token,
    body: { username: username.trim() },
  });
  const user = res.user ? normalizeUser(res.user as Record<string, unknown>) : undefined;
  const friends = Array.isArray(res.friends)
    ? res.friends.map((f) => String(f))
    : user?.friends ?? [];
  return {
    friends,
    user,
    message: typeof res.message === 'string' ? res.message : undefined,
  };
}

function normalizeStoreItem(raw: Record<string, unknown>, idx: number): StoreItem {
  const id = String(raw.id ?? raw.itemId ?? `item_${idx}`);
  const fallback = FALLBACK_STORE_ITEMS.find((f) => f.id === id);
  const rawHero = typeof raw.heroId === 'string' ? normalizeHeroId(raw.heroId) : fallback?.heroId;
  const hero = rawHero ? getHeroById(rawHero) : undefined;
  const rawCategory = String(raw.category ?? raw.type ?? fallback?.category ?? 'skin').toLowerCase();
  const category: StoreItem['category'] =
    rawCategory === 'banner' || rawCategory === 'aura' || rawCategory === 'emote' || rawCategory === 'bundle'
      ? rawCategory
      : 'skin';
  const rawRarity = String(raw.rarity ?? fallback?.rarity ?? 'EPIC').toUpperCase();
  const rarity: StoreItem['rarity'] =
    rawRarity === 'COMMON' ||
    rawRarity === 'RARE' ||
    rawRarity === 'EPIC' ||
    rawRarity === 'LEGENDARY' ||
    rawRarity === 'MYTHIC'
      ? rawRarity
      : 'EPIC';

  return {
    id,
    name: String(raw.name ?? raw.title ?? fallback?.name ?? 'Cyber Cosmetic'),
    category,
    heroId: rawHero,
    price: Math.max(0, Number(raw.price ?? raw.cost ?? fallback?.price ?? 500) || 0),
    rarity,
    description: String(raw.description ?? fallback?.description ?? 'Limited-edition Kachi Wars cosmetic unlock.'),
    accentColor: String(raw.accentColor ?? raw.color ?? hero?.color ?? fallback?.accentColor ?? '#00e5ff'),
    previewPortrait:
      typeof raw.previewPortrait === 'string'
        ? raw.previewPortrait
        : hero?.portrait ?? fallback?.previewPortrait ?? './brand/pcw_mark.png',
  };
}

export async function fetchStoreItems(token?: string | null): Promise<{ items: StoreItem[]; fromServer: boolean }> {
  try {
    const res = await apiRequest<Record<string, unknown>>('/api/store', {
      method: 'GET',
      token,
      timeoutMs: 6000,
    });
    const list = Array.isArray(res.items) ? res.items : Array.isArray(res.store) ? res.store : [];
    if (list.length > 0) {
      return {
        items: list.map((item, idx) => normalizeStoreItem(item as Record<string, unknown>, idx)),
        fromServer: true,
      };
    }
    return { items: FALLBACK_STORE_ITEMS, fromServer: false };
  } catch {
    return { items: FALLBACK_STORE_ITEMS, fromServer: false };
  }
}

export async function buyStoreItem(
  token: string,
  itemId: string
): Promise<{ user?: UserProfile; coins?: number; ownedSkins?: string[] }> {
  const res = await apiRequest<Record<string, unknown>>('/api/store/buy', {
    method: 'POST',
    token,
    body: { itemId },
  });
  const user = res.user ? normalizeUser(res.user as Record<string, unknown>) : undefined;
  if (user) {
    saveAuthSession(token, user);
  }
  return {
    user,
    coins: typeof res.coins === 'number' ? res.coins : user?.coins,
    ownedSkins: Array.isArray(res.ownedSkins)
      ? res.ownedSkins.map(String)
      : user?.ownedSkins,
  };
}

export async function fetchMatchHistory(token: string): Promise<MatchHistoryEntry[]> {
  const res = await apiRequest<Record<string, unknown>>('/api/profile/history', {
    method: 'GET',
    token,
    timeoutMs: 7000,
  });
  const list = Array.isArray(res.history)
    ? res.history
    : Array.isArray(res.matches)
      ? res.matches
      : Array.isArray(res)
        ? res
        : [];
  return list.map((raw, idx) => {
    const m = raw as Record<string, unknown>;
    const team = Number(m.team ?? 0) || 0;
    const winningTeam = Number(m.winningTeam ?? (m.won ? team : 1 - team)) || 0;
    const won = typeof m.won === 'boolean' ? m.won : winningTeam === team;
    return {
      matchId: String(m.matchId ?? m.id ?? `match_${idx}`),
      timestamp: Number(m.timestamp ?? m.endedAt ?? Date.now()) || Date.now(),
      mapName: String(m.mapName ?? 'L_Arena'),
      heroId: normalizeHeroId(String(m.heroId ?? m.classId ?? 'kachi')),
      team,
      won,
      winningTeam,
      reason: typeof m.reason === 'string' ? m.reason : undefined,
      kills: Number(m.kills ?? 0) || 0,
      deaths: Number(m.deaths ?? 0) || 0,
      assists: Number(m.assists ?? 0) || 0,
      gold: Number(m.gold ?? 0) || 0,
      durationSec: Number(m.durationSec ?? m.duration ?? 0) || 0,
      mmrDelta: Number(m.mmrDelta ?? (won ? 24 : -18)) || 0,
      coinsEarned: Number(m.coinsEarned ?? (won ? 250 : 120)) || 0,
      players: Array.isArray(m.players)
        ? (m.players as Record<string, unknown>[]).map((p) => ({
            playerId: p.playerId ? String(p.playerId) : undefined,
            name: String(p.name ?? p.playerName ?? 'Warrior'),
            heroId: normalizeHeroId(String(p.heroId ?? p.classId ?? 'kachi')),
            team: Number(p.team ?? 0) || 0,
            kills: Number(p.kills ?? 0) || 0,
            deaths: Number(p.deaths ?? 0) || 0,
            assists: Number(p.assists ?? 0) || 0,
            gold: Number(p.gold ?? 0) || 0,
          }))
        : undefined,
    };
  });
}

export interface JoinMatchmakingResponse {
  ok?: boolean;
  status?: string;
  error?: string;
  message?: string;
  /** Players in the same queue bucket (server field name). */
  queueCount?: number;
  /** Players needed to fill the match. */
  targetPlayers?: number;
  /** Older/alternate names for the queue count, kept for compatibility. */
  queueSize?: number;
  playersInQueue?: number;
  elapsedSec?: number;
  matchId?: string;
  team?: number | null;
  deadlineMs?: number;
  players?: Record<string, unknown>[];
  champSelect?: Record<string, unknown>;
  match?: Record<string, unknown>;
  room?: Record<string, unknown> | null;
  connectEndpoint?: string;
  matchToken?: string | null;
  tokenExpiresAt?: number | null;
  mapName?: string;
  heroId?: string | null;
  relayHost?: string;
  wsRelayUrl?: string;
  dedicatedAvailable?: boolean;
  practiceFallback?: boolean;
}

/** Queue count from a join/status reply: queueCount, then queueSize, then playersInQueue. 0 is ignored. */
export function readQueueCount(res: JoinMatchmakingResponse): number | null {
  for (const value of [res.queueCount, res.queueSize, res.playersInQueue]) {
    if (typeof value === 'number' && Number.isFinite(value) && value > 0) return value;
  }
  return null;
}

export async function joinMatchmaking(
  token: string | null,
  params: {
    playerId: string;
    playerName: string;
    classId: string;
    teamSize: number;
    killLimit: number;
    fillBots: boolean;
    mapName: string;
    useChampSelect?: boolean;
  }
): Promise<JoinMatchmakingResponse> {
  return apiRequest<JoinMatchmakingResponse>('/api/matchmaking/join', {
    method: 'POST',
    token,
    body: {
      ...params,
      classId: normalizeHeroId(params.classId),
      useChampSelect: params.useChampSelect ?? true,
    },
  });
}

export async function pollMatchmakingStatus(
  token: string | null,
  playerId: string
): Promise<JoinMatchmakingResponse> {
  try {
    return await apiRequest<JoinMatchmakingResponse>(
      `/api/matchmaking/status?playerId=${encodeURIComponent(playerId)}`,
      {
        method: 'GET',
        token,
        timeoutMs: 6000,
      }
    );
  } catch (err) {
    // A definitive server answer ({ok:false, status:'unavailable', error}) is returned to the caller
    // so it can stop searching; network/transport errors still throw and the caller keeps polling.
    if (
      err instanceof ApiError &&
      (String(err.data.status ?? '').toLowerCase() === 'unavailable' ||
        (err.httpStatus >= 200 && err.httpStatus < 300 && err.data.ok === false))
    ) {
      return { ...(err.data as JoinMatchmakingResponse), ok: false, error: err.message };
    }
    throw err;
  }
}

export async function leaveMatchmaking(
  token: string | null,
  playerId: string
): Promise<void> {
  try {
    await apiRequest('/api/matchmaking/leave', {
      method: 'POST',
      token,
      body: { playerId },
      timeoutMs: 5000,
    });
  } catch {
    // Best-effort leave
  }
}

export async function acceptMatchApi(
  token: string | null,
  params: { matchId: string; playerId: string }
): Promise<Record<string, unknown>> {
  return apiRequest<Record<string, unknown>>('/api/matchmaking/accept', {
    method: 'POST',
    token,
    body: params,
  });
}

export async function selectHeroApi(
  token: string | null,
  params: { matchId: string; playerId: string; heroId: string }
): Promise<Record<string, unknown>> {
  return apiRequest<Record<string, unknown>>('/api/matchmaking/select', {
    method: 'POST',
    token,
    body: {
      matchId: params.matchId,
      playerId: params.playerId,
      heroId: normalizeHeroId(params.heroId),
    },
  });
}

export async function lockHeroApi(
  token: string | null,
  params: { matchId: string; playerId: string; heroId: string }
): Promise<Record<string, unknown>> {
  return apiRequest<Record<string, unknown>>('/api/matchmaking/lock', {
    method: 'POST',
    token,
    body: {
      matchId: params.matchId,
      playerId: params.playerId,
      heroId: normalizeHeroId(params.heroId),
    },
  });
}

export function getDefaultRelayHost(): string {
  return `${window.location.host}${API_BASE}`;
}

export function handoffToEngine(payload: MatchHandoffPayload): void {
  const normalized: MatchHandoffPayload = {
    ...payload,
    heroId: normalizeHeroId(payload.heroId),
    relayHost: payload.relayHost || getDefaultRelayHost(),
  };
  try {
    sessionStorage.setItem('kw_active_match', JSON.stringify(normalized));
  } catch {
    // Ignore storage issues
  }
  window.location.assign(`${API_BASE}/engine/?autostart=match`);
}

export function launchPracticeEngine(
  config: MatchConfig,
  heroId: string,
  user: UserProfile
): void {
  const payload: MatchHandoffPayload = {
    matchId: `practice_${Date.now()}`,
    matchToken: '',
    connectEndpoint: 'LOCAL_PRACTICE',
    mapName: config.mapName,
    heroId: normalizeHeroId(heroId),
    team: 0,
    playerId: user.playerId,
    playerName: user.username,
    relayHost: getDefaultRelayHost(),
    dedicatedAvailable: false,
    teamSize: config.teamSize,
    killLimit: config.killLimit,
    fillBots: config.fillBots,
  };
  handoffToEngine(payload);
}

export function openDirectEngineMenu(): void {
  try {
    sessionStorage.removeItem('kw_active_match');
  } catch {
    // Ignore
  }
  window.location.assign(`${API_BASE}/engine/`);
}

export function buildKachiArenaUrl(opts: ArenaLaunchOptions): string {
  const loc = new URL(window.location.href);
  let dirPath = loc.pathname || '/';
  if (!dirPath.endsWith('/')) {
    const lastSeg = dirPath.slice(dirPath.lastIndexOf('/') + 1);
    if (lastSeg.includes('.')) {
      dirPath = dirPath.slice(0, dirPath.lastIndexOf('/') + 1);
    } else {
      dirPath = `${dirPath}/`;
    }
  }
  const baseDir = `${loc.origin}${dirPath}`;
  const target = new URL('./arena/', baseDir);
  const params = target.searchParams;
  const cleanName = (opts.name || '').trim();
  if (cleanName) {
    params.set('name', cleanName);
  }
  params.set('mode', opts.mode);
  params.set('killTarget', String(opts.killTarget));
  params.set('duels', opts.duels ? '1' : '0');
  params.set('rpg', opts.rpg ? '1' : '0');
  params.set('noCd', opts.noCd ? '1' : '0');
  params.set('pick', opts.pick);
  params.set('autoCreate', opts.autoCreate ? '1' : '0');
  params.set('return', opts.returnUrl ?? '../');
  return target.toString();
}

export function launchKachiArena(opts: ArenaLaunchOptions): void {
  window.location.assign(buildKachiArenaUrl(opts));
}

export function readPostGameSummary(): PostGameSummary | null {
  try {
    const raw = sessionStorage.getItem('kw_last_match_summary');
    if (!raw) return null;
    const parsed = JSON.parse(raw) as Record<string, unknown>;
    const playersRaw = Array.isArray(parsed.players) ? parsed.players : [];
    const players = playersRaw.map((item) => {
      const p = item as Record<string, unknown>;
      return {
        playerId: p.playerId ? String(p.playerId) : undefined,
        name: String(p.name ?? p.playerName ?? 'Warrior'),
        heroId: normalizeHeroId(String(p.heroId ?? p.classId ?? 'kachi')),
        team: Number(p.team ?? 0) || 0,
        kills: Number(p.kills ?? 0) || 0,
        deaths: Number(p.deaths ?? 0) || 0,
        assists: Number(p.assists ?? 0) || 0,
        gold: Number(p.gold ?? 0) || 0,
        damage: typeof p.damage === 'number' ? p.damage : undefined,
        isMe: Boolean(p.isMe),
      };
    });
    return {
      matchId: String(parsed.matchId ?? `match_${Date.now()}`),
      winningTeam: Number(parsed.winningTeam ?? 0) || 0,
      myTeam: typeof parsed.myTeam === 'number' ? parsed.myTeam : undefined,
      won: typeof parsed.won === 'boolean' ? parsed.won : undefined,
      reason: typeof parsed.reason === 'string' ? parsed.reason : undefined,
      mapName: typeof parsed.mapName === 'string' ? parsed.mapName : 'L_Arena',
      durationSec: Number(parsed.durationSec ?? parsed.duration ?? 0) || 0,
      mmrDelta: typeof parsed.mmrDelta === 'number' ? parsed.mmrDelta : undefined,
      coinsEarned: typeof parsed.coinsEarned === 'number' ? parsed.coinsEarned : undefined,
      heroId: typeof parsed.heroId === 'string' ? normalizeHeroId(parsed.heroId) : undefined,
      players,
    };
  } catch {
    return null;
  }
}

export function clearPostGameSummary(): void {
  try {
    sessionStorage.removeItem('kw_last_match_summary');
  } catch {
    // Ignore
  }
}

// ---------------------------------------------------------------------------
// Reconnect to a running match
// ---------------------------------------------------------------------------

/** A running match this player still belongs to (GET /api/matchmaking/active). */
export interface ActiveMatchInfo {
  matchId: string;
  roomName: string;
  /** False while the match host is still in its lobby (match not started yet). */
  live: boolean;
  /** Same payload as a normal match start, with a freshly signed match token. */
  handoff: MatchHandoffPayload;
}

export async function getActiveMatch(
  token: string | null,
  user: { playerId: string; username: string }
): Promise<ActiveMatchInfo | null> {
  try {
    const res = await apiRequest<Record<string, unknown>>(
      `/api/matchmaking/active?playerId=${encodeURIComponent(user.playerId)}`,
      { token, timeoutMs: 6000 }
    );
    const h = res.handoff && typeof res.handoff === 'object' ? (res.handoff as Record<string, unknown>) : null;
    const endpoint = h ? String(h.connectEndpoint ?? '') : '';
    if (res.active !== true || !h || !endpoint || endpoint === 'LOCAL_PRACTICE') return null;
    return {
      matchId: String(h.matchId ?? res.matchId ?? ''),
      roomName: String(h.roomName ?? 'Online match'),
      live: h.live === true,
      handoff: {
        matchId: String(h.matchId ?? res.matchId ?? ''),
        matchToken: String(h.matchToken ?? ''),
        connectEndpoint: endpoint,
        mapName: String(h.mapName ?? 'L_Arena'),
        heroId: normalizeHeroId(String(h.heroId ?? 'kachi')),
        team: Number(h.team ?? 0) === 1 ? 1 : 0,
        playerId: String(h.playerId ?? user.playerId),
        playerName: String(h.playerName ?? user.username),
        relayHost: String(h.relayHost ?? getDefaultRelayHost()),
        ...(typeof h.wsRelayUrl === 'string' && h.wsRelayUrl.trim() ? { wsRelayUrl: h.wsRelayUrl.trim() } : {}),
        dedicatedAvailable: true,
        practiceFallback: false,
        teamSize: typeof h.teamSize === 'number' ? h.teamSize : undefined,
        killLimit: typeof h.killLimit === 'number' ? h.killLimit : undefined,
        fillBots: typeof h.fillBots === 'boolean' ? h.fillBots : undefined,
      },
    };
  } catch {
    // Older server without this endpoint, or offline: nothing to offer
    return null;
  }
}

/** Give up the reconnect slot; the hero stays AI-controlled for the rest of that match. */
export async function abandonActiveMatch(
  token: string | null,
  playerId: string,
  matchId: string
): Promise<void> {
  try {
    await apiRequest('/api/matchmaking/abandon', {
      method: 'POST',
      token,
      body: { playerId, matchId },
      timeoutMs: 5000,
    });
  } catch {
    // Best-effort
  }
}

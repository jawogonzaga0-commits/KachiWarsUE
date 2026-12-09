import { normalizeHeroId } from '../data/heroes';
import type {
  ChampSelectPlayer,
  ChatMessage,
  MatchHandoffPayload,
  OnlinePlayerPresence,
  PresenceStatus,
} from '../types';
import { API_BASE, getDefaultRelayHost } from './api';

export interface LobbySocketHandlers {
  onStatusChange: (connected: boolean, rttMs?: number) => void;
  onPresence: (players: OnlinePlayerPresence[]) => void;
  onChat: (msg: ChatMessage) => void;
  onChatHistory?: (messages: ChatMessage[]) => void;
  onChampSelectStart: (payload: {
    matchId: string;
    team: 0 | 1;
    mapName: string;
    teamSize: number;
    killLimit: number;
    fillBots: boolean;
    deadlineMs: number;
    players: ChampSelectPlayer[];
    requireAccept?: boolean;
  }) => void;
  onChampUpdate: (payload: {
    matchId: string;
    players: ChampSelectPlayer[];
    deadlineMs?: number;
  }) => void;
  onMatchStart: (payload: MatchHandoffPayload) => void;
}

function parsePresenceStatus(raw: unknown): PresenceStatus {
  const s = String(raw ?? 'online').toLowerCase();
  if (s === 'in_queue' || s === 'queue' || s === 'searching') return 'in_queue';
  if (s === 'champ_select' || s === 'selecting') return 'champ_select';
  if (s === 'in_game' || s === 'playing' || s === 'matched') return 'in_game';
  if (s === 'offline') return 'offline';
  return 'online';
}

function parseChampPlayers(raw: unknown): ChampSelectPlayer[] {
  if (!Array.isArray(raw)) return [];
  return raw.map((item, idx) => {
    const p = item as Record<string, unknown>;
    return {
      playerId: String(p.playerId ?? p.id ?? `slot_${idx}`),
      playerName: String(p.playerName ?? p.username ?? p.name ?? `Player ${idx + 1}`),
      team: Number(p.team ?? (idx % 2)) === 1 ? 1 : 0,
      heroId: normalizeHeroId(String(p.heroId ?? p.classId ?? 'kachi')),
      locked: Boolean(p.locked),
      isBot: Boolean(p.isBot),
      rank: typeof p.rank === 'string' ? p.rank : undefined,
    };
  });
}

export class LobbySocketClient {
  private ws: WebSocket | null = null;
  private token: string;
  private handlers: LobbySocketHandlers;
  private closedByUser = false;
  private reconnectAttempts = 0;
  private reconnectTimer: number | null = null;
  private pingTimer: number | null = null;
  private lastPingAt = 0;

  constructor(token: string, handlers: LobbySocketHandlers) {
    this.token = token;
    this.handlers = handlers;
  }

  connect(): void {
    this.closedByUser = false;
    this.openSocket();
  }

  disconnect(): void {
    this.closedByUser = true;
    this.clearTimers();
    if (this.ws) {
      try {
        this.ws.close(1000, 'Client disconnect');
      } catch {
        // Ignore
      }
      this.ws = null;
    }
    this.handlers.onStatusChange(false);
  }

  send(payload: Record<string, unknown>): boolean {
    if (!this.ws || this.ws.readyState !== WebSocket.OPEN) {
      return false;
    }
    try {
      this.ws.send(JSON.stringify(payload));
      return true;
    } catch {
      return false;
    }
  }

  sendChat(channel: string, text: string): boolean {
    return this.send({ type: 'chat', channel, text });
  }

  sendChampSelect(matchId: string, heroId: string): boolean {
    return this.send({ type: 'champ_select', matchId, heroId: normalizeHeroId(heroId) });
  }

  sendChampLock(matchId: string, heroId: string): boolean {
    return this.send({ type: 'champ_lock', matchId, heroId: normalizeHeroId(heroId) });
  }

  sendMatchAccept(matchId: string): boolean {
    return this.send({ type: 'match_accept', matchId });
  }

  private clearTimers(): void {
    if (this.reconnectTimer !== null) {
      window.clearTimeout(this.reconnectTimer);
      this.reconnectTimer = null;
    }
    if (this.pingTimer !== null) {
      window.clearInterval(this.pingTimer);
      this.pingTimer = null;
    }
  }

  private openSocket(): void {
    if (this.closedByUser) return;
    const proto = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
    const url = `${proto}//${window.location.host}${API_BASE}/ws-lobby?token=${encodeURIComponent(this.token)}`;

    try {
      const ws = new WebSocket(url);
      this.ws = ws;

      ws.onopen = () => {
        this.reconnectAttempts = 0;
        this.handlers.onStatusChange(true);
        this.lastPingAt = performance.now();
        this.send({ type: 'ping', ts: Date.now() });

        if (this.pingTimer !== null) window.clearInterval(this.pingTimer);
        this.pingTimer = window.setInterval(() => {
          if (this.ws?.readyState === WebSocket.OPEN) {
            this.lastPingAt = performance.now();
            this.send({ type: 'ping', ts: Date.now() });
          }
        }, 12000);
      };

      ws.onmessage = (evt) => {
        if (typeof evt.data !== 'string') return;
        let msg: Record<string, unknown>;
        try {
          msg = JSON.parse(evt.data) as Record<string, unknown>;
        } catch {
          return;
        }
        this.handleMessage(msg);
      };

      ws.onerror = () => {
        // Handled in onclose
      };

      ws.onclose = () => {
        this.clearTimers();
        this.ws = null;
        this.handlers.onStatusChange(false);
        if (!this.closedByUser) {
          const delay = Math.min(10000, 1500 * Math.pow(1.5, this.reconnectAttempts));
          this.reconnectAttempts += 1;
          this.reconnectTimer = window.setTimeout(() => this.openSocket(), delay);
        }
      };
    } catch {
      this.handlers.onStatusChange(false);
    }
  }

  private handleMessage(msg: Record<string, unknown>): void {
    const rawType = String(msg.type ?? '').trim();
    const upper = rawType.toUpperCase();

    if (upper === 'PONG') {
      const rtt = this.lastPingAt > 0 ? Math.max(1, Math.round(performance.now() - this.lastPingAt)) : undefined;
      this.handlers.onStatusChange(true, rtt);
      return;
    }

    if (upper === 'PRESENCE' || upper === 'PRESENCE_LIST' || upper === 'ONLINE_PLAYERS') {
      const arr = Array.isArray(msg.players)
        ? msg.players
        : Array.isArray(msg.online)
          ? msg.online
          : Array.isArray(msg.users)
            ? msg.users
            : [];
      const list: OnlinePlayerPresence[] = arr.map((item, idx) => {
        const u = item as Record<string, unknown>;
        return {
          playerId: String(u.playerId ?? u.id ?? `u_${idx}`),
          username: String(u.username ?? u.playerName ?? u.name ?? 'Player'),
          status: parsePresenceStatus(u.status),
          rank: typeof u.rank === 'string' ? u.rank : undefined,
          mmr: typeof u.mmr === 'number' ? u.mmr : undefined,
          heroId: typeof u.heroId === 'string' ? normalizeHeroId(u.heroId) : undefined,
          level: typeof u.level === 'number' ? u.level : undefined,
        };
      });
      this.handlers.onPresence(list);
      return;
    }

    if (upper === 'WELCOME') {
      if (Array.isArray(msg.players)) {
        const list: OnlinePlayerPresence[] = (msg.players as Record<string, unknown>[]).map((u, idx) => ({
          playerId: String(u.playerId ?? u.id ?? `u_${idx}`),
          username: String(u.username ?? u.playerName ?? u.name ?? 'Player'),
          status: parsePresenceStatus(u.status),
          rank: typeof u.rank === 'string' ? u.rank : undefined,
          mmr: typeof u.mmr === 'number' ? u.mmr : undefined,
          heroId: typeof u.heroId === 'string' ? normalizeHeroId(u.heroId) : undefined,
          level: typeof u.level === 'number' ? u.level : undefined,
        }));
        this.handlers.onPresence(list);
      }
      if (Array.isArray(msg.recentChat)) {
        const parsed: ChatMessage[] = (msg.recentChat as Record<string, unknown>[]).map((c, idx) => ({
          id: String(c.id ?? `hist_${idx}_${Date.now()}`),
          channel: String(c.channel ?? 'global'),
          sender: String(c.senderName ?? c.sender ?? c.username ?? c.from ?? 'System'),
          senderId: c.senderId ? String(c.senderId) : undefined,
          rank: typeof c.rank === 'string' ? c.rank : undefined,
          text: String(c.text ?? c.message ?? ''),
          timestamp: Number(c.timestamp ?? c.ts ?? Date.now()) || Date.now(),
          system: Boolean(c.system),
        }));
        this.handlers.onChatHistory?.(parsed);
      }
      return;
    }

    if (upper === 'CHAT_HISTORY' && Array.isArray(msg.messages)) {
      const parsed: ChatMessage[] = (msg.messages as Record<string, unknown>[]).map((c, idx) => ({
        id: String(c.id ?? `hist_${idx}_${Date.now()}`),
        channel: String(c.channel ?? 'global'),
        sender: String(c.senderName ?? c.sender ?? c.username ?? c.from ?? 'System'),
        senderId: c.senderId ? String(c.senderId) : undefined,
        rank: typeof c.rank === 'string' ? c.rank : undefined,
        text: String(c.text ?? c.message ?? ''),
        timestamp: Number(c.timestamp ?? c.ts ?? Date.now()) || Date.now(),
        system: Boolean(c.system),
      }));
      this.handlers.onChatHistory?.(parsed);
      return;
    }

    if (upper === 'CHAT') {
      const text = String(msg.text ?? msg.message ?? '').trim();
      if (!text) return;
      this.handlers.onChat({
        id: String(msg.id ?? `msg_${Date.now()}_${Math.random().toString(36).slice(2, 7)}`),
        channel: String(msg.channel ?? 'global'),
        sender: String(msg.senderName ?? msg.sender ?? msg.username ?? msg.from ?? 'Player'),
        senderId: msg.senderId ? String(msg.senderId) : undefined,
        rank: typeof msg.rank === 'string' ? msg.rank : undefined,
        text,
        timestamp: Number(msg.timestamp ?? msg.ts ?? Date.now()) || Date.now(),
        system: Boolean(msg.system),
      });
      return;
    }

    if (upper === 'CHAMP_SELECT_START' || upper === 'MATCH_FOUND' || upper === 'READY_CHECK') {
      const payload = (msg.payload as Record<string, unknown>) ?? msg;
      this.handlers.onChampSelectStart({
        matchId: String(payload.matchId ?? `m_${Date.now()}`),
        team: Number(payload.team ?? 0) === 1 ? 1 : 0,
        mapName: String(payload.mapName ?? 'L_Arena'),
        teamSize: Number(payload.teamSize ?? 5) || 5,
        killLimit: Number(payload.killLimit ?? 30) || 30,
        fillBots: payload.fillBots !== false,
        deadlineMs: Number(payload.deadlineMs ?? Date.now() + 30_000) || Date.now() + 30_000,
        players: parseChampPlayers(payload.players),
        requireAccept: upper === 'MATCH_FOUND' || upper === 'READY_CHECK' || Boolean(payload.requireAccept),
      });
      return;
    }

    if (upper === 'CHAMP_UPDATE') {
      const payload = (msg.payload as Record<string, unknown>) ?? msg;
      this.handlers.onChampUpdate({
        matchId: String(payload.matchId ?? ''),
        players: parseChampPlayers(payload.players),
        deadlineMs: typeof payload.deadlineMs === 'number' ? payload.deadlineMs : undefined,
      });
      return;
    }

    if (upper === 'MATCH_START') {
      const payload = (msg.payload as Record<string, unknown>) ?? msg;
      const wsRelayUrl =
        typeof payload.wsRelayUrl === 'string' && payload.wsRelayUrl.trim()
          ? payload.wsRelayUrl.trim()
          : undefined;
      this.handlers.onMatchStart({
        matchId: String(payload.matchId ?? `m_${Date.now()}`),
        matchToken: String(payload.matchToken ?? ''),
        connectEndpoint: String(payload.connectEndpoint ?? 'LOCAL_PRACTICE'),
        mapName: String(payload.mapName ?? 'L_Arena'),
        heroId: normalizeHeroId(String(payload.heroId ?? payload.classId ?? 'kachi')),
        team: Number(payload.team ?? 0) || 0,
        playerId: String(payload.playerId ?? ''),
        playerName: String(payload.playerName ?? ''),
        relayHost: String(payload.relayHost ?? getDefaultRelayHost()),
        ...(wsRelayUrl ? { wsRelayUrl } : {}),
        dedicatedAvailable:
          typeof payload.dedicatedAvailable === 'boolean'
            ? payload.dedicatedAvailable
            : Boolean(payload.connectEndpoint && payload.connectEndpoint !== 'LOCAL_PRACTICE'),
        practiceFallback: payload.practiceFallback === true,
        teamSize: typeof payload.teamSize === 'number' ? payload.teamSize : undefined,
        killLimit: typeof payload.killLimit === 'number' ? payload.killLimit : undefined,
        fillBots: typeof payload.fillBots === 'boolean' ? payload.fillBots : undefined,
      });
    }
  }
}

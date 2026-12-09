import React, { useCallback, useEffect, useRef, useState } from 'react';
import { LaunchHandoffModal } from './components/LaunchHandoffModal';
import { ReadyCheckModal } from './components/ReadyCheckModal';
import { SocialSidebar } from './components/SocialSidebar';
import { TopNav } from './components/TopNav';
import { FALLBACK_STORE_ITEMS, getHeroById, normalizeHeroId } from './data/heroes';
import {
  ApiError,
  abandonActiveMatch,
  acceptMatchApi,
  addFriendRequest,
  buyStoreItem,
  clearAuthSession,
  clearPostGameSummary,
  fetchArenaStatus,
  fetchHealth,
  fetchMatchHistory,
  fetchProfile,
  fetchRooms,
  fetchStoreItems,
  getActiveMatch,
  getDefaultRelayHost,
  getSavedFavoriteHero,
  getSavedToken,
  getSavedUser,
  handoffToEngine,
  joinMatchmaking,
  launchKachiArena,
  launchPracticeEngine,
  leaveMatchmaking,
  lockHeroApi,
  openDirectEngineMenu,
  pollMatchmakingStatus,
  readPostGameSummary,
  readQueueCount,
  requestRoomJoinToken,
  saveAuthSession,
  saveFavoriteHero,
  selectHeroApi,
} from './services/api';
import type { ActiveMatchInfo } from './services/api';
import { LobbySocketClient } from './services/lobbySocket';
import type {
  ArenaConfig,
  ArenaStatus,
  ChampSelectPlayer,
  ChampSelectSession,
  ChatMessage,
  CustomRoom,
  CustomRoomJoinResult,
  MainTab,
  MatchConfig,
  MatchHandoffPayload,
  MatchHistoryEntry,
  OnlinePlayerPresence,
  PlayEngineMode,
  PostGameSummary,
  ServerHealth,
  StoreItem,
  UserProfile,
} from './types';
import { AuthView } from './views/AuthView';
import { ChampSelectView } from './views/ChampSelectView';
import { ChampionsView } from './views/ChampionsView';
import { HistoryView } from './views/HistoryView';
import { PlayView } from './views/PlayView';
import { PostGameView } from './views/PostGameView';
import { StoreView } from './views/StoreView';

interface ToastItem {
  id: string;
  text: string;
  tone?: 'info' | 'gold' | 'error';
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

function parseHandoff(
  raw: Record<string, unknown>,
  fallbackUser: UserProfile,
  fallbackHeroId: string,
  fallbackMap: string
): MatchHandoffPayload {
  const payload = (raw.handoff as Record<string, unknown>) ?? (raw.payload as Record<string, unknown>) ?? raw;
  // Legacy 'matched' replies carry the target in a nested room object.
  const room =
    payload.room && typeof payload.room === 'object' ? (payload.room as Record<string, unknown>) : null;
  const connectEndpoint = String(payload.connectEndpoint ?? room?.connectEndpoint ?? 'LOCAL_PRACTICE');
  const rawWsRelay = payload.wsRelayUrl ?? room?.wsRelayUrl;
  const wsRelayUrl = typeof rawWsRelay === 'string' && rawWsRelay.trim() ? rawWsRelay.trim() : undefined;
  return {
    matchId: String(payload.matchId ?? room?.matchId ?? `m_${Date.now()}`),
    matchToken: String(payload.matchToken ?? ''),
    connectEndpoint,
    mapName: String(payload.mapName ?? room?.mapName ?? fallbackMap),
    heroId: normalizeHeroId(String(payload.heroId ?? payload.classId ?? fallbackHeroId)),
    team: Number(payload.team ?? 0) || 0,
    playerId: String(payload.playerId ?? fallbackUser.playerId),
    playerName: String(payload.playerName ?? fallbackUser.username),
    relayHost: String(payload.relayHost ?? getDefaultRelayHost()),
    ...(wsRelayUrl ? { wsRelayUrl } : {}),
    dedicatedAvailable:
      typeof payload.dedicatedAvailable === 'boolean'
        ? payload.dedicatedAvailable
        : connectEndpoint !== 'LOCAL_PRACTICE' && Boolean(connectEndpoint),
    practiceFallback: payload.practiceFallback === true || raw.practiceFallback === true,
    teamSize: typeof payload.teamSize === 'number' ? payload.teamSize : undefined,
    killLimit: typeof payload.killLimit === 'number' ? payload.killLimit : undefined,
    fillBots: typeof payload.fillBots === 'boolean' ? payload.fillBots : undefined,
  };
}

export const App: React.FC = () => {
  const [token, setToken] = useState<string | null>(() => getSavedToken());
  const [user, setUser] = useState<UserProfile | null>(() => getSavedUser());
  const [favoriteHeroId, setFavoriteHeroId] = useState<string>(() => getSavedFavoriteHero());

  const [activeTab, setActiveTab] = useState<MainTab>('play');
  const [playMode, setPlayMode] = useState<PlayEngineMode>('arena');
  const [arenaFocusSignal, setArenaFocusSignal] = useState(0);
  const [sidebarOpen, setSidebarOpen] = useState(false);

  // Server health & WebSocket connectivity
  const [health, setHealth] = useState<ServerHealth | null>(null);
  const [wsConnected, setWsConnected] = useState(false);
  const [latencyMs, setLatencyMs] = useState<number>(18);
  const [onlinePlayers, setOnlinePlayers] = useState<OnlinePlayerPresence[]>([]);
  const [messages, setMessages] = useState<ChatMessage[]>([]);

  // Matchmaking & Champ Select
  const [matchConfig, setMatchConfig] = useState<MatchConfig>({
    mapName: 'L_Arena',
    teamSize: 5,
    killLimit: 30,
    fillBots: true,
  });
  const [searching, setSearching] = useState(false);
  const [queueSeconds, setQueueSeconds] = useState(0);
  const [queuePlayers, setQueuePlayers] = useState(1);
  const [champSession, setChampSession] = useState<ChampSelectSession | null>(null);
  const [lockedHeroId, setLockedHeroId] = useState<string | null>(null);
  const [lockingHero, setLockingHero] = useState(false);
  const [pendingHandoff, setPendingHandoff] = useState<MatchHandoffPayload | null>(null);
  // A running match the server says this player still belongs to (reconnect banner)
  const [activeMatch, setActiveMatch] = useState<ActiveMatchInfo | null>(null);

  // Rooms, Arena Status, Store, History, Post-Game
  const [rooms, setRooms] = useState<CustomRoom[]>([]);
  const [roomsLoading, setRoomsLoading] = useState(false);
  const [arenaStatus, setArenaStatus] = useState<ArenaStatus>({
    available: true,
    activeRooms: 0,
    onlinePlayers: 0,
    rooms: [],
  });
  const [arenaLoading, setArenaLoading] = useState(false);
  const [storeItems, setStoreItems] = useState<StoreItem[]>(FALLBACK_STORE_ITEMS);
  const [storeFromServer, setStoreFromServer] = useState(false);
  const [buyingItemId, setBuyingItemId] = useState<string | null>(null);
  const [history, setHistory] = useState<MatchHistoryEntry[]>([]);
  const [historyLoading, setHistoryLoading] = useState(false);
  const [postGameSummary, setPostGameSummary] = useState<PostGameSummary | null>(() => {
    const params = new URLSearchParams(window.location.search);
    if (params.get('view') === 'postgame') {
      return readPostGameSummary();
    }
    return null;
  });

  // Toast notifications
  const [toasts, setToasts] = useState<ToastItem[]>([]);

  const socketRef = useRef<LobbySocketClient | null>(null);
  const handoffTimerRef = useRef<number | null>(null);
  const seenReadyCheckMatchRef = useRef<string | null>(null);
  // True once /join was answered for the current search, so a later 'idle' status means the queue entry is gone.
  const queueJoinAckedRef = useRef(false);

  const pushToast = useCallback((text: string, tone: ToastItem['tone'] = 'info') => {
    const id = `t_${Date.now()}_${Math.random().toString(36).slice(2, 6)}`;
    setToasts((prev) => [...prev.slice(-3), { id, text, tone }]);
    window.setTimeout(() => {
      setToasts((prev) => prev.filter((item) => item.id !== id));
    }, 4200);
  }, []);

  const triggerMatchHandoff = useCallback((payload: MatchHandoffPayload) => {
    setSearching(false);
    queueJoinAckedRef.current = false;
    // The same MATCH_START can arrive over WS, the lock reply and the REST status poll.
    // The first one wins; later duplicates must not restart the launch timer or swap the payload.
    if (handoffTimerRef.current !== null) return;
    setPendingHandoff((existing) => existing ?? payload);
    // Give the player time to read the practice-fallback notice before the page navigates.
    const delayMs = payload.practiceFallback ? 4500 : 1250;
    handoffTimerRef.current = window.setTimeout(() => {
      handoffToEngine(payload);
    }, delayMs);
  }, []);

  // When the handoff is dismissed (match ended, sign-out), allow the next handoff to start a new timer.
  useEffect(() => {
    if (pendingHandoff || handoffTimerRef.current === null) return;
    window.clearTimeout(handoffTimerRef.current);
    handoffTimerRef.current = null;
  }, [pendingHandoff]);

  const openChampSelectFromPayload = useCallback(
    (raw: {
      matchId: string;
      team: 0 | 1;
      mapName: string;
      teamSize: number;
      killLimit: number;
      fillBots: boolean;
      deadlineMs: number;
      players: ChampSelectPlayer[];
      requireAccept?: boolean;
    }) => {
      setSearching(false);
      setChampSession((prev) => {
        if (prev && prev.matchId === raw.matchId) {
          return {
            ...prev,
            players: raw.players.length > 0 ? raw.players : prev.players,
            deadlineMs: raw.deadlineMs || prev.deadlineMs,
          };
        }
        const alreadyPrompted = seenReadyCheckMatchRef.current === raw.matchId;
        seenReadyCheckMatchRef.current = raw.matchId;
        return {
          matchId: raw.matchId,
          team: raw.team,
          mapName: raw.mapName,
          teamSize: raw.teamSize,
          killLimit: raw.killLimit,
          fillBots: raw.fillBots,
          deadlineMs: raw.deadlineMs,
          players: raw.players,
          accepted: alreadyPrompted ? true : false,
          readyCheckDeadlineMs: Date.now() + 15_000,
        };
      });
    },
    []
  );

  // Listen for iframe KW_MATCH_ENDED postMessage from App B as well
  useEffect(() => {
    const onMessage = (ev: MessageEvent) => {
      if (!ev.data || typeof ev.data !== 'object') return;
      const msg = ev.data as Record<string, unknown>;
      if (msg.type === 'KW_MATCH_ENDED') {
        const summary = readPostGameSummary();
        if (summary) {
          setPostGameSummary(summary);
          setChampSession(null);
          setPendingHandoff(null);
        }
      }
    };
    window.addEventListener('message', onMessage);
    return () => window.removeEventListener('message', onMessage);
  }, []);

  // Poll /api/health periodically
  useEffect(() => {
    let active = true;
    const check = async () => {
      try {
        const h = await fetchHealth();
        if (!active) return;
        setHealth(h);
        setLatencyMs(h.latencyMs);
      } catch {
        if (!active) return;
        setHealth((prev) => (prev ? { ...prev, ok: false } : null));
      }
    };
    check();
    const id = window.setInterval(check, 15000);
    return () => {
      active = false;
      window.clearInterval(id);
    };
  }, []);

  // Refresh profile, store, rooms, and history when authenticated
  const refreshRooms = useCallback(async () => {
    setRoomsLoading(true);
    try {
      const list = await fetchRooms();
      setRooms(list);
    } catch {
      // Non-fatal
    } finally {
      setRoomsLoading(false);
    }
  }, []);

  const refreshArenaStatus = useCallback(async () => {
    setArenaLoading(true);
    try {
      const status = await fetchArenaStatus();
      setArenaStatus(status);
    } catch {
      // Non-fatal
    } finally {
      setArenaLoading(false);
    }
  }, []);

  const refreshHistory = useCallback(async () => {
    if (!token) return;
    setHistoryLoading(true);
    try {
      const list = await fetchMatchHistory(token);
      setHistory(list);
    } catch {
      // Non-fatal
    } finally {
      setHistoryLoading(false);
    }
  }, [token]);

  const refreshProfile = useCallback(async () => {
    if (!token) return;
    try {
      const fresh = await fetchProfile(token);
      setUser(fresh);
    } catch (err) {
      const msg = err instanceof Error ? err.message : '';
      if (msg.includes('401') || msg.toLowerCase().includes('unauthorized') || msg.toLowerCase().includes('invalid token')) {
        clearAuthSession();
        setToken(null);
        setUser(null);
      }
    }
  }, [token]);

  useEffect(() => {
    if (!token || !user) return;
    refreshProfile();
    refreshRooms();
    refreshArenaStatus();
    refreshHistory();
    fetchStoreItems(token).then(({ items, fromServer }) => {
      setStoreItems(items);
      setStoreFromServer(fromServer);
    });
  }, [token]); // eslint-disable-line react-hooks/exhaustive-deps

  // Periodic room & Kachi Arena status refresh while on Play tab
  useEffect(() => {
    if (!token || activeTab !== 'play' || champSession) return;
    const id = window.setInterval(() => {
      refreshRooms();
      refreshArenaStatus();
    }, 6000);
    return () => window.clearInterval(id);
  }, [token, activeTab, champSession, refreshRooms, refreshArenaStatus]);

  // Real-time /ws-lobby WebSocket connection
  useEffect(() => {
    if (!token || !user) {
      socketRef.current?.disconnect();
      socketRef.current = null;
      setWsConnected(false);
      return;
    }

    const client = new LobbySocketClient(token, {
      onStatusChange: (connected, rtt) => {
        setWsConnected(connected);
        if (typeof rtt === 'number') setLatencyMs(rtt);
      },
      onPresence: (players) => {
        setOnlinePlayers(players);
      },
      onChatHistory: (hist) => {
        setMessages((prev) => {
          const seen = new Set(prev.map((m) => m.id));
          const merged = [...prev];
          for (const m of hist) {
            if (!seen.has(m.id)) {
              seen.add(m.id);
              merged.push(m);
            }
          }
          return merged.slice(-120);
        });
      },
      onChat: (msg) => {
        setMessages((prev) => {
          if (prev.some((m) => m.id === msg.id)) return prev;
          return [...prev.slice(-119), msg];
        });
      },
      onChampSelectStart: (payload) => {
        openChampSelectFromPayload(payload);
        pushToast('Match Found! Accept to enter Champion Select.', 'gold');
      },
      onChampUpdate: (payload) => {
        setChampSession((prev) => {
          if (!prev || (payload.matchId && prev.matchId !== payload.matchId)) return prev;
          return {
            ...prev,
            players: payload.players.length > 0 ? payload.players : prev.players,
            deadlineMs: payload.deadlineMs ?? prev.deadlineMs,
          };
        });
      },
      onMatchStart: (payload) => {
        triggerMatchHandoff(payload);
      },
    });

    socketRef.current = client;
    client.connect();

    return () => {
      client.disconnect();
      socketRef.current = null;
    };
  }, [token, user?.playerId, openChampSelectFromPayload, triggerMatchHandoff, pushToast]);

  // Queue timer + REST matchmaking status polling fallback
  useEffect(() => {
    if (!searching || !user) return;

    const timerId = window.setInterval(() => {
      setQueueSeconds((s) => s + 1);
    }, 1000);

    let cancelled = false;
    const pollId = window.setInterval(async () => {
      try {
        // Snapshot the join ack before sending: a poll sent before /join finished can be answered 'idle'.
        const ackedAtSend = queueJoinAckedRef.current;
        const res = await pollMatchmakingStatus(token, user.playerId);
        if (cancelled) return;
        const queueCount = readQueueCount(res);
        if (queueCount !== null) setQueuePlayers(queueCount);

        const status = String(res.status ?? '').toLowerCase();
        if (res.ok === false || status === 'unavailable') {
          // The server cannot serve this queue (e.g. no online game server); it already removed the entry.
          cancelled = true;
          queueJoinAckedRef.current = false;
          setSearching(false);
          setQueueSeconds(0);
          pushToast(res.error || res.message || 'Matchmaking is unavailable right now.', 'error');
        } else if (status === 'champ_select' || res.champSelect) {
          const cs = (res.champSelect as Record<string, unknown>) ?? (res as unknown as Record<string, unknown>);
          openChampSelectFromPayload({
            matchId: String(cs.matchId ?? res.matchId ?? `m_${Date.now()}`),
            team: Number(cs.team ?? res.team ?? 0) === 1 ? 1 : 0,
            mapName: String(cs.mapName ?? res.mapName ?? matchConfig.mapName),
            teamSize: Number(cs.teamSize ?? matchConfig.teamSize) || matchConfig.teamSize,
            killLimit: Number(cs.killLimit ?? matchConfig.killLimit) || matchConfig.killLimit,
            fillBots: cs.fillBots !== false,
            deadlineMs: Number(cs.deadlineMs ?? Date.now() + 30_000) || Date.now() + 30_000,
            players: parseChampPlayers(cs.players ?? res.players),
          });
        } else if (status === 'match_start' || status === 'matched') {
          const handoff = parseHandoff(
            res as unknown as Record<string, unknown>,
            user,
            favoriteHeroId,
            matchConfig.mapName
          );
          triggerMatchHandoff(handoff);
        } else if (status === 'idle' && ackedAtSend && queueJoinAckedRef.current) {
          // The server no longer has us queued (restart, prune, leave from another tab, expired match).
          cancelled = true;
          queueJoinAckedRef.current = false;
          setSearching(false);
          setQueueSeconds(0);
          pushToast('Matchmaking queue ended - click Find Match to queue again.', 'info');
        }
      } catch {
        // Keep polling gracefully
      }
    }, 1400);

    return () => {
      cancelled = true;
      window.clearInterval(timerId);
      window.clearInterval(pollId);
    };
  }, [searching, token, user, favoriteHeroId, matchConfig, openChampSelectFromPayload, triggerMatchHandoff, pushToast]);

  // REST fallback for MATCH_START while in ready check / champ select: the queue poll above stops once
  // champ select opens, and the WS push is lost if the lobby socket is reconnecting or half-open.
  const champMatchId = champSession?.matchId ?? null;
  const champMapName = champSession?.mapName ?? matchConfig.mapName;
  useEffect(() => {
    if (!champMatchId || pendingHandoff || !user) return;
    let cancelled = false;
    let inFlight = false;
    const pollId = window.setInterval(async () => {
      if (inFlight) return;
      inFlight = true;
      try {
        const res = await pollMatchmakingStatus(token, user.playerId);
        if (cancelled) return;
        const status = String(res.status ?? '').toLowerCase();
        if (status === 'match_start' || status === 'matched') {
          // Ignore a cached handoff for a different (older) champ-select match.
          const raw = res as unknown as Record<string, unknown>;
          const handoffRaw = (raw.handoff as Record<string, unknown> | undefined) ?? raw;
          const resMatchId = handoffRaw.matchId ? String(handoffRaw.matchId) : '';
          if (status === 'match_start' && resMatchId && resMatchId !== champMatchId) return;
          // Stop this poll at once; triggerMatchHandoff ignores a duplicate from the WS or lock reply.
          cancelled = true;
          window.clearInterval(pollId);
          triggerMatchHandoff(
            parseHandoff(
              res as unknown as Record<string, unknown>,
              user,
              lockedHeroId ?? favoriteHeroId,
              champMapName
            )
          );
        }
      } catch {
        // Keep polling; the WS push may still arrive.
      } finally {
        inFlight = false;
      }
    }, 2000);
    return () => {
      cancelled = true;
      window.clearInterval(pollId);
    };
  }, [champMatchId, champMapName, pendingHandoff, token, user, lockedHeroId, favoriteHeroId, triggerMatchHandoff]);

  // Handlers
  const handleAuthenticated = (newToken: string, newUser: UserProfile) => {
    setToken(newToken);
    setUser(newUser);
    pushToast(`Welcome to Kachi Wars, ${newUser.username}!`, 'gold');
  };

  const handleSignOut = () => {
    if (searching && user) {
      leaveMatchmaking(token, user.playerId);
    }
    socketRef.current?.disconnect();
    clearAuthSession();
    setToken(null);
    setUser(null);
    setSearching(false);
    setChampSession(null);
    setLockedHeroId(null);
    setPendingHandoff(null);
    setMessages([]);
  };

  const handleSetFavoriteHero = (heroId: string) => {
    const clean = normalizeHeroId(heroId);
    setFavoriteHeroId(clean);
    saveFavoriteHero(clean);
    const hero = getHeroById(clean);
    pushToast(`Active Main Hero set to ${hero.name}!`, 'info');
  };

  const handleFindMatch = async () => {
    if (!user) return;
    setPlayMode('ue');
    setQueueSeconds(0);
    setQueuePlayers(1);
    setSearching(true);
    setLockedHeroId(null);
    setLockingHero(false);
    seenReadyCheckMatchRef.current = null;
    queueJoinAckedRef.current = false;

    try {
      const res = await joinMatchmaking(token, {
        playerId: user.playerId,
        playerName: user.username,
        classId: favoriteHeroId,
        teamSize: matchConfig.teamSize,
        killLimit: matchConfig.killLimit,
        fillBots: matchConfig.fillBots,
        mapName: matchConfig.mapName,
        useChampSelect: true,
      });
      queueJoinAckedRef.current = true;

      const queueCount = readQueueCount(res);
      if (queueCount !== null) setQueuePlayers(queueCount);

      const status = String(res.status ?? '').toLowerCase();
      if (status === 'champ_select' || res.champSelect) {
        const cs = (res.champSelect as Record<string, unknown>) ?? (res as unknown as Record<string, unknown>);
        openChampSelectFromPayload({
          matchId: String(cs.matchId ?? res.matchId ?? `m_${Date.now()}`),
          team: Number(cs.team ?? res.team ?? 0) === 1 ? 1 : 0,
          mapName: String(cs.mapName ?? res.mapName ?? matchConfig.mapName),
          teamSize: Number(cs.teamSize ?? matchConfig.teamSize) || matchConfig.teamSize,
          killLimit: Number(cs.killLimit ?? matchConfig.killLimit) || matchConfig.killLimit,
          fillBots: cs.fillBots !== false,
          deadlineMs: Number(cs.deadlineMs ?? Date.now() + 30_000) || Date.now() + 30_000,
          players: parseChampPlayers(cs.players ?? res.players),
        });
      } else if (status === 'match_start' || status === 'matched') {
        const handoff = parseHandoff(
          res as unknown as Record<string, unknown>,
          user,
          favoriteHeroId,
          matchConfig.mapName
        );
        triggerMatchHandoff(handoff);
      } else {
        pushToast('Entered Matchmaking Queue — awaiting players...', 'info');
      }
    } catch (err) {
      setSearching(false);
      pushToast(
        err instanceof Error ? err.message : 'Unable to join matchmaking queue.',
        'error'
      );
      // A refusal can mean "still in a match": show the reconnect banner right away
      refreshActiveMatch();
    }
  };

  // Reconnect: ask the server whether this player is still in a running match. Checked on sign-in, every 15 s
  // while idle in the lobby, and right after a refused queue attempt.
  const refreshActiveMatch = useCallback(async () => {
    if (!user) {
      setActiveMatch(null);
      return;
    }
    setActiveMatch(await getActiveMatch(token, user));
  }, [token, user]);

  const lobbyIdle = Boolean(user) && !searching && !champSession && !pendingHandoff;
  useEffect(() => {
    if (!lobbyIdle) return undefined;
    refreshActiveMatch();
    const timer = window.setInterval(refreshActiveMatch, 15_000);
    return () => window.clearInterval(timer);
  }, [lobbyIdle, refreshActiveMatch]);

  const handleReconnect = () => {
    if (!activeMatch) return;
    pushToast('Reconnecting to your match...', 'gold');
    handoffToEngine(activeMatch.handoff);
  };

  const handleAbandonMatch = async () => {
    if (!activeMatch || !user) return;
    const leaving = activeMatch;
    setActiveMatch(null);
    await abandonActiveMatch(token, user.playerId, leaving.matchId);
    pushToast('You left that match. Your hero stays AI-controlled until it ends.', 'info');
  };

  const handleCancelQueue = async () => {
    queueJoinAckedRef.current = false;
    setSearching(false);
    setQueueSeconds(0);
    if (user) {
      await leaveMatchmaking(token, user.playerId);
    }
    pushToast('Left matchmaking queue.', 'info');
  };

  const handleAcceptMatch = () => {
    if (!champSession || !user) return;
    socketRef.current?.sendMatchAccept(champSession.matchId);
    acceptMatchApi(token, { matchId: champSession.matchId, playerId: user.playerId }).catch(() => {});
    setChampSession((prev) => (prev ? { ...prev, accepted: true } : null));
    setActiveTab('play');
  };

  const handleDeclineMatch = async () => {
    if (user) {
      await leaveMatchmaking(token, user.playerId);
    }
    queueJoinAckedRef.current = false;
    setChampSession(null);
    setLockedHeroId(null);
    setSearching(false);
    pushToast('Match declined — returned to lobby.', 'info');
  };

  const handleSelectHeroInDraft = (heroId: string) => {
    if (!champSession || !user) return;
    const clean = normalizeHeroId(heroId);
    socketRef.current?.sendChampSelect(champSession.matchId, clean);
    selectHeroApi(token, {
      matchId: champSession.matchId,
      playerId: user.playerId,
      heroId: clean,
    }).catch(() => {});
  };

  const handleLockHeroInDraft = async (heroId: string) => {
    if (!champSession || !user || lockingHero || lockedHeroId) return;
    const clean = normalizeHeroId(heroId);
    setLockingHero(true);
    setLockedHeroId(clean);
    saveFavoriteHero(clean);
    setFavoriteHeroId(clean);

    // Send WS lock + HTTP lock for guaranteed delivery
    socketRef.current?.sendChampLock(champSession.matchId, clean);
    try {
      const res = await lockHeroApi(token, {
        matchId: champSession.matchId,
        playerId: user.playerId,
        heroId: clean,
      });
      const status = String(res.status ?? '').toLowerCase();
      if (status === 'match_start' || res.handoff || res.matchToken) {
        const handoff = parseHandoff(res, user, clean, champSession.mapName);
        triggerMatchHandoff(handoff);
      } else {
        pushToast(`Locked in ${getHeroById(clean).name}! Waiting for teammates...`, 'gold');
      }
    } catch (err) {
      // If WS already started the match, ignore HTTP error
      if (!pendingHandoff) {
        setLockedHeroId(null);
        pushToast(
          err instanceof Error ? err.message : 'Failed to lock hero.',
          'error'
        );
      }
    } finally {
      setLockingHero(false);
    }
  };

  const handleLaunchKachiArena = (arenaConfig: ArenaConfig, autoCreate: boolean) => {
    if (!user) return;
    launchKachiArena({
      ...arenaConfig,
      name: user.username,
      autoCreate,
      returnUrl: '../',
    });
  };

  const handleJoinCustomRoom = async (
    room: CustomRoom,
    spectator: boolean,
    password?: string
  ): Promise<CustomRoomJoinResult> => {
    if (!user) return { ok: false, error: 'Sign in to join rooms.' };
    // Locked rooms list a blank connectEndpoint; the endpoint, token and room pass come from join-token.
    const locked = room.hasPassword === true;
    if (locked && !room.roomId) {
      return { ok: false, error: 'This room cannot be joined. Refresh rooms and try again.' };
    }
    let matchId = room.roomId || `room_${Date.now()}`;
    let matchToken = '';
    let connectEndpoint = room.connectEndpoint || 'LOCAL_PRACTICE';
    let wsRelayUrl = room.wsRelayUrl && room.wsRelayUrl.trim() ? room.wsRelayUrl.trim() : undefined;
    let mapName = room.mapName || 'L_Arena';
    let heroId = favoriteHeroId;
    let team = 0;
    let teamSize = room.teamSize ?? 5;
    let killLimit = room.killLimit ?? 30;
    let fillBots = true;
    let roomPass: string | undefined;

    if (room.roomId && (room.connectEndpoint || locked)) {
      try {
        const res = await requestRoomJoinToken(token, room.roomId, {
          playerId: user.playerId,
          playerName: user.username,
          heroId: favoriteHeroId,
          spectator,
          ...(locked ? { password: password ?? '' } : {}),
        });
        if (locked && !res.connectEndpoint) {
          return { ok: false, error: 'The room did not return a server address. Refresh rooms and try again.' };
        }
        matchId = res.matchId || matchId;
        matchToken = res.matchToken || '';
        connectEndpoint = res.connectEndpoint || connectEndpoint;
        if (typeof res.wsRelayUrl === 'string' && res.wsRelayUrl.trim()) {
          wsRelayUrl = res.wsRelayUrl.trim();
        }
        mapName = res.mapName || mapName;
        heroId = res.heroId || heroId;
        team = typeof res.team === 'number' ? res.team : team;
        teamSize = res.teamSize ?? teamSize;
        killLimit = res.killLimit ?? killLimit;
        fillBots = res.fillBots ?? fillBots;
        if (locked) {
          roomPass = typeof res.roomPass === 'string' ? res.roomPass : password ?? '';
        }
      } catch (err) {
        if (locked) {
          // Keep the password dialog open and show why the join failed there.
          if (err instanceof ApiError) {
            if (err.code === 'ROOM_PASSWORD' || (err.httpStatus === 403 && !err.code)) {
              return { ok: false, error: 'Wrong room password.', code: 'ROOM_PASSWORD', httpStatus: err.httpStatus };
            }
            if (err.code === 'ROOM_PASSWORD_RATE' || err.httpStatus === 429) {
              return {
                ok: false,
                error: err.message || 'Too many wrong tries. Wait a minute and try again.',
                code: err.code ?? 'ROOM_PASSWORD_RATE',
                httpStatus: err.httpStatus,
              };
            }
            void refreshRooms();
            return { ok: false, error: err.message, code: err.code, httpStatus: err.httpStatus };
          }
          return { ok: false, error: 'Could not reach the lobby server. Try again.' };
        }
        if (room.dedicated || room.requireAuthToken) {
          const message =
            err instanceof Error ? err.message : 'Could not obtain a signed room token. Refreshing rooms...';
          pushToast(message, 'error');
          void refreshRooms();
          return { ok: false, error: message };
        }
      }
    }

    const payload: MatchHandoffPayload = {
      matchId,
      matchToken,
      connectEndpoint,
      mapName,
      heroId,
      team,
      playerId: user.playerId,
      playerName: user.username,
      relayHost: getDefaultRelayHost(),
      ...(wsRelayUrl ? { wsRelayUrl } : {}),
      dedicatedAvailable: Boolean(connectEndpoint && connectEndpoint !== 'LOCAL_PRACTICE'),
      teamSize,
      killLimit,
      fillBots,
      spectator,
      // Only locked rooms carry a room pass; open rooms keep the old payload.
      ...(roomPass !== undefined ? { roomPass } : {}),
    };
    triggerMatchHandoff(payload);
    return { ok: true };
  };

  const handleAddFriend = async (username: string) => {
    if (!token || !user) return;
    try {
      const res = await addFriendRequest(token, username);
      if (res.user) {
        setUser(res.user);
        saveAuthSession(token, res.user);
      } else if (res.friends.length > 0) {
        const updated = { ...user, friends: res.friends };
        setUser(updated);
        saveAuthSession(token, updated);
      } else {
        await refreshProfile();
      }
      pushToast(res.message || `Added ${username} to your Friends list!`, 'gold');
    } catch (err) {
      pushToast(err instanceof Error ? err.message : 'Could not add friend.', 'error');
    }
  };

  const handleSendChat = (channel: string, text: string) => {
    const sent = socketRef.current?.sendChat(channel, text);
    if (!sent && user) {
      // Optimistic local echo if WS is momentarily reconnecting
      setMessages((prev) => [
        ...prev.slice(-119),
        {
          id: `local_${Date.now()}`,
          channel,
          sender: user.username,
          senderId: user.playerId,
          text,
          timestamp: Date.now(),
        },
      ]);
    }
  };

  const handleBuyItem = async (item: StoreItem) => {
    if (!token || !user || buyingItemId) return;
    setBuyingItemId(item.id);
    try {
      const res = await buyStoreItem(token, item.id);
      if (res.user) {
        setUser(res.user);
      } else {
        const updated: UserProfile = {
          ...user,
          coins: typeof res.coins === 'number' ? res.coins : Math.max(0, user.coins - item.price),
          ownedSkins: res.ownedSkins ?? Array.from(new Set([...user.ownedSkins, item.id])),
        };
        setUser(updated);
        saveAuthSession(token, updated);
      }
      pushToast(`Unlocked ${item.name}!`, 'gold');
    } catch (err) {
      pushToast(err instanceof Error ? err.message : 'Purchase failed.', 'error');
    } finally {
      setBuyingItemId(null);
    }
  };

  const clearPostGameUrlAndClose = () => {
    setPostGameSummary(null);
    clearPostGameSummary();
    const url = new URL(window.location.href);
    if (url.searchParams.has('view')) {
      url.searchParams.delete('view');
      window.history.replaceState({}, '', url.pathname + url.search + url.hash);
    }
    refreshProfile();
    refreshHistory();
  };

  const handleInspectHistoryMatch = (entry: MatchHistoryEntry) => {
    if (!user) return;
    setPostGameSummary({
      matchId: entry.matchId,
      winningTeam: entry.winningTeam,
      myTeam: entry.team,
      won: entry.won,
      reason: entry.reason,
      mapName: entry.mapName,
      durationSec: entry.durationSec,
      mmrDelta: entry.mmrDelta,
      coinsEarned: entry.coinsEarned,
      heroId: entry.heroId,
      players:
        entry.players && entry.players.length > 0
          ? entry.players
          : [
              {
                playerId: user.playerId,
                name: user.username,
                heroId: entry.heroId,
                team: entry.team,
                kills: entry.kills,
                deaths: entry.deaths,
                assists: entry.assists,
                gold: entry.gold,
                isMe: true,
              },
            ],
    });
  };

  // Unauthenticated gate -> AuthView
  if (!token || !user) {
    return (
      <AuthView
        onAuthenticated={handleAuthenticated}
        serverOnline={Boolean(health?.ok)}
        latencyMs={latencyMs}
      />
    );
  }

  const showChampSelect = Boolean(champSession && champSession.accepted);

  return (
    <div className="kw-shell">
      <TopNav
        user={user}
        favoriteHeroId={favoriteHeroId}
        activeTab={activeTab}
        playMode={playMode}
        arenaActiveRooms={arenaStatus.activeRooms}
        inChampSelect={showChampSelect}
        searching={searching}
        queueSeconds={queueSeconds}
        connected={wsConnected || Boolean(health?.ok)}
        latencyMs={latencyMs}
        onlineCount={Math.max(1, onlinePlayers.length || health?.onlinePlayers || 1)}
        onSelectTab={(tab) => {
          if (postGameSummary) clearPostGameUrlAndClose();
          setActiveTab(tab);
          if (tab === 'play') {
            setPlayMode('ue');
          }
        }}
        onSelectArena={() => {
          if (postGameSummary) clearPostGameUrlAndClose();
          setActiveTab('play');
          if (!searching) {
            setPlayMode('arena');
            setArenaFocusSignal((n) => n + 1);
          }
        }}
        onPlayButtonClick={() => {
          if (postGameSummary) clearPostGameUrlAndClose();
          setActiveTab('play');
        }}
        onSignOut={handleSignOut}
        onToggleSidebar={() => setSidebarOpen((o) => !o)}
      />

      <div className="kw-body">
        <main className="kw-main">
          {activeMatch && !pendingHandoff && !champSession && (
            <div className="kw-reconnect-banner" role="alert">
              <div className="kw-reconnect-text">
                <div className="kw-reconnect-title">
                  {activeMatch.live ? 'MATCH IN PROGRESS' : 'YOUR MATCH IS WAITING'}
                </div>
                <div className="kw-reconnect-sub">
                  {activeMatch.roomName} · rejoin as {getHeroById(activeMatch.handoff.heroId)?.name ?? activeMatch.handoff.heroId}
                  {activeMatch.live ? ' — position, skills and build are kept' : ''}
                </div>
              </div>
              <button type="button" className="kw-reconnect-go" onClick={handleReconnect}>
                RECONNECT
              </button>
              <button type="button" className="kw-reconnect-leave" onClick={handleAbandonMatch}>
                LEAVE MATCH
              </button>
            </div>
          )}
          {postGameSummary ? (
            <PostGameView
              summary={postGameSummary}
              user={user}
              onPlayAgain={() => {
                clearPostGameUrlAndClose();
                setActiveTab('play');
              }}
              onReturnLobby={() => {
                clearPostGameUrlAndClose();
                setActiveTab('play');
              }}
            />
          ) : showChampSelect && champSession ? (
            <ChampSelectView
              session={champSession}
              user={user}
              initialHeroId={favoriteHeroId}
              locking={lockingHero}
              lockedHeroId={lockedHeroId}
              onSelectHero={handleSelectHeroInDraft}
              onLockHero={handleLockHeroInDraft}
              onLeaveChampSelect={handleDeclineMatch}
            />
          ) : activeTab === 'play' ? (
            <PlayView
              user={user}
              favoriteHeroId={favoriteHeroId}
              config={matchConfig}
              onConfigChange={setMatchConfig}
              playMode={playMode}
              onPlayModeChange={setPlayMode}
              arenaStatus={arenaStatus}
              arenaLoading={arenaLoading}
              onRefreshArena={refreshArenaStatus}
              onLaunchArena={handleLaunchKachiArena}
              arenaFocusSignal={arenaFocusSignal}
              searching={searching}
              queueSeconds={queueSeconds}
              queuePlayers={queuePlayers}
              onFindMatch={handleFindMatch}
              onCancelQueue={handleCancelQueue}
              onLaunchPractice={() => launchPracticeEngine(matchConfig, favoriteHeroId, user)}
              onOpenRawEngine={openDirectEngineMenu}
              rooms={rooms}
              roomsLoading={roomsLoading}
              onRefreshRooms={refreshRooms}
              onJoinRoom={handleJoinCustomRoom}
              onOpenChampions={() => setActiveTab('champions')}
              health={health}
            />
          ) : activeTab === 'champions' ? (
            <ChampionsView
              favoriteHeroId={favoriteHeroId}
              onSetFavoriteHero={handleSetFavoriteHero}
              onPracticeHero={(heroId) => launchPracticeEngine(matchConfig, heroId, user)}
            />
          ) : activeTab === 'store' ? (
            <StoreView
              user={user}
              items={storeItems}
              fromServer={storeFromServer}
              buyingId={buyingItemId}
              onBuyItem={handleBuyItem}
            />
          ) : (
            <HistoryView
              user={user}
              history={history}
              loading={historyLoading}
              onRefresh={refreshHistory}
              onInspectMatch={handleInspectHistoryMatch}
            />
          )}
        </main>

        <SocialSidebar
          open={sidebarOpen}
          user={user}
          onlinePlayers={onlinePlayers}
          messages={messages}
          activeMatchId={champSession?.matchId ?? null}
          wsConnected={wsConnected}
          onAddFriend={handleAddFriend}
          onSendChat={handleSendChat}
        />
      </div>

      {/* Match Found Ready-Check Modal */}
      {champSession && !champSession.accepted && (
        <ReadyCheckModal
          mapName={champSession.mapName}
          teamSize={champSession.teamSize}
          killLimit={champSession.killLimit}
          deadlineMs={champSession.readyCheckDeadlineMs ?? Date.now() + 15_000}
          onAccept={handleAcceptMatch}
          onDecline={handleDeclineMatch}
        />
      )}

      {/* Dynamic Handoff to App B (UE 5.9 WebGPU Engine) */}
      {pendingHandoff && (
        <LaunchHandoffModal
          payload={pendingHandoff}
          onLaunchNow={() => {
            if (handoffTimerRef.current !== null) {
              window.clearTimeout(handoffTimerRef.current);
            }
            handoffToEngine(pendingHandoff);
          }}
        />
      )}

      {/* Toast Notifications */}
      {toasts.length > 0 && (
        <div className="kw-toast-stack" aria-live="polite">
          {toasts.map((t) => (
            <div key={t.id} className={`kw-toast ${t.tone ?? ''}`}>
              {t.text}
            </div>
          ))}
        </div>
      )}
    </div>
  );
};

export default App;

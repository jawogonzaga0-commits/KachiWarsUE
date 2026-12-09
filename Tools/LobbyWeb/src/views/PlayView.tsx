import React, { useCallback, useEffect, useRef, useState } from 'react';
import {
  Bot,
  Compass,
  Cpu,
  DoorOpen,
  Eye,
  Flame,
  Lock,
  Play,
  Radio,
  RefreshCw,
  Search,
  Shield,
  Sparkles,
  Swords,
  Trophy,
  Users,
  X,
  Zap,
} from 'lucide-react';
import { getHeroById, getRankDisplay } from '../data/heroes';
import {
  DEFAULT_ARENA_CONFIG,
  formatMapName,
  KACHI_ARENA_HIGHLIGHTS,
  KACHI_ARENA_PRESETS,
  MAPS,
} from '../data/maps';
import type {
  ArenaConfig,
  ArenaKillTarget,
  ArenaPickMode,
  ArenaStatus,
  CustomRoom,
  CustomRoomJoinResult,
  MatchConfig,
  PlayEngineMode,
  ServerHealth,
  UserProfile,
} from '../types';

interface PlayViewProps {
  user: UserProfile;
  favoriteHeroId: string;
  config: MatchConfig;
  onConfigChange: (next: MatchConfig) => void;
  playMode: PlayEngineMode;
  onPlayModeChange: (next: PlayEngineMode) => void;
  arenaStatus: ArenaStatus;
  arenaLoading: boolean;
  onRefreshArena: () => void;
  onLaunchArena: (arenaConfig: ArenaConfig, autoCreate: boolean) => void;
  arenaFocusSignal: number;
  searching: boolean;
  queueSeconds: number;
  queuePlayers: number;
  onFindMatch: () => void;
  onCancelQueue: () => void;
  onLaunchPractice: () => void;
  onOpenRawEngine: () => void;
  rooms: CustomRoom[];
  roomsLoading: boolean;
  onRefreshRooms: () => void;
  onJoinRoom: (room: CustomRoom, spectator: boolean, password?: string) => Promise<CustomRoomJoinResult>;
  onOpenChampions: () => void;
  health: ServerHealth | null;
}

function formatTimer(sec: number): string {
  const m = Math.floor(sec / 60);
  const s = sec % 60;
  return `${m}:${s < 10 ? '0' : ''}${s}`;
}

const ROOM_PASSWORD_MAX_LENGTH = 24;

interface RoomPasswordDialogProps {
  room: CustomRoom;
  spectator: boolean;
  onSubmit: (password: string) => Promise<CustomRoomJoinResult>;
  onClose: () => void;
}

/** Asks for a locked room's password. The password only lives in this component's state. */
const RoomPasswordDialog: React.FC<RoomPasswordDialogProps> = ({ room, spectator, onSubmit, onClose }) => {
  const [password, setPassword] = useState('');
  const [error, setError] = useState<string | null>(null);
  const [busy, setBusy] = useState(false);
  const inputRef = useRef<HTMLInputElement | null>(null);
  const mountedRef = useRef(true);

  useEffect(() => {
    mountedRef.current = true;
    inputRef.current?.focus();
    return () => {
      mountedRef.current = false;
    };
  }, []);

  useEffect(() => {
    const onKeyDown = (ev: KeyboardEvent) => {
      // Esc cancels, but not while a join request is in flight (it may still launch the game).
      if (ev.key === 'Escape' && !busy) {
        ev.preventDefault();
        onClose();
      }
    };
    window.addEventListener('keydown', onKeyDown);
    return () => window.removeEventListener('keydown', onKeyDown);
  }, [onClose, busy]);

  const handleSubmit = async (ev: React.FormEvent) => {
    ev.preventDefault();
    if (busy || !password) return;
    setBusy(true);
    setError(null);
    let result: CustomRoomJoinResult;
    try {
      result = await onSubmit(password);
    } catch {
      result = { ok: false, error: 'Could not join the room. Try again.' };
    }
    if (!mountedRef.current) return;
    setBusy(false);
    if (result.ok) {
      setPassword('');
      onClose();
      return;
    }
    setError(result.error || 'Could not join the room. Try again.');
    if (result.code === 'ROOM_PASSWORD') {
      setPassword('');
    }
    window.setTimeout(() => inputRef.current?.focus(), 0);
  };

  return (
    <div
      className="kw-modal-backdrop"
      role="dialog"
      aria-modal="true"
      aria-labelledby="kw-room-pass-title"
      onMouseDown={(ev) => {
        if (ev.target === ev.currentTarget && !busy) onClose();
      }}
    >
      <div className="kw-ready-modal" style={{ maxWidth: 380, padding: '24px 22px', textAlign: 'left' }}>
        <h2
          id="kw-room-pass-title"
          className="kw-section-title"
          style={{ margin: '0 0 6px', display: 'flex', alignItems: 'center', gap: 8 }}
        >
          <Lock size={16} color="var(--gold)" /> Password Required
        </h2>
        <div
          style={{
            fontSize: 12.5,
            color: 'var(--text-secondary)',
            marginBottom: 14,
            overflow: 'hidden',
            textOverflow: 'ellipsis',
            whiteSpace: 'nowrap',
          }}
        >
          {spectator ? 'Watch' : 'Join'} <strong style={{ color: '#fff' }}>{room.roomName}</strong>
        </div>

        <form onSubmit={handleSubmit} style={{ display: 'flex', flexDirection: 'column', gap: 12 }}>
          {error && (
            <div className="kw-error-banner" role="alert">
              {error}
            </div>
          )}
          <div className="kw-field">
            <label htmlFor="kw-room-password">Room Password</label>
            <input
              id="kw-room-password"
              ref={inputRef}
              className="kw-input"
              type="password"
              autoComplete="off"
              placeholder="Enter room password"
              maxLength={ROOM_PASSWORD_MAX_LENGTH}
              value={password}
              onChange={(e) => setPassword(e.target.value.slice(0, ROOM_PASSWORD_MAX_LENGTH))}
              disabled={busy}
            />
          </div>
          <div style={{ display: 'flex', gap: 8 }}>
            <button
              type="submit"
              className="kw-btn kw-btn-primary kw-btn-sm"
              style={{ flex: 1 }}
              disabled={busy || !password}
            >
              {spectator ? <Eye size={12} /> : <Swords size={12} />} {busy ? 'Joining...' : 'Join'}
            </button>
            <button type="button" className="kw-btn kw-btn-sm" onClick={onClose} disabled={busy}>
              <X size={12} /> Cancel
            </button>
          </div>
        </form>
      </div>
    </div>
  );
};

const TEAM_SIZES = [1, 2, 3, 4, 5];
const KILL_LIMITS = [15, 30, 50, 100];
const ARENA_KILL_TARGETS: ArenaKillTarget[] = [20, 30, 50, 100];
const ARENA_PICK_MODES: Array<{ id: ArenaPickMode; label: string }> = [
  { id: 'normal', label: 'Normal' },
  { id: 'random', label: 'Random -r' },
  { id: 'select', label: 'Unique -s' },
];

export const PlayView: React.FC<PlayViewProps> = ({
  user,
  favoriteHeroId,
  config,
  onConfigChange,
  playMode,
  onPlayModeChange,
  arenaStatus,
  arenaLoading,
  onRefreshArena,
  onLaunchArena,
  arenaFocusSignal,
  searching,
  queueSeconds,
  queuePlayers,
  onFindMatch,
  onCancelQueue,
  onLaunchPractice,
  onOpenRawEngine,
  rooms,
  roomsLoading,
  onRefreshRooms,
  onJoinRoom,
  onOpenChampions,
  health,
}) => {
  const [arenaConfig, setArenaConfig] = useState<ArenaConfig>(DEFAULT_ARENA_CONFIG);
  // Locked room waiting for its password (null = dialog closed).
  const [passwordPrompt, setPasswordPrompt] = useState<{ room: CustomRoom; spectator: boolean } | null>(null);
  const closePasswordPrompt = useCallback(() => setPasswordPrompt(null), []);

  const handleRoomClick = (room: CustomRoom, spectator: boolean) => {
    if (room.hasPassword) {
      setPasswordPrompt({ room, spectator });
      return;
    }
    void onJoinRoom(room, spectator);
  };
  const arenaPanelRef = useRef<HTMLDivElement | null>(null);

  useEffect(() => {
    if (arenaFocusSignal > 0 && arenaPanelRef.current) {
      arenaPanelRef.current.scrollIntoView({ behavior: 'smooth', block: 'nearest' });
    }
  }, [arenaFocusSignal]);

  const favHero = getHeroById(favoriteHeroId);
  const rank = getRankDisplay(user.mmr, user.rank);
  const totalGames = user.stats.wins + user.stats.losses;
  const winRate = totalGames > 0 ? Math.round((user.stats.wins / totalGames) * 100) : 0;

  const showArenaMode = playMode === 'arena' && !searching;

  const activePresetId = KACHI_ARENA_PRESETS.find(
    (p) =>
      p.config.mode === arenaConfig.mode &&
      (p.config.mode === 'score' || p.config.killTarget === arenaConfig.killTarget) &&
      p.config.duels === arenaConfig.duels &&
      p.config.rpg === arenaConfig.rpg &&
      p.config.noCd === arenaConfig.noCd &&
      p.config.pick === arenaConfig.pick
  )?.id;

  const arenaRoomsSection = (
    <section
      className={`kw-panel ${showArenaMode ? 'kw-panel-arena-side' : ''}`}
      style={{ padding: 16 }}
    >
      <div className="kw-section-header">
        <h2 className="kw-section-title">
          <Flame size={16} color="var(--gold)" /> Kachi Arena Rooms
        </h2>
        <button
          type="button"
          className="kw-btn kw-btn-sm"
          onClick={onRefreshArena}
          disabled={arenaLoading}
        >
          <RefreshCw size={12} /> Refresh
        </button>
      </div>

      <div className="kw-arena-side-meta">
        <span className={`kw-arena-live-dot ${arenaStatus.available ? 'online' : 'offline'}`} />
        <span>
          {arenaStatus.available
            ? `${arenaStatus.activeRooms} active ${arenaStatus.activeRooms === 1 ? 'room' : 'rooms'} · ${arenaStatus.onlinePlayers} online`
            : 'Arena bridge standby'}
        </span>
      </div>

      {arenaStatus.rooms.length === 0 ? (
        <div className="kw-arena-side-empty">
          <Zap size={24} color="var(--gold)" style={{ marginBottom: 6 }} />
          <div style={{ fontSize: 13, fontWeight: 700, color: '#fff', marginBottom: 4 }}>
            Instant 3D Browser Rooms Ready
          </div>
          <div style={{ fontSize: 11.5, color: 'var(--text-secondary)', lineHeight: 1.5, marginBottom: 10 }}>
            Host a 4-letter shareable room in 1 click or open the Arena Lobby to join friends — AI bots fill any open slots!
          </div>
          <button
            type="button"
            className="kw-btn kw-btn-gold kw-btn-sm"
            style={{ width: '100%' }}
            onClick={() => onLaunchArena(arenaConfig, true)}
          >
            <Zap size={13} /> Quick-Host Kachi Arena
          </button>
        </div>
      ) : (
        <div className="kw-room-list">
          {arenaStatus.rooms.map((room) => (
            <div key={room.code} className="kw-room-card kw-arena-room-card">
              <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'space-between', gap: 8 }}>
                <div style={{ display: 'flex', alignItems: 'center', gap: 7, minWidth: 0 }}>
                  <span className="kw-tag arena-gold">CODE: {room.code}</span>
                  {room.duels && <span className="kw-tag int">1v1 DUELS</span>}
                </div>
                <span className="kw-tag agi">
                  {room.players}/{room.maxPlayers}
                </span>
              </div>

              <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'space-between', fontSize: 11.5, color: 'var(--text-secondary)' }}>
                <span>{room.mode ? `Mode: ${room.mode.toUpperCase()}` : 'KachiWar Brawl'}</span>
                <span style={{ fontFamily: 'var(--font-mono)', fontSize: 10.5, color: 'var(--gold)' }}>
                  {room.state.toUpperCase()}
                </span>
              </div>

              <button
                type="button"
                className="kw-btn kw-btn-primary kw-btn-sm"
                style={{ width: '100%' }}
                onClick={() => onLaunchArena(arenaConfig, false)}
              >
                <DoorOpen size={12} /> Open Arena Lobby (Code {room.code})
              </button>
            </div>
          ))}
        </div>
      )}
    </section>
  );

  const ueRoomsSection = (
    <section className="kw-panel" style={{ padding: 16 }}>
      <div className="kw-section-header">
        <h2 className="kw-section-title">
          <Radio size={16} color="var(--emerald)" /> Custom Online Rooms
        </h2>
        <button
          type="button"
          className="kw-btn kw-btn-sm"
          onClick={onRefreshRooms}
          disabled={roomsLoading}
        >
          <RefreshCw size={12} /> Refresh
        </button>
      </div>

      {rooms.length === 0 ? (
        <div
          style={{
            padding: '22px 14px',
            textAlign: 'center',
            borderRadius: 8,
            border: '1px dashed var(--border-subtle)',
            background: 'rgba(6, 11, 22, 0.45)',
          }}
        >
          <Shield size={24} color="var(--text-muted)" style={{ marginBottom: 8 }} />
          <div style={{ fontSize: 13, fontWeight: 700, color: 'var(--text-primary)', marginBottom: 4 }}>
            No Active Dedicated Rooms Yet
          </div>
          <div style={{ fontSize: 11.5, color: 'var(--text-muted)', lineHeight: 1.5 }}>
            Select any Unreal 5.9 map and click <strong style={{ color: 'var(--cyan)' }}>FIND MATCH</strong> to enter
            Champion Select, or launch <strong style={{ color: 'var(--gold)' }}>3D Practice / Solo</strong>!
          </div>
        </div>
      ) : (
        <div className="kw-room-list">
          {rooms.map((room) => (
            <div key={room.roomId} className="kw-room-card">
              <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'space-between', gap: 8 }}>
                <div style={{ fontWeight: 700, fontSize: 13.5, color: '#fff', overflow: 'hidden', textOverflow: 'ellipsis', whiteSpace: 'nowrap' }}>
                  {room.roomName}
                </div>
                <div style={{ display: 'flex', alignItems: 'center', gap: 6, flexShrink: 0 }}>
                  {room.hasPassword && (
                    <span className="kw-tag arena-gold" title="This room needs a password">
                      <Lock size={10} /> Password
                    </span>
                  )}
                  <span className="kw-tag agi">
                    {room.players}/{room.maxPlayers}
                  </span>
                </div>
              </div>

              <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'space-between', fontSize: 11.5, color: 'var(--text-secondary)' }}>
                <span>
                  {formatMapName(room.mapName, false)} ·{' '}
                  {room.teamSize ?? 5}v{room.teamSize ?? 5}
                </span>
                <span style={{ fontFamily: 'var(--font-mono)', fontSize: 10.5, color: 'var(--cyan)' }}>
                  {room.status.toUpperCase()}
                </span>
              </div>

              <div style={{ display: 'flex', gap: 8 }}>
                <button
                  type="button"
                  className="kw-btn kw-btn-primary kw-btn-sm"
                  style={{ flex: 1 }}
                  onClick={() => handleRoomClick(room, false)}
                >
                  {room.hasPassword ? <Lock size={12} /> : <Swords size={12} />} Join
                </button>
                <button
                  type="button"
                  className="kw-btn kw-btn-sm"
                  onClick={() => handleRoomClick(room, true)}
                >
                  <Eye size={12} /> Watch
                </button>
              </div>
            </div>
          ))}
        </div>
      )}
    </section>
  );

  return (
    <div>
      {/* Featured Cyber-Arena Hero Spotlight Banner */}
      <div className="kw-hero-banner">
        <img
          src="./brand/pcw_center_arena.png"
          alt=""
          aria-hidden="true"
          className="kw-hero-banner-bg"
        />

        <div style={{ position: 'relative', zIndex: 2, display: 'flex', alignItems: 'center', gap: 18, minWidth: 0 }}>
          <img
            src={favHero.portrait}
            alt={favHero.name}
            className="kw-banner-portrait"
            style={{ borderColor: favHero.color, boxShadow: `0 0 26px ${favHero.accentGlow}` }}
          />
          <div style={{ minWidth: 0 }}>
            <div style={{ display: 'flex', alignItems: 'center', gap: 8, marginBottom: 4, flexWrap: 'wrap' }}>
              <span className="kw-tag int">SEASON 1 · CYBER ARENA</span>
              <span
                className="kw-tag"
                style={{ color: rank.tierColor, borderColor: `${rank.tierColor}66`, background: `${rank.tierColor}18` }}
              >
                {rank.label} · {user.mmr} MMR
              </span>
              {health?.orchestratorMode && (
                <span className="kw-tag">
                  <Cpu size={10} /> ORCHESTRATOR: {health.orchestratorMode.toUpperCase()}
                </span>
              )}
            </div>
            <h1
              style={{
                margin: '0 0 4px',
                fontFamily: 'var(--font-display)',
                fontSize: 24,
                fontWeight: 900,
                letterSpacing: '0.07em',
                textTransform: 'uppercase',
              }}
            >
              Welcome Back, <span style={{ color: 'var(--cyan)' }}>{user.username}</span>
            </h1>
            <p style={{ margin: 0, fontSize: 13, color: 'var(--text-secondary)' }}>
              Active Main: <strong style={{ color: '#fff' }}>{favHero.name}</strong> ({favHero.attr} · {favHero.title})
              {' · '}Record: <strong style={{ color: '#34d399' }}>{user.stats.wins}W</strong> /{' '}
              <strong style={{ color: '#fb7185' }}>{user.stats.losses}L</strong>
              {totalGames > 0 ? ` (${winRate}% WR)` : ' · Ready for placement'}
            </p>
          </div>
        </div>

        <div style={{ position: 'relative', zIndex: 2, display: 'flex', alignItems: 'center', gap: 9, flexShrink: 0, flexWrap: 'wrap' }}>
          <button type="button" className="kw-btn kw-btn-sm" onClick={onOpenChampions}>
            <Sparkles size={14} /> Change Hero
          </button>
          <button
            type="button"
            className="kw-btn kw-btn-gold kw-btn-sm"
            onClick={onLaunchPractice}
            title="Boot UE 5.9 WebGPU engine immediately in Solo Practice mode"
          >
            <Play size={14} /> 3D Practice
          </button>
        </div>
      </div>

      {/* Live Queue Active Banner */}
      {searching && (
        <div className="kw-queue-banner">
          <div style={{ display: 'flex', alignItems: 'center', gap: 16 }}>
            <div className="kw-queue-timer">{formatTimer(queueSeconds)}</div>
            <div>
              <div
                style={{
                  fontFamily: 'var(--font-display)',
                  fontSize: 15,
                  fontWeight: 900,
                  letterSpacing: '0.14em',
                  color: '#fff',
                }}
              >
                SEARCHING FOR MATCH · {formatMapName(config.mapName, true)}
              </div>
              <div style={{ fontSize: 12.5, color: 'var(--text-secondary)', marginTop: 2 }}>
                {config.teamSize}v{config.teamSize} ·{' '}
                {config.mapName === 'L_Arena_Tropical' ? '10:00 Unite Scoring' : `First to ${config.killLimit} Kills`} ·{' '}
                {config.fillBots ? 'AI Bots Fill Enabled' : 'Humans Only'} ·{' '}
                <strong style={{ color: 'var(--cyan)' }}>{Math.max(1, queuePlayers)} player(s) in queue</strong>
              </div>
            </div>
          </div>

          <button type="button" className="kw-btn kw-btn-crimson" onClick={onCancelQueue}>
            <X size={15} /> Cancel Queue
          </button>
        </div>
      )}

      {/* Main Two-Column Play Grid */}
      <div className="kw-play-grid">
        {/* Left: Game Mode Selector + Active Engine Setup */}
        <section className="kw-panel kw-panel-glow" style={{ padding: 18 }}>
          <div className="kw-section-header">
            <h2 className="kw-section-title">
              {showArenaMode ? (
                <>
                  <Flame size={17} color="var(--gold)" /> Game Modes · Kachi Arena &amp; Unreal 5.9
                </>
              ) : (
                <>
                  <Swords size={17} color="var(--cyan)" /> Matchmaking Arena Setup
                </>
              )}
            </h2>
            {showArenaMode ? (
              <span className="kw-tag arena-gold">INSTANT 3D BROWSER ARENA</span>
            ) : (
              <span className="kw-tag int">CHAMP SELECT ENABLED</span>
            )}
          </div>

          {/* 5-Card Game Mode Selector (4 UE 5.9 Maps + Featured Kachi Arena 16-Hero Brawl) */}
          <div className="kw-map-cards kw-mode-cards-4">
            {MAPS.map((m) => {
              const selected = !showArenaMode && config.mapName === m.id;
              return (
                <button
                  key={m.id}
                  type="button"
                  disabled={searching}
                  onClick={() => {
                    onPlayModeChange('ue');
                    onConfigChange({ ...config, mapName: m.id });
                  }}
                  className={`kw-map-card ${selected ? 'selected' : ''}`}
                >
                  <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'space-between', marginBottom: 6, gap: 6 }}>
                    <span className={`kw-tag ${selected || m.isNew ? 'int' : ''}`}>{m.tag}</span>
                    <span style={{ fontFamily: 'var(--font-mono)', fontSize: 10.5, color: 'var(--text-muted)' }}>
                      {m.pacing}
                    </span>
                  </div>
                  <div className="kw-map-card-title">{m.name}</div>
                  <div className="kw-map-card-sub">{m.subtitle}</div>
                  <div
                    style={{
                      marginTop: 8,
                      fontFamily: 'var(--font-mono)',
                      fontSize: 10.5,
                      color: selected ? 'var(--cyan)' : 'var(--text-muted)',
                    }}
                  >
                    UE 5.9 · MAP: {m.id}
                  </div>
                </button>
              );
            })}

            {/* 4th Featured Game Mode Card: Kachi Arena (16-Hero Brawl) */}
            <button
              type="button"
              disabled={searching}
              onClick={() => onPlayModeChange('arena')}
              className={`kw-map-card kw-map-card-arena ${showArenaMode ? 'selected' : ''}`}
            >
              <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'space-between', marginBottom: 6, gap: 6 }}>
                <span className="kw-tag arena-gold">
                  <Flame size={10} /> NEW · 16-HERO BRAWL
                </span>
                <span style={{ fontFamily: 'var(--font-mono)', fontSize: 10.5, color: 'var(--gold)', fontWeight: 700 }}>
                  {arenaStatus.activeRooms > 0 ? `${arenaStatus.activeRooms} LIVE` : 'INSTANT 3D'}
                </span>
              </div>
              <div className="kw-map-card-title">KACHI ARENA · HERO BRAWL</div>
              <div className="kw-map-card-sub">
                16-hero Fight-of-Characters 3D browser arena with Rank-4 skills, 1v1 duels, evolving bosses &amp; instant load.
              </div>
              <div
                style={{
                  marginTop: 8,
                  fontFamily: 'var(--font-mono)',
                  fontSize: 10.5,
                  color: showArenaMode ? 'var(--gold)' : 'var(--cyan)',
                }}
              >
                KACHIWAR BRAWL · {arenaStatus.activeRooms} ROOMS · {arenaStatus.onlinePlayers} ONLINE
              </div>
            </button>
          </div>

          {showArenaMode ? (
            /* Featured Kachi Arena (KachiWar Hero Brawl) Launch Panel */
            <div ref={arenaPanelRef} className="kw-arena-launch-panel">
              <div className="kw-arena-panel-top">
                <span className="kw-arena-hero-badge">
                  <Sparkles size={12} /> NEW MODE · 16 HEROES · INSTANT 3D BROWSER ARENA
                </span>
                {arenaStatus.available && (
                  <span className="kw-arena-status-pill">
                    <span className="kw-arena-live-dot online" />
                    {arenaStatus.activeRooms} active {arenaStatus.activeRooms === 1 ? 'room' : 'rooms'} ·{' '}
                    {arenaStatus.onlinePlayers} online
                  </span>
                )}
              </div>

              {/* 4 One-Click KachiWar Presets */}
              <div className="kw-arena-block-head">
                <span className="kw-config-label" style={{ marginBottom: 0 }}>
                  <Trophy size={11} style={{ verticalAlign: '-1px', marginRight: 5 }} />
                  One-Click KachiWar Presets
                </span>
                <span className="kw-tag int">
                  {activePresetId
                    ? `PRESET: ${KACHI_ARENA_PRESETS.find((p) => p.id === activePresetId)?.name}`
                    : 'CUSTOM RULESET'}
                </span>
              </div>

              <div className="kw-arena-presets-grid">
                {KACHI_ARENA_PRESETS.map((preset) => {
                  const isActive = activePresetId === preset.id;
                  return (
                    <button
                      key={preset.id}
                      type="button"
                      className={`kw-arena-preset-card ${isActive ? 'active' : ''}`}
                      onClick={() => setArenaConfig({ ...preset.config })}
                    >
                      <div className="kw-arena-preset-top">
                        <span className="kw-arena-preset-name">{preset.name}</span>
                        <span className={`kw-tag ${isActive ? 'arena-gold' : ''}`}>{preset.badge}</span>
                      </div>
                      <div className="kw-arena-preset-sub">{preset.subtitle}</div>
                    </button>
                  );
                })}
              </div>

              {/* Win Target + Pick Mode */}
              <div className="kw-arena-controls-grid">
                <div className="kw-config-box">
                  <div className="kw-config-label">
                    <Swords size={11} style={{ verticalAlign: '-1px', marginRight: 4 }} />
                    Win Mode &amp; Kill Target
                  </div>
                  <div className="kw-pill-group">
                    {ARENA_KILL_TARGETS.map((target) => {
                      const active = arenaConfig.mode === 'kills' && arenaConfig.killTarget === target;
                      return (
                        <button
                          key={target}
                          type="button"
                          className={`kw-choice-pill ${active ? 'active' : ''}`}
                          onClick={() =>
                            setArenaConfig((prev) => ({
                              ...prev,
                              mode: 'kills',
                              killTarget: target,
                            }))
                          }
                        >
                          {target}
                        </button>
                      );
                    })}
                    <button
                      type="button"
                      className={`kw-choice-pill ${arenaConfig.mode === 'score' ? 'active-gold' : ''}`}
                      onClick={() => setArenaConfig((prev) => ({ ...prev, mode: 'score' }))}
                    >
                      24m Score
                    </button>
                  </div>
                </div>

                <div className="kw-config-box">
                  <div className="kw-config-label">
                    <Users size={11} style={{ verticalAlign: '-1px', marginRight: 4 }} />
                    Pick Mode
                  </div>
                  <div className="kw-pill-group">
                    {ARENA_PICK_MODES.map((pm) => (
                      <button
                        key={pm.id}
                        type="button"
                        className={`kw-choice-pill ${arenaConfig.pick === pm.id ? 'active' : ''}`}
                        onClick={() => setArenaConfig((prev) => ({ ...prev, pick: pm.id }))}
                      >
                        {pm.label}
                      </button>
                    ))}
                  </div>
                </div>
              </div>

              {/* Ruleset Toggle Pills */}
              <div className="kw-arena-toggles-row">
                <button
                  type="button"
                  className={`kw-arena-toggle-pill ${arenaConfig.duels ? 'on' : ''}`}
                  onClick={() => setArenaConfig((prev) => ({ ...prev, duels: !prev.duels }))}
                  aria-pressed={arenaConfig.duels}
                >
                  <span className="kw-arena-toggle-label">5-Min 1v1 Duels</span>
                  <span className="kw-arena-toggle-state">{arenaConfig.duels ? 'ON' : 'OFF'}</span>
                </button>

                <button
                  type="button"
                  className={`kw-arena-toggle-pill ${arenaConfig.rpg ? 'on' : ''}`}
                  onClick={() => setArenaConfig((prev) => ({ ...prev, rpg: !prev.rpg }))}
                  aria-pressed={arenaConfig.rpg}
                >
                  <span className="kw-arena-toggle-label">RPG Level-100 Cap (-rpg)</span>
                  <span className="kw-arena-toggle-state">{arenaConfig.rpg ? 'ON' : 'OFF'}</span>
                </button>

                <button
                  type="button"
                  className={`kw-arena-toggle-pill ${arenaConfig.noCd ? 'on' : ''}`}
                  onClick={() => setArenaConfig((prev) => ({ ...prev, noCd: !prev.noCd }))}
                  aria-pressed={arenaConfig.noCd}
                >
                  <span className="kw-arena-toggle-label">No Cooldowns (-nc)</span>
                  <span className="kw-arena-toggle-state">{arenaConfig.noCd ? 'ON' : 'OFF'}</span>
                </button>
              </div>

              {/* Highlight Feature Tags */}
              <div className="kw-arena-highlights">
                {KACHI_ARENA_HIGHLIGHTS.map((label) => (
                  <span key={label} className="kw-arena-highlight-chip">
                    <Sparkles size={10} /> {label}
                  </span>
                ))}
              </div>

              {/* Launch CTAs */}
              <div className="kw-arena-cta-bar">
                <button
                  type="button"
                  className="kw-btn kw-btn-arena-launch kw-btn-lg"
                  onClick={() => onLaunchArena(arenaConfig, true)}
                >
                  <Zap size={18} /> LAUNCH KACHI ARENA (CREATE ROOM)
                </button>
                <button
                  type="button"
                  className="kw-btn kw-btn-arena-secondary kw-btn-lg"
                  onClick={() => onLaunchArena(arenaConfig, false)}
                >
                  <DoorOpen size={17} /> OPEN ARENA LOBBY / JOIN CODE
                </button>
              </div>

              <div className="kw-arena-footnote">
                Auto-signing in as <strong style={{ color: '#fff' }}>{user.username}</strong> ·{' '}
                {arenaConfig.mode === 'score'
                  ? 'Score Battle (24-Min)'
                  : `Kill Race (${arenaConfig.killTarget} Kills)`}
                {arenaConfig.duels ? ' · 1v1 Duels' : ''}
                {arenaConfig.rpg ? ' · RPG Lv.100' : ''}
                {arenaConfig.noCd ? ' · No Cooldowns' : ''} · Pick: {arenaConfig.pick.toUpperCase()}
              </div>
            </div>
          ) : (
            /* Unreal Engine 5.9 Matchmaking Config (100% Intact) */
            <>
              {/* Team Size, Kill Limit, AI Bots Fill */}
              <div className="kw-config-row">
                <div className="kw-config-box">
                  <div className="kw-config-label">
                    <Users size={11} style={{ verticalAlign: '-1px', marginRight: 4 }} />
                    Team Size
                  </div>
                  <div className="kw-pill-group">
                    {TEAM_SIZES.map((sz) => (
                      <button
                        key={sz}
                        type="button"
                        disabled={searching}
                        className={`kw-choice-pill ${config.teamSize === sz ? 'active' : ''}`}
                        onClick={() => onConfigChange({ ...config, teamSize: sz })}
                      >
                        {sz}v{sz}
                      </button>
                    ))}
                  </div>
                </div>

                <div className="kw-config-box">
                  <div className="kw-config-label">
                    <Swords size={11} style={{ verticalAlign: '-1px', marginRight: 4 }} />
                    Kill Limit
                  </div>
                  <div className="kw-pill-group">
                    {KILL_LIMITS.map((lim) => (
                      <button
                        key={lim}
                        type="button"
                        disabled={searching}
                        className={`kw-choice-pill ${config.killLimit === lim ? 'active' : ''}`}
                        onClick={() => onConfigChange({ ...config, killLimit: lim })}
                      >
                        {lim}
                      </button>
                    ))}
                  </div>
                </div>

                <div className="kw-config-box">
                  <div className="kw-config-label">
                    <Bot size={11} style={{ verticalAlign: '-1px', marginRight: 4 }} />
                    AI Bots Fill
                  </div>
                  <div className="kw-pill-group">
                    <button
                      type="button"
                      disabled={searching}
                      className={`kw-choice-pill ${config.fillBots ? 'active' : ''}`}
                      onClick={() => onConfigChange({ ...config, fillBots: true })}
                    >
                      ON
                    </button>
                    <button
                      type="button"
                      disabled={searching}
                      className={`kw-choice-pill ${!config.fillBots ? 'active' : ''}`}
                      onClick={() => onConfigChange({ ...config, fillBots: false })}
                    >
                      OFF
                    </button>
                  </div>
                </div>
              </div>

              {/* Primary Action Bar */}
              <div style={{ display: 'flex', alignItems: 'center', gap: 12, flexWrap: 'wrap' }}>
                {!searching ? (
                  <button
                    type="button"
                    className="kw-btn kw-btn-primary kw-btn-lg"
                    style={{ flex: 1, minWidth: 210 }}
                    onClick={onFindMatch}
                  >
                    <Search size={18} /> FIND MATCH
                  </button>
                ) : (
                  <button
                    type="button"
                    className="kw-btn kw-btn-crimson kw-btn-lg"
                    style={{ flex: 1, minWidth: 210 }}
                    onClick={onCancelQueue}
                  >
                    <X size={18} /> CANCEL QUEUE ({formatTimer(queueSeconds)})
                  </button>
                )}

                <button
                  type="button"
                  className="kw-btn kw-btn-gold kw-btn-lg"
                  onClick={onLaunchPractice}
                >
                  <Play size={17} /> LAUNCH 3D PRACTICE / SOLO
                </button>

                <button
                  type="button"
                  className="kw-btn"
                  style={{ height: 46 }}
                  onClick={onOpenRawEngine}
                  title="Open the Unreal Engine 5.9 WebGPU engine lobby directly without auto-starting a match"
                >
                  <Compass size={16} /> Engine Menu
                </button>
              </div>
            </>
          )}
        </section>

        {/* Right: Live Kachi Arena Rooms + Custom Online Rooms */}
        <div className="kw-right-stack">
          {showArenaMode ? (
            <>
              {arenaRoomsSection}
              {ueRoomsSection}
            </>
          ) : (
            <>
              {ueRoomsSection}
              {arenaRoomsSection}
            </>
          )}
        </div>
      </div>

      {passwordPrompt && (
        <RoomPasswordDialog
          key={`${passwordPrompt.room.roomId}_${passwordPrompt.spectator ? 'watch' : 'join'}`}
          room={passwordPrompt.room}
          spectator={passwordPrompt.spectator}
          onSubmit={(password) => onJoinRoom(passwordPrompt.room, passwordPrompt.spectator, password)}
          onClose={closePasswordPrompt}
        />
      )}
    </div>
  );
};

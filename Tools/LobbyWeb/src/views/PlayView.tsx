import React from 'react';
import {
  Bot,
  Compass,
  Cpu,
  Eye,
  Play,
  Radio,
  RefreshCw,
  Search,
  Shield,
  Sparkles,
  Swords,
  Users,
  X,
} from 'lucide-react';
import { getHeroById, getRankDisplay } from '../data/heroes';
import type { CustomRoom, MapId, MatchConfig, ServerHealth, UserProfile } from '../types';

interface PlayViewProps {
  user: UserProfile;
  favoriteHeroId: string;
  config: MatchConfig;
  onConfigChange: (next: MatchConfig) => void;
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
  onJoinRoom: (room: CustomRoom, spectator: boolean) => void;
  onOpenChampions: () => void;
  health: ServerHealth | null;
}

function formatTimer(sec: number): string {
  const m = Math.floor(sec / 60);
  const s = sec % 60;
  return `${m}:${s < 10 ? '0' : ''}${s}`;
}

const MAPS: {
  id: MapId;
  name: string;
  subtitle: string;
  tag: string;
  pacing: string;
}[] = [
  {
    id: 'L_Arena',
    name: 'CLASSIC COLISEUM',
    subtitle: 'High-tempo cyber coliseum with central rune drops, secret shop, and rapid teamfights.',
    tag: 'FAST BRAWL',
    pacing: '8–14 MIN',
  },
  {
    id: 'L_Arena_3Lane',
    name: '3-LANE CYBER RIFT',
    subtitle: 'Full 3-lane strategic MOBA with defense towers, minion waves, jungle camps, and nexus core.',
    tag: 'COMPETITIVE',
    pacing: '15–25 MIN',
  },
];

const TEAM_SIZES = [1, 2, 3, 4, 5];
const KILL_LIMITS = [15, 30, 50, 100];

export const PlayView: React.FC<PlayViewProps> = ({
  user,
  favoriteHeroId,
  config,
  onConfigChange,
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
  const favHero = getHeroById(favoriteHeroId);
  const rank = getRankDisplay(user.mmr, user.rank);
  const totalGames = user.stats.wins + user.stats.losses;
  const winRate = totalGames > 0 ? Math.round((user.stats.wins / totalGames) * 100) : 0;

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
                SEARCHING FOR MATCH · {config.mapName === 'L_Arena_3Lane' ? '3-LANE CYBER RIFT' : 'CLASSIC COLISEUM'}
              </div>
              <div style={{ fontSize: 12.5, color: 'var(--text-secondary)', marginTop: 2 }}>
                {config.teamSize}v{config.teamSize} · First to {config.killLimit} Kills ·{' '}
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
        {/* Left: Matchmaking Mode Builder */}
        <section className="kw-panel kw-panel-glow" style={{ padding: 18 }}>
          <div className="kw-section-header">
            <h2 className="kw-section-title">
              <Swords size={17} color="var(--cyan)" /> Matchmaking Arena Setup
            </h2>
            <span className="kw-tag int">CHAMP SELECT ENABLED</span>
          </div>

          {/* Map Selector */}
          <div className="kw-map-cards">
            {MAPS.map((m) => {
              const selected = config.mapName === m.id;
              return (
                <button
                  key={m.id}
                  type="button"
                  disabled={searching}
                  onClick={() => onConfigChange({ ...config, mapName: m.id })}
                  className={`kw-map-card ${selected ? 'selected' : ''}`}
                >
                  <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'space-between', marginBottom: 6 }}>
                    <span className={`kw-tag ${selected ? 'int' : ''}`}>{m.tag}</span>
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
                    MAP: {m.id}
                  </div>
                </button>
              );
            })}
          </div>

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
        </section>

        {/* Right: Live Custom Online Rooms Browser */}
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
                padding: '26px 16px',
                textAlign: 'center',
                borderRadius: 8,
                border: '1px dashed var(--border-subtle)',
                background: 'rgba(6, 11, 22, 0.45)',
              }}
            >
              <Shield size={26} color="var(--text-muted)" style={{ marginBottom: 8 }} />
              <div style={{ fontSize: 13.5, fontWeight: 700, color: 'var(--text-primary)', marginBottom: 4 }}>
                No Active Dedicated Rooms Yet
              </div>
              <div style={{ fontSize: 12, color: 'var(--text-muted)', lineHeight: 1.5 }}>
                Click <strong style={{ color: 'var(--cyan)' }}>FIND MATCH</strong> to enter Champion Select and
                auto-allocate a server, or launch <strong style={{ color: 'var(--gold)' }}>3D Practice / Solo</strong>{' '}
                to jump straight into Unreal Engine 5.9!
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
                    <span className="kw-tag agi">
                      {room.players}/{room.maxPlayers}
                    </span>
                  </div>

                  <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'space-between', fontSize: 11.5, color: 'var(--text-secondary)' }}>
                    <span>
                      {room.mapName === 'L_Arena_3Lane' ? '3-Lane Cyber Rift' : 'Classic Coliseum'} ·{' '}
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
                      onClick={() => onJoinRoom(room, false)}
                    >
                      <Swords size={12} /> Join
                    </button>
                    <button
                      type="button"
                      className="kw-btn kw-btn-sm"
                      onClick={() => onJoinRoom(room, true)}
                    >
                      <Eye size={12} /> Watch
                    </button>
                  </div>
                </div>
              ))}
            </div>
          )}
        </section>
      </div>
    </div>
  );
};

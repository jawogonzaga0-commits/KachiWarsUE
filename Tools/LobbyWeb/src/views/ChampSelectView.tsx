import React, { useEffect, useMemo, useRef, useState } from 'react';
import { Check, Cpu, Lock, Shield, Sparkles, Swords, X } from 'lucide-react';
import { HEROES, getHeroById, normalizeHeroId } from '../data/heroes';
import { formatMapName } from '../data/maps';
import { startEnginePrewarm, type PrewarmStatus } from '../services/prewarm';
import type { ChampSelectSession, HeroAttr, UserProfile } from '../types';

interface ChampSelectViewProps {
  session: ChampSelectSession;
  user: UserProfile;
  initialHeroId: string;
  locking: boolean;
  lockedHeroId: string | null;
  onSelectHero: (heroId: string) => void;
  onLockHero: (heroId: string) => void;
  onLeaveChampSelect: () => void;
}

export const ChampSelectView: React.FC<ChampSelectViewProps> = ({
  session,
  user,
  initialHeroId,
  locking,
  lockedHeroId,
  onSelectHero,
  onLockHero,
  onLeaveChampSelect,
}) => {
  const [selectedHeroId, setSelectedHeroId] = useState<string>(() =>
    normalizeHeroId(initialHeroId)
  );
  const [roleFilter, setRoleFilter] = useState<'ALL' | HeroAttr>('ALL');
  const [secondsLeft, setSecondsLeft] = useState<number>(() =>
    Math.max(0, Math.ceil((session.deadlineMs - Date.now()) / 1000))
  );
  const [prewarm, setPrewarm] = useState<PrewarmStatus>({
    phase: 'idle',
    warmedFiles: 0,
    totalFiles: 0,
    warmedMB: 0,
    totalMB: 0,
    percent: 0,
    detail: 'Initializing UE 5.9 background prewarm...',
  });

  const autoLockFired = useRef(false);

  // Silently prewarm UE 5.9 WASM WebGPU cache while players pick heroes!
  useEffect(() => {
    const cancel = startEnginePrewarm((status) => setPrewarm(status));
    return cancel;
  }, [session.matchId]);

  // Countdown timer with automatic hero lock at 0s
  useEffect(() => {
    autoLockFired.current = false;
    const id = window.setInterval(() => {
      const rem = Math.max(0, Math.ceil((session.deadlineMs - Date.now()) / 1000));
      setSecondsLeft(rem);
      if (rem === 0 && !lockedHeroId && !locking && !autoLockFired.current) {
        autoLockFired.current = true;
        onLockHero(selectedHeroId);
      }
    }, 250);
    return () => window.clearInterval(id);
  }, [session.deadlineMs, lockedHeroId, locking, onLockHero, selectedHeroId]);

  const filteredHeroes = useMemo(
    () => (roleFilter === 'ALL' ? HEROES : HEROES.filter((h) => h.attr === roleFilter)),
    [roleFilter]
  );

  const activeHero = getHeroById(lockedHeroId ?? selectedHeroId);

  // Build full Red (team 0, west) and Blue (team 1, east) rosters filling AI bots cleanly if backend only listed humans.
  // Team numbers match UE (KWTeam::Red = 0, Blue = 1).
  const { redSlots, blueSlots } = useMemo(() => {
    const size = Math.max(1, Math.min(5, session.teamSize || 5));
    const existingRed = session.players.filter((p) => p.team === 0);
    const existingBlue = session.players.filter((p) => p.team === 1);

    const ensureMeInTeam = (list: typeof existingRed, team: 0 | 1) => {
      const copy = list.map((p) =>
        p.playerId === user.playerId
          ? {
              ...p,
              heroId: normalizeHeroId(lockedHeroId ?? selectedHeroId),
              locked: Boolean(lockedHeroId || p.locked),
            }
          : p
      );
      if (session.team === team && !copy.some((p) => p.playerId === user.playerId)) {
        copy.unshift({
          playerId: user.playerId,
          playerName: user.username,
          team,
          heroId: normalizeHeroId(lockedHeroId ?? selectedHeroId),
          locked: Boolean(lockedHeroId),
          rank: user.rank,
        });
      }
      const botNamesTeam0 = ['Kachi_Bot_Alpha', 'Aegis_Bot', 'Seraph_Bot', 'Nova_Bot', 'Volt_Bot'];
      const botNamesTeam1 = ['Kurogane_Bot', 'Chronos_Bot', 'Viper_Bot', 'Frost_Bot', 'Ignis_Bot'];
      const botHeroesTeam0 = ['kachi', 'aegis', 'seraphina', 'nova', 'volt'];
      const botHeroesTeam1 = ['ryuji', 'vex', 'kage', 'freya', 'ignis'];

      while (copy.length < size) {
        const idx = copy.length;
        copy.push({
          playerId: `bot_${team}_${idx}`,
          playerName: session.fillBots
            ? team === 0
              ? botNamesTeam0[idx % botNamesTeam0.length]
              : botNamesTeam1[idx % botNamesTeam1.length]
            : 'Open Slot',
          team,
          heroId: team === 0 ? botHeroesTeam0[idx % botHeroesTeam0.length] : botHeroesTeam1[idx % botHeroesTeam1.length],
          locked: session.fillBots,
          isBot: session.fillBots,
        });
      }
      return copy.slice(0, size);
    };

    return {
      redSlots: ensureMeInTeam(existingRed, 0),
      blueSlots: ensureMeInTeam(existingBlue, 1),
    };
  }, [session, user, selectedHeroId, lockedHeroId]);

  const handleTileClick = (heroId: string) => {
    if (lockedHeroId || locking) return;
    setSelectedHeroId(heroId);
    onSelectHero(heroId);
  };

  const mapTitle = formatMapName(session.mapName, true);

  return (
    <div className="kw-champ-select">
      {/* Champ Select Top Banner */}
      <div className="kw-cs-header">
        <div>
          <div style={{ display: 'flex', alignItems: 'center', gap: 8 }}>
            <span className="kw-tag int">CHAMPION SELECT</span>
            <span className="kw-tag">{mapTitle}</span>
            <span className="kw-tag">
              {session.teamSize}v{session.teamSize} · {session.killLimit} KILLS
            </span>
          </div>
          <div
            style={{
              marginTop: 4,
              fontFamily: 'var(--font-display)',
              fontSize: 20,
              fontWeight: 900,
              letterSpacing: '0.09em',
              textTransform: 'uppercase',
            }}
          >
            {lockedHeroId ? (
              <span style={{ color: 'var(--emerald)' }}>
                HERO LOCKED: {activeHero.name} — PREPARING ARENA HANDOFF...
              </span>
            ) : (
              <span>CHOOSE YOUR KACHI CHAMPION</span>
            )}
          </div>
        </div>

        <div className="kw-cs-timer-ring">
          <div className={`kw-cs-countdown ${secondsLeft <= 10 ? 'urgent' : ''}`}>
            {secondsLeft}
          </div>
          <div
            style={{
              fontFamily: 'var(--font-display)',
              fontSize: 10,
              letterSpacing: '0.18em',
              color: 'var(--text-muted)',
              marginTop: 2,
            }}
          >
            LOCK TIMER
          </div>
        </div>

        <button
          type="button"
          className="kw-btn kw-btn-crimson kw-btn-sm"
          onClick={onLeaveChampSelect}
          disabled={locking}
        >
          <X size={14} /> Dodge / Exit
        </button>
      </div>

      {/* Main 3-Column Draft Layout: Red Team (0) | Hero Grid + Preview | Blue Team (1) */}
      <div className="kw-cs-body">
        {/* Red Team Column (team 0) */}
        <div className="kw-cs-team-col">
          <div className="kw-cs-team-head red side-left">RED TEAM</div>
          {redSlots.map((slot) => {
            const h = getHeroById(slot.heroId);
            const isMe = slot.playerId === user.playerId;
            return (
              <div
                key={slot.playerId}
                className={`kw-cs-slot ${isMe ? 'is-me' : ''} ${slot.locked ? 'locked' : ''}`}
              >
                <img src={h.portrait} alt={h.name} className="kw-cs-slot-img" />
                <div style={{ flex: 1, minWidth: 0 }}>
                  <div style={{ fontSize: 12.5, fontWeight: 700, color: isMe ? 'var(--gold)' : '#fff', overflow: 'hidden', textOverflow: 'ellipsis', whiteSpace: 'nowrap' }}>
                    {slot.playerName} {isMe ? '(YOU)' : ''}
                  </div>
                  <div style={{ fontSize: 11, color: '#fb7185' }}>{h.name}</div>
                  <div style={{ fontSize: 10, color: slot.locked ? '#34d399' : 'var(--text-muted)', fontFamily: 'var(--font-mono)' }}>
                    {slot.locked ? 'LOCKED IN' : slot.isBot ? 'AI READY' : 'PICKING...'}
                  </div>
                </div>
                {slot.locked && <Check size={15} color="#34d399" />}
              </div>
            );
          })}
        </div>

        {/* Center Hero Picker + Selected Hero Preview */}
        <div className="kw-cs-center">
          {/* Role Filter Bar */}
          <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'space-between', gap: 10, flexWrap: 'wrap' }}>
            <div style={{ display: 'flex', gap: 6 }}>
              {(['ALL', 'STR', 'AGI', 'INT'] as const).map((role) => (
                <button
                  key={role}
                  type="button"
                  className={`kw-btn kw-btn-sm ${roleFilter === role ? 'kw-btn-primary' : ''}`}
                  onClick={() => setRoleFilter(role)}
                >
                  {role === 'ALL' ? `ALL (${HEROES.length})` : role}
                </button>
              ))}
            </div>

            <div style={{ fontSize: 11.5, color: 'var(--text-secondary)', fontFamily: 'var(--font-mono)' }}>
              CLASS ID: <strong style={{ color: 'var(--cyan)' }}>{activeHero.id}</strong>
            </div>
          </div>

          {/* Hero Grid */}
          <div className="kw-hero-grid">
            {filteredHeroes.map((hero) => {
              const isSelected = activeHero.id === hero.id;
              return (
                <button
                  key={hero.id}
                  type="button"
                  disabled={Boolean(lockedHeroId) || locking}
                  onClick={() => handleTileClick(hero.id)}
                  className={`kw-hero-tile ${isSelected ? 'selected' : ''}`}
                >
                  <img src={hero.portrait} alt={hero.name} />
                  <span className={`kw-tag kw-hero-tile-attr ${hero.attr.toLowerCase()}`}>
                    {hero.attr}
                  </span>
                  <div className="kw-hero-tile-overlay">
                    <div className="kw-hero-tile-name">{hero.shortName}</div>
                    <div style={{ fontSize: 10, color: 'var(--text-secondary)', overflow: 'hidden', textOverflow: 'ellipsis', whiteSpace: 'nowrap' }}>
                      {hero.title}
                    </div>
                  </div>
                </button>
              );
            })}
          </div>

          {/* Selected Hero Details + Lock In CTA */}
          <div className="kw-cs-preview">
            <div style={{ display: 'flex', alignItems: 'center', gap: 14, minWidth: 0 }}>
              <img
                src={activeHero.portrait}
                alt={activeHero.name}
                style={{
                  width: 68,
                  height: 68,
                  borderRadius: 10,
                  objectFit: 'cover',
                  border: `2px solid ${activeHero.color}`,
                  flexShrink: 0,
                }}
              />
              <div style={{ minWidth: 0, flex: 1 }}>
                <div style={{ display: 'flex', alignItems: 'center', gap: 8, flexWrap: 'wrap' }}>
                  <span style={{ fontFamily: 'var(--font-display)', fontSize: 18, fontWeight: 900, letterSpacing: '0.07em', textTransform: 'uppercase' }}>
                    {activeHero.name}
                  </span>
                  <span className={`kw-tag ${activeHero.attr.toLowerCase()}`}>{activeHero.attr}</span>
                  <span className="kw-tag">{activeHero.rangeType}</span>
                  <span style={{ fontSize: 12, color: 'var(--text-secondary)' }}>{activeHero.title}</span>
                </div>

                <div style={{ display: 'flex', gap: 12, marginTop: 6, fontFamily: 'var(--font-mono)', fontSize: 11.5, color: 'var(--text-secondary)', flexWrap: 'wrap' }}>
                  <span>HP <strong style={{ color: '#34d399' }}>{activeHero.stats.hp}</strong></span>
                  <span>ATK <strong style={{ color: '#fb7185' }}>{activeHero.stats.atk}</strong></span>
                  <span>ARM <strong style={{ color: '#fbbf24' }}>{activeHero.stats.armor}</strong></span>
                  <span>CRIT <strong style={{ color: '#c084fc' }}>{activeHero.stats.critPct}%</strong></span>
                </div>

                {/* Compact Q-W-E-D-R-F Skill Strip */}
                <div style={{ display: 'flex', gap: 6, marginTop: 8, flexWrap: 'wrap' }}>
                  {activeHero.skills.map((sk) => (
                    <span
                      key={sk.slot}
                      title={`${sk.slot} — ${sk.name}: ${sk.description}`}
                      style={{
                        display: 'inline-flex',
                        alignItems: 'center',
                        gap: 4,
                        padding: '2px 7px',
                        borderRadius: 4,
                        fontSize: 10.5,
                        background: 'rgba(6, 11, 22, 0.85)',
                        border: `1px solid ${sk.color}55`,
                        color: '#e2ecff',
                      }}
                    >
                      <strong style={{ color: sk.color, fontFamily: 'var(--font-mono)' }}>{sk.slot}</strong>
                      <span>{sk.name}</span>
                    </span>
                  ))}
                </div>
              </div>
            </div>

            <button
              type="button"
              className={`kw-btn kw-btn-lg ${lockedHeroId ? 'kw-btn-emerald' : 'kw-btn-gold'}`}
              disabled={Boolean(lockedHeroId) || locking}
              onClick={() => onLockHero(selectedHeroId)}
              style={{ minWidth: 196 }}
            >
              {lockedHeroId ? (
                <>
                  <Check size={18} /> LOCKED IN
                </>
              ) : locking ? (
                <>
                  <Sparkles size={18} /> LOCKING...
                </>
              ) : (
                <>
                  <Lock size={17} /> LOCK IN HERO
                </>
              )}
            </button>
          </div>

          {/* Background Service Worker Engine Prewarm Status Bar */}
          <div className="kw-prewarm-bar">
            <Cpu size={14} color={prewarm.phase === 'ready' ? 'var(--emerald)' : 'var(--cyan)'} />
            <span style={{ fontFamily: 'var(--font-display)', fontWeight: 800, letterSpacing: '0.1em', color: '#fff', whiteSpace: 'nowrap' }}>
              ENGINE PREWARM
            </span>
            <div className="kw-progress-track">
              <div className="kw-progress-fill" style={{ width: `${prewarm.percent}%` }} />
            </div>
            <span style={{ fontFamily: 'var(--font-mono)', fontSize: 11, color: 'var(--cyan)', whiteSpace: 'nowrap' }}>
              {prewarm.phase === 'ready'
                ? '100% READY'
                : prewarm.phase === 'unavailable'
                  ? 'STANDBY'
                  : `${prewarm.percent}% (${prewarm.warmedMB}/${prewarm.totalMB} MB)`}
            </span>
            <span style={{ color: 'var(--text-muted)', overflow: 'hidden', textOverflow: 'ellipsis', whiteSpace: 'nowrap', maxWidth: 230 }}>
              {prewarm.detail}
            </span>
          </div>
        </div>

        {/* Blue Team Column (team 1) */}
        <div className="kw-cs-team-col">
          <div className="kw-cs-team-head blue side-right">BLUE TEAM</div>
          {blueSlots.map((slot) => {
            const h = getHeroById(slot.heroId);
            const isMe = slot.playerId === user.playerId;
            return (
              <div
                key={slot.playerId}
                className={`kw-cs-slot ${isMe ? 'is-me' : ''} ${slot.locked ? 'locked' : ''}`}
                style={{ flexDirection: 'row-reverse', textAlign: 'right' }}
              >
                <img src={h.portrait} alt={h.name} className="kw-cs-slot-img" />
                <div style={{ flex: 1, minWidth: 0 }}>
                  <div style={{ fontSize: 12.5, fontWeight: 700, color: isMe ? 'var(--gold)' : '#fff', overflow: 'hidden', textOverflow: 'ellipsis', whiteSpace: 'nowrap' }}>
                    {isMe ? '(YOU) ' : ''}{slot.playerName}
                  </div>
                  <div style={{ fontSize: 11, color: 'var(--cyan)' }}>{h.name}</div>
                  <div style={{ fontSize: 10, color: slot.locked ? '#34d399' : 'var(--text-muted)', fontFamily: 'var(--font-mono)' }}>
                    {slot.locked ? 'LOCKED IN' : slot.isBot ? 'AI READY' : 'PICKING...'}
                  </div>
                </div>
                {slot.locked ? <Shield size={14} color="var(--cyan)" /> : <Swords size={14} color="var(--text-muted)" />}
              </div>
            );
          })}
        </div>
      </div>
    </div>
  );
};

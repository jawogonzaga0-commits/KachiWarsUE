import React from 'react';
import { Award, Coins, RotateCcw, Shield, Swords, Trophy } from 'lucide-react';
import { getHeroById } from '../data/heroes';
import { formatMapName } from '../data/maps';
import type { PostGameSummary, UserProfile } from '../types';

interface PostGameViewProps {
  summary: PostGameSummary;
  user: UserProfile;
  onPlayAgain: () => void;
  onReturnLobby: () => void;
}

function formatDuration(sec: number): string {
  const safe = Math.max(0, Math.round(sec));
  const m = Math.floor(safe / 60);
  const s = safe % 60;
  return `${m}m ${s < 10 ? '0' : ''}${s}s`;
}

export const PostGameView: React.FC<PostGameViewProps> = ({
  summary,
  user,
  onPlayAgain,
  onReturnLobby,
}) => {
  const myRow = summary.players.find(
    (p) =>
      p.isMe ||
      (p.playerId && p.playerId === user.playerId) ||
      p.name.toLowerCase() === user.username.toLowerCase()
  );

  const myTeam = summary.myTeam ?? myRow?.team ?? 0;
  const won = typeof summary.won === 'boolean' ? summary.won : summary.winningTeam === myTeam;
  const mmrDelta = summary.mmrDelta ?? (won ? 24 : -18);
  const coinsEarned = summary.coinsEarned ?? (won ? 250 : 120);

  // Team numbers match UE (KWTeam::Red = 0, Blue = 1).
  const redTeam = summary.players.filter((p) => p.team === 0);
  const blueTeam = summary.players.filter((p) => p.team === 1);

  const renderTeamTable = (title: string, rows: typeof redTeam, color: string) => (
    <div className="kw-panel" style={{ padding: 14, borderColor: `${color}44` }}>
      <div
        style={{
          fontFamily: 'var(--font-display)',
          fontSize: 13,
          fontWeight: 800,
          letterSpacing: '0.15em',
          color,
          marginBottom: 10,
          display: 'flex',
          alignItems: 'center',
          justifyContent: 'space-between',
        }}
      >
        <span>{title}</span>
        <span>{rows.reduce((acc, r) => acc + r.kills, 0)} KILLS</span>
      </div>

      {rows.length === 0 ? (
        <div style={{ fontSize: 12, color: 'var(--text-muted)', padding: '12px 0' }}>
          No player telemetry recorded.
        </div>
      ) : (
        <div style={{ display: 'flex', flexDirection: 'column', gap: 7 }}>
          {rows.map((p, idx) => {
            const hero = getHeroById(p.heroId);
            const isMe =
              p.isMe ||
              (p.playerId && p.playerId === user.playerId) ||
              p.name.toLowerCase() === user.username.toLowerCase();
            return (
              <div
                key={`${p.name}_${idx}`}
                style={{
                  display: 'grid',
                  gridTemplateColumns: '38px 1fr 84px 76px',
                  alignItems: 'center',
                  gap: 10,
                  padding: '7px 10px',
                  borderRadius: 7,
                  background: isMe ? 'rgba(245, 184, 61, 0.12)' : 'rgba(6, 11, 22, 0.65)',
                  border: isMe ? '1px solid rgba(245, 184, 61, 0.5)' : '1px solid var(--border-subtle)',
                }}
              >
                <img
                  src={hero.portrait}
                  alt={hero.name}
                  style={{ width: 34, height: 34, borderRadius: 6, objectFit: 'cover' }}
                />
                <div style={{ minWidth: 0 }}>
                  <div style={{ fontSize: 13, fontWeight: 700, color: isMe ? 'var(--gold)' : '#fff', overflow: 'hidden', textOverflow: 'ellipsis', whiteSpace: 'nowrap' }}>
                    {p.name} {isMe ? '(YOU)' : ''}
                  </div>
                  <div style={{ fontSize: 11, color: 'var(--text-secondary)' }}>{hero.name}</div>
                </div>
                <div style={{ fontFamily: 'var(--font-mono)', fontSize: 13, fontWeight: 800, textAlign: 'center' }}>
                  <span style={{ color: '#34d399' }}>{p.kills}</span> /{' '}
                  <span style={{ color: '#fb7185' }}>{p.deaths}</span> /{' '}
                  <span style={{ color: '#38bdf8' }}>{p.assists}</span>
                </div>
                <div style={{ fontFamily: 'var(--font-mono)', fontSize: 12, color: 'var(--gold)', textAlign: 'right' }}>
                  {p.gold.toLocaleString()}g
                </div>
              </div>
            );
          })}
        </div>
      )}
    </div>
  );

  return (
    <div style={{ maxWidth: 1040, margin: '0 auto' }}>
      {/* Victory / Defeat Header */}
      <div
        className="kw-panel"
        style={{
          padding: '24px 28px',
          marginBottom: 18,
          borderColor: won ? 'rgba(16, 185, 129, 0.55)' : 'rgba(255, 45, 70, 0.55)',
          background: won
            ? 'linear-gradient(125deg, rgba(16, 185, 129, 0.2), rgba(12, 22, 40, 0.96) 55%)'
            : 'linear-gradient(125deg, rgba(255, 45, 70, 0.2), rgba(12, 22, 40, 0.96) 55%)',
          display: 'flex',
          alignItems: 'center',
          justifyContent: 'space-between',
          gap: 18,
          flexWrap: 'wrap',
        }}
      >
        <div style={{ display: 'flex', alignItems: 'center', gap: 18 }}>
          <div
            style={{
              width: 64,
              height: 64,
              borderRadius: 14,
              display: 'flex',
              alignItems: 'center',
              justifyContent: 'center',
              background: won ? 'rgba(16, 185, 129, 0.18)' : 'rgba(255, 45, 70, 0.18)',
              border: `2px solid ${won ? 'var(--emerald)' : 'var(--crimson)'}`,
            }}
          >
            {won ? <Trophy size={32} color="var(--gold)" /> : <Shield size={32} color="var(--crimson)" />}
          </div>
          <div>
            <div
              style={{
                fontFamily: 'var(--font-display)',
                fontSize: 11,
                fontWeight: 800,
                letterSpacing: '0.24em',
                color: won ? '#34d399' : '#fb7185',
              }}
            >
              POST-GAME SCOREBOARD · {formatMapName(summary.mapName, true)}
            </div>
            <h1
              style={{
                margin: '2px 0 4px',
                fontFamily: 'var(--font-display)',
                fontSize: 36,
                fontWeight: 900,
                letterSpacing: '0.12em',
                color: won ? '#34d399' : '#fb7185',
                lineHeight: 1,
              }}
            >
              {won ? 'VICTORY' : 'DEFEAT'}
            </h1>
            <div style={{ fontSize: 12.5, color: 'var(--text-secondary)' }}>
              {summary.reason || (won ? 'Enemy arena forces overwhelmed.' : 'Enemy squad claimed the arena.')} ·
              Duration: <strong>{formatDuration(summary.durationSec)}</strong>
            </div>
          </div>
        </div>

        {/* Rewards Summary Pills */}
        <div style={{ display: 'flex', gap: 12, flexWrap: 'wrap' }}>
          <div
            style={{
              padding: '10px 16px',
              borderRadius: 9,
              background: 'rgba(6, 11, 22, 0.78)',
              border: '1px solid var(--border-subtle)',
              textAlign: 'center',
            }}
          >
            <div style={{ fontSize: 10, fontFamily: 'var(--font-display)', letterSpacing: '0.15em', color: 'var(--text-muted)' }}>
              MMR CHANGE
            </div>
            <div
              style={{
                marginTop: 2,
                fontFamily: 'var(--font-mono)',
                fontSize: 20,
                fontWeight: 900,
                color: mmrDelta >= 0 ? '#34d399' : '#fb7185',
                display: 'flex',
                alignItems: 'center',
                gap: 5,
              }}
            >
              <Award size={17} /> {mmrDelta >= 0 ? `+${mmrDelta}` : mmrDelta}
            </div>
          </div>

          <div
            style={{
              padding: '10px 16px',
              borderRadius: 9,
              background: 'rgba(6, 11, 22, 0.78)',
              border: '1px solid rgba(245, 184, 61, 0.35)',
              textAlign: 'center',
            }}
          >
            <div style={{ fontSize: 10, fontFamily: 'var(--font-display)', letterSpacing: '0.15em', color: 'var(--text-muted)' }}>
              KACHI COINS
            </div>
            <div
              style={{
                marginTop: 2,
                fontFamily: 'var(--font-mono)',
                fontSize: 20,
                fontWeight: 900,
                color: 'var(--gold)',
                display: 'flex',
                alignItems: 'center',
                gap: 5,
              }}
            >
              <Coins size={17} /> +{coinsEarned}
            </div>
          </div>
        </div>
      </div>

      {/* Red (team 0) vs Blue (team 1) */}
      <div style={{ display: 'grid', gridTemplateColumns: 'repeat(auto-fit, minmax(340px, 1fr))', gap: 16, marginBottom: 20 }}>
        {renderTeamTable('RED TEAM', redTeam, '#ff2d46')}
        {renderTeamTable('BLUE TEAM', blueTeam, '#00e5ff')}
      </div>

      {/* Footer Actions */}
      <div style={{ display: 'flex', justifyContent: 'center', gap: 14 }}>
        <button type="button" className="kw-btn kw-btn-primary kw-btn-lg" onClick={onPlayAgain}>
          <Swords size={18} /> PLAY AGAIN
        </button>
        <button type="button" className="kw-btn kw-btn-lg" onClick={onReturnLobby}>
          <RotateCcw size={17} /> Return to Lobby
        </button>
      </div>
    </div>
  );
};

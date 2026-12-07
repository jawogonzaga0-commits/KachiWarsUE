import React from 'react';
import { Award, Clock, Coins, History, RefreshCw, Swords, Trophy } from 'lucide-react';
import { getHeroById, getRankDisplay } from '../data/heroes';
import { formatMapName } from '../data/maps';
import type { MatchHistoryEntry, UserProfile } from '../types';

interface HistoryViewProps {
  user: UserProfile;
  history: MatchHistoryEntry[];
  loading: boolean;
  onRefresh: () => void;
  onInspectMatch: (entry: MatchHistoryEntry) => void;
}

function formatDuration(sec: number): string {
  const safe = Math.max(0, Math.round(sec));
  const m = Math.floor(safe / 60);
  const s = safe % 60;
  return `${m}:${s < 10 ? '0' : ''}${s}`;
}

function formatWhen(ts: number): string {
  const diffMin = Math.max(0, Math.floor((Date.now() - ts) / 60000));
  if (diffMin < 1) return 'Just now';
  if (diffMin < 60) return `${diffMin}m ago`;
  const diffHr = Math.floor(diffMin / 60);
  if (diffHr < 24) return `${diffHr}h ago`;
  return new Date(ts).toLocaleDateString();
}

export const HistoryView: React.FC<HistoryViewProps> = ({
  user,
  history,
  loading,
  onRefresh,
  onInspectMatch,
}) => {
  const rank = getRankDisplay(user.mmr, user.rank);
  const totalGames = user.stats.wins + user.stats.losses;
  const winRate = totalGames > 0 ? Math.round((user.stats.wins / totalGames) * 100) : 0;
  const kda =
    user.stats.deaths > 0
      ? ((user.stats.kills + user.stats.assists) / user.stats.deaths).toFixed(2)
      : (user.stats.kills + user.stats.assists).toFixed(2);

  return (
    <div>
      {/* Career & Ranked MMR Overview */}
      <div
        className="kw-panel kw-panel-glow"
        style={{
          padding: '18px 22px',
          marginBottom: 18,
          display: 'grid',
          gridTemplateColumns: '1.2fr 1fr auto',
          gap: 18,
          alignItems: 'center',
        }}
      >
        <div>
          <div style={{ display: 'flex', alignItems: 'center', gap: 9, marginBottom: 6 }}>
            <Award size={20} color={rank.tierColor} />
            <span style={{ fontFamily: 'var(--font-display)', fontSize: 22, fontWeight: 900, letterSpacing: '0.08em', color: rank.tierColor }}>
              {rank.label}
            </span>
            <span className="kw-tag">{user.mmr} MMR</span>
          </div>
          <div style={{ display: 'flex', alignItems: 'center', gap: 10 }}>
            <div className="kw-progress-track" style={{ height: 8 }}>
              <div
                style={{
                  width: `${rank.progressPct}%`,
                  height: '100%',
                  background: `linear-gradient(90deg, ${rank.tierColor}, var(--cyan))`,
                  borderRadius: 999,
                }}
              />
            </div>
            <span style={{ fontFamily: 'var(--font-mono)', fontSize: 11, color: 'var(--text-secondary)', whiteSpace: 'nowrap' }}>
              {rank.progressPct}% TO NEXT TIER
            </span>
          </div>
        </div>

        <div style={{ display: 'grid', gridTemplateColumns: 'repeat(3, 1fr)', gap: 10 }}>
          <div style={{ padding: '8px 10px', borderRadius: 7, background: 'rgba(6,11,22,0.7)', border: '1px solid var(--border-subtle)', textAlign: 'center' }}>
            <div style={{ fontSize: 10, color: 'var(--text-muted)', fontFamily: 'var(--font-display)', letterSpacing: '0.14em' }}>RECORD</div>
            <div style={{ fontFamily: 'var(--font-mono)', fontSize: 15, fontWeight: 800, marginTop: 2 }}>
              <span style={{ color: '#34d399' }}>{user.stats.wins}W</span> · <span style={{ color: '#fb7185' }}>{user.stats.losses}L</span>
            </div>
          </div>
          <div style={{ padding: '8px 10px', borderRadius: 7, background: 'rgba(6,11,22,0.7)', border: '1px solid var(--border-subtle)', textAlign: 'center' }}>
            <div style={{ fontSize: 10, color: 'var(--text-muted)', fontFamily: 'var(--font-display)', letterSpacing: '0.14em' }}>WIN RATE</div>
            <div style={{ fontFamily: 'var(--font-mono)', fontSize: 15, fontWeight: 800, color: 'var(--cyan)', marginTop: 2 }}>
              {winRate}%
            </div>
          </div>
          <div style={{ padding: '8px 10px', borderRadius: 7, background: 'rgba(6,11,22,0.7)', border: '1px solid var(--border-subtle)', textAlign: 'center' }}>
            <div style={{ fontSize: 10, color: 'var(--text-muted)', fontFamily: 'var(--font-display)', letterSpacing: '0.14em' }}>CAREER KDA</div>
            <div style={{ fontFamily: 'var(--font-mono)', fontSize: 15, fontWeight: 800, color: 'var(--gold)', marginTop: 2 }}>
              {kda}
            </div>
          </div>
        </div>

        <button type="button" className="kw-btn kw-btn-sm" onClick={onRefresh} disabled={loading}>
          <RefreshCw size={13} /> Refresh
        </button>
      </div>

      {/* Recent Matches List */}
      <div className="kw-section-header">
        <h2 className="kw-section-title">
          <History size={16} color="var(--cyan)" /> Recent Match History ({history.length})
        </h2>
      </div>

      {history.length === 0 ? (
        <div
          className="kw-panel"
          style={{
            padding: '44px 20px',
            textAlign: 'center',
          }}
        >
          <Trophy size={32} color="var(--text-muted)" style={{ marginBottom: 10 }} />
          <div style={{ fontFamily: 'var(--font-display)', fontSize: 17, fontWeight: 800, letterSpacing: '0.08em', marginBottom: 5 }}>
            NO COMPLETED MATCHES RECORDED YET
          </div>
          <div style={{ fontSize: 13, color: 'var(--text-secondary)', maxWidth: 460, margin: '0 auto' }}>
            Queue up in <strong>HOME / PLAY</strong> and complete a match to log your KDA, Gold, MMR gains, and Kachi Coin rewards here!
          </div>
        </div>
      ) : (
        <div style={{ display: 'flex', flexDirection: 'column', gap: 9 }}>
          {history.map((m) => {
            const hero = getHeroById(m.heroId);
            const ratio =
              m.deaths > 0
                ? ((m.kills + m.assists) / m.deaths).toFixed(2)
                : 'PERFECT';
            return (
              <div
                key={m.matchId}
                className={`kw-history-row ${m.won ? 'win' : 'loss'}`}
                onClick={() => onInspectMatch(m)}
                role="button"
                tabIndex={0}
                onKeyDown={(e) => {
                  if (e.key === 'Enter' || e.key === ' ') onInspectMatch(m);
                }}
              >
                <div>
                  <div
                    style={{
                      fontFamily: 'var(--font-display)',
                      fontSize: 13,
                      fontWeight: 900,
                      letterSpacing: '0.1em',
                      color: m.won ? '#34d399' : '#fb7185',
                    }}
                  >
                    {m.won ? 'VICTORY' : 'DEFEAT'}
                  </div>
                  <div style={{ fontSize: 10.5, color: 'var(--text-muted)', marginTop: 2 }}>
                    {formatWhen(m.timestamp)}
                  </div>
                </div>

                <div style={{ display: 'flex', alignItems: 'center', gap: 11, minWidth: 0 }}>
                  <img
                    src={hero.portrait}
                    alt={hero.name}
                    style={{ width: 42, height: 42, borderRadius: 8, objectFit: 'cover', border: `1px solid ${hero.color}` }}
                  />
                  <div style={{ minWidth: 0 }}>
                    <div style={{ fontSize: 14, fontWeight: 700, color: '#fff' }}>{hero.name}</div>
                    <div style={{ fontSize: 11.5, color: 'var(--text-secondary)' }}>
                      {formatMapName(m.mapName, false)} ·{' '}
                      <Clock size={10} style={{ verticalAlign: '-1px' }} /> {formatDuration(m.durationSec)}
                    </div>
                  </div>
                </div>

                <div>
                  <div style={{ fontFamily: 'var(--font-mono)', fontSize: 14, fontWeight: 800 }}>
                    <span style={{ color: '#34d399' }}>{m.kills}</span> /{' '}
                    <span style={{ color: '#fb7185' }}>{m.deaths}</span> /{' '}
                    <span style={{ color: '#38bdf8' }}>{m.assists}</span>
                  </div>
                  <div style={{ fontSize: 10.5, color: 'var(--text-muted)', fontFamily: 'var(--font-mono)' }}>
                    {ratio} KDA
                  </div>
                </div>

                <div style={{ fontFamily: 'var(--font-mono)', fontSize: 12.5, color: 'var(--gold)' }}>
                  <Swords size={12} style={{ verticalAlign: '-2px', marginRight: 4 }} />
                  {m.gold.toLocaleString()}g
                </div>

                <div
                  style={{
                    fontFamily: 'var(--font-mono)',
                    fontSize: 13,
                    fontWeight: 800,
                    color: m.mmrDelta >= 0 ? '#34d399' : '#fb7185',
                    textAlign: 'right',
                  }}
                >
                  {m.mmrDelta >= 0 ? `+${m.mmrDelta}` : m.mmrDelta} MMR
                </div>

                <div style={{ fontFamily: 'var(--font-mono)', fontSize: 12, color: 'var(--gold)', textAlign: 'right' }}>
                  <Coins size={12} style={{ verticalAlign: '-2px', marginRight: 3 }} />+{m.coinsEarned}
                </div>
              </div>
            );
          })}
        </div>
      )}
    </div>
  );
};

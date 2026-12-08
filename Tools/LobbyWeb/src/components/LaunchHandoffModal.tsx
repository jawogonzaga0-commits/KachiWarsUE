import React from 'react';
import { AlertTriangle, Cpu, Play, ShieldCheck, Swords } from 'lucide-react';
import { getHeroById } from '../data/heroes';
import { formatMapName } from '../data/maps';
import type { MatchHandoffPayload } from '../types';

interface LaunchHandoffModalProps {
  payload: MatchHandoffPayload;
  onLaunchNow: () => void;
}

export const LaunchHandoffModal: React.FC<LaunchHandoffModalProps> = ({
  payload,
  onLaunchNow,
}) => {
  const hero = getHeroById(payload.heroId);
  const mapLabel = formatMapName(payload.mapName, true);
  const isDedicated =
    payload.dedicatedAvailable !== false &&
    Boolean(payload.connectEndpoint) &&
    payload.connectEndpoint !== 'LOCAL_PRACTICE';
  const isPracticeFallback = payload.practiceFallback === true;
  // Team numbers match UE (KWTeam::Red = 0, Blue = 1).
  const teamLabel = payload.team === 1 ? 'BLUE' : 'RED';

  return (
    <div className="kw-modal-backdrop" role="dialog" aria-modal="true" aria-label="Launching Arena">
      <div className="kw-ready-modal" style={{ maxWidth: 500 }}>
        <img
          src={hero.portrait}
          alt={hero.name}
          style={{
            width: 108,
            height: 108,
            borderRadius: 16,
            objectFit: 'cover',
            border: `3px solid ${hero.color}`,
            boxShadow: `0 0 36px ${hero.accentGlow}`,
            marginBottom: 14,
          }}
        />
        <div
          style={{
            fontFamily: 'var(--font-display)',
            fontSize: 11,
            fontWeight: 800,
            letterSpacing: '0.24em',
            color: 'var(--cyan)',
            marginBottom: 4,
          }}
        >
          HANDING OFF TO UNREAL ENGINE 5.9 WEBGPU
        </div>
        <h2
          style={{
            margin: '0 0 8px',
            fontFamily: 'var(--font-display)',
            fontSize: 28,
            fontWeight: 900,
            letterSpacing: '0.1em',
            textTransform: 'uppercase',
            color: '#fff',
          }}
        >
          ENTERING {mapLabel}
        </h2>
        <div
          style={{
            display: 'flex',
            justifyContent: 'center',
            gap: 8,
            flexWrap: 'wrap',
            marginBottom: 16,
          }}
        >
          <span className="kw-tag int">
            <Swords size={11} /> {hero.name} ({hero.id})
          </span>
          <span className="kw-tag agi">
            <ShieldCheck size={11} /> {isDedicated ? 'DEDICATED SERVER' : 'SOLO / LOCAL ARENA'}
          </span>
          <span className="kw-tag">
            <Cpu size={11} /> TEAM {teamLabel}
          </span>
        </div>

        {isPracticeFallback && (
          <div
            role="alert"
            style={{
              display: 'flex',
              alignItems: 'flex-start',
              gap: 10,
              textAlign: 'left',
              margin: '0 0 16px',
              padding: '10px 12px',
              borderRadius: 10,
              border: '1px solid rgba(251, 191, 36, 0.55)',
              background: 'rgba(251, 191, 36, 0.12)',
              color: '#fde68a',
              fontSize: 12.5,
              lineHeight: 1.45,
            }}
          >
            <AlertTriangle size={18} style={{ flexShrink: 0, marginTop: 1 }} />
            <div>
              <strong style={{ display: 'block', letterSpacing: '0.06em', color: '#fbbf24' }}>
                LOCAL PRACTICE MATCH
              </strong>
              No online game server is available right now, so you are starting a local practice match
              against bots. Other players from this lobby will not be in your game.
            </div>
          </div>
        )}

        <p style={{ margin: '0 0 20px', fontSize: 12.5, color: 'var(--text-secondary)', lineHeight: 1.5 }}>
          Match session signed &amp; saved to <code style={{ color: 'var(--cyan)' }}>kw_active_match</code>.
          Launching full-tab WebGPU canvas for maximum 4GB WASM heap performance...
        </p>

        <button
          type="button"
          className="kw-btn kw-btn-primary kw-btn-lg"
          style={{ width: '100%' }}
          onClick={onLaunchNow}
        >
          <Play size={18} /> ENTER 3D ARENA NOW
        </button>
      </div>
    </div>
  );
};

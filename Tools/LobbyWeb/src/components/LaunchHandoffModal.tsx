import React from 'react';
import { Cpu, Play, ShieldCheck, Swords } from 'lucide-react';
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
            <Cpu size={11} /> TEAM {payload.team === 1 ? 'RED' : 'BLUE'}
          </span>
        </div>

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

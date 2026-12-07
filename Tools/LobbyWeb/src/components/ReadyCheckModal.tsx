import React, { useEffect, useState } from 'react';
import { Check, Swords, X } from 'lucide-react';

interface ReadyCheckModalProps {
  mapName: string;
  teamSize: number;
  killLimit: number;
  deadlineMs: number;
  onAccept: () => void;
  onDecline: () => void;
}

export const ReadyCheckModal: React.FC<ReadyCheckModalProps> = ({
  mapName,
  teamSize,
  killLimit,
  deadlineMs,
  onAccept,
  onDecline,
}) => {
  const [secondsLeft, setSecondsLeft] = useState(() =>
    Math.max(0, Math.ceil((deadlineMs - Date.now()) / 1000))
  );

  useEffect(() => {
    const id = window.setInterval(() => {
      const rem = Math.max(0, Math.ceil((deadlineMs - Date.now()) / 1000));
      setSecondsLeft(rem);
    }, 200);
    return () => window.clearInterval(id);
  }, [deadlineMs]);

  const mapLabel =
    mapName === 'L_Arena_3Lane' ? '3-LANE CYBER RIFT' : 'CLASSIC COLISEUM';

  return (
    <div className="kw-modal-backdrop" role="dialog" aria-modal="true" aria-label="Match Found">
      <div className="kw-ready-modal">
        <div className="kw-ready-ring">
          <Swords size={26} color="var(--cyan)" />
          <div
            style={{
              fontFamily: 'var(--font-mono)',
              fontSize: 28,
              fontWeight: 900,
              color: 'var(--gold)',
              lineHeight: 1.05,
              marginTop: 2,
            }}
          >
            {secondsLeft}s
          </div>
        </div>

        <div
          style={{
            fontFamily: 'var(--font-display)',
            fontSize: 12,
            fontWeight: 800,
            letterSpacing: '0.24em',
            color: 'var(--cyan)',
            marginBottom: 4,
          }}
        >
          READY CHECK
        </div>
        <h2
          style={{
            margin: '0 0 8px',
            fontFamily: 'var(--font-display)',
            fontSize: 30,
            fontWeight: 900,
            letterSpacing: '0.1em',
            color: '#fff',
          }}
        >
          MATCH FOUND
        </h2>
        <p style={{ margin: '0 0 22px', fontSize: 13.5, color: 'var(--text-secondary)' }}>
          {mapLabel} · {teamSize}v{teamSize} · First to {killLimit} Kills
        </p>

        <div style={{ display: 'flex', gap: 12 }}>
          <button
            type="button"
            className="kw-btn kw-btn-crimson"
            style={{ flex: 0.7, height: 46 }}
            onClick={onDecline}
          >
            <X size={16} /> Decline
          </button>
          <button
            type="button"
            className="kw-btn kw-btn-emerald"
            style={{ flex: 1.3, height: 46, fontSize: 15, letterSpacing: '0.15em' }}
            onClick={onAccept}
          >
            <Check size={18} /> ACCEPT MATCH
          </button>
        </div>
      </div>
    </div>
  );
};

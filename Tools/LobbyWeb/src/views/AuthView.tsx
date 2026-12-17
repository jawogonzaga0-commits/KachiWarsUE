import React, { useState } from 'react';
import { ShieldCheck, Sparkles, Swords, UserPlus, Zap } from 'lucide-react';
import { HEROES } from '../data/heroes';
import { loginAccount, loginGuest, registerAccount } from '../services/api';
import type { UserProfile } from '../types';

interface AuthViewProps {
  onAuthenticated: (token: string, user: UserProfile) => void;
  serverOnline: boolean;
  latencyMs: number;
}

export const AuthView: React.FC<AuthViewProps> = ({
  onAuthenticated,
  serverOnline,
  latencyMs,
}) => {
  const [mode, setMode] = useState<'login' | 'register'>('login');
  const [username, setUsername] = useState('');
  const [password, setPassword] = useState('');
  const [guestName, setGuestName] = useState('');
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState<string | null>(null);

  const handleAccountSubmit = async (e: React.FormEvent) => {
    e.preventDefault();
    setError(null);
    if (!username.trim() || username.trim().length < 2) {
      setError('Enter a Summoner Name (at least 2 characters).');
      return;
    }
    if (!password || password.length < 4) {
      setError('Password must be at least 4 characters.');
      return;
    }
    setBusy(true);
    try {
      const res =
        mode === 'login'
          ? await loginAccount(username, password)
          : await registerAccount(username, password);
      onAuthenticated(res.token, res.user);
    } catch (err) {
      setError(err instanceof Error ? err.message : 'Authentication failed.');
    } finally {
      setBusy(false);
    }
  };

  const handleGuest = async () => {
    setError(null);
    setBusy(true);
    try {
      const res = await loginGuest(guestName || username);
      onAuthenticated(res.token, res.user);
    } catch (err) {
      setError(err instanceof Error ? err.message : 'Guest login failed.');
    } finally {
      setBusy(false);
    }
  };

  return (
    <div className="kw-auth-page">
      <div className="kw-auth-layout">
        {/* Left Esports Arena Showcase */}
        <div className="kw-auth-showcase">
          <img
            src="./brand/pcw_center_arena.png"
            alt=""
            aria-hidden="true"
            style={{
              position: 'absolute',
              inset: 0,
              width: '100%',
              height: '100%',
              objectFit: 'cover',
              opacity: 0.22,
              pointerEvents: 'none',
            }}
          />
          <div style={{ position: 'relative', zIndex: 2 }}>
            <div style={{ display: 'flex', alignItems: 'center', gap: 12, marginBottom: 22 }}>
              <img
                src="./brand/pcw_mark.png"
                alt="PC Worth"
                style={{
                  width: 46,
                  height: 46,
                  borderRadius: 10,
                  border: '1px solid rgba(0,229,255,0.45)',
                  background: 'rgba(6,11,22,0.85)',
                  padding: 4,
                }}
              />
              <div>
                <div
                  style={{
                    fontFamily: 'var(--font-display)',
                    fontSize: 11,
                    letterSpacing: '0.24em',
                    color: 'var(--cyan)',
                    fontWeight: 800,
                  }}
                >
                  PC WORTH ESPORTS ARENA
                </div>
                <div
                  style={{
                    fontFamily: 'var(--font-display)',
                    fontSize: 28,
                    fontWeight: 900,
                    letterSpacing: '0.1em',
                    color: '#fff',
                    lineHeight: 1.05,
                  }}
                >
                  KACHI WARS
                </div>
              </div>
            </div>

            <h1
              style={{
                margin: '0 0 12px',
                fontFamily: 'var(--font-display)',
                fontSize: 34,
                lineHeight: 1.08,
                letterSpacing: '0.04em',
                textTransform: 'uppercase',
                color: '#fff',
              }}
            >
              Cyber-Arena <span style={{ color: 'var(--cyan)' }}>5v5 MOBA</span>
              <br />
              Direct in WebGPU
            </h1>
            <p
              style={{
                margin: 0,
                fontSize: 14,
                lineHeight: 1.6,
                color: 'var(--text-secondary)',
                maxWidth: 440,
              }}
            >
              Draft from {HEROES.length} distinct Kachi Heroes, queue with real-time matchmaking and
              champion select, then drop directly into Unreal Engine 5.9 WebGPU combat.
            </p>
          </div>

          <div>
            <div style={{ display: 'flex', flexWrap: 'wrap', gap: 8, marginBottom: 16 }}>
              <span className="kw-tag int">
                <Swords size={12} /> 1v1 TO 5v5 ARENA
              </span>
              <span className="kw-tag agi">
                <Zap size={12} /> UE 5.9 WEBGPU ENGINE
              </span>
              <span className="kw-tag str">
                <ShieldCheck size={12} /> 2,500 STARTER COINS
              </span>
            </div>

            <div className="kw-auth-hero-strip">
              {HEROES.slice(0, 8).map((h) => (
                <img
                  key={h.id}
                  src={h.portrait}
                  alt={h.name}
                  title={`${h.name} · ${h.title}`}
                  className="kw-auth-hero-thumb"
                />
              ))}
            </div>

            <div
              style={{
                marginTop: 18,
                display: 'flex',
                alignItems: 'center',
                justifyContent: 'space-between',
                fontSize: 11.5,
                color: 'var(--text-muted)',
                fontFamily: 'var(--font-mono)',
              }}
            >
              <span>CLIENT v2.0.0 · SIMSO LOBBY</span>
              <span style={{ color: serverOnline ? '#34d399' : '#fb7185' }}>
                {serverOnline ? `ONLINE · ${latencyMs}ms` : 'RECONNECTING...'}
              </span>
            </div>
          </div>
        </div>

        {/* Right Sign-In / Register / Guest Panel */}
        <div className="kw-auth-form-pane">
          <div>
            <div
              style={{
                fontFamily: 'var(--font-display)',
                fontSize: 11,
                fontWeight: 800,
                letterSpacing: '0.2em',
                color: 'var(--gold)',
                marginBottom: 4,
              }}
            >
              SUMMONER ACCESS
            </div>
            <h2
              style={{
                margin: 0,
                fontFamily: 'var(--font-display)',
                fontSize: 22,
                letterSpacing: '0.06em',
                textTransform: 'uppercase',
              }}
            >
              {mode === 'login' ? 'Sign In to Lobby' : 'Create Summoner Account'}
            </h2>
          </div>

          <div className="kw-auth-mode-tabs">
            <button
              type="button"
              className={`kw-auth-mode-btn ${mode === 'login' ? 'active' : ''}`}
              onClick={() => {
                setMode('login');
                setError(null);
              }}
            >
              Sign In
            </button>
            <button
              type="button"
              className={`kw-auth-mode-btn ${mode === 'register' ? 'active' : ''}`}
              onClick={() => {
                setMode('register');
                setError(null);
              }}
            >
              Create Account
            </button>
          </div>

          {error && <div className="kw-error-banner">{error}</div>}

          <form onSubmit={handleAccountSubmit} style={{ display: 'flex', flexDirection: 'column', gap: 13 }}>
            <div className="kw-field">
              <label htmlFor="kw-username">Summoner Name</label>
              <input
                id="kw-username"
                className="kw-input"
                type="text"
                autoComplete="username"
                placeholder="e.g. KachiMaster"
                maxLength={24}
                value={username}
                onChange={(e) => setUsername(e.target.value)}
                disabled={busy}
              />
            </div>

            <div className="kw-field">
              <label htmlFor="kw-password">Password</label>
              <input
                id="kw-password"
                className="kw-input"
                type="password"
                autoComplete={mode === 'login' ? 'current-password' : 'new-password'}
                placeholder="Enter password (min 4 chars)"
                value={password}
                onChange={(e) => setPassword(e.target.value)}
                disabled={busy}
              />
            </div>

            <button
              type="submit"
              className="kw-btn kw-btn-primary kw-btn-lg"
              disabled={busy}
              style={{ width: '100%', marginTop: 4 }}
            >
              {mode === 'login' ? (
                <>
                  <Zap size={16} /> {busy ? 'Entering Lobby...' : 'Enter Kachi Lobby'}
                </>
              ) : (
                <>
                  <UserPlus size={16} /> {busy ? 'Creating Account...' : 'Create Account & Play'}
                </>
              )}
            </button>
          </form>

          <div
            style={{
              display: 'flex',
              alignItems: 'center',
              gap: 10,
              color: 'var(--text-muted)',
              fontSize: 11,
              fontFamily: 'var(--font-display)',
              letterSpacing: '0.16em',
            }}
          >
            <div style={{ flex: 1, height: 1, background: 'var(--border-subtle)' }} />
            <span>INSTANT ACCESS</span>
            <div style={{ flex: 1, height: 1, background: 'var(--border-subtle)' }} />
          </div>

          <div style={{ display: 'flex', flexDirection: 'column', gap: 9 }}>
            <input
              className="kw-input"
              type="text"
              placeholder="Optional Guest Callsign (auto-generated if blank)"
              maxLength={20}
              value={guestName}
              onChange={(e) => setGuestName(e.target.value)}
              disabled={busy}
            />
            <button
              type="button"
              className="kw-btn kw-btn-gold"
              disabled={busy}
              onClick={handleGuest}
              style={{ width: '100%', height: 42 }}
            >
              <Sparkles size={16} /> Quick Play as Guest
            </button>
          </div>
        </div>
      </div>
    </div>
  );
};

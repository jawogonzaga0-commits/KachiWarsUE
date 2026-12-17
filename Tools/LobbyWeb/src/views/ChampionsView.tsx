import React, { useMemo, useState } from 'react';
import { Play, Search, Shield, Sparkles, Star, Swords, Zap } from 'lucide-react';
import { HEROES, getHeroById } from '../data/heroes';
import type { HeroAttr } from '../types';

interface ChampionsViewProps {
  favoriteHeroId: string;
  onSetFavoriteHero: (heroId: string) => void;
  onPracticeHero: (heroId: string) => void;
}

export const ChampionsView: React.FC<ChampionsViewProps> = ({
  favoriteHeroId,
  onSetFavoriteHero,
  onPracticeHero,
}) => {
  const [selectedId, setSelectedId] = useState<string>(favoriteHeroId);
  const [attrFilter, setAttrFilter] = useState<'ALL' | HeroAttr>('ALL');
  const [query, setQuery] = useState('');

  const filtered = useMemo(() => {
    const q = query.trim().toLowerCase();
    return HEROES.filter((h) => {
      if (attrFilter !== 'ALL' && h.attr !== attrFilter) return false;
      if (!q) return true;
      return (
        h.name.toLowerCase().includes(q) ||
        h.title.toLowerCase().includes(q) ||
        h.id.toLowerCase().includes(q) ||
        h.aliases.some((a) => a.toLowerCase().includes(q))
      );
    });
  }, [attrFilter, query]);

  const hero = getHeroById(selectedId);
  const isFavorite = favoriteHeroId === hero.id;

  return (
    <div className="kw-champs-layout">
      {/* Left: Filter + Hero Roster Grid */}
      <div className="kw-panel" style={{ padding: 14 }}>
        <div className="kw-section-header" style={{ marginBottom: 10 }}>
          <h2 className="kw-section-title">
            <Shield size={16} color="var(--cyan)" /> Champions ({filtered.length}/{HEROES.length})
          </h2>
        </div>

        <div style={{ position: 'relative', marginBottom: 10 }}>
          <Search
            size={14}
            color="var(--text-muted)"
            style={{ position: 'absolute', left: 10, top: 10, pointerEvents: 'none' }}
          />
          <input
            className="kw-input"
            style={{ paddingLeft: 30 }}
            placeholder="Search Kachi heroes..."
            value={query}
            onChange={(e) => setQuery(e.target.value)}
          />
        </div>

        <div style={{ display: 'flex', gap: 5, marginBottom: 12 }}>
          {(['ALL', 'STR', 'AGI', 'INT'] as const).map((a) => (
            <button
              key={a}
              type="button"
              className={`kw-choice-pill ${attrFilter === a ? 'active' : ''}`}
              onClick={() => setAttrFilter(a)}
            >
              {a}
            </button>
          ))}
        </div>

        <div className="kw-champs-roster">
          {filtered.map((h) => {
            const active = h.id === hero.id;
            return (
              <button
                key={h.id}
                type="button"
                className={`kw-hero-tile ${active ? 'selected' : ''}`}
                onClick={() => setSelectedId(h.id)}
              >
                <img src={h.portrait} alt={h.name} />
                <span className={`kw-tag kw-hero-tile-attr ${h.attr.toLowerCase()}`}>
                  {h.attr}
                </span>
                {favoriteHeroId === h.id && (
                  <span
                    style={{
                      position: 'absolute',
                      top: 6,
                      left: 6,
                      background: 'rgba(6,11,22,0.85)',
                      borderRadius: 4,
                      padding: '2px 5px',
                      border: '1px solid var(--gold)',
                      display: 'inline-flex',
                    }}
                    title="Favorite Hero"
                  >
                    <Star size={11} color="var(--gold)" fill="var(--gold)" />
                  </span>
                )}
                <div className="kw-hero-tile-overlay">
                  <div className="kw-hero-tile-name">{h.name}</div>
                  <div style={{ fontSize: 10, color: 'var(--text-secondary)' }}>{h.title}</div>
                </div>
              </button>
            );
          })}
        </div>
      </div>

      {/* Right: Deep Hero Dossier — Stats, Combat Profile & Full 6-Skill Kit */}
      <div className="kw-panel kw-panel-glow" style={{ padding: 20 }}>
        {/* Hero Header */}
        <div
          style={{
            display: 'flex',
            alignItems: 'center',
            justifyContent: 'space-between',
            gap: 18,
            paddingBottom: 16,
            borderBottom: '1px solid var(--border-subtle)',
            flexWrap: 'wrap',
          }}
        >
          <div style={{ display: 'flex', alignItems: 'center', gap: 16 }}>
            <img
              src={hero.portrait}
              alt={hero.name}
              style={{
                width: 96,
                height: 96,
                borderRadius: 12,
                objectFit: 'cover',
                border: `2px solid ${hero.color}`,
                boxShadow: `0 0 26px ${hero.accentGlow}`,
              }}
            />
            <div>
              <div style={{ display: 'flex', alignItems: 'center', gap: 7, marginBottom: 4, flexWrap: 'wrap' }}>
                <span className={`kw-tag ${hero.attr.toLowerCase()}`}>{hero.attr} PRIMARY</span>
                <span className="kw-tag">{hero.rangeType}</span>
                <span className="kw-tag">{hero.roleBadge}</span>
                <span className="kw-tag">CLASS ID: {hero.id}</span>
              </div>
              <h1
                style={{
                  margin: 0,
                  fontFamily: 'var(--font-display)',
                  fontSize: 30,
                  fontWeight: 900,
                  letterSpacing: '0.07em',
                  textTransform: 'uppercase',
                }}
              >
                {hero.name}
              </h1>
              <div style={{ fontSize: 13, color: 'var(--text-secondary)', marginTop: 3, maxWidth: 520 }}>
                {hero.tagline}
              </div>
            </div>
          </div>

          <div style={{ display: 'flex', gap: 9, flexWrap: 'wrap' }}>
            <button
              type="button"
              className={`kw-btn ${isFavorite ? 'kw-btn-gold' : ''}`}
              onClick={() => onSetFavoriteHero(hero.id)}
            >
              <Star size={15} fill={isFavorite ? 'currentColor' : 'none'} />
              {isFavorite ? 'Active Main' : 'Set Main Hero'}
            </button>
            <button
              type="button"
              className="kw-btn kw-btn-primary"
              onClick={() => onPracticeHero(hero.id)}
            >
              <Play size={15} /> Practice in 3D
            </button>
          </div>
        </div>

        {/* Base Stats & Combat Bars */}
        <div style={{ display: 'grid', gridTemplateColumns: '1.2fr 0.8fr', gap: 16, marginTop: 16, marginBottom: 18 }}>
          <div
            style={{
              display: 'grid',
              gridTemplateColumns: 'repeat(4, minmax(0, 1fr))',
              gap: 8,
            }}
          >
            {[
              { label: 'BASE HP', val: hero.stats.hp, color: '#34d399' },
              { label: 'BASE MP', val: hero.stats.mp, color: '#38bdf8' },
              { label: 'ATTACK', val: hero.stats.atk, color: '#fb7185' },
              { label: 'ARMOR', val: hero.stats.armor, color: '#fbbf24' },
              { label: 'MOVE SPD', val: `${hero.stats.moveSpeed} m/s`, color: '#e2ecff' },
              { label: 'RANGE', val: `${hero.stats.attackRange}m`, color: '#a78bfa' },
              { label: 'CRIT', val: `${hero.stats.critPct}%`, color: '#f472b6' },
              {
                label: 'STR/AGI/INT',
                val: `${hero.stats.str}/${hero.stats.agi}/${hero.stats.int}`,
                color: 'var(--cyan)',
              },
            ].map((st) => (
              <div
                key={st.label}
                style={{
                  padding: '9px 10px',
                  borderRadius: 7,
                  background: 'rgba(6, 11, 22, 0.72)',
                  border: '1px solid var(--border-subtle)',
                }}
              >
                <div style={{ fontSize: 9.5, fontFamily: 'var(--font-display)', letterSpacing: '0.13em', color: 'var(--text-muted)' }}>
                  {st.label}
                </div>
                <div style={{ fontFamily: 'var(--font-mono)', fontSize: 14, fontWeight: 800, color: st.color, marginTop: 2 }}>
                  {st.val}
                </div>
              </div>
            ))}
          </div>

          <div
            style={{
              padding: '10px 14px',
              borderRadius: 8,
              background: 'rgba(6, 11, 22, 0.72)',
              border: '1px solid var(--border-subtle)',
              display: 'flex',
              flexDirection: 'column',
              justifyContent: 'center',
              gap: 7,
            }}
          >
            {[
              { label: 'OFFENSE', val: hero.ratings.offense, color: '#ff2d46' },
              { label: 'DEFENSE', val: hero.ratings.defense, color: '#10b981' },
              { label: 'CONTROL', val: hero.ratings.control, color: '#8b5cf6' },
              { label: 'MOBILITY', val: hero.ratings.mobility, color: '#00e5ff' },
            ].map((bar) => (
              <div key={bar.label} style={{ display: 'flex', alignItems: 'center', gap: 10 }}>
                <span style={{ width: 66, fontSize: 10, fontFamily: 'var(--font-display)', letterSpacing: '0.12em', color: 'var(--text-secondary)' }}>
                  {bar.label}
                </span>
                <div className="kw-progress-track">
                  <div style={{ width: `${bar.val}%`, height: '100%', background: bar.color, borderRadius: 999 }} />
                </div>
                <span style={{ width: 26, textAlign: 'right', fontFamily: 'var(--font-mono)', fontSize: 11, color: '#fff' }}>
                  {bar.val}
                </span>
              </div>
            ))}
          </div>
        </div>

        {/* Full 6-Ability Loadout (Q / W / E / D / R / F) */}
        <div className="kw-section-header" style={{ marginBottom: 10 }}>
          <h3 className="kw-section-title">
            <Zap size={15} color="var(--gold)" /> Combat Ability Loadout (Q · W · E · D · R · F)
          </h3>
          <span className="kw-tag">
            <Sparkles size={10} /> SYNCED WITH UE 5.9 GAS
          </span>
        </div>

        <div style={{ display: 'grid', gridTemplateColumns: 'repeat(auto-fit, minmax(310px, 1fr))', gap: 10 }}>
          {hero.skills.map((sk) => (
            <div key={sk.id} className="kw-skill-card">
              <div className="kw-skill-key" style={{ color: sk.color }}>
                {sk.slot}
              </div>
              <div style={{ flex: 1, minWidth: 0 }}>
                <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'space-between', gap: 6, flexWrap: 'wrap' }}>
                  <strong style={{ fontSize: 13.5, color: '#fff' }}>{sk.name}</strong>
                  <span style={{ fontFamily: 'var(--font-mono)', fontSize: 10.5, color: sk.color }}>
                    {sk.damageType} · {sk.element}
                  </span>
                </div>
                <p style={{ margin: '5px 0 7px', fontSize: 12, lineHeight: 1.45, color: 'var(--text-secondary)' }}>
                  {sk.description}
                </p>
                <div style={{ display: 'flex', gap: 10, fontFamily: 'var(--font-mono)', fontSize: 10.5, color: 'var(--text-muted)', flexWrap: 'wrap' }}>
                  <span><Swords size={10} /> {sk.baseDamage} (+{sk.perRank}/rk)</span>
                  <span>MP {sk.mana}</span>
                  <span>CD {sk.cooldown}s</span>
                  <span>{sk.range > 0 ? `RNG ${sk.range}m` : `SELF ${sk.radius}m`}</span>
                </div>
              </div>
            </div>
          ))}
        </div>
      </div>
    </div>
  );
};

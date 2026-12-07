import React, { useMemo, useState } from 'react';
import { Check, Coins, ShoppingBag, Sparkles } from 'lucide-react';
import { getHeroById } from '../data/heroes';
import type { StoreItem, UserProfile } from '../types';

interface StoreViewProps {
  user: UserProfile;
  items: StoreItem[];
  fromServer: boolean;
  buyingId: string | null;
  onBuyItem: (item: StoreItem) => void;
}

const RARITY_COLOR: Record<StoreItem['rarity'], string> = {
  COMMON: '#94a3b8',
  RARE: '#38bdf8',
  EPIC: '#a855f7',
  LEGENDARY: '#f5b83d',
  MYTHIC: '#ff2d46',
};

export const StoreView: React.FC<StoreViewProps> = ({
  user,
  items,
  fromServer,
  buyingId,
  onBuyItem,
}) => {
  const [category, setCategory] = useState<'all' | StoreItem['category']>('all');

  const filtered = useMemo(() => {
    if (category === 'all') return items;
    return items.filter((item) => item.category === category);
  }, [items, category]);

  return (
    <div>
      <div
        className="kw-panel kw-panel-glow"
        style={{
          padding: '16px 20px',
          marginBottom: 18,
          display: 'flex',
          alignItems: 'center',
          justifyContent: 'space-between',
          gap: 14,
          flexWrap: 'wrap',
        }}
      >
        <div>
          <div style={{ display: 'flex', alignItems: 'center', gap: 8 }}>
            <h1 className="kw-section-title" style={{ fontSize: 20 }}>
              <ShoppingBag size={19} color="var(--gold)" /> Kachi Armory & Cosmetics Store
            </h1>
            <span className={`kw-tag ${fromServer ? 'agi' : ''}`}>
              {fromServer ? 'LIVE CATALOG' : 'LOCAL PREVIEW'}
            </span>
          </div>
          <p style={{ margin: '4px 0 0', fontSize: 12.5, color: 'var(--text-secondary)' }}>
            Unlock exclusive hero skins, banners, overcharge auras, and PC Worth esports emotes using Kachi Coins earned from matches.
          </p>
        </div>

        <div style={{ display: 'flex', alignItems: 'center', gap: 10 }}>
          <div
            style={{
              display: 'inline-flex',
              alignItems: 'center',
              gap: 8,
              padding: '8px 14px',
              borderRadius: 8,
              background: 'rgba(245, 184, 61, 0.12)',
              border: '1px solid rgba(245, 184, 61, 0.45)',
              color: 'var(--gold)',
              fontFamily: 'var(--font-mono)',
              fontSize: 15,
              fontWeight: 900,
            }}
          >
            <Coins size={17} /> {user.coins.toLocaleString()} COINS
          </div>
        </div>
      </div>

      {/* Category Filter */}
      <div style={{ display: 'flex', gap: 8, marginBottom: 16, flexWrap: 'wrap' }}>
        {(['all', 'skin', 'banner', 'aura', 'emote'] as const).map((cat) => (
          <button
            key={cat}
            type="button"
            className={`kw-btn kw-btn-sm ${category === cat ? 'kw-btn-primary' : ''}`}
            onClick={() => setCategory(cat)}
          >
            {cat === 'all' ? 'All Items' : `${cat}s`}
          </button>
        ))}
      </div>

      {/* Store Grid */}
      <div className="kw-store-grid">
        {filtered.map((item) => {
          const owned = user.ownedSkins.includes(item.id);
          const canAfford = user.coins >= item.price;
          const rarityColor = RARITY_COLOR[item.rarity] ?? '#00e5ff';
          const linkedHero = item.heroId ? getHeroById(item.heroId) : null;
          const isBuying = buyingId === item.id;

          return (
            <article key={item.id} className="kw-store-card">
              <div className="kw-store-art" style={{ borderBottom: `2px solid ${rarityColor}` }}>
                <img
                  src={item.previewPortrait || linkedHero?.portrait || './brand/pcw_mark.png'}
                  alt={item.name}
                  style={
                    item.previewPortrait?.includes('pcw_mark')
                      ? { objectFit: 'contain', padding: 24, background: 'radial-gradient(circle, rgba(0,229,255,0.22), #060b16)' }
                      : undefined
                  }
                />
                <div
                  style={{
                    position: 'absolute',
                    inset: 0,
                    background: 'linear-gradient(180deg, rgba(6,11,22,0.12) 0%, rgba(6,11,22,0.82) 100%)',
                  }}
                />
                <span
                  className="kw-tag"
                  style={{
                    position: 'absolute',
                    top: 10,
                    left: 10,
                    color: rarityColor,
                    borderColor: `${rarityColor}80`,
                    background: 'rgba(6, 11, 22, 0.85)',
                  }}
                >
                  <Sparkles size={10} /> {item.rarity}
                </span>
                <span
                  className="kw-tag"
                  style={{
                    position: 'absolute',
                    top: 10,
                    right: 10,
                    background: 'rgba(6, 11, 22, 0.85)',
                  }}
                >
                  {item.category}
                </span>
                {linkedHero && (
                  <div
                    style={{
                      position: 'absolute',
                      bottom: 9,
                      left: 12,
                      fontFamily: 'var(--font-display)',
                      fontSize: 11,
                      fontWeight: 800,
                      letterSpacing: '0.12em',
                      color: '#fff',
                      textTransform: 'uppercase',
                    }}
                  >
                    HERO: {linkedHero.name}
                  </div>
                )}
              </div>

              <div style={{ padding: 14, flex: 1, display: 'flex', flexDirection: 'column', justifyContent: 'space-between', gap: 12 }}>
                <div>
                  <h3
                    style={{
                      margin: '0 0 5px',
                      fontFamily: 'var(--font-display)',
                      fontSize: 16,
                      fontWeight: 800,
                      letterSpacing: '0.06em',
                      textTransform: 'uppercase',
                      color: '#fff',
                    }}
                  >
                    {item.name}
                  </h3>
                  <p style={{ margin: 0, fontSize: 12.5, lineHeight: 1.48, color: 'var(--text-secondary)' }}>
                    {item.description}
                  </p>
                </div>

                <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'space-between', gap: 10, paddingTop: 10, borderTop: '1px solid var(--border-subtle)' }}>
                  <div style={{ display: 'inline-flex', alignItems: 'center', gap: 5, fontFamily: 'var(--font-mono)', fontSize: 15, fontWeight: 900, color: owned ? '#34d399' : 'var(--gold)' }}>
                    {owned ? (
                      <>
                        <Check size={16} /> OWNED
                      </>
                    ) : (
                      <>
                        <Coins size={15} /> {item.price.toLocaleString()}
                      </>
                    )}
                  </div>

                  {owned ? (
                    <button type="button" className="kw-btn kw-btn-sm" disabled>
                      Unlocked
                    </button>
                  ) : (
                    <button
                      type="button"
                      className={`kw-btn kw-btn-sm ${canAfford ? 'kw-btn-gold' : ''}`}
                      disabled={!canAfford || isBuying}
                      onClick={() => onBuyItem(item)}
                    >
                      {isBuying ? 'Unlocking...' : canAfford ? 'Unlock' : 'Need Coins'}
                    </button>
                  )}
                </div>
              </div>
            </article>
          );
        })}
      </div>
    </div>
  );
};

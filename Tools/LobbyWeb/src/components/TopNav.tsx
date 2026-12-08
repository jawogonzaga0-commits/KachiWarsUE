import React from 'react';
import {
  Coins,
  Flame,
  Gem,
  History,
  LogOut,
  Play,
  Shield,
  ShoppingBag,
  Swords,
  Users,
} from 'lucide-react';
import { getHeroById, getRankDisplay } from '../data/heroes';
import type { MainTab, PlayEngineMode, UserProfile } from '../types';

interface TopNavProps {
  user: UserProfile;
  favoriteHeroId: string;
  activeTab: MainTab;
  playMode: PlayEngineMode;
  arenaActiveRooms: number;
  inChampSelect: boolean;
  searching: boolean;
  queueSeconds: number;
  connected: boolean;
  latencyMs: number;
  onlineCount: number;
  onSelectTab: (tab: MainTab) => void;
  onSelectArena: () => void;
  onPlayButtonClick: () => void;
  onSignOut: () => void;
  onToggleSidebar: () => void;
}

function formatQueueShort(sec: number): string {
  const m = Math.floor(sec / 60);
  const s = sec % 60;
  return `${m}:${s < 10 ? '0' : ''}${s}`;
}

export const TopNav: React.FC<TopNavProps> = ({
  user,
  favoriteHeroId,
  activeTab,
  playMode,
  arenaActiveRooms,
  inChampSelect,
  searching,
  queueSeconds,
  connected,
  latencyMs,
  onlineCount,
  onSelectTab,
  onSelectArena,
  onPlayButtonClick,
  onSignOut,
  onToggleSidebar,
}) => {
  const hero = getHeroById(favoriteHeroId);
  const rank = getRankDisplay(user.mmr, user.rank);
  const isArenaActive = activeTab === 'play' && !inChampSelect && playMode === 'arena' && !searching;
  const isHomeActive = activeTab === 'play' && !inChampSelect && (playMode === 'ue' || searching);

  return (
    <header className="kw-topbar">
      {/* Left: Brand + Iconic Glowing PLAY CTA + Navigation Tabs */}
      <div className="kw-topbar-left">
        <div
          className="kw-brand"
          onClick={onPlayButtonClick}
          role="button"
          tabIndex={0}
          onKeyDown={(e) => {
            if (e.key === 'Enter' || e.key === ' ') onPlayButtonClick();
          }}
        >
          <img src="./brand/pcw_mark.png" alt="PC Worth" className="kw-brand-mark" />
          <div className="kw-brand-text">
            <span className="kw-brand-sub">PC WORTH</span>
            <span className="kw-brand-title">KACHI WARS</span>
          </div>
        </div>

        <button
          type="button"
          className={`kw-play-cta ${inChampSelect ? 'is-champ' : searching ? 'is-searching' : ''}`}
          onClick={onPlayButtonClick}
        >
          <Play size={15} fill="currentColor" />
          {inChampSelect
            ? 'CHAMP SELECT'
            : searching
              ? `QUEUE ${formatQueueShort(queueSeconds)}`
              : 'PLAY'}
        </button>

        <nav className="kw-nav-tabs" aria-label="Primary Navigation">
          <button
            type="button"
            className={`kw-nav-tab ${isHomeActive ? 'active' : ''}`}
            onClick={() => onSelectTab('play')}
          >
            <Swords size={15} /> HOME / PLAY
          </button>
          <button
            type="button"
            className={`kw-nav-tab kw-nav-tab-arena ${isArenaActive ? 'active' : ''}`}
            onClick={onSelectArena}
            title="Jump to Kachi Arena · 16-Hero Instant 3D Browser Brawl"
          >
            <Flame size={15} />
            <span>KACHI ARENA</span>
            <span className="kw-nav-arena-badge">
              {arenaActiveRooms > 0 ? `${arenaActiveRooms} LIVE` : 'NEW'}
            </span>
          </button>
          <button
            type="button"
            className={`kw-nav-tab ${activeTab === 'champions' ? 'active' : ''}`}
            onClick={() => onSelectTab('champions')}
          >
            <Shield size={15} /> CHAMPIONS
          </button>
          <button
            type="button"
            className={`kw-nav-tab ${activeTab === 'store' ? 'active' : ''}`}
            onClick={() => onSelectTab('store')}
          >
            <ShoppingBag size={15} /> STORE
          </button>
          <button
            type="button"
            className={`kw-nav-tab ${activeTab === 'history' ? 'active' : ''}`}
            onClick={() => onSelectTab('history')}
          >
            <History size={15} /> MATCH HISTORY
          </button>
        </nav>
      </div>

      {/* Right: Currency, Connection Status, Summoner Profile, Sign Out */}
      <div className="kw-topbar-right">
        <div className="kw-currency-group" title="Kachi Coins & Gems">
          <span className="kw-currency-pill coins">
            <Coins size={14} /> {user.coins.toLocaleString()}
          </span>
          <span className="kw-currency-sep" />
          <span className="kw-currency-pill gems">
            <Gem size={14} /> {(user.gems ?? 150).toLocaleString()}
          </span>
        </div>

        <div
          className={`kw-conn-pill ${connected ? '' : 'offline'}`}
          title={connected ? `${onlineCount} online in lobby` : 'Reconnecting to lobby server'}
        >
          <span className="kw-conn-dot" />
          <span>{connected ? `ONLINE · ${latencyMs}ms` : 'OFFLINE'}</span>
        </div>

        <div className="kw-profile-chip">
          <div className="kw-profile-avatar-wrap">
            <img src={hero.portrait} alt={user.username} className="kw-profile-avatar" />
            <span className="kw-profile-lvl">{user.level}</span>
          </div>
          <div className="kw-profile-meta">
            <span className="kw-profile-name">{user.username}</span>
            <span className="kw-profile-rank" style={{ color: rank.tierColor }}>
              {rank.label} · {user.mmr} MMR
            </span>
          </div>
        </div>

        <button
          type="button"
          className="kw-icon-btn kw-sidebar-toggle"
          onClick={onToggleSidebar}
          title="Toggle Social & Chat Sidebar"
          aria-label="Toggle Social Sidebar"
        >
          <Users size={16} />
        </button>

        <button
          type="button"
          className="kw-icon-btn"
          onClick={onSignOut}
          title="Sign Out"
          aria-label="Sign Out"
        >
          <LogOut size={15} />
        </button>
      </div>
    </header>
  );
};

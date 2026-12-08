import type { ArenaConfig, MapId } from '../types';

export interface MapDef {
  id: MapId;
  name: string;
  titleCase: string;
  subtitle: string;
  tag: string;
  pacing: string;
  isNew?: boolean;
}

export const MAPS: MapDef[] = [
  {
    id: 'L_Arena',
    name: 'CLASSIC COLISEUM',
    titleCase: 'Classic Coliseum',
    subtitle: 'High-tempo cyber coliseum with central rune drops, secret shop, and rapid 5v5 teamfights.',
    tag: 'FAST BRAWL',
    pacing: '8–14 MIN',
  },
  {
    id: 'L_Arena_3Lane',
    name: '3-LANE CYBER RIFT',
    titleCase: '3-Lane Cyber Rift',
    subtitle: 'Full 3-lane strategic MOBA with defense towers, minion waves, jungle camps, and nexus core.',
    tag: 'COMPETITIVE',
    pacing: '15–25 MIN',
  },
  {
    id: 'L_Arena_Skybridge',
    name: 'SKYBRIDGE ARAM',
    titleCase: 'Skybridge ARAM',
    subtitle: 'Single-lane high-altitude cyber skybridge with 4 crystal spire towers, center relic, and nonstop siege.',
    tag: '1-LANE ARAM',
    pacing: '10–16 MIN',
  },
  {
    id: 'L_Arena_Tropical',
    name: 'TROPICAL UNITE ISLAND',
    titleCase: 'Tropical Unite Island',
    subtitle: 'Sunlit tropical island arena with wild Blu monsters, Aeos energy orbs, score goals, and 5v5 Unite brawls.',
    tag: 'NEW · UNITE ISLAND',
    pacing: '8–12 MIN',
    isNew: true,
  },
];

export interface ArenaPresetDef {
  id: 'brawl' | 'kills' | 'score' | 'rpg';
  name: string;
  badge: string;
  subtitle: string;
  config: ArenaConfig;
}

export const DEFAULT_ARENA_CONFIG: ArenaConfig = {
  mode: 'kills',
  killTarget: 30,
  duels: true,
  rpg: false,
  noCd: false,
  pick: 'normal',
};

export const KACHI_ARENA_PRESETS: ArenaPresetDef[] = [
  {
    id: 'brawl',
    name: 'KachiWar Brawl',
    badge: 'SIGNATURE',
    subtitle: 'Kills 30 + 5-Min 1v1 Duels ON — signature mode!',
    config: {
      mode: 'kills',
      killTarget: 30,
      duels: true,
      rpg: false,
      noCd: false,
      pick: 'normal',
    },
  },
  {
    id: 'kills',
    name: 'Kill Race',
    badge: 'CLASSIC FoC',
    subtitle: 'First to 30 Kills, Classic FoC',
    config: {
      mode: 'kills',
      killTarget: 30,
      duels: false,
      rpg: false,
      noCd: false,
      pick: 'normal',
    },
  },
  {
    id: 'score',
    name: 'Score Battle',
    badge: '24-MIN POINTS',
    subtitle: '24-Min Points · Bosses & Duels',
    config: {
      mode: 'score',
      killTarget: 30,
      duels: true,
      rpg: false,
      noCd: false,
      pick: 'normal',
    },
  },
  {
    id: 'rpg',
    name: 'RPG Overdrive',
    badge: 'LVL 100 CAP',
    subtitle: 'Level 100 Cap + Fast Action',
    config: {
      mode: 'kills',
      killTarget: 50,
      duels: true,
      rpg: true,
      noCd: false,
      pick: 'normal',
    },
  },
];

export const KACHI_ARENA_HIGHLIGHTS: string[] = [
  '16 Original Kachi Heroes',
  'Rank-4 Evolved Skills',
  'Awakening (D) & Secret Ult (F)',
  'Evolving Top Boss & Guardians',
  'AI Bots Supported',
  'Instant Load (No Wasm Wait)',
];

export function formatMapName(mapName?: string, uppercase = true): string {
  const raw = String(mapName || 'L_Arena');
  const low = raw.toLowerCase();
  if (low.includes('kachi_arena') || low.includes('kachi-arena')) {
    return uppercase ? 'KACHI ARENA' : 'Kachi Arena';
  }
  if (low.includes('tropical') || low.includes('unite')) {
    return uppercase ? 'TROPICAL UNITE ISLAND' : 'Tropical Unite Island';
  }
  if (low.includes('skybridge')) {
    return uppercase ? 'SKYBRIDGE ARAM' : 'Skybridge ARAM';
  }
  if (low.includes('3lane')) {
    return uppercase ? '3-LANE CYBER RIFT' : '3-Lane Cyber Rift';
  }
  return uppercase ? 'CLASSIC COLISEUM' : 'Classic Coliseum';
}

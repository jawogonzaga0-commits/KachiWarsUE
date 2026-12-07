import type { MapId } from '../types';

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
    tag: 'NEW · 1-LANE ARAM',
    pacing: '10–16 MIN',
    isNew: true,
  },
];

export function formatMapName(mapName?: string, uppercase = true): string {
  const raw = String(mapName || 'L_Arena');
  const low = raw.toLowerCase();
  if (low.includes('skybridge')) {
    return uppercase ? 'SKYBRIDGE ARAM' : 'Skybridge ARAM';
  }
  if (low.includes('3lane')) {
    return uppercase ? '3-LANE CYBER RIFT' : '3-Lane Cyber Rift';
  }
  return uppercase ? 'CLASSIC COLISEUM' : 'Classic Coliseum';
}

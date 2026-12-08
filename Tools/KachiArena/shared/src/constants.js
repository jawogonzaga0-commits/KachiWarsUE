// Core game constants shared by server and client.
export const TICK_RATE = 20;              // server ticks per second
export const TICK_MS = 1000 / TICK_RATE;
export const PORT = 7350;
export const MAX_PLAYERS = 10;
export const TEAM_SIZE = 5;
export const TEAMS = ['A', 'B'];
export const MAP_SIZE = 120;              // square arena, x/z in [0, MAP_SIZE]
export const BASES = {                    // opposite corners
  A: { x: 10, z: 10 },
  B: { x: MAP_SIZE - 10, z: MAP_SIZE - 10 },
};
export const BASE_RADIUS = 8;             // fountain heal zone
export const BASE_REGEN_PCT = 0.1;        // % of max hp/mp per second in base
export const KILL_TARGET = 30;
export const MATCH_TIME_LIMIT_S = 20 * 60;
export const RESPAWN_BASE_S = 4;          // respawn = base + per level
export const RESPAWN_PER_LEVEL_S = 1;
export const UNIT_RADIUS = 0.8;
export const MAX_LEVEL = 18; // R ranks at 6/12/18; super ultimate (F) at 18
export const ROOM_CODE_LENGTH = 4;

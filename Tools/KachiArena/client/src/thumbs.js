// Small hero images everywhere (lobby strip, team lists, resume, HUD, scoreboard, kill feed): dedicated Astra bust thumbs.
import { assetUrl } from './asset-url.js';
export const heroThumb = (heroId) => assetUrl(`brand/thumbs/${String(heroId || '').replace(/^kachi-/, '')}.webp`);

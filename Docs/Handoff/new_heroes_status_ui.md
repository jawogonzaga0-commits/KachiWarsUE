# New heroes - UI art status (worker: icons and portraits)

## Skill icons: DONE, 90 / 90 in Unreal
- `/Game/KachiWars/UI/SkillIcons/HeroSkills/T_Skill_<id>_<q|w|e|d|r|f>`, 256 px, same texture settings as the first 12 heroes. Source: `SourceArt/SkillIcons/HeroSkills`.
- Made locally: Blender renders of each hero's own weapon and body (own hand-set poses, no clip used) plus effects painted by code. No paid service, no web image.
- Rebuild one icon (about 2 s): edit its function in `Tools/Scripts/ui_icons/new_heroes/icons_{str,agi,int}.py`, then
  1. `blender -b --python bl_weapons.py -- <sprites>` and `blender -b --python bl_bodies.py -- <sprites>` (only if the sprite folder is gone)
  2. `python build_icons.py <sprites> <out> jade_q` and copy the PNG to `SourceArt/SkillIcons/HeroSkills`
  3. `Tools\kw_run.ps1 py Tools\Scripts\ui_icons\import_hero_skill_icons.py -ScriptArgs "jade"`

## Portraits
- 15 / 15: `/Game/KachiWars/UI/Portraits/T_Portrait_<id>`, shot in Unreal from the real `SKM_Kachi_<id>` bodies re-imported 2026-12-18 00:00-00:04 (shot 00:38). Source: `Tools/Assets/Portraits/portrait_<id>.png`, 512 px. Same face size and eye height as the first 12.
- All booths now hold `MM_Idle` (arms down): the fighting idles put weapons in front of faces. Booth spacing is 720 cm, because the stage is black beyond +-100 m.
- glacia, tigra, ember, shogun, raven, vanguard were cleaned up, re-imported and shot again 2026-12-18 01:21 (zoom: `portraits_six_after_cleanup.png`; `portraits_neck_and_headgear_zoom.png` is the state before).
- If the models worker re-imports a body, take the portrait again with the steps below (about 3 minutes plus lock waiting).

- Steps: `build_portrait_studio.py` (all 27, or `-ScriptArgs "ids"`), `kw_run.ps1 shot ... -KWPortraitDir`, `normalize_class_portraits.py <dir> <ids>`, `import_class_portraits.py -ScriptArgs "ids"`.
- The 15 new heroes share a different face from the first 12 (no white eye highlights), so `normalize_class_portraits.py` finds it by matching `Tools/Scripts/ui/new_face_ref.png`. If the face texture or head shape changes, replace that crop.
- The existing 12 images were not touched. Always pass the new ids, otherwise the scripts process all 27.

## Contact sheets (`Saved/Screenshots/NewHeroesUI`)
`icons_str_256.png`, `icons_agi_256.png`, `icons_int_256.png` (full size + 48 px), `icons_48px_new_and_old_x2.png` (48 px, shown at 2x, beside the first 12 heroes), `portraits_all_27.png`.

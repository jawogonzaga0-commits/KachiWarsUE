"""Dresses L_Arena_3Lane with the Godot arena (g03_arena_assets.py), in place: only the old visible pieces and lights go.
Markers, blockers, PlayerStart and the nav bounds stay as they are, so gameplay and navigation do not move. Running it again rebuilds the dressing.
Run: kw_run.ps1 py <this file> -AllowRender      Undo: git checkout -- Content/KachiWars/Maps/L_Arena_3Lane.umap
"""
import json, os, re
import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
P = json.load(open(os.path.join(PROJ, 'Saved', 'GodotPort', 'arena_ue', 'placements.json')))
MAP, ROOT = '/Game/KachiWars/Maps/L_Arena_3Lane', '/Game/KachiWars/Arena3LaneG'
les, eas = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem), unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
V = lambda x, y, z=0.0: unreal.Vector(float(x), float(y), float(z))
log = lambda *a: print('KWG', *a)
OLD = re.compile(r'^(Backdrop_|Terrain_|River_|Ramp_|Bridge_|ISM_|Perimeter|BaseCornerFort_|BaseDeck_|BaseRamp_|BaseCoreSpire_|Plateau_|RockWallCurve_|BossPit_|CampAlcove_|SecretShop_|RunePedestal_|StealthBrush_|'
                 r'Key_DioramaStudio|SkyLight_|HeightFog_|PostProcess_|KWG_)')
KEEP = re.compile(r'^(Block|NavMesh|PlayerStart)')

assert les.load_level(MAP)
gone, kept, odd = 0, 0, []
for a in eas.get_all_level_actors():
    n = a.get_actor_label()
    if isinstance(a, (unreal.TargetPoint, unreal.PlayerStart, unreal.NavMeshBoundsVolume)) or KEEP.match(n): kept += 1
    elif OLD.match(n): eas.destroy_actor(a); gone += 1
    else: odd.append(n + ':' + a.get_class().get_name())
log('removed', gone, 'kept', kept, 'left alone', odd[:40])


def mi(n): m = unreal.load_asset(ROOT + '/Materials/' + n); assert m, n; return m
def mesh(n): m = unreal.load_asset(ROOT + '/Meshes/' + n); assert m, n; return m
def setp(o, k, v):
    try: o.set_editor_property(k, v)
    except Exception as e: log('no property', k, str(e)[:80])


def setup(c, m, mats, collide, shadow, cull=0):
    c.set_static_mesh(m); setp(c, 'mobility', unreal.ComponentMobility.STATIC)
    for i, s in enumerate(str(x.material_slot_name) for x in m.static_materials):
        x = mats.get(s) if isinstance(mats, dict) else mats
        if x: c.set_material(i, mi(x))
        else: log('no material for', m.get_name(), s)
    c.set_collision_profile_name('BlockAll' if collide else 'NoCollision'); setp(c, 'can_ever_affect_navigation', collide); setp(c, 'cast_shadow', shadow)
    if cull: setp(c, 'ld_max_draw_distance', float(cull))


def put(n, mats, at=(0, 0, 0), yaw=0.0, collide=False, shadow=True, label=None, tags=(), decals=True):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(*at), unreal.Rotator(yaw=yaw)); c = a.static_mesh_component; setup(c, mesh(n), mats, collide, shadow); setp(c, 'receives_decals', decals)
    a.set_actor_label('KWG_' + (label or n[7:])); a.set_folder_path('Arena')
    if tags: a.set_editor_property('tags', [unreal.Name(t) for t in tags])
    return a


def transform(row):
    """Godot's basis columns and origin (x, y up, z) in metres -> Unreal's (x, z, y) in cm"""
    s = lambda v: unreal.Vector(v[0], v[2], v[1]); x, up, z, o = (s(v) for v in row[:4])
    return unreal.Transform(V(o.x * 100, o.y * 100, o.z * 100), unreal.MathLibrary.make_rotation_from_axes(x.normal(), z.normal(), up.normal()), V(x.length(), z.length(), up.length()))


def many(n, rows, mats, shadow=True, collide=False, colour=False, cull=0):
    a = eas.spawn_actor_from_class(unreal.Actor, V(0, 0)); p = unreal.AddNewSubobjectParams(); p.set_editor_property('parent_handle', sub.k2_gather_subobject_data_for_instance(a)[0]); p.set_editor_property('new_class', unreal.InstancedStaticMeshComponent)
    sub.add_new_subobject(p); c = a.get_component_by_class(unreal.InstancedStaticMeshComponent); setup(c, mesh(n), mats, collide, shadow, cull)
    if colour: c.set_num_custom_data_floats(3)
    for i, r in enumerate(rows):
        c.add_instance(transform(r), False)
        if colour and len(r) > 4:
            for k in range(3): c.set_custom_data_value(i, k, r[4][k], False)
    a.set_actor_label('KWG_ISM_' + n[7:]); a.set_folder_path('Arena'); log(n, len(rows)); return a


# ---- ground, river, bases
terrain = [p.split('/')[-1].split('.')[0] for p in sorted(unreal.EditorAssetLibrary.list_assets(ROOT + '/Meshes')) if 'SM_KWG_Terrain_' in p]
for n in terrain: put(n, 'M_KWG_Ground', collide=True)
put('SM_KWG_Void', 'M_KWG_Void', shadow=False)
put('SM_KWG_River', 'M_KWG_Water', shadow=False, decals=False, tags=['KW.Water'])
for t, k in (('Red', 'Red'), ('Blue', 'Blue')):
    put('SM_KWG_BaseFloor_' + t, 'MI_KWG_BaseFloor_' + k, shadow=False); put('SM_KWG_BaseProps_' + t, 'M_KWG_BaseProps')

# ---- plants and stones
LOOK = {'Oak': ('Oak', 'Oak'), 'Birch': ('Birch', 'Birch'), 'PineA': ('Pine', 'Pine'), 'PineB': ('Pine', 'Pine'), 'DeadA': (None, 'Oak'), 'DeadB': (None, 'Oak'), 'DeadC': (None, 'Oak'), 'BaseTreesRed': ('Blossom', 'Oak'), 'BaseTreesBlue': ('Blossom', 'Oak')}
for k, rows in P.items():
    if k.startswith('SM_KWG_Tree_'): l, t = LOOK[k[12:]]; many(k, rows, {'Leaves': 'MI_KWG_Leaves_' + (l or 'Oak'), 'Trunk': 'MI_KWG_Trunk_' + t})
many('SM_KWG_Boulder', P['SM_KWG_Boulder'], 'M_KWG_Prop', colour=True); many('SM_KWG_LilyPad', P['SM_KWG_LilyPad'], 'M_KWG_Prop', shadow=False, colour=True)
for g in P['grass']: put(g['mesh'], 'M_KWG_Grass', (g['x'], g['y'], g['z']), g['yaw'], tags=['KW.Foliage'], label='Grass_' + g['mesh'][-2:])

# ---- light in the air
put('SM_KWG_Shafts_Sun', 'M_KWG_Shaft', shadow=False, decals=False)
for t in ('Red', 'Blue'): put('SM_KWG_Shafts_' + t, 'MI_KWG_Shaft_' + t, shadow=False, decals=False)
for t in ('Pollen', 'Leaves', 'Petals', 'Embers'): put('SM_KWG_Air_' + t, 'MI_KWG_Air_' + t, shadow=False, decals=False)

# ---- sun, sky, fog, grade (high/high_look.gd: sun 1.3 (1, .90, .76), sky 1.25; Godot's 1.0 is pi lux)
sun = eas.spawn_actor_from_class(unreal.DirectionalLight, V(0, 0, 3000), unreal.Rotator(pitch=-45.5, yaw=45.0)); c = sun.get_component_by_class(unreal.DirectionalLightComponent)
for k, v in dict(mobility=unreal.ComponentMobility.MOVABLE, intensity=1.3 * 3.14159, light_color=unreal.Color(r=255, g=243, b=226, a=255), light_source_angle=1.0, dynamic_shadow_distance_movable_light=9000.0, dynamic_shadow_cascades=3, cast_shadows=True,
                 contact_shadow_length=0.0, atmosphere_sun_light=False).items(): setp(c, k, v)
sun.set_actor_label('KWG_Sun'); sun.set_folder_path('Light')
sky = eas.spawn_actor_from_class(unreal.SkyLight, V(0, 0, 4000)); c = sky.light_component
for k, v in dict(mobility=unreal.ComponentMobility.MOVABLE, real_time_capture=False, source_type=unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP, cubemap=unreal.load_asset(ROOT + '/Textures/T_KWG_Sky'), intensity=1.25, lower_hemisphere_is_black=False, cast_shadows=True).items(): setp(c, k, v)
sky.set_actor_label('KWG_Sky'); sky.set_folder_path('Light')
def glow(n, x, y, z, rgb, power, reach):
    l = eas.spawn_actor_from_class(unreal.PointLight, V(x, y, z)); c = l.get_component_by_class(unreal.PointLightComponent)
    for k, v in dict(mobility=unreal.ComponentMobility.MOVABLE, intensity_units=unreal.LightUnits.CANDELAS, intensity=power, attenuation_radius=reach, light_color=unreal.Color(r=rgb[0], g=rgb[1], b=rgb[2], a=255), cast_shadows=False, max_draw_distance=6000.0, max_distance_fade_range=800.0).items(): setp(c, k, v)
    l.set_actor_label('KWG_Glow_' + n); l.set_folder_path('Light')
for s, n, rgb in ((-1, 'Red', (90, 215, 255)), (1, 'Blue', (255, 120, 45))):
    for i, (x, y, z, p, r) in enumerate(((5600, 5600, 520, 9, 1500), (7240, 7240, 420, 6, 1100), (6720, 3850, 420, 4, 900), (3850, 6720, 420, 4, 900), (5050, 4250, 420, 4, 900))):
        glow(f'{n}_{i}', s * x, -s * y, z, rgb, p, r)
pv = eas.spawn_actor_from_class(unreal.PostProcessVolume, V(0, 0, 500)); pv.set_editor_property('unbound', True); pps = pv.settings
def pp(k, v): setp(pps, 'override_' + k, True); setp(pps, k, v)
V4 = unreal.Vector4
for k, v in dict(auto_exposure_method=unreal.AutoExposureMethod.AEM_MANUAL, auto_exposure_apply_physical_camera_exposure=False, auto_exposure_bias=0.0, bloom_method=unreal.BloomMethod.BM_SOG, bloom_intensity=0.45, bloom_threshold=1.0,
                 dynamic_global_illumination_method=unreal.DynamicGlobalIlluminationMethod.LUMEN, reflection_method=unreal.ReflectionMethod.LUMEN, lumen_final_gather_quality=1.0, ambient_occlusion_intensity=0.5, ambient_occlusion_radius=90.0,
                 vignette_intensity=0.30, motion_blur_amount=0.0, color_saturation=V4(.98, .98, .98, 1), color_contrast=V4(1.05, 1.05, 1.05, 1), color_gain_highlights=V4(1.03, 1.0, .95, 1), color_gain_shadows=V4(.95, 1.02, 1.0, 1)).items(): pp(k, v)
pv.set_editor_property('settings', pps); pv.set_actor_label('KWG_Grade'); pv.set_folder_path('Light')
for a in eas.get_all_level_actors():                     # hidden blockers must not bounce or darken Lumen's light
    if a.get_actor_label().startswith('Block') and isinstance(a, unreal.StaticMeshActor):
        setp(a.static_mesh_component, 'affect_distance_field_lighting', False); setp(a.static_mesh_component, 'affect_dynamic_indirect_lighting', False)

nav = [a.get_class().get_name() for a in eas.get_all_level_actors() if 'Recast' in a.get_class().get_name()]
log('recast actors in the level', nav); assert les.save_current_level(); log('DONE g04', len(eas.get_all_level_actors()), 'actors')

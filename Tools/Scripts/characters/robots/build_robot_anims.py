"""Step 3: key the procedural animation set onto the Unreal skeleton (AnimSequences), material curve GlowBoost,
montages with PlayMontageNotify 'Hit' / 'Explode', and a 1D locomotion blend space.
Usage: kw_run.ps1 py build_robot_anims.py -ScriptArgs "MinionRobot|GpuMonster" """
import unreal, sys, os, importlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kw_robots_common as C
robot = sys.argv[1] if len(sys.argv) > 1 else 'MinionRobot'
mod = importlib.import_module({'MinionRobot': 'anim_minion', 'GpuMonster': 'anim_gpu'}[robot])
cfg = C.ROBOTS[robot]; folder = cfg['folder']; af = f"{folder}/Anims"
mesh = unreal.load_asset(f"{folder}/SKM_{robot}")
skel = mesh.get_editor_property('skeleton')
AT = unreal.AssetToolsHelpers.get_asset_tools()
AL = unreal.AnimationLibrary
FPS = 30

ref = unreal.AnimPoseExtensions.get_reference_pose(skel)
bones = [str(b) for b in unreal.AnimPoseExtensions.get_bone_names(ref)]
rest = {b: unreal.AnimPoseExtensions.get_ref_bone_pose(ref, b, unreal.AnimPoseSpaces.LOCAL) for b in bones}
C.log('bones', len(bones), bones)

for name in ('Montages',):
    pass
# clean old assets of ours
for p in unreal.EditorAssetLibrary.list_assets(af, recursive=True) if unreal.EditorAssetLibrary.does_directory_exist(af) else []:
    unreal.EditorAssetLibrary.delete_asset(p.split('.')[0])

def make_seq(anim_name, fn, length, curve=None):
    path = f"{af}/A_{robot}_{anim_name}"
    fac = unreal.AnimSequenceFactory()
    fac.set_editor_property('target_skeleton', skel)
    fac.set_editor_property('preview_skeletal_mesh', mesh)
    seq = AT.create_asset(f"A_{robot}_{anim_name}", af, unreal.AnimSequence, fac)
    ctrl = seq.controller
    nf = max(1, int(round(length * FPS)))
    ctrl.open_bracket('kw build', False)
    ctrl.set_frame_rate(unreal.FrameRate(FPS, 1), False)
    ctrl.set_number_of_frames(unreal.FrameNumber(nf), False)
    poses = [fn(min(length, i / FPS)) for i in range(nf + 1)]
    for b in bones:
        r = rest[b]
        pos, rots, scl = [], [], []
        for pz in poses:
            e = pz.get(b)
            if e:
                l, ro = e['loc'], e['rot']
                pos.append(unreal.Vector(r.translation.x + l[0], r.translation.y + l[1], r.translation.z + l[2]))
                q = unreal.Rotator(roll=ro[0], pitch=ro[1], yaw=ro[2]).quaternion()
                rots.append(unreal.MathLibrary.multiply_quat_quat(r.rotation, q) if hasattr(unreal.MathLibrary, 'multiply_quat_quat') else q)
            else:
                pos.append(r.translation); rots.append(r.rotation)
            scl.append(unreal.Vector(1, 1, 1))
        ctrl.add_bone_curve(b, False)
        if not ctrl.set_bone_track_keys(b, pos, rots, scl, False):
            C.log('set keys failed', anim_name, b)
    ctrl.close_bracket(False)
    if curve:
        AL.add_curve(seq, 'GlowBoost', unreal.RawCurveTrackTypes.RCT_FLOAT, False)
        AL.add_float_curve_keys(seq, 'GlowBoost', [k[0] for k in curve], [float(k[1]) for k in curve])
    C.save(path)
    C.log('anim', path, 'frames', nf, 'len', seq.get_play_length())
    return seq

seqs = {}
for an, (fn, length, loop, speed) in mod.ANIMS.items():
    seqs[an] = make_seq(an, fn, length, mod.CURVES.get(an))
try:
    AL.set_curve_meta_data_material(skel, 'GlowBoost', True)
    C.log('GlowBoost flagged as material curve')
except Exception as ex:
    C.log('material curve flag failed', ex)
C.save(skel.get_path_name().split('.')[0])

# ---- montages ----
def make_montage(an, blend_out=0.2, auto_blend_out=True):
    path = f"{folder}/AM_{robot}_{an}"          # montages live next to the mesh (gameplay loads <folder>/AM_<Robot>_<Name>)
    C.delete_asset(path)
    fac = unreal.AnimMontageFactory()
    fac.set_editor_property('target_skeleton', skel)
    fac.set_editor_property('source_animation', seqs[an])
    mon = AT.create_asset(f"AM_{robot}_{an}", folder, unreal.AnimMontage, fac)
    for (nn, tt) in mod.NOTIFIES.get(an, []):
        try: AL.add_animation_notify_track(mon, 'Gameplay')
        except Exception: pass
        n = AL.add_animation_notify_event(mon, 'Gameplay', tt, unreal.AnimNotify_PlayMontageNotify)
        n.set_editor_property('notify_name', nn)
        C.log('notify', an, nn, tt)
    bi = mon.get_editor_property('blend_in'); bi.set_editor_property('blend_time', 0.08); mon.set_editor_property('blend_in', bi)
    bo = mon.get_editor_property('blend_out'); bo.set_editor_property('blend_time', blend_out); mon.set_editor_property('blend_out', bo)
    mon.set_editor_property('enable_auto_blend_out', auto_blend_out)
    C.save(path)
    C.log('montage', path, mon.get_play_length())
    return mon
make_montage('Attack')
if 'Laser' in seqs:
    make_montage('Laser', 0.18)
make_montage('HitReact', 0.15)
make_montage('Death', 0.0, False)      # holds the final collapsed pose until gameplay removes the actor

# ---- 1D locomotion blend space (speed cm/s) ----
bs_path = f"{af}/BS_{robot}_Locomotion"
fac = unreal.BlendSpaceFactory1D()
fac.set_editor_property('target_skeleton', skel)
bs = AT.create_asset(f"BS_{robot}_Locomotion", af, unreal.BlendSpace1D, fac)
walk_v = mod.ANIMS['Walk'][3]; run_v = mod.ANIMS['Run'][3]
try:
    params = bs.get_editor_property('blend_parameters')
    p0 = params[0]
    p0.set_editor_property('display_name', 'Speed'); p0.set_editor_property('min', 0.0); p0.set_editor_property('max', float(run_v) * 1.5)
    p0.set_editor_property('grid_num', 6)
    params[0] = p0
    bs.set_editor_property('blend_parameters', params)
    samples = []
    for an, v in (('Idle', 0.0), ('Walk', float(walk_v)), ('Run', float(run_v))):
        s = unreal.BlendSample()
        s.set_editor_property('animation', seqs[an])
        s.set_editor_property('sample_value', unreal.Vector(v, 0, 0))
        s.set_editor_property('rate_scale', 1.0)
        samples.append(s)
    bs.set_editor_property('sample_data', samples)
    if hasattr(unreal, 'KWKachiAnimLibrary') and hasattr(unreal.KWKachiAnimLibrary, 'resample_blend_space'):
        C.log('blendspace resampled:', unreal.KWKachiAnimLibrary.resample_blend_space(bs))
    C.log('blendspace samples set', len(bs.get_editor_property('sample_data')))
except Exception as ex:
    C.log('blendspace edit FAILED', ex)
C.save(bs_path)
C.log('DONE anims', robot)

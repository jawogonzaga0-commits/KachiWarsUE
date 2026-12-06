"""kwfx — thin Python wrapper over Epic's NiagaraToolsets (ToolsetRegistry JSON tools).

Used by the Kachi Wars VFX build scripts (Tools/Scripts/vfx). Runs inside the headless editor.
All Niagara stack editing goes through unreal.ToolsetRegistry.execute_tool(
'NiagaraToolsets.NiagaraToolset_System', <Tool>, json) which completes synchronously for edit tools.
"""
import json
import unreal

R = unreal.ToolsetRegistry
TS = "NiagaraToolsets.NiagaraToolset_System"
TS_INFO = "NiagaraToolsets.NiagaraToolset_Info"

VERBOSE = False
ERRORS = []


class KWFXError(RuntimeError):
    pass


def tool(name, toolset=TS, _quiet=False, **kw):
    res = R.execute_tool(toolset, name, json.dumps(kw))
    if not res.is_complete:
        raise KWFXError(f"{name}: async result not complete")
    err = res.error
    if err:
        msg = f"{name}: {err}"
        if _quiet:
            return None
        ERRORS.append(msg)
        raise KWFXError(msg)
    v = res.value
    try:
        v = json.loads(v)
    except Exception:
        return v
    if isinstance(v, dict) and "returnValue" in v:
        return v["returnValue"]
    return v


def ref(p):
    return {"refPath": p}


def obj_path(p):
    """'/Game/A/B' -> '/Game/A/B.B'"""
    if "." in p.split("/")[-1]:
        return p
    return f"{p}.{p.split('/')[-1]}"


# ---------------------------------------------------------------- value builders
S_FLOAT = "/Script/Niagara.NiagaraFloat"
S_INT = "/Script/Niagara.NiagaraInt32"
S_BOOL = "/Script/Niagara.NiagaraBool"
S_POS = "/Script/Niagara.NiagaraPosition"
S_VEC3 = "/Script/CoreUObject.Vector3f"
S_VEC2 = "/Script/CoreUObject.Vector2f"
S_VEC4 = "/Script/CoreUObject.Vector4f"
S_COLOR = "/Script/CoreUObject.LinearColor"
S_QUAT = "/Script/CoreUObject.Quat4f"

TYPE_STRUCT = {
    "float": S_FLOAT, "int": S_INT, "bool": S_BOOL, "pos": S_POS, "vec3": S_VEC3, "vec2": S_VEC2,
    "vec4": S_VEC4, "color": S_COLOR, "quat": S_QUAT,
}


def F(x):
    return {"struct": ref(S_FLOAT), "value": {"value": float(x)}}


def I(x):
    return {"struct": ref(S_INT), "value": {"value": int(x)}}


def B(x):
    return {"struct": ref(S_BOOL), "value": {"value": -1 if x else 0}}


def V3(x, y, z):
    return {"struct": ref(S_VEC3), "value": {"x": float(x), "y": float(y), "z": float(z)}}


def V2(x, y):
    return {"struct": ref(S_VEC2), "value": {"x": float(x), "y": float(y)}}


def POS(x, y, z):
    return {"struct": ref(S_POS), "value": {"x": float(x), "y": float(y), "z": float(z)}}


def COL(r, g, b, a=1.0):
    return {"struct": ref(S_COLOR), "value": {"r": float(r), "g": float(g), "b": float(b), "a": float(a)}}


def HLSL(expr):
    return {"struct": ref("/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression"), "value": {"hlslExpression": expr}}


def LINK(name, typ):
    return {"struct": ref("/Script/NiagaraEditor.NiagaraExt_StackInputData_Linked"),
            "value": {"linkedVariable": {"name": name, "type": {"classStructOrEnum": ref(TYPE_STRUCT[typ])}}}}


def DYN(asset):
    return {"struct": ref("/Script/NiagaraEditor.NiagaraExt_StackInputData_DynamicInput"),
            "value": {"dynamicInputAsset": ref(obj_path(asset))}}


_ENUM_CACHE = {}


def enum_info(enum_path):
    if enum_path not in _ENUM_CACHE:
        s = tool("UEnum_Info", toolset=TS_INFO, enum=ref(obj_path(enum_path)))
        _ENUM_CACHE[enum_path] = s
    return _ENUM_CACHE[enum_path]


def ENUM(enum_path, enum_name, display=""):
    return {"struct": ref("/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum"),
            "value": {"enum": ref(obj_path(enum_path)), "enumName": enum_name, "displayName": display}}


# ---------------------------------------------------------------- stack refs
def sref(sysp, emitter="", script="", module="", inputs=None, renderer=-1):
    return {"system": ref(sysp), "emitterName": emitter, "scriptName": script, "moduleName": module,
            "rendererIndex": renderer, "inputNameStack": list(inputs or [])}


class System:
    """Handle to a Niagara system asset being authored."""

    def __init__(self, path):
        self.path = obj_path(path)
        self.pkg = path.split(".")[0]
        self._enum_by_input = {}

    # -- creation
    @staticmethod
    def create(folder, name):
        """Create the system, or empty an existing one in place (deleting referenced assets in the
        commandlet can crash, and in-place keeps every reference to the asset valid)."""
        pkg = f"{folder}/{name}"
        if not unreal.EditorAssetLibrary.does_asset_exist(pkg):
            tool("CreateNiagaraSystem", assetName=name, assetPath=folder,
                 templateSystem=ref("/Niagara/DefaultAssets/DefaultSystem.DefaultSystem"))
        s = System(pkg)
        summ = s.summary()
        for em in summ.get("emitters", []):
            s.remove_emitter(em["emitterName"])
        uv = [{"name": v["name"], "type": v["type"]} for v in summ.get("userVariables", [])]
        if uv:
            tool("RemoveUserVariables", system=ref(s.path), variablesToRemove=uv)
        return s

    def summary(self):
        return tool("GetSystemSummary", system=ref(self.path))

    def remove_emitter(self, name):
        tool("RemoveEmitter", emitterToRemove=sref(self.path, name))

    def add_emitter(self, name, template="Minimal"):
        if "/" not in template:
            template = f"/Niagara/DefaultAssets/Templates/Emitters/{template}"
        return tool("AddEmitter", system=ref(self.path), templateEmitter=ref(obj_path(template)), emitterName=name)

    def topology(self, emitter):
        return tool("GetEmitterTopology", emitterRef=sref(self.path, emitter))

    # -- data
    def system_data(self, props):
        tool("SetSystemData", system=ref(self.path), systemData={"propertyValues": json.dumps(props)})

    def emitter_data(self, emitter, props):
        tool("SetEmitterData", emitter=sref(self.path, emitter), emitterData={"propertyValues": json.dumps(props)})

    def renderer_data(self, emitter, idx, props):
        tool("SetRendererData", renderer=sref(self.path, emitter, renderer=idx), rendererData={"propertyValues": json.dumps(props)})

    def get_renderer_data(self, emitter, idx):
        d = tool("GetRendererData", rendererRef=sref(self.path, emitter, renderer=idx))
        return json.loads(d["propertyValues"])

    def add_renderer(self, emitter, cls):
        r = tool("AddRenderer", newRendererLocation=sref(self.path, emitter), rendererClass=ref(f"/Script/Niagara.{cls}"))
        return r["rendererIndex"]

    def remove_renderer(self, emitter, idx):
        tool("RemoveRenderer", rendererToRemove=sref(self.path, emitter, renderer=idx))

    def user_vars(self, specs):
        """specs: list of (name, value_dict) e.g. ('User.Color', COL(..))"""
        vs = []
        for name, val in specs:
            st = val["struct"]["refPath"]
            vs.append({"name": name, "type": {"classStructOrEnum": ref(st)}, "defaultValue": val, "description": ""})
        tool("AddUserVariables", system=ref(self.path), variablesToAdd=vs)

    # -- modules
    def add_module(self, emitter, script, asset):
        t = tool("AddModule", moduleLocationRef=sref(self.path, emitter, script), moduleAsset=ref(obj_path(asset)))
        return t["moduleName"]

    def remove_module(self, emitter, script, module):
        tool("RemoveModule", moduleToRemove=sref(self.path, emitter, script, module))

    def enable_module(self, emitter, script, module, on=True):
        tool("SetModuleEnabled", moduleRef=sref(self.path, emitter, script, module), bEnabled=on)

    def set_params(self, emitter, script, entries):
        """entries: list of (attr_name, type_key, value_dict). Adds a SetParameters module, then sets each value."""
        params = []
        for name, typ, val in entries:
            params.append({"variable": {"name": name, "type": {"classStructOrEnum": ref(TYPE_STRUCT[typ])}},
                           "defaultValue": {"struct": ref(TYPE_STRUCT[typ]), "value": _zero(typ)}})
        t = tool("AddSetParametersModule", moduleLocationRef=sref(self.path, emitter, script), parameters=params)
        mod = t["moduleName"]
        names = [i["name"] for i in t["inputs"]]
        for (name, typ, val) in entries:
            iname = name if name in names else _match_input(name, names)
            self.set(emitter, script, mod, iname, val)
        return mod

    def set(self, emitter, script, module, inp, value):
        stack = inp if isinstance(inp, (list, tuple)) else [inp]
        if value.get("struct", {}).get("refPath", "").endswith("StackInputData_Enum") and not value["value"].get("enumName", "").count("::"):
            value = self._resolve_enum(value)
        return tool("SetStackInputData", stackInputRef=sref(self.path, emitter, script, module, stack), inputData=value)

    def get(self, emitter, script, module, inp):
        stack = inp if isinstance(inp, (list, tuple)) else [inp]
        return tool("GetStackInputData", stackInputRef=sref(self.path, emitter, script, module, stack))

    def set_enum(self, emitter, script, module, inp, display):
        """Set an enum/static-switch input by its display name (reads current value to learn the enum type)."""
        cur = self.get(emitter, script, module, inp)
        epath = cur["value"]["enum"]["refPath"]
        info = enum_info(epath)
        name = _enum_name_from_info(info, display)
        if name is None:
            raise KWFXError(f"enum {epath} has no value '{display}': {info}")
        if "::" not in name:
            name = f"{epath.split('.')[-1]}::{name}"
        return self.set(emitter, script, module, inp, ENUM(epath, name, display))

    def module_inputs(self, emitter, script, module):
        return tool("GetModuleTopology", moduleRef=sref(self.path, emitter, script, module))

    def _resolve_enum(self, value):
        return value

    def save(self):
        unreal.EditorAssetLibrary.save_asset(self.pkg, only_if_is_dirty=False)

    def compile_state(self):
        try:
            res = R.execute_tool(TS, "GetSystemCompileState", json.dumps({"system": ref(self.path)}))
            if not res.is_complete:
                return None
            return json.loads(res.value)
        except Exception as e:
            return str(e)


def _zero(typ):
    return {"float": {"value": 0.0}, "int": {"value": 0}, "bool": {"value": 0},
            "pos": {"x": 0, "y": 0, "z": 0}, "vec3": {"x": 0, "y": 0, "z": 0}, "vec2": {"x": 0, "y": 0},
            "vec4": {"x": 0, "y": 0, "z": 0, "w": 0}, "color": {"r": 1, "g": 1, "b": 1, "a": 1},
            "quat": {"x": 0, "y": 0, "z": 0, "w": 1}}[typ]


def _match_input(name, names):
    short = name.split(".")[-1]
    for n in names:
        if n == short or n.endswith("." + short) or n.split(".")[-1] == short:
            return n
    raise KWFXError(f"set-param input {name} not in {names}")


def _enum_name_from_info(info, display):
    # info is a string description; try JSON first
    try:
        d = json.loads(info) if isinstance(info, str) else info
    except Exception:
        d = None
    if isinstance(d, dict):
        for k in ("Values", "values", "entries", "enumValues"):
            if k in d:
                for e in d[k]:
                    nm = e.get("Name") or e.get("name") or e.get("enumName")
                    dn = e.get("DisplayName") or e.get("displayName") or e.get("display")
                    if dn == display or nm == display or (nm and nm.endswith("::" + display)):
                        return nm
    s = info if isinstance(info, str) else json.dumps(info)
    # fallback: scan text lines "Name: X, DisplayName: Y"
    import re
    for m in re.finditer(r'"name"\s*:\s*"([^"]+)"[^}]*?"displayName"\s*:\s*"([^"]+)"', s):
        if m.group(2) == display:
            return m.group(1)
    return None

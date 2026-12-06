import unreal
for cls in ["NiagaraSystem", "NiagaraEditorLibrary", "NiagaraSystemEditorLibrary", "NiagaraFunctionLibrary", "NiagaraDataInterfaceLibrary"]:
    c = getattr(unreal, cls, None)
    if c is None:
        print("[api]", cls, "MISSING"); continue
    print("[api]", cls, [m for m in dir(c) if not m.startswith("_") and any(k in m.lower() for k in ("compil", "wait", "valid", "ready", "request", "bake"))])
print("[api] all niagara classes", [n for n in dir(unreal) if "Niagara" in n and ("Library" in n or "Subsystem" in n or "Editor" in n)][:80])

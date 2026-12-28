# Effekseer plugin in Kachi Wars

Official plugin 1.80.8 from https://github.com/effekseer/EffekseerForUE (MIT, see LICENSE), commit 373fa5a35df924209595fe068fdc53ee75d08bdc.

Our changes (repeat them after an update):

- `Effekseer.uplugin`: both modules only on Win64.
- `UEffekseerSystemComponent::bDrawAllEffects` (new) and its use in `EffekseerSystemSceneProxy.cpp/.h`: the system draws all effects itself, without an emitter component per effect.
- `EffekseerSystemComponent` owns the effect player (`EffekseerSystem`) and hands it to each new scene proxy (`EffekseerSystem.h`, `EffekseerSystemSceneProxy.cpp/.h`, `EffekseerSystemComponent.cpp/.h`). Before, all playing effects vanished whenever Unreal made a new proxy.

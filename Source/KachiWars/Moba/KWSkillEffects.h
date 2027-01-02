#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "KWTypes.h"
#include "KWSkillEffects.generated.h"

class AKWHeroCharacter;
class UStaticMesh;
class UStaticMeshComponent;

/** Where and how a skill effect is placed. */
enum class EKWEfkPlace : uint8
{
	Area,		// on the skill's area (the target spot, or the feet for self skills); SizeM = its own radius, scaled to the skill radius
	Forward,	// from the caster's feet toward the target; SizeM = its own length, scaled to the distance (+ Reach x skill radius)
	Beam,		// the same from chest height
	Target,		// on the target spot at a fixed size (SizeM = scale)
	Caster,		// on the caster and following it at a fixed size (SizeM = scale)
	Missile,	// flies from the chest to the target (SizeM = scale), then HitAsset plays there
	Fist,		// around the striking fist until the hit (SizeM = scale), then HitAsset bursts there (scale Reach)
	Guns,		// Maverick's guns, drawn by KWSmallFx; no asset
	Blood		// Reaper's blood alone, drawn by KWSmallFx; no asset
};

/** One row of the table in KWSkillEffects.cpp: the Effekseer effect of one hero skill. */
struct FKWSkillEffectDef
{
	const TCHAR* Hero;
	EKWSkillSlot Slot;
	const TCHAR* Asset;
	EKWEfkPlace Place;
	float SizeM;
	/** frame (60 fps) of the effect that must land together with the skill's hit */
	float HitFrame;
	/** playback speed after the hit */
	float TailRate = 1.f;
	/** Forward / Beam: how many skill radii past the target spot the effect should reach; Missile: degrees the burst leans back toward the camera */
	float Reach = 0.f;
	/** Missile: plays where it lands. Caster: worn on the back (wings), fixed between the shoulder blades and turning with the hero */
	const TCHAR* HitAsset = nullptr;
};

/**
 * Plays the hand-made Effekseer skill effects (/Game/KachiWars/EffekseerVFX). Only the Windows game has the Effekseer plugin;
 * everywhere else (web, Linux) IsReady() is false and the skill's Niagara effect plays instead. The missiles of the basic attacks
 * are shown there as plain arrow meshes (/Game/KachiWars/VFX/Arrows, made by Tools/Scripts/vfx/arrows).
 */
UCLASS()
class KACHIWARS_API UKWSkillEffectSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UKWSkillEffectSubsystem* Get(const UObject* WorldContext);
	static const FKWSkillEffectDef* Find(FName Hero, EKWSkillSlot Slot);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** True when this machine shows the Effekseer effects, so the Niagara effect of a skill in the table must not play as well. */
	bool IsReady() const;
	/** How many heroes carry their aura right now, and how many of those effects really exist (dev test). */
	void CountAuras(const AKWHeroCharacter* Of, int32& Tracked, int32& Drawn) const;
	static bool HasAura(FName HeroId);

	/** Server / standalone: plays the effect of a cast here and on every client. HitDelay = seconds until the skill hits. */
	static void PlayCast(AKWHeroCharacter* Hero, const FKWSkillDef& Skill, const FVector& Origin, const FVector& Target, float HitDelay);
	/** The same for the missile of a basic attack: it leaves From now, reaches the target after FlightTime and follows it on the way. */
	static void PlayBasicMissile(AKWHeroCharacter* Hero, AActor* Aim, const FVector& From, const FVector& To, float FlightTime);
	void PlayLocal(const FKWSkillEffectDef& Def, AKWHeroCharacter* Hero, const FVector& Location, const FVector& Target, float Scale, float HitDelay, AActor* Aim = nullptr);

private:
	struct FPlaying
	{
		const FKWSkillEffectDef* Def = nullptr;
		TWeakObjectPtr<AKWHeroCharacter> Hero;
		TWeakObjectPtr<AActor> Aim;		// basic attacks: the unit the missile follows
		FVector From = FVector::ZeroVector, To = FVector::ZeroVector;
		FQuat Rot = FQuat::Identity;
		float Scale = 1.f, Age = 0.f, HitDelay = 0.f, Lead = 0.f;
		int32 Handle = -1;
		int32 BackHandle = -1;	// Caster rows with a HitAsset: the wings worn on the back
		bool bStarted = false, bHit = false;
		// beams stay on their caster, who can walk while casting
		FVector Start = FVector::ZeroVector, Arm = FVector::ZeroVector, Dir = FVector::ForwardVector;
		float Length = 0.f;		// cm at scale 1
		bool bHeld = false, bTip = false, bArm = false, bAims = false, bStreak = false, bLeavesTip = false;
	};
	/** Keeps a beam on its caster: at the tip of the weapon, or before the chest. Its damage starts there too. */
	void HoldBeam(FPlaying& X, const AKWHeroCharacter& Hero, float DeltaTime) const;
	static FVector BeamOrigin(const FPlaying& X);
	TArray<FPlaying> Playing;
	/** The magic circle or shield some heroes always carry (table Auras in the cpp): it follows what this player sees, so it is gone while the hero is dead or hidden by fog and grass. */
	void TickAuras();
	TMap<TWeakObjectPtr<AKWHeroCharacter>, TPair<const TCHAR*, int32>> Auras;
	/** Plain-mesh arrow of a basic attack, for machines without Effekseer. Its two components are ArrowParts[2 * index] (arrow) and [+ 1] (trail). */
	struct FArrow
	{
		TWeakObjectPtr<AActor> Aim;
		FVector From = FVector::ZeroVector, To = FVector::ZeroVector;
		float Age = 0.f, FlightTime = 0.f, Scale = 1.f;
		bool bFlying = false;
	};
	TArray<FArrow> Arrows;
	void LaunchArrow(const TCHAR* Asset, AActor* Aim, const FVector& From, const FVector& To, float Scale, float FlightTime);
	void TickArrows(float DeltaTime);
	void PlaceArrow(int32 Index);

	int32 Start(const TCHAR* Asset, const FVector& Location, const FQuat& Rot, float Scale, float Rate);
	UObject* LoadEffect(const TCHAR* Asset);

	UPROPERTY(Transient) TObjectPtr<AActor> SystemActor;
	UPROPERTY(Transient) TObjectPtr<UObject> SystemComponent;
	UPROPERTY(Transient) TMap<FString, TObjectPtr<UObject>> Effects;
	/** arrow and trail mesh of every basic-attack missile, by name */
	UPROPERTY(Transient) TMap<FString, TObjectPtr<UStaticMesh>> ArrowMeshes;
	UPROPERTY(Transient) TObjectPtr<AActor> ArrowActor;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> ArrowParts;
	TArray<const TCHAR*> LoadQueue;
};

// Kachi Wars - small effects, Reaper's blood and Maverick's guns as they are drawn in the Godot version
// (match/small_fx.gd, blood_fx.gd, gun_fx.gd). One mesh, three draw calls; the picture is in the materials
// M_KWG_SmallFx, M_KWG_BloodStrand and M_KWG_BloodPool (Tools/Scripts/godot_port/g15_fx_materials.py).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "KWTypes.h"
#include "KWSmallFx.generated.h"

class AKWHeroCharacter;
class AKWUnitBase;
class UProceduralMeshComponent;

UCLASS()
class KACHIWARS_API UKWSmallFxSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UKWSmallFxSubsystem* Get(const UObject* WorldContext);
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** One of the recipes in the cpp. WidthCm = diameter for the layers that ask for one. */
	void Play(FName What, const FVector& At, const FLinearColor& Color, float Size = 1.f, float WidthCm = 300.f);
	/** A streak that fades in place: dashes, lasers. */
	void Streak(const FVector& A, const FVector& B, const FLinearColor& Color, float WidthCm, float Seconds);
	/** Reaper: To = the spot (on the ground), RadiusCm = of the skill. */
	void CastBlood(AKWHeroCharacter* Hero, EKWSkillSlot Slot, const FVector& To, float RadiusCm, float HitDelay);
	/** Maverick: his skills, and with Slot Basic one bullet that follows Aim. */
	void CastGuns(AKWHeroCharacter* Hero, EKWSkillSlot Slot, const FVector& To, float RadiusCm, float HitDelay, AActor* Aim);

private:
	struct FSprite
	{
		int32 Shape = 0, Mode = 0;
		FVector At = FVector::ZeroVector, Dir = FVector::ZeroVector;
		float Size = 0.f, Birth = 0.f, Life = 0.f, First = 1.f, Last = 1.f, Strength = 1.f, White = 0.f, Seed = 0.f, Length = 1.f;
		FLinearColor Color = FLinearColor::White;
	};
	struct FStrand { FVector A, B, Bend; float First, Last, Width, Alpha, Seed, Pointed; };
	struct FPool { FVector At = FVector::ZeroVector, X = FVector::ForwardVector, Y = FVector::RightVector; float Spread = 0.f, Strength = 1.f, Seed = 0.f; };
	struct FVictim { TWeakObjectPtr<AKWUnitBase> Unit; float Seed = 0.f; };
	struct FBlood
	{
		TWeakObjectPtr<AKWHeroCharacter> Hero;
		EKWSkillSlot Slot = EKWSkillSlot::Q;
		FVector At = FVector::ZeroVector, From = FVector::ZeroVector;
		float Wide = 300.f, Windup = 0.3f, Time = 0.f, Seed = 0.f;
		bool bHit = false, bFed = false, bSeized = false;
		TArray<FVictim> Victims;
		FPool Pool;
	};
	struct FGuns
	{
		TWeakObjectPtr<AKWHeroCharacter> Hero;
		TWeakObjectPtr<AActor> Aim;
		EKWSkillSlot Slot = EKWSkillSlot::Q;
		FVector To = FVector::ZeroVector;
		float Radius = 300.f, Left = 0.f;
		int32 Fired = 0;
		bool bCharged = false;
	};
	struct FBolt { FVector From; TWeakObjectPtr<AActor> Aim; FVector To; float Age, Seconds; };

	FSprite& Add(int32 Shape, int32 Mode, const FVector& At, const FVector& Dir, const FLinearColor& Color, float SizeCm, float Delay, float Seconds);
	void Disc(int32 Shape, const FVector& At, const FVector& Dir, const FLinearColor& Color, float SizeCm, float Seconds, float First, float Last, float Delay = 0.f);
	void Flame(const FVector& At, const FVector& Dir, const FLinearColor& Color, float WidthCm, float Seconds);
	void Strand(const FVector& A, const FVector& B, const FVector& Bend, float First, float Last, float Width, float Alpha, float Seed, float Pointed);
	bool TickBlood(FBlood& C, float DeltaTime);
	bool TickGuns(FGuns& C, float DeltaTime);
	void HighNoon(FGuns& C, AKWHeroCharacter& Hero);
	void Heavy(const FVector& From, const FVector& To, float Size);
	void Beam(const FVector& From, const FVector& To, float BeyondCm);
	void Lay(FPool& Pool, const FVector& At, float Wide) const;
	float Floor(const FVector& At) const;
	FVector Open(const FVector& Dir, float Share) const;
	void Draw();

	UPROPERTY(Transient) TObjectPtr<AActor> Holder;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Mesh;
	TArray<FSprite> Sprites;
	TArray<FStrand> Strands;
	TArray<FBlood> Bloods;
	TArray<FGuns> Guns;
	TArray<FBolt> Bolts;
	FVector Eye = FVector::ZeroVector, EyeRight = FVector::RightVector, EyeUp = FVector::UpVector, EyeBack = FVector::BackwardVector;
	float Now = 0.f;
	bool bDrawn[3] = { false, false, false };
};

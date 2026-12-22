// Kachi Wars — base of every combat unit (heroes, robot minions, cores, pillars, neutrals).
// ACharacter + AbilitySystemComponent + UKWAttributeSet + team id + status (stun, forced moves) + team tint.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "KWTypes.h"
#include "KWUnitBase.generated.h"

class UAbilitySystemComponent;
class UKWAttributeSet;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class USkeletalMesh;
class UNiagaraComponent;

UCLASS(Abstract)
class KACHIWARS_API AKWUnitBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AKWUnitBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	UKWAttributeSet* GetAttributes() const { return Attributes; }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---------------- identity ----------------
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") uint8 GetTeam() const { return TeamId; }
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") virtual void SetTeam(uint8 NewTeam);
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") EKWUnitKind GetKind() const { return Kind; }
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") FText GetDisplayName() const { return DisplayName; }
	void SetDisplayName(const FText& InName) { DisplayName = InName; }
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") virtual int32 GetUnitLevel() const { return 1; }
	bool IsEnemyOf(const AKWUnitBase* Other) const { return Other && Other->TeamId != TeamId; }
	bool IsHero() const { return Kind == EKWUnitKind::Hero; }

	// ---------------- vitals ----------------
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") float GetHealth() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") float GetMaxHealth() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") float GetHealthPct() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") float GetMana() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") float GetMaxMana() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") float GetShield() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") bool IsDead() const { return bDead; }
	/** Alive, active (not pooled) and damageable at all. */
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") bool IsTargetable() const;
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") bool IsStunned() const { return HasAuthority() ? (StunRemaining > 0.f) : (bRepStunned || StunRemaining > 0.f); }
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") float GetStunRemaining() const { return StunRemaining; }
	/** Stacking Defense Break debuff (-4% Defense per stack, e.g. from Kachi Seraphina's Radiant Dash & hits). */
	void ApplyDefenseBreak(int32 AddStacks = 1, float Duration = 6.f);
	void ClearDefenseBreak() { DefenseBreakStacks = 0; DefenseBreakRemaining = 0.f; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unit") int32 GetDefenseBreakStacks() const { return DefenseBreakRemaining > 0.f ? DefenseBreakStacks : 0; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unit") float GetDefenseBreakPct() const { return DefenseBreakRemaining > 0.f ? FMath::Min(0.60f, DefenseBreakStacks * 0.04f) : 0.f; }
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "KW|Unit") float GetDefenseBreakRemaining() const { return DefenseBreakRemaining; }
	// ---- slow, damage over time, mark, resist shred (KWUnitStatus.cpp): server sets them, FKWUnitStatus is replicated for the HUD ----
	/** Slows movement by Pct for Seconds (shortened by tenacity, half strength on world bosses). The strongest slow counts. */
	void ApplySlow(float Pct, float Seconds);
	/** TotalDamage (before armor / magic resist) spread over Seconds in half-second ticks. One effect per kind and source; a new one refreshes it. */
	void ApplyDamageOverTime(EKWDotKind DotKind, float TotalDamage, float Seconds, AKWUnitBase* Source, EKWSkillSlot Slot);
	/** The next Hits direct hero hits on this unit deal Pct more damage. */
	void ApplyMark(int32 Hits, float Pct, float Seconds);
	/** Takes Add points of magic resist away (0.12 = 12); stacks up to Max. */
	void ApplyResistShred(float Add, float Max, float Seconds);
	/** Takes Amount points of armor away for Seconds; the strongest shred counts, a new hit refreshes it. */
	void ApplyArmorShred(float Amount, float Seconds);
	/** Damage multiplier of an active mark; uses up one of its hits. */
	float ConsumeMark();
	/** Removes slow, damage over time, mark and resist shred (death, respawn, cleanse). */
	void ClearStatusEffects();
	const FKWUnitStatus& GetStatus() const { return Status; }
	/** Clock of the End values in FKWUnitStatus: the server's world time, on every machine. */
	float GetStatusTime() const;
	float GetSlowPct() const { return GetStatusTime() < Status.SlowEnd ? Status.SlowPct : 0.f; }
	float GetSlowMultiplier() const { return 1.f - GetSlowPct(); }
	float GetResistShred() const { return GetStatusTime() < Status.ResistShredEnd ? Status.ResistShred : 0.f; }
	float GetArmorShred() const { return GetStatusTime() < Status.ArmorShredEnd ? Status.ArmorShred : 0.f; }
	bool IsBurning() const { return GetStatusTime() < Status.BurnEnd; }
	bool HasDamageOverTime() const { const float T = GetStatusTime(); return T < Status.BurnEnd || T < Status.BleedEnd || T < Status.PoisonEnd || T < Status.OverheatEnd; }
	/** THROTTLED (item anti-heal): healing, regeneration, lifesteal and new shields are cut by Pct for Seconds. The strongest counts. */
	void ApplyThrottle(float Pct, float Seconds);
	float GetThrottlePct() const { return GetStatusTime() < Status.ThrottleEnd ? Status.ThrottlePct : 0.f; }
	/** 1 - throttle: multiply every heal, regen tick and new shield by this. */
	float GetHealMultiplier() const { return 1.f - GetThrottlePct(); }
	/** Attacks Pct slower for Seconds (Sub-Ambient Chiller). The strongest counts. */
	void ApplyAttackSlow(float Pct, float Seconds);
	float GetAttackSlowPct() const { return GetStatusTime() < Status.AttackSlowEnd ? Status.AttackSlowPct : 0.f; }
	int32 GetMarkHits() const { return GetStatusTime() < Status.MarkEnd ? Status.MarkHits : 0; }
	/** Slowed or stunned. */
	bool IsControlled() const { return IsStunned() || GetSlowPct() > 0.f; }
	/** Short labels of the active effects for status badges ("SLOW 35% 1.2s"), strongest first. */
	struct FStatusBadge { FString Text; FLinearColor Color; };
	void GetStatusBadges(TArray<FStatusBadge>& Out) const;
	/** Mark unit as actively fighting in battle (reveals through Fog edge & Stealth Grass for DurationSec). */
	void NotifyBattleReveal(float DurationSec = 2.4f);
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") bool IsBattleRevealed() const { return BattleRevealRemaining > 0.f; }
	UFUNCTION(BlueprintCallable, Category = "KW|Unit") float GetBattleRevealRemaining() const { return BattleRevealRemaining; }
	/** Local visual indicator on the hero ground ring when concealed inside Stealth Grass. */
	void SetStealthGrassRingActive(bool bConcealed);
	/** Collision radius in cm (for range checks: edge-to-edge distances). */
	float GetUnitRadius() const;
	float DistanceTo2D(const AKWUnitBase* Other) const;
	float EdgeDistanceTo(const AKWUnitBase* Other) const;
	FVector GetPopupLocation() const;

	void SetHealth(float NewHealth);
	void SetMana(float NewMana);
	void AddShield(float Amount, float Duration);
	/** Restore health (clamped), broadcasts a Heal event if Amount >= 1. */
	void Heal(float Amount, AKWUnitBase* Source = nullptr, bool bShowPopup = true);
	void RestoreMana(float Amount);

	/** Which damage types can hurt this unit (Core: Siege only). */
	virtual bool CanBeDamagedBy(EKWDamageType Type) const { return Type != EKWDamageType::Heal; }
	/** Called by the damage pipeline after health was reduced. */
	virtual void OnDamaged(const FKWDamageEvent& Event);
	/** Called by the pipeline when health hits 0. */
	virtual void Die(AKWUnitBase* Killer);
	/** Gold / XP awarded to the killer (spec §5, §8). */
	virtual float GetGoldBounty() const { return 0.f; }
	virtual float GetXpBounty() const { return 0.f; }
	/** Multiplier on knockbacks / pulls received (world bosses 0.25). */
	virtual float GetKnockbackScale() const { return 1.f; }

	// ---------------- crowd control ----------------
	/** Hard stun after tenacity (min min(dur,0.2)). Cancels channels. */
	void ApplyStun(float Seconds, bool bIgnoreTenacity = false, bool bIgnoreImmunity = false);
	void ClearStun();
	/** Displace by Delta over Duration with sweep (knockback, pull, dashes). */
	void StartForcedMove(const FVector& Delta, float Duration, bool bIsDash = false, bool bKeepFacing = false);
	/** Cancel any active knockback/pull/dash forced move cleanly (e.g. on teleport, blink, or Aegis stasis). */
	void ClearForcedMove();
	/** Re-evaluate floor contact and restore MOVE_Walking after teleports/blinks/jump-pad landings. */
	void GroundMovementAfterTeleport();
	bool IsInForcedMove() const { return ForcedMoveRemaining > 0.f; }

	/** Fallback steering when no nav path exists (AddMovementInput toward Dest each tick). */
	void SetDirectMoveTarget(const FVector& Dest, float Acceptance);
	void ClearDirectMove() { bDirectMove = false; }
	bool HasDirectMoveTarget() const { return bDirectMove; }

	/** PRD miss counter (crit) used by UKWCombat. */
	int32 PrdCritMisses = 0;

	/** Records damage dealers (heroes) for assists. */
	void RecordDamager(class AKWHeroCharacter* Hero);
	void GetRecentHeroDamagers(float WindowSeconds, TArray<class AKWHeroCharacter*>& Out) const;
	/** Records any enemy unit (hero, boss, neutral, minion, tower) that just hit this unit; bots read it to defend allies. */
	void RecordAttacker(AKWUnitBase* Attacker);
	/** Enemy units that hit this unit within WindowSeconds, most recent first. */
	void GetRecentAttackers(float WindowSeconds, TArray<AKWUnitBase*>& Out) const;

	/** Face a world location (yaw only). */
	void FaceLocation(const FVector& Location);
	/** Smoothly track facing toward Target for Duration seconds while not moving (combat wind-ups, laser charges). */
	void TrackFacing(AKWUnitBase* Target, float Duration = 0.8f);
	void ClearFacingTarget();

	/** Play a montage from Contracts §5 (or a fallback sequence on DefaultSlot). Returns the montage that plays (may be dynamic) or nullptr.
	 *  MoveCancelAfter >= 0: after that many seconds the montage is cut as soon as the unit moves (heroes, see AKWHeroCharacter::Tick); < 0 = never. */
	UAnimMontage* PlayUnitMontage(UAnimMontage* Montage, float Rate = 1.f, FName Section = NAME_None, float MoveCancelAfter = -1.f);
	/** Stop a montage locally and reliably on all clients (used for looping montages like AM_Kachi_Stun and AM_Kachi_Recall). */
	void StopUnitMontage(UAnimMontage* Montage, float BlendOut = 0.15f);
	UAnimMontage* PlayFallbackAnim(const TCHAR* SequencePath, float Rate = 1.f, float BlendOut = 0.15f);
	UFUNCTION(NetMulticast, Unreliable) void MulticastPlayMontage(const FString& MontagePath, float Rate, FName Section, float MoveCancelAfter);
	UFUNCTION(NetMulticast, Reliable) void MulticastStopMontage(const FString& MontagePath, float BlendOut);
	UFUNCTION(NetMulticast, Unreliable) void MulticastPlayFallbackAnim(const FString& SequencePath, float Rate, float BlendOut);
	/** Mannequin sequence path -> a sequence playable on this mesh's skeleton (retargeted copy under <mesh>/Anims/Retargeted/), cached. */
	UAnimSequenceBase* ResolveFallbackSequence(const TCHAR* SequencePath);
	/** Feet (capsule bottom) location. */
	FVector GetFeetLocation() const;
	/** Online clients: how far the smoothed body is drawn from the last network position (zero elsewhere). */
	FVector GetNetSmoothOffset() const;
	/** VFX size factor: capsule height / 250 cm (Contracts VFX are authored for a ~2.5 m hero). */
	float GetVfxBodyScale() const;

	/** Visual root for team tint (ring under feet). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW") TObjectPtr<UStaticMeshComponent> TeamRing;

protected:
	/** Load the skeletal mesh + anim class (soft, with fallback) and scale it to TargetHeightCm.
	 *  AssetYawOffset aligns the asset's forward axis with UE +X (-90 for mannequin/+Y meshes like Kachi, 0 for +X robot meshes).
	 *  Fallback mannequin meshes always use -90. */
	void SetupVisual(const TCHAR* MeshPath, const TCHAR* AnimClassPath, float TargetHeightCm, const FLinearColor& Tint, const TCHAR* FallbackMeshPath = nullptr, float AssetYawOffset = -90.f);
	/** Keeps ACharacter::BaseTranslationOffset / BaseRotationOffset synced with MeshRelLocation/MeshRelRotation so
	 *  Online/LAN Exponential network smoothing never snaps the skeletal mesh up (+HalfHeight) or sideways (+90 deg). */
	void SyncMeshBaseOffset();
	/** Updates TeamRing relative location & radius scale cleanly for both hollow SM_KW_HoloRing and Cylinder fallback. */
	void UpdateTeamRingTransform(float CapsuleHalfHeight);
	virtual void ApplyTint(const FLinearColor& Tint);
	virtual void OnStunChanged(bool bStunned) {}
	/** A slow started, changed or ended (server). */
	virtual void OnSlowChanged();
	/** An attack slow started or ended (server). Heroes recompute their attack interval. */
	virtual void OnAttackSlowChanged() {}
	/** Server: damage ticks and the end of a slow. */
	void TickStatusEffects();
	void EnableRagdoll();
	void ResetMeshAfterRagdoll();
	/** Unconditionally resets ragdoll physics, mesh base offset, and any stuck death montage on respawn (server & client). */
	void ResetVisualPoseAfterRespawn();
	/** Set alive state (tags, collision, visibility). */
	void SetDeadState(bool bNewDead);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KW") TObjectPtr<UAbilitySystemComponent> AbilitySystem;
	UPROPERTY() TObjectPtr<UKWAttributeSet> Attributes;

	UPROPERTY(ReplicatedUsing = OnRep_TeamId, EditAnywhere, BlueprintReadOnly, Category = "KW") uint8 TeamId = 0;
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadOnly, Category = "KW") EKWUnitKind Kind = EKWUnitKind::Minion;
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadOnly, Category = "KW") FText DisplayName;
	UPROPERTY(ReplicatedUsing = OnRep_Dead, BlueprintReadOnly, Category = "KW") bool bDead = false;
	/** Pooled & inactive (minions). */
	UPROPERTY(ReplicatedUsing = OnRep_Pooled, BlueprintReadOnly, Category = "KW") bool bPooled = false;

	UPROPERTY(ReplicatedUsing = OnRep_Vitals) float RepHealth = 100.f;
	UPROPERTY(ReplicatedUsing = OnRep_Vitals) float RepMaxHealth = 100.f;
	UPROPERTY(ReplicatedUsing = OnRep_Vitals) float RepMana = 0.f;
	UPROPERTY(ReplicatedUsing = OnRep_Vitals) float RepMaxMana = 0.f;
	UPROPERTY(ReplicatedUsing = OnRep_Vitals) float RepShield = 0.f;
	UPROPERTY(ReplicatedUsing = OnRep_Stunned) bool bRepStunned = false;
	UPROPERTY(ReplicatedUsing = OnRep_StunRemaining) float StunRemaining = 0.f;
	UPROPERTY(Replicated) int32 DefenseBreakStacks = 0;
	UPROPERTY(Replicated) float DefenseBreakRemaining = 0.f;
	UPROPERTY(Replicated) float BattleRevealRemaining = 0.f;
	UPROPERTY(Replicated) FKWUnitStatus Status;
	struct FDotEffect { EKWDotKind Kind = EKWDotKind::None; TWeakObjectPtr<AKWUnitBase> Source; EKWSkillSlot Slot = EKWSkillSlot::Basic; float PerTick = 0.f; int32 TicksLeft = 0; float NextTick = 0.f; };
	TArray<FDotEffect> Dots;
	bool bStealthGrassRing = false;

	UFUNCTION() virtual void OnRep_TeamId();
	UFUNCTION() virtual void OnRep_Dead();
	UFUNCTION() virtual void OnRep_Pooled();
	UFUNCTION() void OnRep_Vitals();
	UFUNCTION() void OnRep_Stunned();
	UFUNCTION() void OnRep_StunRemaining();
	void SyncReplicatedVitals();
	UAnimMontage* PlayUnitMontageLocal(UAnimMontage* Montage, float Rate, FName Section, float MoveCancelAfter = -1.f);
	void StopUnitMontageLocal(UAnimMontage* Montage, float BlendOut = 0.15f);
	UAnimMontage* PlayFallbackAnimLocal(const TCHAR* SequencePath, float Rate, float BlendOut);

	/** Regen ticks while alive (heroes only by default). */
	bool bRegenEnabled = false;
	float RingRadiusCm = 70.f;
	bool bShowRing = true;
	bool bTeamRingUsesHoloMesh = false;

	bool bDirectMove = false;
	FVector DirectMoveDest = FVector::ZeroVector;
	float DirectMoveAcceptance = 50.f;
	float ShieldRemaining = 0.f;
	FVector ForcedMoveVelocity = FVector::ZeroVector;
	float ForcedMoveRemaining = 0.f;
	bool bForcedMoveIsDash = false;
	TWeakObjectPtr<AKWUnitBase> FacingTarget;
	float FacingTrackRemaining = 0.f;
	/** Last montage played with a move-cancel time (local on every machine); null = nothing to cut. */
	TWeakObjectPtr<UAnimMontage> MoveCancelMontage;
	/** World time from which moving cuts MoveCancelMontage (0 = disabled). */
	double MoveCancelAt = 0.0;

	UPROPERTY() TObjectPtr<UNiagaraComponent> StunVfx;
	UPROPERTY() TObjectPtr<UNiagaraComponent> ShieldVfx;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> TintMids;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RingMid;
	FVector MeshRelLocation = FVector::ZeroVector;
	FRotator MeshRelRotation = FRotator::ZeroRotator;
	FVector MeshRelScale = FVector::OneVector;
	bool bUsingFallbackMesh = false;
	bool bRagdoll = false;
	UPROPERTY() TMap<FName, TObjectPtr<UAnimSequenceBase>> FallbackSeqCache;

	struct FDamagerRecord { TWeakObjectPtr<class AKWHeroCharacter> Hero; double Time = 0.0; };
	FDamagerRecord Damagers[6];
	struct FAttackerRecord { TWeakObjectPtr<AKWUnitBase> Unit; double Time = -100.0; };
	FAttackerRecord Attackers[4];
};

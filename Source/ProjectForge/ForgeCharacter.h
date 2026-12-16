// Personaje jugable del hito 2: cámara en tercera persona, correr, sprint, salto,
// esquiva según clase de peso, escalada libre con estamina y fijado de objetivo (GDD 2.3, 2.4, 2.9, 6.2).
// Todas las cifras vienen de DefaultGame.ini (Config=Game) para ajustarlas sin recompilar.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"

#include "forge/Attributes.h"
#include "forge/Combat.h"
#include "forge/Death.h"
#include "forge/Defense.h"
#include "forge/Metrics.h"
#include "forge/Experience.h"
#include "forge/Stamina.h"

#include "ForgeCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
class UStaticMeshComponent;
class UAnimSequence;
class ATargetDummy;
class AForgeLootBag;

UENUM(BlueprintType)
enum class EForgeMoveState : uint8
{
	Walking,
	Sprinting,
	Dodging,
	Climbing,
	Exhausted,
	Attacking,
	Blocking,
	Parrying,
	Staggered,
	Dead
};

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AForgeCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// ---- Lectura para el HUD ----
	EForgeMoveState GetMoveState() const { return MoveState; }
	const forge::Stamina& GetStamina() const { return StaminaModel; }
	const forge::Progression& GetProgression() const { return ProgressionModel; }
	double GetHealth() const { return Health; }
	double GetMaxHealth() const;
	AActor* GetLockedTarget() const { return LockedTarget.Get(); }
	bool IsInvulnerable() const { return InvulnerableTime > 0.f; }
	bool IsClimbableAhead() const { return bClimbableAhead; }
	forge::WeightClass GetWeightClass() const;
	FString GetMoveStateName() const;
	float GetChargeFraction() const;
	bool IsPanelVisible() const { return bPanelVisible; }
	AActor* GetLastHitTarget() const { return LastHitTarget.Get(); }
	const forge::MetricsLog& GetMetrics() const { return Metrics; }
	double GetMeleeDamage() const;
	const forge::DefenseState& GetDefense() const { return Defense; }
	float GetStaggerTimeLeft() const { return StaggerTimeLeft; }

	// Golpe de un enemigo o muñeco (hitos 4 y 5): el núcleo decide bloqueo, parry, esquiva o golpe recibido.
	void ReceiveEnemyAttack(const forge::IncomingAttack& Attack, AActor* From);
	// Un enemigo ha caído: su botín provisional va a lo recogido en la salida.
	void OnEnemyKilled(AActor* Enemy, const FString& Material, int32 Count);

	// ---- Muerte y bolsa recuperable (hito 5, GDD 2.6) ----
	bool IsDead() const { return MoveState == EForgeMoveState::Dead; }
	float GetDeathTimeLeft() const { return DeathTimeLeft; }
	const TArray<FString>& GetDeathSummary() const { return DeathSummary; }
	const forge::Expedition& GetExpedition() const { return Expedition; }
	AForgeLootBag* GetBagActor() const { return BagActor.Get(); }
	bool IsNearBag() const;
	float GetExitHoldFraction() const;
	FVector GetSafePoint() const { return SafePoint; }
	bool IsInSafeZone() const;

	FString GetCurrentAttackName() const { return MoveState == EForgeMoveState::Attacking ? FString(UTF8_TO_TCHAR(CurrentAttack.name.c_str())) : FString(); }

	// ---- Panel de pruebas: órdenes de consola (tecla º o ` para abrir la consola) ----
	UFUNCTION(Exec) void ForgeNivel(const FString& Disciplina, int32 Nivel);
	UFUNCTION(Exec) void ForgePerfil(const FString& Perfil);
	UFUNCTION(Exec) void ForgePeso(float Peso);
	UFUNCTION(Exec) void ForgeExportar();
	UFUNCTION(Exec) void ForgeMunecos(int32 Atacan);
	UFUNCTION(Exec) void ForgePatron(const FString& Patron);
	UFUNCTION(Exec) void ForgeMorir();
	UFUNCTION(Exec) void ForgeMateriales(int32 Cantidad);
	UFUNCTION(Exec) void ForgeBolsaTiempo(float Segundos);
	UFUNCTION(Exec) void ForgeMazmorra(int32 Dentro);
	UFUNCTION(Exec) void ForgeJefe();
	UFUNCTION(Exec) void ForgeReaparecer();
	UFUNCTION(Exec) void ForgeFichas(int32 Fichas);
	UFUNCTION(Exec) void ForgeEnemigos(int32 Activos);

	// ---- Ajustes (Config/DefaultGame.ini, sección [/Script/ProjectForge.ForgeCharacter]) ----
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Movimiento") float WalkSpeed = 220.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Movimiento") float RunSpeed = 500.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Movimiento") float SprintSpeed = 760.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Movimiento") float SprintStaminaPerSecond = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Movimiento") float SprintHoldThreshold = 0.25f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Movimiento") float JumpVelocity = 520.f;

	// Esquiva: distancia (cm), duración e invulnerabilidad por clase de peso (2.3).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float DodgeStaminaCost = 20.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float DashDistance = 500.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float DashDuration = 0.20f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float DashInvulnerability = 0.20f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float RollDistance = 420.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float RollDuration = 0.45f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float RollInvulnerability = 0.25f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float HopDistance = 260.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float HopDuration = 0.35f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float HopInvulnerability = 0.15f;
	// Peso del equipo de combate de prueba; cambia la clase (ligera < 8, media < 16, pesada).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Esquiva") float TestEquipmentWeight = 4.f;

	// Escalada libre (6.2).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float ClimbSpeed = 160.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float ClimbStaminaPerSecond = 6.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float ClimbJumpStaminaCost = 15.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float ClimbJumpVelocity = 450.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float ClimbDetectDistance = 70.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float MinClimbSurfaceAngle = 45.f;  // inclinación mínima (90 = pared)
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Escalada") float ClimbGrabWindow = 1.0f;     // s tras pulsar Espacio en que se agarra

	// Jadeo provisional durante el agotamiento.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Agotamiento") float BreathRate = 1.6f;        // jadeos por segundo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Agotamiento") float BreathDepth = 2.5f;       // cm
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Agotamiento") float BreathHunchDegrees = 6.f;

	// Cámara y fijado (2.9).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Camara") float CameraDistance = 420.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Camara") float LockOnRange = 2000.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Camara") float LockOnBreakRange = 2800.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Camara") float LockOnTurnSpeed = 10.f;

	// Golpes (hito 3). Arma de prueba: guanteletes de bronce.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float WeaponDamage = 10.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float WeaponStrengthWeight = 0.5f;  // Fuerza/Agilidad 50/50
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float StatCritChance = 0.05f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float LungeSpeed = 350.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float AssistRange = 350.f;  // Orientación suave sin fijar (2.9)
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float HitstopScale = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float AttackTimeScale = 1.4f;  // >1 = golpes más pausados
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float CameraShakeScale = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") TArray<FSoftObjectPath> ComboAnimPaths;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") FSoftObjectPath ChargedAnimPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") FSoftObjectPath CounterAnimPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float GapCloseStopDistance = 110.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float CounterDashDuration = 0.2f;  // s del dash hacia el enemigo  // cm del objetivo al acabar el acercamiento

	// Defensa (hito 4, GDD 1.5.3 y 2.3). Arma de prueba: guanteletes, estabilidad 0,6 = bloquea el 60 %.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float BlockStability = 0.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float BlockWalkSpeed = 260.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float EquipmentDefence = 0.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float PerfectBlockWindow = 0.20f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float PerfectBlockRetapLockout = 0.35f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float ParryWindow = 0.18f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float ParryFailRecovery = 0.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float ParryBreakImpact = 120.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float PerfectDodgeWindow = 0.15f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float GuardBreakSeconds = 1.2f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float StaggerSeconds = 0.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float PlayerStability = 35.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float CounterWindow = 1.0f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Defensa") float KnockbackSpeed = 450.f;

	// Muerte y bolsa recuperable (hito 5, GDD 2.6).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muerte") float DeathScreenSeconds = 4.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muerte") float BagLifetimeHours = 24.f;       // Horas de juego jugado
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muerte") float SafeZoneRadius = 3500.f;       // cm: el pueblo asegura lo recogido
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muerte") float BagPickupRadius = 250.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muerte") int32 DungeonAttempts = 3;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muerte") float DungeonExitHoldSeconds = 1.f;  // Mantener G para salir

	// Malla del maniquí (rutas que deja Tools/ImportEngineContent.ps1). Vacías: se ve un cilindro gris.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Aspecto") FSoftObjectPath MeshPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Aspecto") FSoftClassPath AnimClassPath;

protected:
	virtual void BeginPlay() override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void BuildInput();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void JumpPressed();
	void ShiftPressed();
	void ShiftReleased();
	void ToggleLockOn();
	void SwitchTarget(const FInputActionValue& Value);

	void StartDodge();
	void UpdateDodge(float DeltaSeconds);
	void UpdateSprint(float DeltaSeconds);
	void UpdateSpeed();

	bool FindClimbSurface(FHitResult& OutHit) const;
	void TryStartClimb();
	void StartClimb(const FHitResult& Wall);
	void UpdateClimb(float DeltaSeconds);
	void StopClimb(bool bMantle);

	TArray<AActor*> GatherLockTargets() const;
	void UpdateLockOn(float DeltaSeconds);

	void GrantStaminaExperience();
	void AttackPressed();
	void AttackReleased();
	void TogglePanel();
	void StartAttack(const forge::AttackAction& Action, UAnimSequence* Anim);
	void UpdateAttack(float DeltaSeconds);
	void CancelAttack();
	void FaceAttackTarget();
	void SetDashBraking(bool bDash);
	void StartCounterDash();
	AActor* FindGapCloseTarget(double Range) const;
	void PerformHitCheck();
	void StartHitstop(float Seconds, AActor* Other);
	void UpdateHitstop();
	void UpdateCameraShake(float DeltaSeconds);
	void GrantCombatExperience(const forge::HitOutcome& Outcome);
	double SessionTime() const;
	FString ExportMetrics();
	void UpdateExhaustionBreathing(float DeltaSeconds);

	void BlockPressed();
	void BlockReleased();
	void ParryPressed();
	void UpdateDefense(float DeltaSeconds);
	void StartStagger(float Seconds, const FVector& FromDirection);
	void ReturnToIdleState();
	void ApplyAwards(const forge::XpAwards& Awards, const char* Origin);
	void ShowFloatingText(const FVector& Location, const FString& Text, const FLinearColor& Color, float Scale);

	void Die();
	void Respawn();
	void UpdateDeathAndOuting(float DeltaSeconds);
	void UpdateDeathPose(float DeltaSeconds);
	void InteractPressed();
	void ExitPressed();
	void ExitReleased();
	void ExitDungeon();
	void SpawnBag(const FVector& Location);
	void DestroyBag();
	bool IsValidTarget(const AActor* Actor) const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> FollowCamera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	UPROPERTY() TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY() TObjectPtr<UInputAction> MoveAction;
	UPROPERTY() TObjectPtr<UInputAction> LookAction;
	UPROPERTY() TObjectPtr<UInputAction> JumpAction;
	UPROPERTY() TObjectPtr<UInputAction> ShiftAction;
	UPROPERTY() TObjectPtr<UInputAction> LockOnAction;
	UPROPERTY() TObjectPtr<UInputAction> SwitchTargetAction;
	UPROPERTY() TObjectPtr<UInputAction> AttackInputAction;
	UPROPERTY() TObjectPtr<UInputAction> PanelAction;
	UPROPERTY() TObjectPtr<UInputAction> BlockAction;
	UPROPERTY() TObjectPtr<UInputAction> ParryAction;
	UPROPERTY() TObjectPtr<UInputAction> InteractAction;
	UPROPERTY() TObjectPtr<UInputAction> ExitAction;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> ComboAnims;
	UPROPERTY() TObjectPtr<UAnimSequence> ChargedAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> CounterAnim;

	forge::Progression ProgressionModel{forge::defaultProgressionConfig()};
	forge::ExperienceConfig ExperienceSettings;
	forge::AttributeConfig AttributeSettings;
	forge::Stamina StaminaModel;
	double Health = 100.0;

	EForgeMoveState MoveState = EForgeMoveState::Walking;
	FVector2D MoveInput = FVector2D::ZeroVector;
	bool bShiftHeld = false;
	float ShiftHeldTime = 0.f;
	bool bSprinting = false;

	FVector DodgeVelocity = FVector::ZeroVector;
	float DodgeTimeLeft = 0.f;
	float InvulnerableTime = 0.f;

	FVector ClimbNormal = FVector::ZeroVector;
	float ClimbGrabTimeLeft = 0.f;
	bool bClimbableAhead = false;

	float BreathBlend = 0.f;
	float BreathPhase = 0.f;

	TWeakObjectPtr<AActor> LockedTarget;

	// Combate
	forge::WeaponMoveset Moveset = forge::gauntletMoveset();
	forge::ComboTracker Combo;
	forge::Random Rng{20261216};
	forge::MetricsLog Metrics;
	forge::AttackAction CurrentAttack;
	float AttackElapsed = 0.f;
	float CurrentLungeSpeed = 0.f;
	bool bCounterDashPending = false;  // El dash de contraataque termina en uppercut
	TWeakObjectPtr<AActor> CounterTarget;  // Enemigo esquivado a la perfección: destino del acercamiento
	bool bHitDone = false;
	bool bAttackHeld = false;
	float AttackHeldTime = 0.f;
	bool bQueuedLight = false;
	double HitstopEndRealTime = 0.0;
	TArray<TWeakObjectPtr<AActor>> HitstopActors;
	float ShakeStrength = 0.f;
	FVector BaseSocketOffset = FVector::ZeroVector;
	bool bPanelVisible = false;
	TWeakObjectPtr<AActor> LastHitTarget;
	double SessionStartRealTime = 0.0;

	// Defensa
	forge::DefenseState Defense;
	bool bBlockHeld = false;
	float ParryPoseLeft = 0.f;
	float StaggerTimeLeft = 0.f;
	float SinceCombat = 1e6f;

	// Muerte, salida y bolsa
	forge::Expedition Expedition;
	FVector SafePoint = FVector::ZeroVector;
	FRotator SafeRotation = FRotator::ZeroRotator;
	FVector DungeonEntry = FVector::ZeroVector;
	FVector BossDoor = FVector::ZeroVector;
	forge::RespawnPlace PendingRespawn = forge::RespawnPlace::SafePoint;
	float DeathTimeLeft = 0.f;
	float DeathPose = 0.f;
	TArray<FString> DeathSummary;
	TWeakObjectPtr<AForgeLootBag> BagActor;
	bool bExitHeld = false;
	float ExitHeldTime = 0.f;
};

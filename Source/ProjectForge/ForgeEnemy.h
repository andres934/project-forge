// Enemigos con IA del hito 5 (GDD 2.5, 5.4): el saqueador raso (enjambre) y el duelista saqueador (ágil).
// Las decisiones las toma forge::EnemyBrain (núcleo); aquí solo percepción, movimiento, golpes y aspecto gris.
// Fichas de ataque: el director de combate del modo de juego limita cuántos atacan a la vez.
// Todas las cifras vienen de DefaultGame.ini (una sección por tipo de enemigo).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"

#include "ForgeCombatant.h"
#include "forge/Enemy.h"

#include "ForgeEnemy.generated.h"

class UStaticMeshComponent;
class USceneComponent;
class UMaterialInstanceDynamic;
class UAnimSequence;
class AForgeCharacter;

UCLASS(Abstract, Config = Game)
class PROJECTFORGE_API AForgeEnemy : public ACharacter, public IForgeCombatant
{
	GENERATED_BODY()

public:
	AForgeEnemy();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- IForgeCombatant ----
	virtual void ReceiveHit(const forge::HitOutcome& Outcome, const FVector& FromDirection) override;
	virtual void ReceiveParry(double BreakImpact, const FVector& FromDirection) override;
	virtual void ApplyKnock(const FVector& Velocity) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual double GetHealth() const override { return Brain.health(); }
	virtual double GetMaxHealth() const override { return Brain.maxHealth(); }
	virtual const forge::BreakMeter& GetBreak() const override { return Brain.breakMeter(); }
	virtual int32 GetLevel() const override { return Level; }
	virtual FString GetCombatantName() const override { return DisplayName; }
	virtual bool IsAlive() const override { return Brain.alive(); }
	virtual bool IsTelegraphing() const override { return Brain.telegraphing(); }
	virtual bool IsCurrentUnblockable() const override { return Brain.telegraphing() && Brain.currentKind() == 'I'; }
	virtual bool IsCurrentFast() const override { return Brain.telegraphing() && Brain.currentKind() == 'R'; }
	virtual float GetTelegraphFraction() const override { return static_cast<float>(Brain.telegraphFraction()); }
	virtual bool IsAlerting() const override { return Brain.mode() == forge::EnemyMode::Alert; }
	virtual FString GetDebugState() const override;

	// Un aliado cercano ha detectado al jugador.
	void AlertFromAlly() { if (bAIEnabled) Brain.alert(); }
	// Vuelve a su puesto entero (panel de pruebas o reaparición normal).
	void Respawn();
	void SetAIEnabled(bool bEnabled);
	bool HoldsToken() const;

	// ---- Ajustes (Config/DefaultGame.ini) ----
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") FString DisplayName = TEXT("Enemigo");
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") int32 Level = 1;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") int32 Tier = 1;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float MaxHealth = 120.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float BreakMaximum = 80.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float BreakResistance = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float VulnerableSeconds = 2.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float Stability = 25.f;          // Impacto que lo tambalea
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float StaggerSeconds = 0.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float StaggerImmunity = 1.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float ParriedStun = 1.2f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float StaggerPush = 300.f;       // Retroceso al tambalearse
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float AirGravityScale = 0.55f;   // Lanzado al aire: cae despacio para seguir el combo

	// Percepción y persecución (2.5).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float SightRange = 1800.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float SightHalfAngle = 70.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float HearingRange = 450.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float SprintHearingMultiplier = 2.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float AlertTime = 0.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float LoseTime = 5.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float AllyAlertRadius = 1500.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float EngageRange = 420.f;    // Radio al que rodea sin ficha
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float AttackRange = 190.f;    // Empieza el combo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float ApproachTimeout = 4.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float StrikeGap = 0.25f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float RecoverTime = 1.4f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") int32 TokenCost = 1;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") bool bFlanks = false;         // Busca la espalda (duelista)
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float CircleSwitchSeconds = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float OutOfCombatDelay = 5.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|IA") float RegenFraction = 0.02f;

	// Golpes: combos separados por «|» (N normal, R rápido, I imparable); se elige uno al azar.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") FString Combos = TEXT("N");
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float NormalTelegraph = 0.9f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float NormalDamage = 9.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float NormalImpact = 20.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float FastTelegraph = 0.45f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float FastDamage = 6.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float FastImpact = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float UnblockableTelegraph = 1.2f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float UnblockableDamage = 20.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float UnblockableImpact = 60.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float AttackReach = 190.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float AttackHalfAngle = 70.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float AimLockTime = 0.3f;  // s finales del aviso sin girarse
	// Aspecto del aviso: parte del aviso en que sube el arma (el resto la mantiene arriba) y duración del golpe hacia abajo.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float RaiseShare = 0.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Ataque") float SwingTime = 0.12f;

	// Movimiento (cm/s y grados/s).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Movimiento") float RunSpeed = 450.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Movimiento") float CircleSpeed = 160.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Movimiento") float WalkSpeed = 220.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Movimiento") float TurnRate = 360.f;

	// Botín provisional (hasta el hito 8, el botín depende del equipo que lleva) y reaparición (5.1).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Botin") FString DropMaterial = TEXT("Restos de bronce");
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Botin") int32 DropCount = 1;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Botin") float RespawnSeconds = 90.f;      // s de juego jugado
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Botin") float RespawnMinDistance = 3000.f; // Nunca a la vista

	// Aspecto gris provisional.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FLinearColor BodyColor = FLinearColor(0.45f, 0.35f, 0.25f);
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float BodyWidth = 0.7f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float WeaponLength = 80.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float WeaponThickness = 0.18f;
	// Maniquí de Epic teñido con BodyColor (rutas que deja Tools/ImportEngineContent.ps1). Vacías o sin importar:
	// cuerpo de cilindro y esfera. Los colores de aviso funcionan igual en los dos casos.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FSoftObjectPath MeshPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FSoftClassPath AnimClassPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float MeshScale = 1.f;  // 1 = 1,80 m
	// Animaciones (con maniquí). Ataques: «tipo|ruta|fracción del contacto», tipo N normal, R rápido, I imparable;
	// la animación se estira para que el contacto caiga justo al acabar el aviso (la preparación lenta es el aviso).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") TArray<FString> AttackAnims;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") TArray<FSoftObjectPath> HitReactAnimPaths;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") FSoftObjectPath StunAnimPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") FSoftObjectPath DeathAnimPath;
	// Con maniquí el arma va en la mano derecha (postura por los nudillos) en vez de colgar del hombro.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") bool bWeaponInHand = true;

private:
	void BuildBrain();
	forge::EnemyPerception Perceive(const AForgeCharacter* Hero) const;
	void Steer(const forge::EnemyCommand& Command, const AForgeCharacter* Hero, float DeltaSeconds);
	void Face(const forge::EnemyCommand& Command, const AForgeCharacter* Hero, float DeltaSeconds);
	void Strike(const forge::EnemyStrike& Spec, AForgeCharacter* Hero);
	void AlertAllies();
	void Die();
	void UpdateDeath(float DeltaSeconds);
	bool IsHomeVisibleToPlayer() const;
	void UpdateVisuals(float DeltaSeconds);
	void SetColor(const FLinearColor& Color);
	bool UseMannequin();
	void LoadAnimations();
	void PlayAnim(UAnimSequence* Anim, float Rate, float BlendIn = 0.08f);
	void UpdateAnimations();
	UAnimSequence* PickAttackAnim(char Kind, float& OutContact) const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Visual;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> ArmPivot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Weapon;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> WeaponMaterial;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> LoadedAttackAnims;
	TArray<char> AttackAnimKinds;
	TArray<float> AttackAnimContacts;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> HitReactAnims;
	UPROPERTY() TObjectPtr<UAnimSequence> StunAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> DeathAnim;
	bool bHasMannequin = false;
	bool bWeaponOnHand = false;
	forge::EnemyMode LastAnimMode = forge::EnemyMode::Idle;
	bool bSwingStarted = false;  // Ya suena la animación del golpe en curso
	int32 AttackAnimCursor = 0;

	forge::EnemyBrain Brain;
	int32 EnemyId = 0;
	bool bAIEnabled = true;
	FVector Home = FVector::ZeroVector;
	float HomeYaw = 0.f;
	float FacingYaw = 0.f;
	float ArmPitch = -60.f;
	float CircleSign = 1.f;
	float CircleTimer = 0.f;
	float DeadTime = 0.f;
	float DeathLean = 0.f;
	FVector2D Tilt = FVector2D::ZeroVector;
	FVector2D TiltVelocity = FVector2D::ZeroVector;
	forge::EnemyMode LastMode = forge::EnemyMode::Idle;
};

// Saqueador raso: enjambre débil, golpes lentos y sueltos; va en grupos de 4–6 (5.4).
UCLASS(Config = Game)
class PROJECTFORGE_API AForgeRaider : public AForgeEnemy
{
	GENERATED_BODY()
public:
	AForgeRaider();
};

// Duelista saqueador: ágil, espada, combos cortos y rápidos; flanquea y busca la espalda (5.4).
UCLASS(Config = Game)
class PROJECTFORGE_API AForgeDuelist : public AForgeEnemy
{
	GENERATED_BODY()
public:
	AForgeDuelist();
};

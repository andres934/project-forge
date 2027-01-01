// Enemigos con IA (GDD 2.5, 5.4). Hito 5: saqueador raso (enjambre) y duelista saqueador (ágil). Hito 8: el resto
// del plantel (rompemuros, lanzador de jabalinas, jabalí acorazado, lobo de la estepa, ciervo y larva de anomalía),
// élites con rasgos (5.3) y botín según el equipo que llevan (3.8).
// Las decisiones las toma forge::EnemyBrain (núcleo); aquí solo percepción, movimiento, golpes y aspecto gris.
// Los humanoides usan el maniquí teñido con animaciones de ataque propias (Tools/Editor/enemy_anims.py); las
// criaturas son formas grises con animación procedural propia (patas, cabeza, segmentos).
// Fichas de ataque: el director de combate del modo de juego limita cuántos atacan a la vez.
// Todas las cifras vienen de DefaultGame.ini (una sección por tipo de enemigo).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"

#include "ForgeAsh.h"
#include "ForgeCombatant.h"
#include "ForgeCreatureVisual.h"
#include "ForgeOutfitVisual.h"
#include "forge/Defense.h"
#include "forge/Enemy.h"
#include "forge/EnemySounds.h"

#include "ForgeEnemy.generated.h"

class AForgeFeel;
class UCapsuleComponent;
class UAudioComponent;
class UStaticMeshComponent;
class USceneComponent;
class UMaterialInstanceDynamic;
class UAnimSequence;
class UAnimMontage;
class AForgeCharacter;
class AForgeEnemyCamp;

// Colores de aviso y de estado, los mismos para todos los enemigos y el jefe.
namespace ForgeSignal
{
const FLinearColor Warn(1.f, 0.2f, 0.f);         // Golpe normal: naranja (en lineal: con 0.55 se veía dorado, casi como el rápido)
const FLinearColor Fast(1.f, 0.9f, 0.1f);        // Golpe rápido: amarillo
const FLinearColor Unblock(1.f, 0.05f, 0.05f);   // Imparable: rojo que parpadea
const FLinearColor Stun(0.6f, 0.3f, 0.9f);       // Tambaleo o desviado por parry
const FLinearColor Broken(0.4f, 0.8f, 1.f);      // Ruptura: vulnerable
const FLinearColor Dead(0.12f, 0.12f, 0.12f);
} // namespace ForgeSignal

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
	virtual void ApplyKnock(const FVector& Velocity, bool bKnockdown = false) override;
	virtual void Shudder(float Seconds, const FVector& Direction) override;
	virtual bool IsNotable() const override { return bElite; }
	virtual bool IsFighting() const override;
	virtual forge::HitMaterial GetHitMaterial() const override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual double GetHealth() const override { return Brain.health(); }
	virtual double GetMaxHealth() const override { return Brain.maxHealth(); }
	virtual const forge::BreakMeter& GetBreak() const override { return Brain.breakMeter(); }
	virtual int32 GetLevel() const override { return Brain.config().level; }
	virtual FString GetCombatantName() const override;
	virtual bool IsAlive() const override { return Brain.alive(); }
	virtual bool IsTelegraphing() const override { return Brain.telegraphing(); }
	virtual bool IsCurrentUnblockable() const override { return Brain.telegraphing() && (Brain.currentKind() == 'I' || Brain.currentKind() == 'C'); }
	virtual bool IsCurrentFast() const override { return Brain.telegraphing() && Brain.currentKind() == 'R'; }
	virtual float GetTelegraphFraction() const override { return static_cast<float>(Brain.telegraphFraction()); }
	virtual bool IsAlerting() const override { return Brain.mode() == forge::EnemyMode::Alert; }
	virtual float GetBulk(const FVector& From) const override;
	virtual float GetAimHeight(const FVector& From) const override;
	virtual FString GetDebugState() const override;

	// Un aliado cercano ha detectado al jugador.
	void AlertFromAlly() { if (bAIEnabled && !bDormant) Brain.alert(); }
	// Vuelve a su puesto entero (panel de pruebas o reaparición normal).
	virtual void Respawn();
	virtual void SetAIEnabled(bool bEnabled);
	bool HoldsToken() const;
	// Campamentos (hito 8): el campamento decide cuándo reaparece; dormido = oculto y sin IA hasta su oleada.
	void SetCamp(AForgeEnemyCamp* InCamp);
	virtual void SetDormant(bool bInDormant);
	bool IsDormant() const { return bDormant; }
	// Mazmorra (hito 13): nunca reaparece por su cuenta; decide AForgeDungeon.
	void SetManagedRespawn(bool bManaged) { bManagedRespawn = bManaged; }
	bool HasManagedRespawn() const { return bManagedRespawn; }
	bool IsElite() const { return bElite; }
	bool IsWarlord() const { return Brain.config().warlord; }
	bool IsFauna() const { return Brain.config().temperament != forge::Temperament::Aggressive; }
	FString GetFaction() const { return Faction; }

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
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float BodyThrowSeconds = 0.6f;   // Lo que tarda en frenarse un cuerpo rematado
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float AirGravityScale = 0.55f;   // Lanzado al aire: cae despacio para seguir el combo
	// Peso (1 = saqueador raso; forge::weightResponse): lo que lo mueven los empujones y lanzamientos y lo que acusa cada golpe.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float BodyWeight = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float LandSeconds = 0.35f;      // En recomponerse al caer de un lanzamiento
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo") float KnockdownSeconds = 0.9f;  // En levantarse tras un remate que lo tumba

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

	// Botín según el equipo que lleva (3.8, hito 8): una línea por pieza, «Pieza = objeto:mín-máx:probabilidad ; …»
	// (formato en forge/Loot.h). Sin equipo apuntado se usa el botín simple DropMaterial × DropCount.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Botin") TArray<FString> Equipment;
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
	// La copia con UForgeAnimInstance (create_forge_abp.py): permite cerrar la mano sobre el arma. Si falta, AnimClassPath.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FSoftClassPath ForgeAnimClassPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float MeshScale = 1.f;  // 1 = 1,80 m
	// Ropa sobre el maniquí (forge/EnemyOutfit.h): Saqueador, Lanzador, Duelista, Rompemuros, Caudillo o vacío. Con ella el
	// arma es la del modelo, no el cubo. OutfitColors cambia sus colores: «pieza|RRGGBB» (capucha, tunica, piedra…).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FString Outfit;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FString WarlordOutfit;  // La del élite con el rasgo Caudillo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") TArray<FString> OutfitColors;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FString SkinColor;   // Brazos (RRGGBB); vacío = el de su ropa
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FString PantsColor;  // Piernas; igual
	// Al morir se deshace en ceniza (ForgeAsh.h). AshSeconds 0 = desaparece sin más, como antes.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float AshDelay = 1.3f;     // s desde que muere: el tiempo de caer
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float AshSeconds = 2.8f;   // s en deshacerse entero
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") int32 AshFlakes = 260;     // Puntos del cuerpo que sueltan ceniza
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float AshGrain = 13.f;     // cm de los trozos que se desprenden
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FString AshEffect = TEXT("ceniza");  // «ceniza_clara» en sitios oscuros
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float DressedDeathLift = 13.f;  // cm: tumbado sobre lo que lleva a la espalda
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FVector AshWind = FVector(0.75, 0.6, 0.3);
	// Animaciones (con maniquí). Ataques: «tipo|ruta|fracción del contacto», tipo N normal, R rápido, I imparable;
	// la animación se estira para que el contacto caiga justo al acabar el aviso (la preparación lenta es el aviso).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") TArray<FString> AttackAnims;
	// Según de dónde viene el golpe: delante, detrás, izquierda, derecha. Con ocho, las cuatro últimas son para los golpes fuertes.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") TArray<FSoftObjectPath> HitReactAnimPaths;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") float StrongHitImpact = 30.f;  // Impacto, ya con su peso, desde el que es fuerte
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") FSoftObjectPath StunAnimPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") float StunLoopStart = 0.6f;  // s desde los que se repite mientras siga roto
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") FSoftObjectPath LaunchAnimPath;  // Por el aire
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") FSoftObjectPath GetUpAnimPath;   // Al caer: empieza tumbado
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") float GetUpFrom = 0.34f;         // s por los que empieza si no fue un remate
	// Con animaciones de reacción, parte de la inclinación de antes que conserva el cuerpo entero.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") float HitTiltShare = 0.35f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") float ShudderDistance = 3.5f;    // cm que tiembla en la micro-pausa
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") FSoftObjectPath DeathAnimPath;
	// Con maniquí el arma va en la mano derecha (postura por los nudillos) en vez de colgar del hombro.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Animacion") bool bWeaponInHand = true;

	// ---- Plantel (hito 8) ----
	// Bando: solo avisa a los aliados de su bando (los ciervos no despiertan a los jabalíes).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") FString Faction = TEXT("Saqueadores");
	// Agresivo | Territorial (solo si invades su terreno) | Huidizo (fauna neutral: huye y nunca ataca).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") FString Temperament = TEXT("Agresivo");
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float TerritoryRadius = 1500.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float TerritoryLeash = 1.4f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float FleeSeconds = 4.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float FleeSpeed = 650.f;
	// Tirador: sus golpes son proyectiles (jabalinas); retrocede si te acercas a menos de RetreatRange.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") bool bRanged = false;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float RetreatRange = 0.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float ProjectileSpeed = 2200.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float ProjectileMaxRange = 2600.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float ProjectileAimLead = 0.5f;  // 0 = apunta donde estás; 1 = adelanta todo tu movimiento
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float ProjectileHitRadius = 45.f;
	// Carga imparable en línea recta (C en los combos): aviso parado, embestida a ChargeSpeed durante ChargeSeconds.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float ChargeTelegraph = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float ChargeDamage = 30.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float ChargeImpact = 70.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float ChargeSeconds = 0.9f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float ChargeSpeed = 1300.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float ChargeHitRadius = 70.f;  // Además de las dos cápsulas
	// Golpe al suelo: los imparables dan en todas direcciones hasta AreaReach (rompemuros).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") bool bUnblockableArea = false;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Plantel") float AreaReach = 320.f;
	// Élites (5.3): los marca el campamento por ejemplar. Rasgos separados por comas, con su nombre en español.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Elite") bool bElite = false;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Elite") FString EliteTraits;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Elite") float EliteScale = 1.12f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Elite") float WarlordRadius = 1500.f;  // Caudillo: anima a los de su bando en este radio
	// Cuerpo: Humano (maniquí o cilindro) | Cuadrupedo | Larva. Medidas en cm.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FString BodyShape = TEXT("Humano");
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float CapsuleRadius = 40.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float CapsuleHalfHeight = 90.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FVector CreatureSize = FVector(120.f, 50.f, 55.f);  // Tronco: largo, ancho, alto
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float CreatureLegLength = 45.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float CreatureHeadSize = 34.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float CreatureStride = 90.f;  // cm por ciclo de paso
	// Colmillos | Astas | Orejas | (vacío)
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FString CreatureExtra;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") int32 LarvaSegments = 4;
	// Modelo de forge/CreatureModel.h: Lobo, Jabali, Ciervo, Larva o vacío (formas grises con las medidas de arriba).
	// OutfitColors también vale para sus colores: pelo, oscuro, claro, placa, musgo…
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") FString CreatureModel;
	// cm que el puño entra en el cuerpo de un animal: cuánto más cerca de su morro se planta el jugador
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float LongBodyContact = 6.f;
	// Embestida de un animal que ya ha chocado: cm que quedan entre su morro y el centro del jugador al frenarse
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float ChargeStopGap = 40.f;
	// Rapidez (1/s) con la que un animal o una larva se inclina con el suelo que pisa. 0 = siempre horizontal
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Enemigo|Aspecto") float SlopeTiltRate = 10.f;

protected:
	virtual void BuildBrain();
	forge::EnemyPerception Perceive(const AForgeCharacter* Hero) const;
	void Steer(const forge::EnemyCommand& Command, const AForgeCharacter* Hero, float DeltaSeconds);
	void Face(const forge::EnemyCommand& Command, const AForgeCharacter* Hero, float DeltaSeconds);
	void Strike(const forge::EnemyStrike& Spec, AForgeCharacter* Hero);
	void AlertAllies();
	void Die();
	void UpdateToken(bool bWants, int32 Cost);  // Pide o suelta su ficha de ataque
	void UpdateDeath(float DeltaSeconds);
	void SlideBody(float DeltaSeconds);
	void DropBody(float DeltaSeconds);
	void LayWeaponDown();
	bool IsHomeVisibleToPlayer() const;
	void UpdateVisuals(float DeltaSeconds);
	void SetColor(const FLinearColor& Color);
	bool UseMannequin();
	void DressUp();
	void SetGrip(bool bClosed);  // Dedos cerrados sobre el arma
	void SetDressedSignal(const FLinearColor& Color, float Strength);
	void LoadAnimations();
	UAnimMontage* PlayAnim(UAnimSequence* Anim, float Rate, float BlendIn = 0.08f, float StartAt = 0.f);
	void PlayHitReact(const FVector& Local, double Impact, bool bStrong);
	void StopStunAnim();
	void UpdateAnimations();
	UAnimSequence* PickAttackAnim(char Kind, float& OutContact) const;
	// Hito 8.
	virtual void ApplyBodyShape();
	UStaticMeshComponent* AddPart(USceneComponent* Parent, UStaticMesh* Mesh, const FVector& Location, const FVector& Size);
	void UpdateCreaturePose(float DeltaSeconds);
	void UpdateSlope(float DeltaSeconds);
	void ThrowProjectile(const forge::EnemyStrike& Spec, AForgeCharacter* Hero);
	void UpdateCharge(AForgeCharacter* Hero);
	void UpdateRally(float DeltaSeconds);
	void GiveLoot();
	// Efectos y sonidos: silbido, estela del arma, aviso imparable, pisadas y polvo de la embestida (solo aspecto).
	void UpdateFeel(float DeltaSeconds);
	void FeelSteps(AForgeFeel& Feel, float DeltaSeconds, float Speed);
	void Speak(const forge::SoundPlay& Line);
	std::string HitSoundId() const;  // Lo que oye el jugador cuando este enemigo le alcanza
	FVector FeetPoint() const;
	forge::IncomingAttack MakeAttack(const forge::EnemyStrike& Spec) const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Visual;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> ArmPivot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Weapon;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> WeaponMaterial;
	UPROPERTY() FForgeOutfitVisual OutfitVisual;
	UPROPERTY() FForgeCreatureVisual CreatureVisual;
	UPROPERTY() TObjectPtr<UCapsuleComponent> LongHit;  // Zona de golpe de la grupa al morro (solo animales)
	FTransform LongHitRest;             // La misma, en llano y desde los pies
	forge::LongBody LongBody;
	forge::LongBody TiltedBody;         // LongBody con la inclinación de ahora
	FVector SlopeNormal = FVector::UpVector;  // Suelo que pisa, suavizado
	FQuat SlopeTurn = FQuat::Identity;  // Lo que gira el cuerpo para seguirlo
	float SlopeDrop = 0.f;              // cm que la cápsula queda por encima del suelo en cuesta
	forge::CreatureState CreatureMood;  // Suavizado entre fotogramas
	forge::CreatureState LastMood;      // El del fotograma anterior: dice qué patas acaban de pisar
	forge::CreatureKind Species = forge::CreatureKind::Wolf;  // Solo cuenta con CreatureVisual construido
	forge::CreatureVoice Voice;
	TWeakObjectPtr<UAudioComponent> Speaking;
	forge::Footfall Footfalls[2];
	UPROPERTY() FForgeAsh Ash;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> LimbMaterials;  // Con ropa: una por ranura del maniquí
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> LoadedAttackAnims;
	TArray<char> AttackAnimKinds;
	TArray<float> AttackAnimContacts;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> HitReactAnims;
	UPROPERTY() TObjectPtr<UAnimSequence> StunAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> DeathAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> LaunchAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> GetUpAnim;
	TWeakObjectPtr<UAnimMontage> StunMontage;
	bool bStaggerShown = false;  // El tambaleo en curso ya lo cuenta la reacción al golpe
	bool bHasMannequin = false;
	bool bWeaponOnHand = false;
	bool bOwnEliteLook = false;  // Su ropa ya dice que es élite (el estandarte del Caudillo): sin cono dorado
	FTransform WeaponGrip;  // El arma en la mano, para devolverla al reaparecer
	forge::EnemyMode LastAnimMode = forge::EnemyMode::Idle;
	bool bSwingStarted = false;  // Ya suena la animación del golpe en curso
	int32 AttackAnimCursor = 0;

	// Cuerpo de criatura (hito 8): piezas creadas al empezar según BodyShape.
	UPROPERTY() TObjectPtr<USceneComponent> CreatureRoot;
	UPROPERTY() TObjectPtr<USceneComponent> CreatureHeadPivot;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> CreatureLegs;      // Pivotes en la cadera/hombro
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> CreatureSegments;  // Larva: de la cabeza a la cola
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> CreatureParts;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> EliteMark;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> EliteMaterial;
	bool bQuadruped = false;
	bool bLarva = false;
	float GaitPhase = 0.f;
	float HeadLunge = 0.f;    // 1 = cabeza (o larva) lanzada hacia delante al golpear; baja sola
	bool bWhooshed = false;       // El golpe en curso ya ha silbado
	bool bWarned = false;         // …y, si es imparable, ya ha avisado
	float SwingTrailLeft = 0.f;   // s que el arma sigue dejando estela tras el golpe
	bool bTrailKnown = false;
	FVector TrailTip = FVector::ZeroVector;
	float StrideWalked = 0.f;     // cm desde la última pisada
	float ChargeDustTimer = 0.f;
	FVector ChargeDir = FVector::ForwardVector;
	bool bChargeHit = false;
	float RallyTimer = 0.f;
	FString TraitLabel;

	UPROPERTY() TObjectPtr<UStaticMesh> CubeMeshRef;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMeshRef;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMeshRef;
	UPROPERTY() TObjectPtr<UStaticMesh> ConeMeshRef;

	TWeakObjectPtr<AForgeEnemyCamp> Camp;
	bool bDormant = false;
	bool bManagedRespawn = false;
	float ProjectileHideLeft = 0.f;  // Tras lanzar, la jabalina de la mano no se ve un momento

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
	float DeadFall = -1.f;        // cm/s con los que cae un cuerpo que murió en el aire; negativo: ya está en el suelo
	double ShudderStart = -1.0;   // Tiempo real
	float ShudderSeconds = 0.f;
	FVector ShudderAxis = FVector::ForwardVector;  // En ejes del actor
	FVector ShudderOffset = FVector::ZeroVector;
	FVector BodyThrow = FVector::ZeroVector;  // cm/s: el remate que lo mató lo manda por el suelo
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

// ---- Plantel del hito 8 (GDD 5.4) ----

// Rompemuros: bruto saqueador con armadura pesada y guanteletes grandes; golpes al suelo imparables en área.
UCLASS(Config = Game)
class PROJECTFORGE_API AForgeWallbreaker : public AForgeEnemy
{
	GENERATED_BODY()
public:
	AForgeWallbreaker();
};

// Lanzador de jabalinas: tirador saqueador; mantiene la distancia y retrocede si te acercas.
UCLASS(Config = Game)
class PROJECTFORGE_API AForgeJavelineer : public AForgeEnemy
{
	GENERATED_BODY()
public:
	AForgeJavelineer();
};

// Jabalí acorazado: bruto territorial; carga imparable en línea recta si invades su terreno.
UCLASS(Config = Game)
class PROJECTFORGE_API AForgeBoar : public AForgeEnemy
{
	GENERATED_BODY()
public:
	AForgeBoar();
};

// Lobo de la estepa: ágil cazador en manadas de 3; uno distrae de frente y los otros flanquean.
UCLASS(Config = Game)
class PROJECTFORGE_API AForgeWolf : public AForgeEnemy
{
	GENERATED_BODY()
public:
	AForgeWolf();
};

// Ciervo: fauna neutral; huye y no ataca (desuello desde MVP1.1).
UCLASS(Config = Game)
class PROJECTFORGE_API AForgeDeer : public AForgeEnemy
{
	GENERATED_BODY()
public:
	AForgeDeer();
};

// Larva de anomalía: enjambre que sale en oleadas junto a la grieta de la mazmorra.
UCLASS(Config = Game)
class PROJECTFORGE_API AForgeLarva : public AForgeEnemy
{
	GENERATED_BODY()
public:
	AForgeLarva();
};

#include "ForgeEnemy.h"

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ForgeAnimInstance.h"
#include "ForgeCharacter.h"
#include "ForgeEnemyCamp.h"
#include "ForgeEnemyProjectile.h"
#include "ForgeFeel.h"
#include "ForgeGameMode.h"
#include "ForgeHandPose.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

#include "forge/Defense.h"
#include "forge/Loot.h"

namespace
{
const FName ColorParam(TEXT("Color"));
const FName LockOnTag(TEXT("Fijable"));
const FLinearColor EliteColor(1.f, 0.8f, 0.15f);       // Marca de élite: dorado
int32 NextEnemyId = 1;

forge::Temperament ParseTemperament(const FString& Text)
{
	const FString T = Text.TrimStartAndEnd().ToLower();
	if (T.StartsWith(TEXT("terr"))) return forge::Temperament::Territorial;
	if (T.StartsWith(TEXT("huid")) || T.StartsWith(TEXT("skit"))) return forge::Temperament::Skittish;
	return forge::Temperament::Aggressive;
}

forge::AttackDirector* GetDirector(const UObject* Context)
{
	if (AForgeGameMode* Mode = Cast<AForgeGameMode>(UGameplayStatics::GetGameMode(Context)))
	{
		return &Mode->GetDirector();
	}
	return nullptr;
}
} // namespace

AForgeEnemy::AForgeEnemy()
{
	PrimaryActorTick.bCanEverTick = true;
	Tags.Add(LockOnTag);
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	GetCapsuleComponent()->InitCapsuleSize(40.f, 90.f);
	// La cámara del jugador no choca con los enemigos (evita tirones al pelear rodeado).
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;
	Move->MaxWalkSpeed = 450.f;
	Move->BrakingDecelerationWalking = 1500.f;

	// Cuerpo gris provisional; todo cuelga de Visual para poder inclinarlo sin tocar la cápsula.
	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(RootComponent);
	Visual->SetRelativeLocation(FVector(0.f, 0.f, -90.f));  // Pies
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Visual);
	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Visual);
	ArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ArmPivot"));
	ArmPivot->SetupAttachment(Visual);
	ArmPivot->SetRelativeLocation(FVector(10.f, 32.f, 135.f));  // Hombro derecho
	Weapon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Weapon"));
	Weapon->SetupAttachment(ArmPivot);
	for (UStaticMeshComponent* Part : {Body.Get(), Head.Get(), Weapon.Get()})
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
	}
	// La malla esquelética (maniquí, si está configurado) también cuelga de Visual para inclinarse y caer igual.
	// El maniquí mira hacia +Y: se gira -90° para que mire hacia delante. Sin colisión: los golpes usan la cápsula.
	GetMesh()->SetupAttachment(Visual);
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CubeMeshRef = Cube.Object;
	SphereMeshRef = Sphere.Object;
	CylinderMeshRef = Cylinder.Object;
	ConeMeshRef = Cone.Object;
	if (Cylinder.Succeeded())
	{
		Body->SetStaticMesh(Cylinder.Object);
	}
	if (Sphere.Succeeded())
	{
		Head->SetStaticMesh(Sphere.Object);
	}
	if (Cube.Succeeded())
	{
		Weapon->SetStaticMesh(Cube.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Body->SetMaterial(0, ShapeMaterial.Object);
		Head->SetMaterial(0, ShapeMaterial.Object);
		Weapon->SetMaterial(0, ShapeMaterial.Object);
	}
}

void AForgeEnemy::BeginPlay()
{
	Super::BeginPlay();
	EnemyId = NextEnemyId++;
	Home = GetActorLocation();
	HomeYaw = GetActorRotation().Yaw;
	FacingYaw = HomeYaw;
	CircleSign = (EnemyId % 2 == 0) ? 1.f : -1.f;
	CircleTimer = CircleSwitchSeconds * (0.5f + 0.1f * (EnemyId % 5));
	BuildBrain();

	// Proporciones a partir de los ajustes: cuerpo de 160 cm, cabeza encima y arma en la mano derecha.
	Body->SetRelativeLocation(FVector(0.f, 0.f, 80.f));
	Body->SetRelativeScale3D(FVector(BodyWidth, BodyWidth, 1.6f));
	Head->SetRelativeLocation(FVector(0.f, 0.f, 172.f));
	Head->SetRelativeScale3D(FVector(0.38f));
	Weapon->SetRelativeLocation(FVector(WeaponLength * 0.5f, 0.f, 0.f));
	Weapon->SetRelativeScale3D(FVector(WeaponLength / 100.f, WeaponThickness, FMath::Max(0.06f, WeaponThickness * 0.8f)));

	if (UMaterialInterface* Base = Body->GetMaterial(0))
	{
		BodyMaterial = UMaterialInstanceDynamic::Create(Base, this);
		Body->SetMaterial(0, BodyMaterial);
		Head->SetMaterial(0, BodyMaterial);
		WeaponMaterial = UMaterialInstanceDynamic::Create(Base, this);
		Weapon->SetMaterial(0, WeaponMaterial);
	}
	if (UseMannequin() && BodyMaterial)
	{
		// El material de las formas básicas no vale para mallas con esqueleto (saldría el gris del motor): M_Ropa sí.
		if (UMaterialInterface* Cloth = FForgeOutfitVisual::LoadCloth())
		{
			BodyMaterial = UMaterialInstanceDynamic::Create(Cloth, this);
			BodyMaterial->SetScalarParameterValue(TEXT("Detalle"), 0.f);
		}
		// Todas las ranuras del maniquí con el mismo material de color: así el aviso (naranja, amarillo, rojo)
		// se lee en todo el cuerpo igual que en el cilindro.
		for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
		{
			GetMesh()->SetMaterial(Slot, BodyMaterial);
		}
	}
	ApplyBodyShape();
	SetColor(BodyColor);
	DressUp();
}

void AForgeEnemy::EndPlay(const EEndPlayReason::Type Reason)
{
	if (forge::AttackDirector* Director = GetDirector(this))
	{
		Director->release(EnemyId);
	}
	Super::EndPlay(Reason);
}

void AForgeEnemy::BuildBrain()
{
	forge::EnemyConfig C;
	C.temperament = ParseTemperament(Temperament);
	C.territoryRadius = TerritoryRadius;
	C.territoryLeash = TerritoryLeash;
	C.fleeSeconds = FleeSeconds;
	C.ranged = bRanged;
	C.retreatRange = RetreatRange;
	C.charge = {ChargeTelegraph, ChargeDamage, ChargeImpact};
	C.chargeSeconds = ChargeSeconds;
	C.maxHealth = MaxHealth;
	C.level = Level;
	C.tier = Tier;
	C.breakConfig.maximum = BreakMaximum;
	C.breakConfig.resistance = BreakResistance;
	C.breakConfig.vulnerableSeconds = VulnerableSeconds;
	C.stability = Stability;
	C.staggerSeconds = StaggerSeconds;
	C.staggerImmunity = StaggerImmunity;
	C.weight = BodyWeight;
	C.landSeconds = LandSeconds;
	C.knockdownSeconds = KnockdownSeconds;
	C.parriedStun = ParriedStun;
	C.alertTime = AlertTime;
	C.loseTime = LoseTime;
	C.engageRange = EngageRange;
	C.attackRange = AttackRange;
	C.approachTimeout = ApproachTimeout;
	C.strikeGap = StrikeGap;
	C.recoverTime = RecoverTime;
	C.tokenCost = TokenCost;
	C.normal = {NormalTelegraph, NormalDamage, NormalImpact};
	C.fast = {FastTelegraph, FastDamage, FastImpact};
	C.unblockable = {UnblockableTelegraph, UnblockableDamage, UnblockableImpact};
	C.outOfCombatDelay = OutOfCombatDelay;
	C.regenFraction = RegenFraction;
	C.combos.clear();
	TArray<FString> Parts;
	Combos.ParseIntoArray(Parts, TEXT("|"), true);
	for (const FString& Part : Parts)
	{
		C.combos.push_back(TCHAR_TO_UTF8(*Part.TrimStartAndEnd().ToUpper()));
	}
	if (C.combos.empty())
	{
		C.combos.push_back("N");
	}
	// Élite (5.3): normal mejorado con 1–2 rasgos visibles.
	TraitLabel.Reset();
	if (bElite)
	{
		std::vector<forge::EliteTrait> Traits;
		TArray<FString> Names;
		EliteTraits.ParseIntoArray(Names, TEXT(","), true);
		for (const FString& Name : Names)
		{
			forge::EliteTrait Trait;
			if (forge::parseEliteTrait(TCHAR_TO_UTF8(*Name.TrimStartAndEnd()), Trait))
			{
				Traits.push_back(Trait);
				TraitLabel += (TraitLabel.IsEmpty() ? TEXT("") : TEXT(", ")) + FString(UTF8_TO_TCHAR(forge::eliteTraitName(Trait)));
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("[Forge] Rasgo de elite desconocido: %s"), *Name);
			}
		}
		forge::EliteConfig Elite;
		if (const AForgeGameMode* Mode = Cast<AForgeGameMode>(UGameplayStatics::GetGameMode(this)))
		{
			Elite = Mode->GetEliteConfig();
		}
		C = forge::makeElite(C, Traits, Elite);
	}
	Brain = forge::EnemyBrain(C, 7919ull * static_cast<uint64>(EnemyId) + 17ull);
}

FString AForgeEnemy::GetCombatantName() const
{
	if (!bElite)
	{
		return DisplayName;
	}
	return TraitLabel.IsEmpty() ? DisplayName + TEXT(" (elite)") : FString::Printf(TEXT("%s (elite: %s)"), *DisplayName, *TraitLabel);
}

void AForgeEnemy::SetCamp(AForgeEnemyCamp* InCamp)
{
	Camp = InCamp;
}

void AForgeEnemy::SetDormant(bool bInDormant)
{
	bDormant = bInDormant;
	if (bDormant)
	{
		if (forge::AttackDirector* Director = GetDirector(this))
		{
			Director->release(EnemyId);
		}
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		GetCharacterMovement()->DisableMovement();
		Tags.Remove(LockOnTag);
	}
}

FString AForgeEnemy::GetDebugState() const
{
	return FString::Printf(TEXT("%s%s"), UTF8_TO_TCHAR(forge::enemyModeName(Brain.mode())), HoldsToken() ? TEXT("  [FICHA]") : TEXT(""));
}

bool AForgeEnemy::HoldsToken() const
{
	const forge::AttackDirector* Director = GetDirector(this);
	return Director && Director->holds(EnemyId);
}

void AForgeEnemy::SetAIEnabled(bool bEnabled)
{
	bAIEnabled = bEnabled;
	if (!bEnabled)
	{
		Brain.forgetTarget();
		if (forge::AttackDirector* Director = GetDirector(this))
		{
			Director->release(EnemyId);
		}
	}
}

// ---------------------------------------------------------------- Percepción

forge::EnemyPerception AForgeEnemy::Perceive(const AForgeCharacter* Hero) const
{
	forge::EnemyPerception P;
	P.distanceHome = FVector::Dist2D(GetActorLocation(), Home);
	P.targetValid = bAIEnabled && Hero && !Hero->IsDead();
	if (!P.targetValid)
	{
		return P;
	}
	const FVector To = Hero->GetActorLocation() - GetActorLocation();
	P.distance = To.Size2D();
	P.targetDistanceHome = FVector::Dist2D(Hero->GetActorLocation(), Home);
	if (FMath::Abs(To.Z) > 400.f)
	{
		return P;  // En otra altura (escalando una pared, por ejemplo): ni lo ve ni lo alcanza
	}

	// Oído: en todas direcciones; el sprint se oye más lejos.
	const float Hearing = HearingRange * (Hero->GetMoveState() == EForgeMoveState::Sprinting ? SprintHearingMultiplier : 1.f);
	P.heard = P.distance <= Hearing;

	// Vista: en combate lo sigue en cualquier dirección; tranquilo, solo hacia delante. Sin obstáculos en medio.
	if (P.distance <= SightRange)
	{
		const FVector Facing = FRotator(0.f, FacingYaw, 0.f).Vector();
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Facing | To.GetSafeNormal2D(), -1.f, 1.f)));
		if (Brain.inCombat() || Angle <= SightHalfAngle)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeEnemySight), false, this);
			Params.AddIgnoredActor(Hero);
			const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, 70.f);
			const FVector Target = Hero->GetActorLocation() + FVector(0.f, 0.f, 50.f);
			P.seen = !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_Visibility, Params);
		}
	}
	return P;
}

// ---------------------------------------------------------------- Tick

void AForgeEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bDormant)
	{
		return;
	}
	if (ProjectileHideLeft > 0.f)
	{
		ProjectileHideLeft -= DeltaSeconds;
		Weapon->SetVisibility(ProjectileHideLeft <= 0.f);
		OutfitVisual.SetWeaponVisible(ProjectileHideLeft <= 0.f);
	}
	if (!Brain.alive())
	{
		UpdateDeath(DeltaSeconds);
		UpdateAnimations();
		UpdateVisuals(DeltaSeconds);
		return;
	}

	AForgeCharacter* Hero = Cast<AForgeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	UpdateRally(DeltaSeconds);
	const forge::EnemyCommand Command = Brain.tick(DeltaSeconds, Perceive(Hero), HoldsToken());

	UpdateToken(Command.wantsToken, Brain.config().tokenCost);
	if (Command.justAlerted)
	{
		AlertAllies();
	}
	if (Command.strike && Hero)
	{
		Strike(Command.strikeSpec, Hero);
	}
	UpdateCharge(Hero);

	Steer(Command, Hero, DeltaSeconds);
	Face(Command, Hero, DeltaSeconds);
	LastMode = Command.mode;
	UpdateAnimations();
	UpdateVisuals(DeltaSeconds);
	UpdateFeel(DeltaSeconds);
}

void AForgeEnemy::UpdateToken(bool bWants, int32 Cost)
{
	forge::AttackDirector* Director = GetDirector(this);
	if (!Director)
	{
		return;
	}
	if (bWants)
	{
		Director->request(EnemyId, Cost);
	}
	else
	{
		Director->release(EnemyId);
	}
	Director->update();
}

void AForgeEnemy::AlertAllies()
{
	// Solo a los de su bando: un ciervo que huye no despierta a los jabalíes.
	for (TActorIterator<AForgeEnemy> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->Faction == Faction && FVector::Dist(It->GetActorLocation(), GetActorLocation()) <= AllyAlertRadius)
		{
			It->AlertFromAlly();
		}
	}
}

void AForgeEnemy::UpdateRally(float DeltaSeconds)
{
	// Caudillo (5.3): cada medio segundo mira si hay un caudillo vivo de su bando cerca.
	RallyTimer -= DeltaSeconds;
	if (RallyTimer > 0.f)
	{
		return;
	}
	RallyTimer = 0.5f;
	const AForgeEnemy* Leader = nullptr;
	for (TActorIterator<AForgeEnemy> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->IsWarlord() && It->IsAlive() && !It->IsDormant() && It->Faction == Faction &&
			FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= It->WarlordRadius)
		{
			Leader = *It;
			break;
		}
	}
	Brain.setRallied(Leader != nullptr, Leader ? Leader->Brain.config().warlordRallyScale : 1.0);
}

void AForgeEnemy::Steer(const forge::EnemyCommand& Command, const AForgeCharacter* Hero, float DeltaSeconds)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	FVector Want = FVector::ZeroVector;
	float Speed = WalkSpeed;
	const FVector Me = GetActorLocation();
	const FVector ToHero = Hero ? (Hero->GetActorLocation() - Me) : FVector::ZeroVector;
	const FVector Dir = ToHero.GetSafeNormal2D();
	const float Dist = ToHero.Size2D();

	switch (Command.move)
	{
	case forge::EnemyMove::Approach:
		if (Dist > EngageRange * 0.9f)
		{
			Want = Dir;
			Speed = RunSpeed;
		}
		break;
	case forge::EnemyMove::Engage:
		if (Dist > AttackRange * 0.75f)
		{
			Want = Dir;
			Speed = RunSpeed;
		}
		break;
	case forge::EnemyMove::Circle:
	{
		FVector Tangent(-Dir.Y, Dir.X, 0.f);
		if (bFlanks && Hero)
		{
			// Busca la espalda: gira hacia el lado que lo lleva detrás del jugador; una vez detrás, aguanta.
			const FVector HeroBack = -Hero->GetActorForwardVector().GetSafeNormal2D();
			const bool bBehind = (Dir | -HeroBack) > 0.7f;
			if (!bBehind)
			{
				CircleSign = (Tangent | HeroBack) >= 0.f ? 1.f : -1.f;
			}
		}
		else
		{
			CircleTimer -= DeltaSeconds;
			if (CircleTimer <= 0.f)
			{
				CircleSign = -CircleSign;
				CircleTimer = CircleSwitchSeconds;
			}
		}
		const float Radial = FMath::Clamp((Dist - EngageRange) / 150.f, -1.f, 1.f);
		Want = Tangent * CircleSign * 0.8f + Dir * Radial;
		Speed = CircleSpeed;
		break;
	}
	case forge::EnemyMove::ReturnHome:
		Want = (Home - Me).GetSafeNormal2D();
		Speed = WalkSpeed;
		break;
	case forge::EnemyMove::Retreat:
		// Tirador: retrocede de cara al jugador, con un poco de lado para no ir siempre en línea.
		Want = -Dir + FVector(-Dir.Y, Dir.X, 0.f) * CircleSign * 0.4f;
		Speed = WalkSpeed * 1.4f;
		break;
	case forge::EnemyMove::Flee:
		Want = Hero ? -Dir : (Me - Home).GetSafeNormal2D();
		Speed = FleeSpeed;
		break;
	case forge::EnemyMove::Charge:
		Want = ChargeDir;
		Speed = ChargeSpeed;
		if (bChargeHit && Hero && LongBody.active())
		{
			// Ya ha chocado: se frena en el morro en vez de seguir hasta meter la cabeza en el jugador. Si se ha apartado, pasa.
			const float Scale = bElite ? EliteScale : 1.f;
			const FVector To = Hero->GetActorLocation() - Me;
			const float Ahead = static_cast<float>(To | ChargeDir), Side = static_cast<float>(FMath::Abs(To | FVector(-ChargeDir.Y, ChargeDir.X, 0.f)));
			if (Ahead > 0.f && Ahead < static_cast<float>(TiltedBody.nose) * Scale + ChargeStopGap && Side < static_cast<float>(LongBody.half) * Scale + ChargeStopGap)
			{
				Want = FVector::ZeroVector;
				Move->Velocity = FVector(0.f, 0.f, Move->Velocity.Z);
			}
		}
		break;
	case forge::EnemyMove::Hold:
		// Durante el aviso da un paso hacia el jugador si se ha alejado, hasta que fija la dirección del golpe.
		if (Brain.telegraphing() && Brain.telegraphLeft() > AimLockTime && Dist > AttackReach * 0.8f && !bRanged &&
			Brain.currentKind() != 'C')
		{
			Want = Dir;
			Speed = CircleSpeed;
		}
		break;
	case forge::EnemyMove::None:
		break;
	}

	// Separación: que el grupo no se amontone en un mismo punto (salvo embistiendo).
	if (Command.move != forge::EnemyMove::Charge && (!Want.IsNearlyZero() || Command.mode == forge::EnemyMode::Circle))
	{
		for (TActorIterator<AForgeEnemy> It(GetWorld()); It; ++It)
		{
			if (*It == this || !It->IsAlive())
			{
				continue;
			}
			const FVector Away = Me - It->GetActorLocation();
			const float D = Away.Size2D();
			if (D < 180.f && D > 1.f)
			{
				Want += Away.GetSafeNormal2D() * (1.f - D / 180.f) * 1.5f;
			}
		}
	}

	Move->MaxWalkSpeed = Speed;
	if (!Want.IsNearlyZero())
	{
		AddMovementInput(Want.GetClampedToMaxSize(1.f));
	}
}

void AForgeEnemy::Face(const forge::EnemyCommand& Command, const AForgeCharacter* Hero, float DeltaSeconds)
{
	float WantYaw = FacingYaw;
	bool bTurn = true;
	switch (Command.mode)
	{
	case forge::EnemyMode::Idle:
		WantYaw = HomeYaw;
		break;
	case forge::EnemyMode::Return:
	case forge::EnemyMode::Flee:
		if (!GetVelocity().IsNearlyZero())
		{
			WantYaw = GetVelocity().GetSafeNormal2D().Rotation().Yaw;
		}
		break;
	case forge::EnemyMode::Attack:
		if (Brain.charging())
		{
			bTurn = false;  // La embestida va recta: se esquiva a un lado
			break;
		}
		// Sigue al jugador hasta poco antes del golpe; después la dirección queda fija y se puede esquivar a un lado.
		bTurn = Brain.telegraphing() && Brain.telegraphLeft() > AimLockTime;
		if (Hero) WantYaw = (Hero->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation().Yaw;
		break;
	case forge::EnemyMode::Staggered:
	case forge::EnemyMode::Broken:
	case forge::EnemyMode::Dead:
		bTurn = false;
		break;
	default:
		if (Hero) WantYaw = (Hero->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation().Yaw;
		break;
	}
	if (bTurn && !Brain.airborne() && !Brain.grounded())
	{
		FacingYaw = FMath::FixedTurn(FacingYaw, WantYaw, TurnRate * DeltaSeconds);
	}
	SetActorRotation(FRotator(0.f, FacingYaw, 0.f));
}

// ---------------------------------------------------------------- Golpes

forge::IncomingAttack AForgeEnemy::MakeAttack(const forge::EnemyStrike& Spec) const
{
	forge::IncomingAttack Attack;
	Attack.enemyLevel = GetLevel();
	Attack.enemyTier = Tier;
	Attack.damage = Spec.damage;
	Attack.impact = Spec.impact;
	Attack.unblockable = Spec.unblockable;
	return Attack;
}

void AForgeEnemy::Strike(const forge::EnemyStrike& Spec, AForgeCharacter* Hero)
{
	ArmPitch = -45.f;  // Golpe seco hacia abajo
	HeadLunge = 1.f;   // Criaturas: mordisco o embestida de cabeza
	SwingTrailLeft = 0.08f;
	if (Spec.ranged)
	{
		ThrowProjectile(Spec, Hero);
		return;
	}
	if (Spec.charge)
	{
		// La embestida sale recta hacia donde mira; el golpe se resuelve al chocar (UpdateCharge).
		ChargeDir = FRotator(0.f, FacingYaw, 0.f).Vector();
		bChargeHit = false;
		LaunchCharacter(ChargeDir * ChargeSpeed, true, false);
		return;
	}
	forge::IncomingAttack Attack = MakeAttack(Spec);
	const FVector To = Hero->GetActorLocation() - GetActorLocation();
	if (Spec.kind == 'I' && bUnblockableArea)
	{
		// Golpe al suelo: alcanza en todas direcciones (hay que esquivar lejos o saltar).
		const FVector Ground = FeetPoint() + FRotator(0.f, FacingYaw, 0.f).Vector() * 70.f;
		AForgeFeel::Fx(this, "suelo_enemigo", Ground + FVector(0.f, 0.f, 4.f), FVector::UpVector, FMath::Clamp(AreaReach / 300.f, 0.7f, 1.6f));
		AForgeFeel::Sound(this, "enemigo_suelo", Ground);
		const float Near = 1.f - FMath::Clamp(static_cast<float>(To.Size2D()) / 1200.f, 0.f, 1.f);
		Hero->AddCameraShake(0.6f * Near);
		Attack.inReach = To.Size2D() <= AreaReach + 42.f && FMath::Abs(To.Z) < 200.f;
	}
	else
	{
		// Alcance: distancia y ángulo respecto a hacia dónde mira al soltar el golpe.
		const FVector Facing = FRotator(0.f, FacingYaw, 0.f).Vector();
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Facing | To.GetSafeNormal2D(), -1.f, 1.f)));
		Attack.inReach = To.Size2D() <= AttackReach + 42.f && Angle <= AttackHalfAngle && FMath::Abs(To.Z) < 200.f;
	}
	Hero->ReceiveEnemyAttack(Attack, this, HitSoundId());
}

void AForgeEnemy::ThrowProjectile(const forge::EnemyStrike& Spec, AForgeCharacter* Hero)
{
	// Sale de la mano (o del hombro) y apunta adonde irá el jugador si sigue igual (solo una parte: se puede esquivar).
	const FVector From = (bWeaponOnHand ? ArmPivot->GetComponentLocation() : GetActorLocation() + FVector(0.f, 0.f, 60.f));
	const FVector Target = Hero->GetActorLocation() + FVector(0.f, 0.f, 20.f);
	const float Time = FVector::Dist(From, Target) / FMath::Max(100.f, ProjectileSpeed);
	const FVector Aim = Target + Hero->GetVelocity() * FVector(1.f, 1.f, 0.f) * Time * ProjectileAimLead;
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AForgeEnemyProjectile* Projectile = GetWorld()->SpawnActor<AForgeEnemyProjectile>(From, (Aim - From).Rotation(), Params))
	{
		Projectile->Launch(this, Hero, MakeAttack(Spec), (Aim - From).GetSafeNormal(), ProjectileSpeed, ProjectileMaxRange,
			ProjectileHitRadius, WeaponLength, BodyColor * 0.6f);
		if (OutfitVisual.IsBuilt())
		{
			Projectile->Dress(OutfitVisual.GetKind());
		}
	}
	ProjectileHideLeft = 0.8f;
	Weapon->SetVisibility(false);
	OutfitVisual.SetWeaponVisible(false);
}

void AForgeEnemy::UpdateCharge(AForgeCharacter* Hero)
{
	if (!Brain.charging() || bChargeHit || !Hero || Hero->IsDead())
	{
		return;
	}
	const FVector To = Hero->GetActorLocation() - GetActorLocation();
	if (To.Size2D() <= CapsuleRadius + 42.f + ChargeHitRadius && (To.GetSafeNormal2D() | ChargeDir) > 0.1f && FMath::Abs(To.Z) < 150.f)
	{
		bChargeHit = true;
		forge::EnemyStrike Spec;
		Spec.kind = 'C';
		Spec.damage = ChargeDamage;
		Spec.impact = ChargeImpact;
		Spec.unblockable = true;
		forge::IncomingAttack Attack = MakeAttack(Spec);
		Attack.damage = Brain.config().charge.damage;
		Attack.impact = Brain.config().charge.impact;
		Attack.inReach = true;
		Hero->ReceiveEnemyAttack(Attack, this, HitSoundId());
	}
}

void AForgeEnemy::ReceiveHit(const forge::HitOutcome& Outcome, const FVector& FromDirection)
{
	const forge::EnemyHitReaction R = Brain.receiveHit(Outcome.damage, Outcome.impact, Outcome.finisher, Outcome.releases);
	const double Response = forge::weightResponse(Brain.config().weight);
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(FromDirection.GetSafeNormal2D());
	const float Push = FMath::Clamp(static_cast<float>(Outcome.impact) * (Outcome.finisher ? 4.f : 1.5f), 10.f, 250.f) * static_cast<float>(Response);
	// Preparando un golpe no se interrumpe: solo se inclina. En el aire manda la postura del lanzamiento.
	const bool bReacts = !R.died && bHasMannequin && HitReactAnims.Num() > 0 && !Brain.telegraphing() && !Brain.airborne() && !Brain.grounded();
	TiltVelocity += FVector2D(Local.X, Local.Y) * Push * (bReacts ? HitTiltShare : 1.f);
	if (R.staggered)
	{
		if (!Brain.airborne())
		{
			LaunchCharacter(FromDirection.GetSafeNormal2D() * StaggerPush * Response, true, false);
		}
		if (forge::AttackDirector* Director = GetDirector(this))
		{
			Director->release(EnemyId);
		}
	}
	if (bReacts && !R.brokeGuard)
	{
		PlayHitReact(Local, Outcome.impact * Response, R.staggered || Outcome.finisher);
		bStaggerShown = R.staggered;
	}
	CreatureMood.hurt = FMath::Max(CreatureMood.hurt, FMath::Clamp(Outcome.impact * Response / 40.0, 0.45, 1.0));
	CreatureMood.hurtSide = FMath::Clamp(-Local.Y, -1.0, 1.0);
	if (CreatureVisual.IsBuilt())
	{
		Speak(R.died ? Voice.die() : Voice.hurt(R.staggered));
	}
	if (R.died)
	{
		Die();
	}
	else if (!R.staggered && Brain.mode() == forge::EnemyMode::Alert)
	{
		AlertAllies();
	}
}

void AForgeEnemy::ReceiveParry(double BreakImpact, const FVector& FromDirection)
{
	Brain.receiveParry(BreakImpact);
	if (CreatureVisual.IsBuilt())
	{
		Speak(Voice.hurt(true));
	}
	ArmPitch = 120.f;  // El arma sale despedida hacia atrás
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(FromDirection.GetSafeNormal2D());
	TiltVelocity += FVector2D(Local.X, Local.Y) * 160.f;
	if (forge::AttackDirector* Director = GetDirector(this))
	{
		Director->release(EnemyId);
	}
}

void AForgeEnemy::PlayHitReact(const FVector& Local, double Impact, bool bStrong)
{
	// Reacción según de dónde viene el golpe: delante, detrás, izquierda, derecha; detrás de esas cuatro, las fuertes.
	const int32 Count = HitReactAnims.Num();
	int32 Pick = (AttackAnimCursor++) % Count;
	if (Count >= 4)
	{
		Pick = FMath::Abs(Local.X) >= FMath::Abs(Local.Y) ? (Local.X < 0.f ? 0 : 1) : (Local.Y < 0.f ? 3 : 2);
		if (Count >= 8 && (bStrong || Impact >= StrongHitImpact))
		{
			Pick += 4;
		}
	}
	// Sin mezcla: la animación empieza ya golpeada y la micro-pausa congela justo esa postura.
	PlayAnim(HitReactAnims[Pick], 1.f, 0.f);
}

bool AForgeEnemy::IsFighting() const
{
	const forge::EnemyMode Mode = Brain.mode();
	return Brain.alive() && !bDormant && Mode != forge::EnemyMode::Idle && Mode != forge::EnemyMode::Return && Mode != forge::EnemyMode::Flee;
}

forge::HitMaterial AForgeEnemy::GetHitMaterial() const
{
	if (CreatureVisual.IsBuilt())
	{
		return forge::bodyMaterial(Species);
	}
	return OutfitVisual.IsBuilt() ? forge::bodyMaterial(OutfitVisual.GetKind()) : forge::HitMaterial::Cloth;
}

void AForgeEnemy::Shudder(float Seconds, const FVector& Direction)
{
	ShudderStart = GetWorld()->GetRealTimeSeconds();
	ShudderSeconds = Seconds;
	ShudderAxis = GetActorTransform().InverseTransformVectorNoScale(Direction.GetSafeNormal2D());
}

void AForgeEnemy::ApplyKnock(const FVector& Velocity, bool bKnockdown)
{
	if (!Brain.alive())
	{
		BodyThrow = FVector(Velocity.X, Velocity.Y, 0.0) * forge::weightResponse(Brain.config().weight);  // Cayó con ese golpe: el cuerpo sale despedido
		return;
	}
	// Habilidades que lanzan al aire o empujan (hito 6): el enemigo flota un poco para seguir el combo.
	// Cuánto se mueve depende de su peso, y un ataque imparable en marcha no se corta.
	const forge::EnemyKnock Knock = Brain.receiveKnock(Velocity.Size2D(), Velocity.Z, bKnockdown);
	if (Knock.push < 1.0 && Knock.lift <= 0.0)
	{
		return;
	}
	if (Knock.lift > 0.0)
	{
		GetCharacterMovement()->GravityScale = AirGravityScale;
		PlayAnim(LaunchAnim, 1.f, 0.f);
	}
	LaunchCharacter(Velocity.GetSafeNormal2D() * Knock.push + FVector(0.0, 0.0, Knock.lift), true, Knock.lift > 0.0);
	if (forge::AttackDirector* Director = GetDirector(this))
	{
		Director->release(EnemyId);
	}
}

void AForgeEnemy::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	GetCharacterMovement()->GravityScale = 1.f;
	if (!Brain.alive() || !Brain.airborne())
	{
		return;
	}
	const bool bDown = Brain.knockedDown();
	Brain.land();
	AForgeFeel::Fx(this, "paso_polvo", FeetPoint() + FVector(0.f, 0.f, 6.f), FVector::UpVector, bDown ? 1.8f : 1.2f);
	if (GetUpAnim)
	{
		// Tras un remate se levanta entero; si no, cae ya incorporándose. Ocupa lo que tarda en volver a moverse.
		const float From = bDown ? 0.f : FMath::Min(GetUpFrom, GetUpAnim->GetPlayLength() * 0.8f);
		PlayAnim(GetUpAnim, (GetUpAnim->GetPlayLength() - From) / FMath::Max(0.1f, static_cast<float>(Brain.downLeft())), 0.06f, From);
	}
}

// ---------------------------------------------------------------- Efectos y sonidos

FVector AForgeEnemy::FeetPoint() const
{
	return GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

void AForgeEnemy::UpdateFeel(float DeltaSeconds)
{
	AForgeFeel* Feel = AForgeFeel::Get(this);
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	const double Away = Hero ? FVector::DistSquared(Hero->GetActorLocation(), GetActorLocation()) : MAX_dbl;
	if (Feel && CreatureVisual.IsBuilt() && Away < FMath::Square(10000.0))
	{
		// La voz llega más lejos que lo demás: un aullido se oye desde la aldea.
		Speak(Voice.tick(DeltaSeconds, {Brain.mode(), Brain.telegraphing(), Brain.currentKind(), Brain.charging()}));
	}
	if (!Feel || !Hero || Away > FMath::Square(2500.0))
	{
		bTrailKnown = false;
		return;  // Lejos: nadie lo ve ni lo oye
	}
	const bool bArmed = !bQuadruped && !bLarva && !bRanged;
	const bool bAiming = Brain.telegraphing();
	const char Kind = Brain.currentKind();
	const float Left = static_cast<float>(Brain.telegraphLeft());
	if (!bAiming)
	{
		bWhooshed = bWarned = false;
	}
	else
	{
		if (Kind == 'I' && !bWarned)
		{
			// Imparable: destello rojo en el arma y un aviso que siempre suena igual.
			bWarned = true;
			const FVector At = bArmed ? ArmPivot->GetComponentLocation() + FVector(0.f, 0.f, 30.f) : GetActorLocation() + FVector(0.f, 0.f, 40.f);
			AForgeFeel::Fx(this, "aviso_imparable", At, FVector::UpVector);
			AForgeFeel::Sound(this, "aviso_imparable", At);
		}
		if (Left <= SwingTime && !bWhooshed)
		{
			bWhooshed = true;
			AForgeFeel::Sound(this, Kind == 'I' || Kind == 'C' ? "enemigo_aire_pesado" : "enemigo_aire", GetActorLocation(), 1.f, bQuadruped || bLarva ? 1.25f : 1.f);
		}
	}

	// Estela del arma mientras baja: enseña por dónde viene el golpe.
	SwingTrailLeft = FMath::Max(0.f, SwingTrailLeft - DeltaSeconds);
	if (bArmed && ((bAiming && Left <= SwingTime) || SwingTrailLeft > 0.f))
	{
		const FVector Tip = ArmPivot->GetComponentTransform().TransformPosition(FVector(WeaponLength * 0.85f, 0.f, 0.f));
		if (bTrailKnown && FVector::DistSquared(Tip, TrailTip) < FMath::Square(250.0))
		{
			AForgeFeel::Trail(this, TrailTip, Tip, Kind == 'I' ? 34.f : 22.f, 0.17f,
				Kind == 'I' ? FLinearColor(1.f, 0.07f, 0.1f) : FLinearColor(1.f, 0.38f, 0.1f), 2.f);
		}
		TrailTip = Tip;
		bTrailKnown = true;
	}
	else
	{
		bTrailKnown = false;
	}

	const float Speed = static_cast<float>(GetVelocity().Size2D());
	const bool bGrounded = GetCharacterMovement()->IsMovingOnGround();
	if (Brain.charging() && bGrounded)
	{
		ChargeDustTimer -= DeltaSeconds;
		if (ChargeDustTimer <= 0.f)
		{
			ChargeDustTimer = 0.07f;
			AForgeFeel::Fx(this, "embestida_enemigo", FeetPoint() + FVector(0.f, 0.f, 6.f), -ChargeDir + FVector(0.f, 0.f, 0.6f));
		}
	}
	FeelSteps(*Feel, DeltaSeconds, bGrounded ? Speed : 0.f);
}

void AForgeEnemy::FeelSteps(AForgeFeel& Feel, float DeltaSeconds, float Speed)
{
	const float Weight = CapsuleRadius / 40.f;
	const float Volume = FMath::Clamp(0.32f + 0.25f * Weight + Speed / 2500.f, 0.3f, 1.f);
	const FVector Over = FeetPoint() + FVector(0.f, 0.f, 45.f);
	if (CreatureVisual.IsBuilt())
	{
		// Una pisada por pata, cuando la animación la apoya y donde la apoya.
		const unsigned Feet = Speed > 20.f ? forge::creatureFootfalls(Species, LastMood, CreatureMood) : 0u;
		LastMood = CreatureMood;
		const auto& Joints = forge::creatureJoints(Species);
		const int32 First = static_cast<int32>(bLarva ? forge::CreatureBone::Segment0 : forge::CreatureBone::Upper0);
		for (int32 i = 0; i < 4; ++i)
		{
			if (Feet & (1u << i))
			{
				const forge::RigPoint At = Joints[First + i].at;
				Feel.Step(Over + GetActorRotation().RotateVector(FVector(At.x, At.y, 0.0)), this, Volume, 0.5f * Weight, forge::footFor(Species));
			}
		}
		return;
	}
	if (Speed <= 60.f || bLarva)
	{
		StrideWalked = 0.f;
		Footfalls[0].reset();
		Footfalls[1].reset();
		return;
	}
	const forge::FootKind Foot = OutfitVisual.IsBuilt() ? forge::footFor(OutfitVisual.GetKind()) : forge::FootKind::Boot;
	StrideWalked += Speed * DeltaSeconds;
	float Stride = bQuadruped ? FMath::Max(40.f, CreatureStride * 0.5f) : 75.f + 0.12f * Speed;
	if (bHasMannequin && GetMesh()->WasRecentlyRendered(0.2f))
	{
		// A la vista pisa cuando cada pie baja de verdad; la cuenta por distancia queda por si la animación no lo levanta.
		Stride *= 1.6f;
		const TCHAR* const Bones[] = {TEXT("foot_l"), TEXT("foot_r")};
		for (int32 i = 0; i < 2; ++i)
		{
			const FVector At = GetMesh()->GetSocketLocation(FName(Bones[i]));
			if (Footfalls[i].tick(DeltaSeconds, At.Z - FeetPoint().Z))
			{
				StrideWalked = 0.f;
				Feel.Step(FVector(At.X, At.Y, Over.Z), this, Volume, 0.8f * Weight, Foot);
			}
		}
	}
	if (StrideWalked >= Stride)
	{
		// Fuera de la vista la animación no avanza, pero a quien te rodea por la espalda hay que oírlo.
		StrideWalked = 0.f;
		Feel.Step(Over, this, Volume, 0.8f * Weight, Foot);
	}
}

std::string AForgeEnemy::HitSoundId() const
{
	if (CreatureVisual.IsBuilt())
	{
		return forge::hitSound(Species);
	}
	return OutfitVisual.IsBuilt() ? forge::hitSound(OutfitVisual.GetKind()) : std::string();
}

void AForgeEnemy::Speak(const forge::SoundPlay& Line)
{
	if (Line.id.empty())
	{
		return;
	}
	if (UAudioComponent* Before = Speaking.Get())
	{
		Before->FadeOut(0.06f, 0.f);  // Una sola garganta
	}
	Speaking = AForgeFeel::Voice(this, Line);
}

// ---------------------------------------------------------------- Muerte y reaparición

void AForgeEnemy::Die()
{
	if (forge::AttackDirector* Director = GetDirector(this))
	{
		Director->release(EnemyId);
	}
	Tags.Remove(LockOnTag);
	DeadTime = 0.f;
	DeathLean = 0.f;
	DeadFall = GetCharacterMovement()->IsFalling() ? FMath::Max(0.f, static_cast<float>(-GetVelocity().Z)) : -1.f;
	BodyThrow = FVector::ZeroVector;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (LongHit)
	{
		LongHit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	GiveLoot();
	if (AForgeEnemyCamp* MyCamp = Camp.Get())
	{
		MyCamp->OnMemberDied(this);
	}
}

void AForgeEnemy::GiveLoot()
{
	AForgeCharacter* Hero = Cast<AForgeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Hero)
	{
		return;
	}
	TArray<TPair<FString, int32>> Loot;
	std::vector<forge::EquipmentLoot> Kit;
	for (const FString& Line : Equipment)
	{
		forge::EquipmentLoot Piece;
		if (forge::parseEquipmentLoot(TCHAR_TO_UTF8(*Line), Piece))
		{
			Kit.push_back(Piece);
		}
	}
	if (Kit.empty())
	{
		if (DropCount > 0 && !DropMaterial.IsEmpty())
		{
			Loot.Emplace(DropMaterial, DropCount);
		}
	}
	else
	{
		// Botín según el equipo que lleva (3.8): cada pieza suelta lo suyo; los élites, más.
		forge::LootConfig LootSettings;
		if (const AForgeGameMode* Mode = Cast<AForgeGameMode>(UGameplayStatics::GetGameMode(this)))
		{
			LootSettings = Mode->GetLootConfig();
		}
		static uint64 KillCounter = 0;
		forge::Random Rng(104729ull * static_cast<uint64>(EnemyId) + 31ull * ++KillCounter);
		for (const forge::LootItem& Item : forge::rollLoot(Kit, Rng, bElite, LootSettings))
		{
			Loot.Emplace(FString(UTF8_TO_TCHAR(Item.item.c_str())), Item.count);
		}
	}
	Hero->OnEnemyKilled(this, Loot);
}

bool AForgeEnemy::IsHomeVisibleToPlayer() const
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FVector View = PC->PlayerCameraManager->GetCameraRotation().Vector();
	if (((Home - Eye).GetSafeNormal() | View) < 0.3f)
	{
		return false;  // Fuera del campo de visión
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeRespawnSight), false, this);
	Params.AddIgnoredActor(PC->GetPawn());
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Home + FVector(0.f, 0.f, 50.f), ECC_Visibility, Params);
}

void AForgeEnemy::SlideBody(float DeltaSeconds)
{
	if (BodyThrow.SizeSquared() < 400.0 || Ash.IsActive())
	{
		BodyThrow = FVector::ZeroVector;
		return;
	}
	const FVector Step = BodyThrow * DeltaSeconds;
	BodyThrow *= FMath::Exp(-DeltaSeconds / FMath::Max(0.05f, BodyThrowSeconds));
	const FVector From = GetActorLocation();
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeBody), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, From + Step + BodyThrow.GetSafeNormal() * 45.0, ECC_WorldStatic, Params))
	{
		BodyThrow = FVector::ZeroVector;  // Una pared lo para
		return;
	}
	if (DeadFall >= 0.f)
	{
		SetActorLocation(From + Step);  // Aún por el aire: DropBody lo baja
		return;
	}
	// Muerto no tiene colisión: sigue el suelo a mano y no se cae por un borde.
	const FVector Ahead = From + Step;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Ahead, Ahead - FVector(0.0, 0.0, HalfHeight + 60.0), ECC_WorldStatic, Params))
	{
		BodyThrow = FVector::ZeroVector;
		return;
	}
	SetActorLocation(FVector(Ahead.X, Ahead.Y, Hit.ImpactPoint.Z + HalfHeight));
}

void AForgeEnemy::DropBody(float DeltaSeconds)
{
	// Murió por el aire: sin colisión ni movimiento se quedaría flotando.
	if (DeadFall < 0.f)
	{
		return;
	}
	DeadFall += 980.f * DeltaSeconds;
	const FVector From = GetActorLocation();
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const double Step = DeadFall * DeltaSeconds;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeBody), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, From - FVector(0.0, 0.0, HalfHeight + Step), ECC_WorldStatic, Params))
	{
		SetActorLocation(FVector(From.X, From.Y, Hit.ImpactPoint.Z + HalfHeight));
		DeadFall = -1.f;
		return;
	}
	SetActorLocation(From - FVector(0.0, 0.0, Step));
}

void AForgeEnemy::UpdateDeath(float DeltaSeconds)
{
	DeadTime += DeltaSeconds;
	DropBody(DeltaSeconds);
	SlideBody(DeltaSeconds);
	if (!(bHasMannequin && DeathAnim))
	{
		DeathLean = FMath::FInterpTo(DeathLean, 85.f, DeltaSeconds, 5.f);  // Sin animación: cae de espaldas
	}
	if (bWeaponOnHand)
	{
		LayWeaponDown();
		SetGrip(false);
	}
	if (!IsHidden())
	{
		if (AshSeconds > 0.f && DeadTime >= AshDelay && !Ash.IsActive() && DeadTime < AshDelay + AshSeconds)
		{
			// Tumbado de espaldas, «arriba» apunta a la cabeza; las criaturas caen de lado y empiezan por la cola.
			const bool bCreature = !bHasMannequin;
			// Con la animación de morir el cuerpo cae sin girar Visual: la cabeza queda a la espalda de donde miraba.
			const FVector ToHead = DeathAnim ? -Visual->GetForwardVector() : Visual->GetUpVector();
			if (Ash.Begin(this, bCreature ? Visual->GetForwardVector() : ToHead, AshWind, AshFlakes, AshGrain, AshEffect))
			{
				GetMesh()->bPauseAnims = true;  // Quieto: si respirase, los trozos bailarían sobre él
			}
		}
		if (Ash.IsActive())
		{
			Ash.Advance((DeadTime - AshDelay) / FMath::Max(0.1f, AshSeconds));
		}
		if (DeadTime > (Ash.IsActive() ? AshDelay + AshSeconds : 4.f))
		{
			SetActorHiddenInGame(true);
		}
	}
	// Reaparece tras un tiempo de juego, lejos y nunca a la vista (5.1). En un campamento decide el campamento.
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Camp.IsValid() && !bManagedRespawn && DeadTime >= RespawnSeconds && Hero && FVector::Dist2D(Hero->GetActorLocation(), Home) >= RespawnMinDistance &&
		!IsHomeVisibleToPlayer())
	{
		Respawn();
	}
}

void AForgeEnemy::LayWeaponDown()
{
	// El arma cae de la mano y queda plana junto al cuerpo, con el filo hacia fuera.
	const float Fall = FMath::InterpEaseIn(0.f, 1.f, FMath::Clamp(DeadTime / 0.7f, 0.f, 1.f), 2.f);
	const FTransform Hand = GetMesh()->GetSocketTransform(TEXT("hand_r"));
	const FTransform Held = FTransform(WeaponGrip.GetRotation(), WeaponGrip.GetLocation()) * Hand;
	const FVector Side = Visual->GetRightVector();
	const FVector Feet = DeathAnim ? Visual->GetForwardVector() : -FVector::VectorPlaneProject(Visual->GetUpVector(), FVector::UpVector).GetSafeNormal();
	const FQuat Flat = FRotationMatrix::MakeFromXZ((Side + Feet * 0.6).GetSafeNormal(UE_SMALL_NUMBER, Side), FVector::UpVector).ToQuat();
	FVector Ground = Held.GetLocation() + Side * 8.f;
	Ground.Z = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.f;
	ArmPivot->SetWorldLocationAndRotation(FMath::Lerp(Held.GetLocation(), Ground, Fall), FQuat::Slerp(Held.GetRotation(), Flat, Fall));
}

void AForgeEnemy::Respawn()
{
	Ash.Restore();
	GetMesh()->bPauseAnims = false;
	if (bWeaponOnHand)
	{
		ArmPivot->SetRelativeTransform(WeaponGrip);
		SetGrip(true);
	}
	bDormant = false;
	SetActorEnableCollision(true);
	Brain.reset();
	Voice.reset();
	if (forge::AttackDirector* Director = GetDirector(this))
	{
		Director->release(EnemyId);
	}
	SetActorLocationAndRotation(Home, FRotator(0.f, HomeYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	FacingYaw = HomeYaw;
	SetActorHiddenInGame(false);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	if (LongHit)
	{
		LongHit->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Tags.AddUnique(LockOnTag);
	DeadTime = 0.f;
	DeathLean = 0.f;
	DeadFall = -1.f;
	ShudderStart = -1.0;
	GetCharacterMovement()->GravityScale = 1.f;
	CreatureMood.hurt = CreatureMood.dazed = 0.0;
	StunMontage.Reset();
	bStaggerShown = false;
	Tilt = TiltVelocity = FVector2D::ZeroVector;
	ArmPitch = -60.f;
	HeadLunge = 0.f;
	bChargeHit = false;
	ProjectileHideLeft = 0.f;
	Weapon->SetVisibility(!(bQuadruped || bLarva));
	OutfitVisual.SetWeaponVisible(true);
	bSwingStarted = false;
	LastAnimMode = forge::EnemyMode::Idle;
	if (bHasMannequin)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->StopSlotAnimation(0.f, TEXT("DefaultSlot"));
		}
	}
}

// ---------------------------------------------------------------- Aspecto

bool AForgeEnemy::UseMannequin()
{
	USkeletalMesh* LoadedMesh = Cast<USkeletalMesh>(MeshPath.TryLoad());
	if (!LoadedMesh)
	{
		GetMesh()->SetVisibility(false);
		return false;
	}
	GetMesh()->SetSkeletalMesh(LoadedMesh);
	UClass* Anim = ForgeAnimClassPath.IsValid() ? ForgeAnimClassPath.TryLoadClass<UAnimInstance>() : nullptr;
	if (!Anim)
	{
		Anim = AnimClassPath.TryLoadClass<UAnimInstance>();
	}
	if (Anim)
	{
		GetMesh()->SetAnimInstanceClass(Anim);
	}
	GetMesh()->SetRelativeScale3D(FVector(MeshScale));
	GetMesh()->SetVisibility(true);
	Body->SetVisibility(false);
	Head->SetVisibility(false);
	bHasMannequin = true;
	LoadAnimations();
	FQuat GripRotation;
	FVector GripLocation;
	// El arma solo va en la mano si hay animaciones de ataque que la muevan; si no, el brazo procedural del
	// hombro sigue haciendo el aviso (subir el arma y bajarla de golpe).
	if (bWeaponInHand && LoadedAttackAnims.Num() > 0 && ForgeComputeHandGripPose(LoadedMesh, GripRotation, GripLocation))
	{
		// El arma en la mano: la mueve la animación, no el brazo procedural.
		ArmPivot->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
		WeaponGrip = FTransform(GripRotation, GripLocation);
		ArmPivot->SetRelativeTransform(WeaponGrip);
		bWeaponOnHand = true;
		SetGrip(true);
	}
	else
	{
		// El arma sigue colgando del hombro: se sube a la altura del hombro del maniquí.
		ArmPivot->SetRelativeLocation(FVector(10.f, 28.f, 145.f * MeshScale));
	}
	return true;
}

void AForgeEnemy::DressUp()
{
	const bool bWarlord = bElite && IsWarlord() && !WarlordOutfit.IsEmpty();
	const FString Wanted = (bWarlord ? WarlordOutfit : Outfit).TrimStartAndEnd();
	if (!bHasMannequin || Wanted.IsEmpty())
	{
		return;
	}
	forge::OutfitKind Kind;
	if (!forge::parseOutfitKind(TCHAR_TO_UTF8(*Wanted), Kind))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Forge] Ropa desconocida: %s"), *Wanted);
		return;
	}
	if (!OutfitVisual.Build(GetMesh(), ArmPivot, Kind, OutfitColors))
	{
		return;
	}
	bOwnEliteLook = bWarlord;
	const forge::OutfitBody BodyLook = forge::outfitBody(Kind);
	auto Hex = [](const FString& Setting, unsigned Default)
	{
		return Setting.IsEmpty() ? FLinearColor(FColor((Default >> 16) & 255, (Default >> 8) & 255, Default & 255)) : FLinearColor(FColor::FromHex(Setting));
	};
	Weapon->SetStaticMesh(nullptr);  // El arma ya es la del modelo
	const TArray<FName> Slots = GetMesh()->GetMaterialSlotNames();
	for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
	{
		// El maniquí de Epic lleva los brazos en la ranura del torso, y la cabeza y las piernas en la otra.
		const bool bArms = Slots.IsValidIndex(Slot) && Slots[Slot].ToString().Contains(TEXT("Torso"));
		UMaterialInstanceDynamic* Limb = UMaterialInstanceDynamic::Create(FForgeOutfitVisual::LoadCloth(), this);
		Limb->SetScalarParameterValue(TEXT("Detalle"), 0.f);
		Limb->SetVectorParameterValue(ColorParam, bArms ? Hex(SkinColor, BodyLook.arms) : Hex(PantsColor, BodyLook.legs));
		GetMesh()->SetMaterial(Slot, Limb);
		LimbMaterials.Add(Limb);
	}
}

void AForgeEnemy::SetGrip(bool bClosed)
{
	if (UForgeAnimInstance* Pose = Cast<UForgeAnimInstance>(GetMesh()->GetAnimInstance()))
	{
		Pose->SetGrip(bClosed);
	}
}

void AForgeEnemy::SetDressedSignal(const FLinearColor& Color, float Strength)
{
	OutfitVisual.SetSignal(Color, Strength);
	CreatureVisual.SetSignal(Color, Strength);
	for (UMaterialInstanceDynamic* Limb : LimbMaterials)
	{
		Limb->SetVectorParameterValue(TEXT("Aviso"), Color);
		Limb->SetScalarParameterValue(TEXT("FuerzaAviso"), Strength);
	}
}

void AForgeEnemy::LoadAnimations()
{
	LoadedAttackAnims.Reset();
	AttackAnimKinds.Reset();
	AttackAnimContacts.Reset();
	for (const FString& Entry : AttackAnims)
	{
		TArray<FString> Parts;
		Entry.ParseIntoArray(Parts, TEXT("|"));
		if (Parts.Num() < 2 || Parts[0].IsEmpty())
		{
			continue;
		}
		if (UAnimSequence* Anim = Cast<UAnimSequence>(FSoftObjectPath(Parts[1]).TryLoad()))
		{
			LoadedAttackAnims.Add(Anim);
			AttackAnimKinds.Add(static_cast<char>(Parts[0][0]));
			AttackAnimContacts.Add(Parts.Num() > 2 ? FMath::Clamp(FCString::Atof(*Parts[2]), 0.05f, 0.95f) : 0.4f);
		}
	}
	HitReactAnims.Reset();
	for (const FSoftObjectPath& Path : HitReactAnimPaths)
	{
		if (UAnimSequence* Anim = Cast<UAnimSequence>(Path.TryLoad()))
		{
			HitReactAnims.Add(Anim);
		}
	}
	StunAnim = Cast<UAnimSequence>(StunAnimPath.TryLoad());
	DeathAnim = Cast<UAnimSequence>(DeathAnimPath.TryLoad());
	LaunchAnim = Cast<UAnimSequence>(LaunchAnimPath.TryLoad());
	GetUpAnim = Cast<UAnimSequence>(GetUpAnimPath.TryLoad());
}

UAnimSequence* AForgeEnemy::PickAttackAnim(char Kind, float& OutContact) const
{
	// Va rotando entre las del mismo tipo; si no hay de ese tipo, sirve una normal.
	for (const char Want : {Kind, 'N'})
	{
		TArray<int32> Matches;
		for (int32 i = 0; i < LoadedAttackAnims.Num(); ++i)
		{
			if (AttackAnimKinds[i] == Want)
			{
				Matches.Add(i);
			}
		}
		if (Matches.Num() > 0)
		{
			const int32 i = Matches[AttackAnimCursor % Matches.Num()];
			OutContact = AttackAnimContacts[i];
			return LoadedAttackAnims[i];
		}
	}
	return nullptr;
}

UAnimMontage* AForgeEnemy::PlayAnim(UAnimSequence* Anim, float Rate, float BlendIn, float StartAt)
{
	if (!Anim || !bHasMannequin)
	{
		return nullptr;
	}
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		return AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, TEXT("DefaultSlot"), BlendIn, 0.15f, FMath::Clamp(Rate, 0.2f, 3.f), 1, -1.f, StartAt);
	}
	return nullptr;
}

void AForgeEnemy::StopStunAnim()
{
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (AnimInstance && StunMontage.IsValid())
	{
		AnimInstance->Montage_Stop(0.2f, StunMontage.Get());
	}
	StunMontage.Reset();
}

void AForgeEnemy::UpdateAnimations()
{
	if (!bHasMannequin)
	{
		return;
	}
	const forge::EnemyMode Mode = Brain.mode();
	if (Brain.telegraphing())
	{
		if (!bSwingStarted)
		{
			// La preparación de la animación ocupa todo el aviso: el contacto llega cuando acaba.
			bSwingStarted = true;
			const char Kind = Brain.currentKind();
			const float Total = Kind == 'R' ? FastTelegraph : (Kind == 'I' ? UnblockableTelegraph : NormalTelegraph);
			const float Left = FMath::Max(0.05f, static_cast<float>(Brain.telegraphLeft()));
			float Contact = 0.4f;
			if (UAnimSequence* Anim = PickAttackAnim(Kind, Contact))
			{
				++AttackAnimCursor;
				PlayAnim(Anim, Contact * Anim->GetPlayLength() / FMath::Min(Left, Total), 0.1f);
			}
		}
	}
	else
	{
		bSwingStarted = false;
	}
	if (Mode != LastAnimMode)
	{
		if (Mode == forge::EnemyMode::Staggered || Mode == forge::EnemyMode::Broken)
		{
			// Empiezan ya golpeados, así que sin mezcla. Lanzado por los aires, la postura es la de volar.
			if (!Brain.airborne() && !Brain.grounded() && !(Mode == forge::EnemyMode::Staggered && bStaggerShown))
			{
				StunMontage = PlayAnim(StunAnim, 1.f, 0.f);
			}
		}
		else if (Mode == forge::EnemyMode::Dead)
		{
			PlayAnim(DeathAnim, 1.f, 0.f);
		}
		else
		{
			StopStunAnim();
		}
		bStaggerShown = false;
		LastAnimMode = Mode;
	}
	else if (Mode == forge::EnemyMode::Broken && StunAnim && !Brain.airborne() && !Brain.grounded())
	{
		// Sigue roto y la reacción a un golpe (o la propia animación) ha terminado: vuelve a quedarse aturdido.
		const UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
		if (AnimInstance && !AnimInstance->GetCurrentActiveMontage())
		{
			StunMontage = PlayAnim(StunAnim, 1.f, 0.15f, StunLoopStart);
		}
	}
}

void AForgeEnemy::SetColor(const FLinearColor& Color)
{
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(ColorParam, Color);
	}
	if (WeaponMaterial)
	{
		WeaponMaterial->SetVectorParameterValue(ColorParam, Color);
	}
}

void AForgeEnemy::UpdateVisuals(float DeltaSeconds)
{
	float WantPitch = -60.f;
	float ArmSpeed = 6.f;
	FLinearColor Color = BodyColor;
	FLinearColor WeaponColor = BodyColor * 0.6f;
	float Signal = 0.f;  // Con ropa: cuánto la tiñe el color de aviso o de estado
	const double Now = GetWorld()->GetTimeSeconds();
	const forge::EnemyMode Mode = Brain.mode();
	Visual->AddRelativeLocation(-ShudderOffset);
	ShudderOffset = FVector::ZeroVector;

	if (Mode == forge::EnemyMode::Dead)
	{
		Color = WeaponColor = ForgeSignal::Dead;
		Signal = 0.55f;
	}
	else if (Brain.breakMeter().vulnerable())
	{
		Color = WeaponColor = ForgeSignal::Broken;
		Signal = 0.65f;
	}
	else if (Brain.telegraphing())
	{
		const float T = Brain.telegraphFraction();
		const char Kind = Brain.currentKind();
		if (Kind == 'I')
		{
			WantPitch = 110.f;
			const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(Now) * 25.f);
			Color = WeaponColor = FMath::Lerp(FLinearColor(0.3f, 0.f, 0.f), ForgeSignal::Unblock, Pulse);
			Signal = 0.8f;
		}
		else
		{
			WantPitch = 75.f;
			WeaponColor = FMath::Lerp(BodyColor, Kind == 'R' ? ForgeSignal::Fast : ForgeSignal::Warn, FMath::Min(1.f, T * 1.5f));
			Color = FMath::Lerp(BodyColor, WeaponColor, 0.6f);
			Signal = 0.65f * FMath::Min(1.f, T * 1.5f);
		}
		ArmSpeed = Kind == 'R' ? 14.f : 8.f;
	}
	else if (Mode == forge::EnemyMode::Staggered)
	{
		Color = WeaponColor = ForgeSignal::Stun;
		Signal = 0.6f;
		ArmSpeed = 2.f;
	}
	if (Brain.telegraphing())
	{
		// Postura ligada al tiempo real del aviso para que el golpe llegue justo cuando el arma termina de bajar:
		// sube durante la primera parte, se mantiene arriba y en los últimos SwingTime s baja de golpe hasta el impacto.
		const char Kind = Brain.currentKind();
		const float Total = Kind == 'R' ? FastTelegraph : (Kind == 'I' ? UnblockableTelegraph : NormalTelegraph);
		const float Left = static_cast<float>(Brain.telegraphLeft());
		const float Swing = FMath::Min(SwingTime, Total * 0.4f);
		if (Left > Swing)
		{
			const float Raise = FMath::Clamp((Total - Left) / FMath::Max(0.05f, (Total - Swing) * RaiseShare), 0.f, 1.f);
			ArmPitch = FMath::Lerp(-60.f, WantPitch, FMath::InterpEaseOut(0.f, 1.f, Raise, 2.f));
		}
		else
		{
			const float Down = 1.f - Left / FMath::Max(0.01f, Swing);
			ArmPitch = FMath::Lerp(WantPitch, -45.f, FMath::InterpEaseIn(0.f, 1.f, Down, 2.f));
		}
	}
	else
	{
		ArmPitch = FMath::FInterpTo(ArmPitch, WantPitch, DeltaSeconds, ArmSpeed);
	}
	if (!bWeaponOnHand)
	{
		ArmPivot->SetRelativeRotation(FRotator(ArmPitch, 0.f, 0.f));
	}
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(ColorParam, Color);
	}
	if (WeaponMaterial)
	{
		WeaponMaterial->SetVectorParameterValue(ColorParam, WeaponColor);
	}

	if (OutfitVisual.IsBuilt() || CreatureVisual.IsBuilt())
	{
		const bool bNormalWarning = Brain.alive() && Brain.telegraphing() && Brain.currentKind() != 'I' && !Brain.breakMeter().vulnerable();
		SetDressedSignal(bNormalWarning ? (IsCurrentFast() ? ForgeSignal::Fast : ForgeSignal::Warn) : Color, Signal);
	}

	// Muelle amortiguado hacia la vertical; roto se queda inclinado y muerto cae de espaldas.
	const FVector2D Rest = Brain.breakMeter().vulnerable() && !(bHasMannequin && StunAnim) ? FVector2D(-12.f, 0.f) : FVector2D::ZeroVector;
	const float TiltStep = FMath::Min(DeltaSeconds, 1.f / 30.f);  // Con un tirón largo el muelle se dispara y hasta levanta a los muertos
	TiltVelocity += ((Rest - Tilt) * 120.f - TiltVelocity * 9.f) * TiltStep;
	Tilt += TiltVelocity * TiltStep;
	Tilt.X = FMath::Clamp(Tilt.X, -40.f, 40.f);
	Tilt.Y = FMath::Clamp(Tilt.Y, -40.f, 40.f);
	if (bQuadruped || bLarva)
	{
		// Las criaturas caen de lado.
		UpdateSlope(DeltaSeconds);
		Visual->SetRelativeRotation(SlopeTurn * FRotator(-Tilt.X, 0.f, Tilt.Y + DeathLean).Quaternion());
		Visual->SetRelativeLocation(FVector(0.f, 0.f, -CapsuleHalfHeight - SlopeDrop));
		if (CreatureVisual.IsBuilt())
		{
			// Gira sobre el suelo: sin subirla, medio cuerpo quedaría enterrado.
			Visual->SetRelativeLocation(FVector(0.f, 0.f, -CapsuleHalfHeight - SlopeDrop + CreatureVisual.GetHalfWidth() * Visual->GetRelativeScale3D().Z * DeathLean / 85.f));
		}
		UpdateCreaturePose(DeltaSeconds);
	}
	else
	{
		Visual->SetRelativeRotation(FRotator(-Tilt.X + DeathLean, 0.f, Tilt.Y));
		if (OutfitVisual.IsBuilt())
		{
			const float Lying = DeathAnim && !Brain.alive() ? FMath::Clamp((DeadTime - 0.3f) / 0.3f, 0.f, 1.f) : DeathLean / 85.f;
			Visual->SetRelativeLocation(FVector(0.f, 0.f, -CapsuleHalfHeight + DressedDeathLift * Lying));
		}
	}
	// Micro-pausa: el cuerpo golpeado vibra en la dirección del golpe. Va en tiempo real, que el suyo está parado.
	if (ShudderStart >= 0.0)
	{
		const double Since = GetWorld()->GetRealTimeSeconds() - ShudderStart;
		if (Since < ShudderSeconds)
		{
			ShudderOffset = ShudderAxis * forge::hitShudder(Since, ShudderSeconds, ShudderDistance);
			Visual->AddRelativeLocation(ShudderOffset);
		}
		else
		{
			ShudderStart = -1.0;
		}
	}
	if (EliteMark)
	{
		EliteMark->SetVisibility(Brain.alive() && !bDormant && !bOwnEliteLook);
		EliteMark->AddLocalRotation(FRotator(0.f, 90.f * DeltaSeconds, 0.f));
	}
}

void AForgeEnemy::UpdateSlope(float DeltaSeconds)
{
	// Horizontal en una cuesta, un animal tiene las patas de abajo en el aire y el morro fuera del alcance de los puños.
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	if (SlopeTiltRate <= 0.f || !Brain.alive())
	{
		return;  // Muerto se queda tumbado como estaba
	}
	const bool bFloor = Move->IsMovingOnGround() && Move->CurrentFloor.IsWalkableFloor();
	SlopeNormal = FMath::VInterpTo(SlopeNormal, bFloor ? Move->CurrentFloor.HitResult.ImpactNormal : FVector::UpVector, DeltaSeconds, SlopeTiltRate).GetSafeNormal();
	const FQuat Turn = FQuat::FindBetweenNormals(FVector::UpVector, GetActorQuat().UnrotateVector(SlopeNormal));
	if (Turn.Equals(SlopeTurn, 1.e-4))
	{
		return;
	}
	SlopeTurn = Turn;
	// En cuesta la cápsula toca el suelo por un lado y su punto más bajo queda en el aire.
	SlopeDrop = CapsuleRadius * (1.f / FMath::Max(0.6f, static_cast<float>(SlopeNormal.Z)) - 1.f);
	TiltedBody = forge::tiltedBody(LongBody, FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(SlopeTurn.GetForwardVector().Z, -1.0, 1.0))));
	if (LongHit)
	{
		LongHit->SetRelativeTransform(LongHitRest * FTransform(SlopeTurn, FVector(0.0, 0.0, -CapsuleHalfHeight - SlopeDrop)));
	}
}

// ---------------------------------------------------------------- Cuerpos del plantel (hito 8)

UStaticMeshComponent* AForgeEnemy::AddPart(USceneComponent* Parent, UStaticMesh* PartMesh, const FVector& Location, const FVector& Size)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetupAttachment(Parent);
	Part->SetStaticMesh(PartMesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetRelativeLocation(Location);
	Part->SetRelativeScale3D(Size / 100.f);  // Las formas básicas miden 1 m
	if (BodyMaterial)
	{
		Part->SetMaterial(0, BodyMaterial);
	}
	Part->RegisterComponent();
	CreatureParts.Add(Part);
	return Part;
}

float AForgeEnemy::GetBulk(const FVector& From) const
{
	const double Scale = bElite ? EliteScale : 1.0;
	const FVector Local = GetActorRotation().UnrotateVector(From - GetActorLocation()) / Scale;
	return static_cast<float>(forge::bodyOverhang(TiltedBody, Local.X, Local.Y, (40.0 + LongBodyContact) / Scale) * Scale);
}

float AForgeEnemy::GetAimHeight(const FVector& From) const
{
	if (!LongBody.active())
	{
		return 0.f;
	}
	const FVector Local = GetActorRotation().UnrotateVector(From - GetActorLocation());
	return static_cast<float>(forge::bodyAim(TiltedBody, Local.X, Local.Y)) * (bElite ? EliteScale : 1.f) - SlopeDrop;
}

void AForgeEnemy::ApplyBodyShape()
{
	GetCapsuleComponent()->SetCapsuleSize(CapsuleRadius, CapsuleHalfHeight);
	Visual->SetRelativeLocation(FVector(0.f, 0.f, -CapsuleHalfHeight));
	const FString Shape = BodyShape.TrimStartAndEnd().ToLower();
	bQuadruped = Shape.StartsWith(TEXT("cuad"));
	bLarva = Shape.StartsWith(TEXT("larv"));
	float Top = bQuadruped ? CreatureLegLength + CreatureSize.Z + CreatureHeadSize * 0.5f
					 : (bLarva ? CreatureSize.Z * 1.6f : 185.f * (bHasMannequin ? MeshScale : 1.f));

	if (bQuadruped || bLarva)
	{
		Body->SetVisibility(false);
		Head->SetVisibility(false);
		Weapon->SetVisibility(false);
		GetMesh()->SetVisibility(false);
		CreatureRoot = NewObject<USceneComponent>(this);
		CreatureRoot->SetupAttachment(Visual);
		CreatureRoot->RegisterComponent();
	}

	forge::CreatureKind Creature = forge::CreatureKind::Wolf;
	const FString Wanted = CreatureModel.TrimStartAndEnd();
	if (CreatureRoot && !Wanted.IsEmpty() && forge::parseCreatureKind(TCHAR_TO_UTF8(*Wanted), Creature) && CreatureVisual.Build(CreatureRoot, Creature, OutfitColors))
	{
		Top = CreatureVisual.GetTop();
		CreatureMood.seed = EnemyId;
		Species = Creature;
		LongBody = TiltedBody = forge::creatureBody(Species);
		Voice = forge::CreatureVoice(Species, static_cast<std::uint64_t>(EnemyId) + 1);
	}
	else if (bQuadruped)
	{
		const float L = CreatureLegLength;
		const FVector T = CreatureSize;
		const float HS = CreatureHeadSize;
		// Tronco, patas (con pivote en la cadera y el hombro), cabeza con hocico y cola. Todo gris del color del cuerpo.
		AddPart(CreatureRoot, CubeMeshRef, FVector(0.f, 0.f, L + T.Z * 0.5f), T);
		const float LegW = FMath::Max(8.f, T.Y * 0.24f);
		for (int32 i = 0; i < 4; ++i)
		{
			const bool bFront = i < 2;
			const float Side = (i % 2 == 0) ? -1.f : 1.f;
			USceneComponent* Pivot = NewObject<USceneComponent>(this);
			Pivot->SetupAttachment(CreatureRoot);
			Pivot->SetRelativeLocation(FVector((bFront ? 1.f : -1.f) * (T.X * 0.5f - LegW), Side * (T.Y * 0.5f - LegW * 0.5f), L + 4.f));
			Pivot->RegisterComponent();
			AddPart(Pivot, CubeMeshRef, FVector(0.f, 0.f, -(L + 4.f) * 0.5f), FVector(LegW, LegW, L + 4.f));
			CreatureLegs.Add(Pivot);
		}
		CreatureHeadPivot = NewObject<USceneComponent>(this);
		CreatureHeadPivot->SetupAttachment(CreatureRoot);
		CreatureHeadPivot->SetRelativeLocation(FVector(T.X * 0.5f, 0.f, L + T.Z * 0.75f));
		CreatureHeadPivot->RegisterComponent();
		AddPart(CreatureHeadPivot, CubeMeshRef, FVector(HS * 0.45f, 0.f, 0.f), FVector(HS * 1.1f, HS * 0.85f, HS * 0.85f));
		AddPart(CreatureHeadPivot, CubeMeshRef, FVector(HS * 1.15f, 0.f, -HS * 0.15f), FVector(HS * 0.6f, HS * 0.55f, HS * 0.5f));  // Hocico
		AddPart(CreatureRoot, CubeMeshRef, FVector(-T.X * 0.5f - 6.f, 0.f, L + T.Z * 0.8f), FVector(14.f, 6.f, 6.f));          // Cola
		const FString Extra = CreatureExtra.ToLower();
		if (Extra.Contains(TEXT("colmillo")))
		{
			for (const float Side : {-1.f, 1.f})
			{
				UStaticMeshComponent* Tusk = AddPart(CreatureHeadPivot, ConeMeshRef, FVector(HS * 1.35f, Side * HS * 0.3f, -HS * 0.05f), FVector(5.f, 5.f, 16.f));
				Tusk->SetRelativeRotation(FRotator(-25.f, 0.f, 0.f));
			}
		}
		if (Extra.Contains(TEXT("coraza")))
		{
			// Placas del lomo (jabalí acorazado): dos bloques más oscuros encima del tronco.
			AddPart(CreatureRoot, CubeMeshRef, FVector(T.X * 0.15f, 0.f, L + T.Z + 6.f), FVector(T.X * 0.4f, T.Y * 1.05f, 12.f));
			AddPart(CreatureRoot, CubeMeshRef, FVector(-T.X * 0.22f, 0.f, L + T.Z + 4.f), FVector(T.X * 0.35f, T.Y * 1.0f, 10.f));
		}
		if (Extra.Contains(TEXT("asta")))
		{
			for (const float Side : {-1.f, 1.f})
			{
				UStaticMeshComponent* Beam = AddPart(CreatureHeadPivot, CylinderMeshRef, FVector(HS * 0.3f, Side * HS * 0.3f, HS * 0.9f), FVector(4.f, 4.f, HS * 1.6f));
				Beam->SetRelativeRotation(FRotator(0.f, 0.f, Side * 18.f));
				UStaticMeshComponent* Tine = AddPart(CreatureHeadPivot, CylinderMeshRef, FVector(HS * 0.55f, Side * HS * 0.45f, HS * 1.2f), FVector(3.f, 3.f, HS * 0.7f));
				Tine->SetRelativeRotation(FRotator(-40.f, 0.f, Side * 20.f));
			}
		}
		if (Extra.Contains(TEXT("oreja")))
		{
			for (const float Side : {-1.f, 1.f})
			{
				AddPart(CreatureHeadPivot, ConeMeshRef, FVector(HS * 0.2f, Side * HS * 0.28f, HS * 0.6f), FVector(9.f, 6.f, 16.f));
			}
		}
	}
	else if (bLarva)
	{
		// Larva: segmentos de esfera que menguan hacia la cola; la cabeza lleva mandíbulas.
		const int32 Count = FMath::Clamp(LarvaSegments, 2, 8);
		float X = 0.f;
		for (int32 i = 0; i < Count; ++i)
		{
			const float Size = CreatureSize.Z * (1.f - 0.12f * i);
			USceneComponent* Segment = NewObject<USceneComponent>(this);
			Segment->SetupAttachment(CreatureRoot);
			Segment->SetRelativeLocation(FVector(X, 0.f, Size * 0.5f));
			Segment->RegisterComponent();
			AddPart(Segment, SphereMeshRef, FVector::ZeroVector, FVector(Size * 1.15f, Size, Size));
			if (i == 0)
			{
				for (const float Side : {-1.f, 1.f})
				{
					UStaticMeshComponent* Jaw = AddPart(Segment, ConeMeshRef, FVector(Size * 0.6f, Side * Size * 0.22f, -Size * 0.1f), FVector(6.f, 6.f, Size * 0.45f));
					Jaw->SetRelativeRotation(FRotator(-90.f, Side * 15.f, 0.f));
				}
			}
			CreatureSegments.Add(Segment);
			X -= Size * 0.8f;
		}
	}

	// Zona de golpe a lo largo de un animal, de la grupa al morro: la cápsula solo cubre el centro y los puños le dan en la
	// cabeza. No choca con nada; solo la encuentran los golpes.
	if (LongBody.active())
	{
		const float Scale = bElite ? EliteScale : 1.f, Half = static_cast<float>(LongBody.half);
		const FVector Rump(-LongBody.tail, 0.0, LongBody.flankZ), Nose(LongBody.nose, 0.0, LongBody.headZ);
		LongHit = NewObject<UCapsuleComponent>(this);
		LongHit->SetupAttachment(RootComponent);
		LongHit->SetCapsuleSize(Half * Scale, static_cast<float>((Nose - Rump).Size()) * 0.5f * Scale);
		LongHitRest = FTransform(FRotationMatrix::MakeFromZ(Nose - Rump).ToQuat(), (Nose + Rump) * 0.5 * Scale);
		LongHit->SetRelativeTransform(LongHitRest * FTransform(FVector(0.0, 0.0, -CapsuleHalfHeight)));
		LongHit->SetCollisionObjectType(ECC_WorldDynamic);
		LongHit->SetCollisionResponseToAllChannels(ECR_Ignore);
		LongHit->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		LongHit->SetGenerateOverlapEvents(false);
		LongHit->SetCanEverAffectNavigation(false);
		LongHit->RegisterComponent();
	}

	// Élite: algo más grande y con una marca dorada que gira sobre la cabeza (5.3: rasgos visibles).
	if (bElite)
	{
		Visual->SetRelativeScale3D(FVector(EliteScale));
		EliteMark = NewObject<UStaticMeshComponent>(this);
		EliteMark->SetupAttachment(Visual);
		EliteMark->SetStaticMesh(ConeMeshRef);
		EliteMark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		EliteMark->SetRelativeLocation(FVector(0.f, 0.f, Top + 35.f));
		EliteMark->SetRelativeRotation(FRotator(180.f, 0.f, 0.f));  // Punta hacia abajo
		EliteMark->SetRelativeScale3D(FVector(0.22f, 0.22f, 0.3f));
		if (UMaterialInterface* Base = Body->GetMaterial(0))
		{
			EliteMaterial = UMaterialInstanceDynamic::Create(Base->GetMaterial(), this);
			EliteMaterial->SetVectorParameterValue(ColorParam, EliteColor);
			EliteMark->SetMaterial(0, EliteMaterial);
		}
		EliteMark->RegisterComponent();
	}
}

void AForgeEnemy::UpdateCreaturePose(float DeltaSeconds)
{
	if (!CreatureRoot)
	{
		return;
	}
	const float Now = static_cast<float>(GetWorld()->GetTimeSeconds());
	const float Speed = GetVelocity().Size2D();
	const bool bAlive = Brain.alive();
	const bool bFast = Brain.charging() || Brain.mode() == forge::EnemyMode::Flee || Speed > RunSpeed * 0.8f;
	const float Run = bAlive ? FMath::Clamp(Speed / FMath::Max(1.f, RunSpeed), 0.f, 1.3f) : 0.f;
	// CreatureStride es la zancada al galope; al trote las patas se abren menos y avanza unas tres cuartas partes.
	const float Stride = CreatureStride * (CreatureVisual.IsBuilt() && !bFast ? 0.75f : 1.f);
	GaitPhase = FMath::Fmod(GaitPhase + DeltaSeconds * Speed / FMath::Max(10.f, Stride) * 2.f * PI, 2.f * PI);
	HeadLunge = FMath::Max(0.f, HeadLunge - DeltaSeconds * 4.f);
	const bool bTelegraph = Brain.telegraphing();
	const char Kind = Brain.currentKind();
	const float Frac = Brain.telegraphFraction();

	if (CreatureVisual.IsBuilt())
	{
		const forge::EnemyMode Mode = Brain.mode();
		const bool bGraze = bAlive && Mode == forge::EnemyMode::Idle && Speed < 20.f && FMath::Sin(Now * 0.45f + EnemyId) > 0.35f;
		const bool bStalk = bAlive && !bTelegraph && (Mode == forge::EnemyMode::Alert || Mode == forge::EnemyMode::Chase || Mode == forge::EnemyMode::Circle);
		CreatureMood.gait = GaitPhase;
		CreatureMood.run = Run;
		CreatureMood.time = Now;
		CreatureMood.gallop = bFast;
		CreatureMood.graze = FMath::FInterpTo(CreatureMood.graze, bGraze ? 1.0 : 0.0, DeltaSeconds, 3.0);
		CreatureMood.stalk = FMath::FInterpTo(CreatureMood.stalk, bStalk ? 1.0 : 0.0, DeltaSeconds, 4.0);
		CreatureMood.charge = FMath::FInterpTo(CreatureMood.charge, bAlive && Brain.charging() ? 1.0 : 0.0, DeltaSeconds, 12.0);
		CreatureMood.telegraph = bAlive && bTelegraph ? Frac : FMath::FInterpTo(CreatureMood.telegraph, 0.0, DeltaSeconds, 14.0);
		CreatureMood.strike = bTelegraph ? Kind : CreatureMood.strike;
		CreatureMood.lunge = HeadLunge;
		const bool bDazed = bAlive && (Mode == forge::EnemyMode::Broken || Mode == forge::EnemyMode::Staggered || Brain.airborne() || Brain.grounded());
		CreatureMood.hurt = FMath::Max(0.0, CreatureMood.hurt - 5.0 * DeltaSeconds);
		CreatureMood.dazed = FMath::FInterpTo(CreatureMood.dazed, bDazed ? 1.0 : 0.0, DeltaSeconds, 8.0);
		CreatureMood.fall = FMath::Clamp(DeathLean / 85.f, 0.f, 1.f);
		CreatureVisual.SetPose(CreatureMood);
	}
	else if (bQuadruped)
	{
		// Paso: al trote las patas van en diagonal; al galope (carga, huida) las de delante juntas y las de detrás juntas.
		static const float Trot[4] = {0.f, PI, PI, 0.f};       // Delantera izq., delantera der., trasera izq., trasera der.
		static const float Gallop[4] = {0.f, 0.35f, PI, PI + 0.35f};
		const float Amp = (bFast ? 42.f : 30.f) * FMath::Min(Run, 1.2f);
		for (int32 i = 0; i < CreatureLegs.Num(); ++i)
		{
			float Pitch = FMath::Sin(GaitPhase + (bFast ? Gallop[i] : Trot[i])) * Amp;
			if (bTelegraph && Kind == 'C' && i == 0)
			{
				Pitch = FMath::Sin(Now * 14.f) * 35.f - 10.f;  // Escarba el suelo antes de cargar
			}
			if (!bAlive)
			{
				Pitch = (i < 2 ? 25.f : -25.f);  // Patas estiradas al caer
			}
			CreatureLegs[i]->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));
		}
		const float Bob = FMath::Abs(FMath::Sin(GaitPhase)) * (bFast ? 7.f : 3.f) * Run;
		float BodyPitch = bFast ? FMath::Sin(GaitPhase * 2.f) * 4.f * Run : 0.f;
		float HeadPitch = 0.f;
		float HeadForward = 0.f;
		if (bTelegraph)
		{
			if (Kind == 'C')
			{
				BodyPitch -= 6.f * Frac;   // Baja la cabeza y se echa atrás
				HeadPitch = -22.f * Frac;
				HeadForward = -6.f * Frac;
			}
			else
			{
				HeadPitch = 18.f * Frac;   // Levanta la cabeza (gruñido) antes del mordisco o la cornada
				HeadForward = -8.f * Frac;
			}
		}
		else if (Brain.charging())
		{
			HeadPitch = -22.f;
		}
		else if (bAlive && Brain.mode() == forge::EnemyMode::Idle && Speed < 20.f && FMath::Sin(Now * 0.45f + EnemyId) > 0.35f)
		{
			HeadPitch = -40.f;  // Pasta o husmea el suelo
		}
		HeadPitch -= 25.f * HeadLunge;
		HeadForward += CreatureHeadSize * 0.6f * HeadLunge;
		CreatureRoot->SetRelativeLocation(FVector(0.f, 0.f, Bob));
		CreatureRoot->SetRelativeRotation(FRotator(BodyPitch, 0.f, 0.f));
		if (CreatureHeadPivot)
		{
			const FVector Base(CreatureSize.X * 0.5f, 0.f, CreatureLegLength + CreatureSize.Z * 0.75f);
			CreatureHeadPivot->SetRelativeLocation(Base + FVector(HeadForward, 0.f, 0.f));
			CreatureHeadPivot->SetRelativeRotation(FRotator(HeadPitch, FMath::Sin(Now * 1.3f + EnemyId) * 6.f * (1.f - Run), 0.f));
		}
	}
	else if (bLarva)
	{
		// Ondula de lado; más deprisa cuanto más corre. Antes de morder levanta la parte delantera.
		const float Wiggle = bAlive ? (6.f + 10.f * Run) : 0.f;
		const float Freq = 6.f + 8.f * Run;
		float X = 0.f;
		for (int32 i = 0; i < CreatureSegments.Num(); ++i)
		{
			const float Size = CreatureSize.Z * (1.f - 0.12f * i);
			const float Y = i == 0 ? 0.f : FMath::Sin(Now * Freq - i * 0.9f) * Wiggle;
			float Z = Size * 0.5f + FMath::Abs(FMath::Sin(Now * Freq * 0.5f - i * 0.9f)) * 3.f * Run;
			float Pitch = 0.f;
			if (bTelegraph && i < 2)
			{
				Z += Frac * Size * (i == 0 ? 0.9f : 0.45f);
				Pitch = Frac * (i == 0 ? 35.f : 15.f);
			}
			const float Forward = i == 0 ? HeadLunge * Size * 0.9f : HeadLunge * Size * 0.4f / i;
			CreatureSegments[i]->SetRelativeLocation(FVector(X + Forward, Y, Z));
			CreatureSegments[i]->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));
			X -= Size * 0.8f;
		}
	}
}

// ---------------------------------------------------------------- Tipos

AForgeRaider::AForgeRaider()
{
	DisplayName = TEXT("Saqueador raso");
}

AForgeDuelist::AForgeDuelist()
{
	DisplayName = TEXT("Duelista saqueador");
	bFlanks = true;
	Combos = TEXT("RR|RRN|RN");
	BodyColor = FLinearColor(0.55f, 0.15f, 0.12f);
	BodyWidth = 0.55f;
	WeaponLength = 115.f;
	WeaponThickness = 0.07f;
}

AForgeWallbreaker::AForgeWallbreaker()
{
	DisplayName = TEXT("Rompemuros");
	Combos = TEXT("N|NI|I");
	bUnblockableArea = true;
	MeshScale = 1.15f;
	BodyWidth = 0.9f;
	WeaponLength = 30.f;
	WeaponThickness = 0.35f;
}

AForgeJavelineer::AForgeJavelineer()
{
	DisplayName = TEXT("Lanzador de jabalinas");
	bRanged = true;
	RetreatRange = 600.f;
	WeaponLength = 150.f;
	WeaponThickness = 0.04f;
}

AForgeBoar::AForgeBoar()
{
	DisplayName = TEXT("Jabali acorazado");
	Faction = TEXT("Jabalies");
	Temperament = TEXT("Territorial");
	Combos = TEXT("C");
	BodyShape = TEXT("Cuadrupedo");
	CreatureExtra = TEXT("Colmillos,Coraza");
	bWeaponInHand = false;
}

AForgeWolf::AForgeWolf()
{
	DisplayName = TEXT("Lobo de la estepa");
	Faction = TEXT("Lobos");
	bFlanks = true;
	Combos = TEXT("R|RR");
	BodyShape = TEXT("Cuadrupedo");
	CreatureExtra = TEXT("Orejas");
	bWeaponInHand = false;
}

AForgeDeer::AForgeDeer()
{
	DisplayName = TEXT("Ciervo");
	Faction = TEXT("Ciervos");
	Temperament = TEXT("Huidizo");
	BodyShape = TEXT("Cuadrupedo");
	CreatureExtra = TEXT("Astas,Orejas");
	bWeaponInHand = false;
}

AForgeLarva::AForgeLarva()
{
	DisplayName = TEXT("Larva de anomalia");
	Faction = TEXT("Larvas");
	BodyShape = TEXT("Larva");
	bWeaponInHand = false;
}

#include "ForgeEnemy.h"

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ForgeCharacter.h"
#include "ForgeGameMode.h"
#include "ForgeHandPose.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

#include "forge/Defense.h"

namespace
{
const FName ColorParam(TEXT("Color"));
const FName LockOnTag(TEXT("Fijable"));
const FLinearColor WarnColor(1.f, 0.55f, 0.f);       // Golpe normal: naranja
const FLinearColor FastColor(1.f, 0.9f, 0.1f);       // Golpe rápido: amarillo
const FLinearColor UnblockColor(1.f, 0.05f, 0.05f);  // Imparable: rojo que parpadea
const FLinearColor StunColor(0.6f, 0.3f, 0.9f);      // Tambaleo o desviado por parry
const FLinearColor BrokenColor(0.4f, 0.8f, 1.f);     // Ruptura: vulnerable
const FLinearColor DeadColor(0.12f, 0.12f, 0.12f);
int32 NextEnemyId = 1;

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
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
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
		// Todas las ranuras del maniquí con el mismo material de color: así el aviso (naranja, amarillo, rojo)
		// se lee en todo el cuerpo igual que en el cilindro.
		for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
		{
			GetMesh()->SetMaterial(Slot, BodyMaterial);
		}
	}
	SetColor(BodyColor);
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
	C.maxHealth = MaxHealth;
	C.level = Level;
	C.tier = Tier;
	C.breakConfig.maximum = BreakMaximum;
	C.breakConfig.resistance = BreakResistance;
	C.breakConfig.vulnerableSeconds = VulnerableSeconds;
	C.stability = Stability;
	C.staggerSeconds = StaggerSeconds;
	C.staggerImmunity = StaggerImmunity;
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
	Brain = forge::EnemyBrain(C, 7919ull * static_cast<uint64>(EnemyId) + 17ull);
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

	if (!Brain.alive())
	{
		UpdateDeath(DeltaSeconds);
		UpdateAnimations();
		UpdateVisuals(DeltaSeconds);
		return;
	}

	AForgeCharacter* Hero = Cast<AForgeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	forge::AttackDirector* Director = GetDirector(this);
	const bool bHasToken = Director && Director->holds(EnemyId);

	const forge::EnemyCommand Command = Brain.tick(DeltaSeconds, Perceive(Hero), bHasToken);

	if (Director)
	{
		if (Command.wantsToken)
		{
			Director->request(EnemyId, TokenCost);
		}
		else
		{
			Director->release(EnemyId);
		}
		Director->update();
	}
	if (Command.justAlerted)
	{
		AlertAllies();
	}
	if (Command.strike && Hero)
	{
		Strike(Command.strikeSpec, Hero);
	}

	Steer(Command, Hero, DeltaSeconds);
	Face(Command, Hero, DeltaSeconds);
	LastMode = Command.mode;
	UpdateAnimations();
	UpdateVisuals(DeltaSeconds);
}

void AForgeEnemy::AlertAllies()
{
	for (TActorIterator<AForgeEnemy> It(GetWorld()); It; ++It)
	{
		if (*It != this && FVector::Dist(It->GetActorLocation(), GetActorLocation()) <= AllyAlertRadius)
		{
			It->AlertFromAlly();
		}
	}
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
	case forge::EnemyMove::Hold:
		// Durante el aviso da un paso hacia el jugador si se ha alejado, hasta que fija la dirección del golpe.
		if (Brain.telegraphing() && Brain.telegraphLeft() > AimLockTime && Dist > AttackReach * 0.8f)
		{
			Want = Dir;
			Speed = CircleSpeed;
		}
		break;
	case forge::EnemyMove::None:
		break;
	}

	// Separación: que el grupo no se amontone en un mismo punto.
	if (!Want.IsNearlyZero() || Command.mode == forge::EnemyMode::Circle)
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
		if (!GetVelocity().IsNearlyZero())
		{
			WantYaw = GetVelocity().GetSafeNormal2D().Rotation().Yaw;
		}
		break;
	case forge::EnemyMode::Attack:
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
	if (bTurn)
	{
		FacingYaw = FMath::FixedTurn(FacingYaw, WantYaw, TurnRate * DeltaSeconds);
	}
	SetActorRotation(FRotator(0.f, FacingYaw, 0.f));
}

// ---------------------------------------------------------------- Golpes

void AForgeEnemy::Strike(const forge::EnemyStrike& Spec, AForgeCharacter* Hero)
{
	ArmPitch = -45.f;  // Golpe seco hacia abajo
	forge::IncomingAttack Attack;
	Attack.enemyLevel = Level;
	Attack.enemyTier = Tier;
	Attack.damage = Spec.damage;
	Attack.impact = Spec.impact;
	Attack.unblockable = Spec.unblockable;
	// Alcance: distancia y ángulo respecto a hacia dónde mira al soltar el golpe.
	const FVector To = Hero->GetActorLocation() - GetActorLocation();
	const FVector Facing = FRotator(0.f, FacingYaw, 0.f).Vector();
	const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Facing | To.GetSafeNormal2D(), -1.f, 1.f)));
	Attack.inReach = To.Size2D() <= AttackReach + 42.f && Angle <= AttackHalfAngle && FMath::Abs(To.Z) < 200.f;
	Hero->ReceiveEnemyAttack(Attack, this);
}

void AForgeEnemy::ReceiveHit(const forge::HitOutcome& Outcome, const FVector& FromDirection)
{
	const forge::EnemyHitReaction R = Brain.receiveHit(Outcome.damage, Outcome.impact, Outcome.finisher);
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(FromDirection.GetSafeNormal2D());
	const float Push = FMath::Clamp(static_cast<float>(Outcome.impact) * (Outcome.finisher ? 4.f : 1.5f), 10.f, 250.f);
	TiltVelocity += FVector2D(Local.X, Local.Y) * Push;
	if (R.staggered)
	{
		LaunchCharacter(FromDirection.GetSafeNormal2D() * StaggerPush, true, false);
		if (forge::AttackDirector* Director = GetDirector(this))
		{
			Director->release(EnemyId);
		}
	}
	if (!R.died && !R.staggered && !Brain.telegraphing() && HitReactAnims.Num() > 0)
	{
		// Reacción según de dónde viene el golpe; con 4 animaciones el orden es: delante, detrás, izquierda, derecha.
		const int32 Count = HitReactAnims.Num();
		int32 Pick = (AttackAnimCursor++) % Count;
		if (Count >= 4)
		{
			Pick = FMath::Abs(Local.X) >= FMath::Abs(Local.Y) ? (Local.X < 0.f ? 0 : 1) : (Local.Y < 0.f ? 3 : 2);
		}
		PlayAnim(HitReactAnims[Pick], 1.f, 0.05f);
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
	ArmPitch = 120.f;  // El arma sale despedida hacia atrás
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(FromDirection.GetSafeNormal2D());
	TiltVelocity += FVector2D(Local.X, Local.Y) * 160.f;
	if (forge::AttackDirector* Director = GetDirector(this))
	{
		Director->release(EnemyId);
	}
}

void AForgeEnemy::ApplyKnock(const FVector& Velocity)
{
	// Habilidades que lanzan al aire o empujan (hito 6): el enemigo flota un poco para seguir el combo.
	if (Velocity.Z > 0.f)
	{
		GetCharacterMovement()->GravityScale = AirGravityScale;
	}
	LaunchCharacter(Velocity, true, Velocity.Z > 0.f);
	if (forge::AttackDirector* Director = GetDirector(this))
	{
		Director->release(EnemyId);
	}
}

void AForgeEnemy::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	GetCharacterMovement()->GravityScale = 1.f;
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
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (AForgeCharacter* Hero = Cast<AForgeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Hero->OnEnemyKilled(this, DropMaterial, DropCount);
	}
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

void AForgeEnemy::UpdateDeath(float DeltaSeconds)
{
	DeadTime += DeltaSeconds;
	if (!(bHasMannequin && DeathAnim))
	{
		DeathLean = FMath::FInterpTo(DeathLean, 85.f, DeltaSeconds, 5.f);  // Sin animación: cae de espaldas
	}
	if (DeadTime > 4.f && !IsHidden())
	{
		SetActorHiddenInGame(true);
	}
	// Reaparece tras un tiempo de juego, lejos y nunca a la vista (5.1).
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (DeadTime >= RespawnSeconds && Hero && FVector::Dist2D(Hero->GetActorLocation(), Home) >= RespawnMinDistance &&
		!IsHomeVisibleToPlayer())
	{
		Respawn();
	}
}

void AForgeEnemy::Respawn()
{
	Brain.reset();
	if (forge::AttackDirector* Director = GetDirector(this))
	{
		Director->release(EnemyId);
	}
	SetActorLocationAndRotation(Home, FRotator(0.f, HomeYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	FacingYaw = HomeYaw;
	SetActorHiddenInGame(false);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Tags.AddUnique(LockOnTag);
	DeadTime = 0.f;
	DeathLean = 0.f;
	Tilt = TiltVelocity = FVector2D::ZeroVector;
	ArmPitch = -60.f;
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
	if (UClass* Anim = AnimClassPath.TryLoadClass<UAnimInstance>())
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
		ArmPivot->SetRelativeTransform(FTransform(GripRotation, GripLocation));
		bWeaponOnHand = true;
	}
	else
	{
		// El arma sigue colgando del hombro: se sube a la altura del hombro del maniquí.
		ArmPivot->SetRelativeLocation(FVector(10.f, 28.f, 145.f * MeshScale));
	}
	return true;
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

void AForgeEnemy::PlayAnim(UAnimSequence* Anim, float Rate, float BlendIn)
{
	if (!Anim || !bHasMannequin)
	{
		return;
	}
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, TEXT("DefaultSlot"), BlendIn, 0.15f, FMath::Clamp(Rate, 0.2f, 3.f));
	}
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
			PlayAnim(StunAnim, 1.f);
		}
		else if (Mode == forge::EnemyMode::Dead)
		{
			PlayAnim(DeathAnim, 1.f, 0.05f);
		}
		LastAnimMode = Mode;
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
	const double Now = GetWorld()->GetTimeSeconds();
	const forge::EnemyMode Mode = Brain.mode();

	if (Mode == forge::EnemyMode::Dead)
	{
		Color = WeaponColor = DeadColor;
	}
	else if (Brain.breakMeter().vulnerable())
	{
		Color = WeaponColor = BrokenColor;
	}
	else if (Brain.telegraphing())
	{
		const float T = Brain.telegraphFraction();
		const char Kind = Brain.currentKind();
		if (Kind == 'I')
		{
			WantPitch = 110.f;
			const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(Now) * 25.f);
			Color = WeaponColor = FMath::Lerp(FLinearColor(0.3f, 0.f, 0.f), UnblockColor, Pulse);
		}
		else
		{
			WantPitch = 75.f;
			WeaponColor = FMath::Lerp(BodyColor, Kind == 'R' ? FastColor : WarnColor, FMath::Min(1.f, T * 1.5f));
			Color = FMath::Lerp(BodyColor, WeaponColor, 0.6f);
		}
		ArmSpeed = Kind == 'R' ? 14.f : 8.f;
	}
	else if (Mode == forge::EnemyMode::Staggered)
	{
		Color = WeaponColor = StunColor;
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

	// Muelle amortiguado hacia la vertical; roto se queda inclinado y muerto cae de espaldas.
	const FVector2D Rest = Brain.breakMeter().vulnerable() ? FVector2D(-12.f, 0.f) : FVector2D::ZeroVector;
	TiltVelocity += ((Rest - Tilt) * 120.f - TiltVelocity * 9.f) * DeltaSeconds;
	Tilt += TiltVelocity * DeltaSeconds;
	Tilt.X = FMath::Clamp(Tilt.X, -40.f, 40.f);
	Tilt.Y = FMath::Clamp(Tilt.Y, -40.f, 40.f);
	Visual->SetRelativeRotation(FRotator(-Tilt.X + DeathLean, 0.f, Tilt.Y));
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

#include "TargetDummy.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ForgeCharacter.h"
#include "ForgeFeel.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

#include "forge/Defense.h"

namespace
{
const FName ColorParam(TEXT("Color"));
const FLinearColor IdleColor(0.45f, 0.45f, 0.45f);
const FLinearColor WarnColor(1.f, 0.2f, 0.f);      // Golpe normal: naranja, igual que ForgeSignal::Warn
const FLinearColor FastColor(1.f, 0.9f, 0.1f);     // Golpe rápido: amarillo
const FLinearColor UnblockColor(1.f, 0.05f, 0.05f); // Imparable: rojo que parpadea
const FLinearColor StunColor(0.6f, 0.3f, 0.9f);    // Desviado por parry
const FLinearColor BrokenColor(0.4f, 0.8f, 1.f);   // Ruptura: vulnerable
} // namespace

ATargetDummy::ATargetDummy()
{
	PrimaryActorTick.bCanEverTick = true;
	Tags.Add(TEXT("Fijable"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Body);

	// Brazo que se levanta durante el aviso y baja al golpear. Escala absoluta para no heredar la del cuerpo.
	ArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ArmPivot"));
	ArmPivot->SetupAttachment(Body);
	ArmPivot->SetUsingAbsoluteScale(true);
	ArmPivot->SetRelativeLocation(FVector(0.f, 0.f, 50.f / 1.6f));  // Hombro: 50 cm sobre el centro
	Arm = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Arm"));
	Arm->SetupAttachment(ArmPivot);
	Arm->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Cylinder.Succeeded())
	{
		Body->SetStaticMesh(Cylinder.Object);
		Body->SetRelativeScale3D(FVector(0.7f, 0.7f, 1.6f));
	}
	if (Sphere.Succeeded())
	{
		Head->SetStaticMesh(Sphere.Object);
		Head->SetRelativeLocation(FVector(0.f, 0.f, 75.f));
		Head->SetRelativeScale3D(FVector(0.7f, 0.7f, 0.35f));
	}
	if (Cube.Succeeded())
	{
		Arm->SetStaticMesh(Cube.Object);
		Arm->SetRelativeLocation(FVector(55.f, 0.f, 0.f));
		Arm->SetRelativeScale3D(FVector(1.1f, 0.2f, 0.2f));
	}
	if (ShapeMaterial.Succeeded())
	{
		Body->SetMaterial(0, ShapeMaterial.Object);
		Head->SetMaterial(0, ShapeMaterial.Object);
		Arm->SetMaterial(0, ShapeMaterial.Object);
	}
}

void ATargetDummy::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	forge::BreakConfig Config;
	Config.resistance = BreakResistance;
	Config.maximum = BreakMaximum;
	Config.vulnerableSeconds = VulnerableSeconds;
	Break = forge::BreakMeter(Config);
	FacingYaw = GetActorRotation().Yaw;

	if (UMaterialInterface* Base = Body->GetMaterial(0))
	{
		BodyMaterial = UMaterialInstanceDynamic::Create(Base, this);
		Body->SetMaterial(0, BodyMaterial);
		Head->SetMaterial(0, BodyMaterial);
		ArmMaterial = UMaterialInstanceDynamic::Create(Base, this);
		Arm->SetMaterial(0, ArmMaterial);
	}
	SetColor(IdleColor);
}

void ATargetDummy::SetColor(const FLinearColor& Color)
{
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(ColorParam, Color);
	}
	if (ArmMaterial)
	{
		// El brazo lleva el color del aviso con más fuerza que el cuerpo.
		ArmMaterial->SetVectorParameterValue(ColorParam, Color);
	}
}

float ATargetDummy::TelegraphDuration() const
{
	if (CurrentKind == TEXT('I')) return TelegraphUnblockable;
	if (CurrentKind == TEXT('R')) return TelegraphFast;
	return TelegraphNormal;
}

float ATargetDummy::GetTelegraphFraction() const
{
	return Phase == EPhase::Telegraph ? FMath::Clamp(PhaseTime / FMath::Max(0.05f, TelegraphDuration()), 0.f, 1.f) : 0.f;
}

void ATargetDummy::ReceiveHit(const forge::HitOutcome& Outcome, const FVector& FromDirection)
{
	Health = FMath::Max(0.0, Health - Outcome.damage);
	SinceHit = 0.f;
	if (Outcome.finisher || Outcome.releases)
	{
		Break.consumeVulnerability();
	}
	else
	{
		Break.addImpact(Outcome.impact);
	}
	// Empujón proporcional al impacto: estremecimiento leve o tambaleo fuerte (2.2).
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(FromDirection.GetSafeNormal2D());
	const float Push = FMath::Clamp(static_cast<float>(Outcome.impact) * (Outcome.finisher ? 4.f : 1.5f), 10.f, 250.f);
	TiltVelocity += FVector2D(Local.X, Local.Y) * Push;
}

void ATargetDummy::ReceiveParry(double BreakImpact, const FVector& FromDirection)
{
	Break.addImpact(BreakImpact);
	Phase = EPhase::Stunned;
	PhaseTime = 0.f;
	ArmPitch = 120.f;  // El brazo sale despedido hacia atrás
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(FromDirection.GetSafeNormal2D());
	TiltVelocity += FVector2D(Local.X, Local.Y) * 160.f;
}

void ATargetDummy::Strike()
{
	AForgeCharacter* Hero = Cast<AForgeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Hero)
	{
		return;
	}
	forge::IncomingAttack Attack;
	Attack.enemyLevel = Level;
	Attack.enemyTier = Tier;
	switch (CurrentKind)
	{
	case TEXT('I'):
		Attack.damage = UnblockableDamage;
		Attack.impact = UnblockableImpact;
		Attack.unblockable = true;
		break;
	case TEXT('R'):
		Attack.damage = FastDamage;
		Attack.impact = FastImpact;
		break;
	default:
		Attack.damage = AttackDamage;
		Attack.impact = AttackImpact;
		break;
	}
	// Alcance: distancia y ángulo respecto a hacia dónde mira el muñeco al soltar el golpe.
	const FVector To = Hero->GetActorLocation() - GetActorLocation();
	const FVector Facing = FRotator(0.f, FacingYaw, 0.f).Vector();
	const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Facing | To.GetSafeNormal2D(), -1.f, 1.f)));
	Attack.inReach = To.Size2D() <= AttackReach + 42.f && Angle <= AttackHalfAngle && FMath::Abs(To.Z) < 200.f;
	Hero->ReceiveEnemyAttack(Attack, this);
}

void ATargetDummy::UpdateAttack(float DeltaSeconds)
{
	const AForgeCharacter* Hero = Cast<AForgeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const bool bInRange = Hero && !Hero->IsDead() && FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) <= AggroRange;
	auto FacePlayer = [&]()
	{
		if (Hero)
		{
			const float Want = (Hero->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation().Yaw;
			FacingYaw = FMath::FixedTurn(FacingYaw, Want, 360.f * DeltaSeconds);
		}
	};

	if (Break.vulnerable())
	{
		// Roto: no ataca mientras dura la ventana de remate.
		Phase = EPhase::Idle;
		PhaseTime = 0.f;
		return;
	}

	PhaseTime += DeltaSeconds;
	switch (Phase)
	{
	case EPhase::Idle:
		if (!bAttacks || !bInRange || AttackPattern.IsEmpty())
		{
			PhaseTime = 0.f;
			return;
		}
		FacePlayer();
		if (PhaseTime >= AttackPause)
		{
			CurrentKind = FChar::ToUpper(AttackPattern[PatternIndex % AttackPattern.Len()]);
			if (CurrentKind != TEXT('R') && CurrentKind != TEXT('I'))
			{
				CurrentKind = TEXT('N');
			}
			PatternIndex = (PatternIndex + 1) % AttackPattern.Len();
			Phase = EPhase::Telegraph;
			PhaseTime = 0.f;
			bWhooshed = false;
			if (CurrentKind == TEXT('I'))
			{
				AForgeFeel::Fx(this, "aviso_imparable", GetActorLocation() + FVector(0.f, 0.f, 90.f));
				AForgeFeel::Sound(this, "aviso_imparable", GetActorLocation());
			}
		}
		break;
	case EPhase::Telegraph:
		// Sigue al jugador hasta poco antes del golpe; después la dirección queda fija y se puede esquivar a un lado.
		if (TelegraphDuration() - PhaseTime > AimLockTime)
		{
			FacePlayer();
		}
		if (!bWhooshed && TelegraphDuration() - PhaseTime <= 0.12f)
		{
			bWhooshed = true;
			AForgeFeel::Sound(this, CurrentKind == TEXT('I') ? "enemigo_aire_pesado" : "enemigo_aire", GetActorLocation());
		}
		if (PhaseTime >= TelegraphDuration())
		{
			ArmPitch = -45.f;  // Golpe seco hacia abajo
			Strike();
			Phase = EPhase::Recover;
			PhaseTime = 0.f;
		}
		break;
	case EPhase::Recover:
		if (PhaseTime >= StrikeRecovery)
		{
			Phase = EPhase::Idle;
			PhaseTime = 0.f;
		}
		break;
	case EPhase::Stunned:
		if (PhaseTime >= ParriedStun)
		{
			Phase = EPhase::Idle;
			PhaseTime = AttackPause * 0.5f;
		}
		break;
	}
}

void ATargetDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Break.tick(DeltaSeconds);

	SinceHit += DeltaSeconds;
	if (SinceHit >= RecoverDelay)
	{
		Health = MaxHealth;
	}

	UpdateAttack(DeltaSeconds);

	// Brazo: abajo en reposo, levantado durante el aviso (más alto si es imparable).
	float WantPitch = -60.f;
	float ArmSpeed = 6.f;
	FLinearColor Color = IdleColor;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Break.vulnerable())
	{
		Color = BrokenColor;
	}
	else if (Phase == EPhase::Telegraph)
	{
		const float T = GetTelegraphFraction();
		if (CurrentKind == TEXT('I'))
		{
			WantPitch = 110.f;
			const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(Now) * 25.f);
			Color = FMath::Lerp(FLinearColor(0.3f, 0.f, 0.f), UnblockColor, Pulse);
		}
		else
		{
			WantPitch = 75.f;
			Color = FMath::Lerp(IdleColor, CurrentKind == TEXT('R') ? FastColor : WarnColor, FMath::Min(1.f, T * 1.5f));
		}
		ArmSpeed = CurrentKind == TEXT('R') ? 14.f : 8.f;
	}
	else if (Phase == EPhase::Stunned)
	{
		Color = StunColor;
		ArmSpeed = 2.f;
	}
	ArmPitch = FMath::FInterpTo(ArmPitch, WantPitch, DeltaSeconds, ArmSpeed);
	ArmPivot->SetRelativeRotation(FRotator(ArmPitch, 0.f, 0.f));
	SetColor(Color);

	// Muelle amortiguado hacia la posición vertical; roto, se queda inclinado.
	const FVector2D Rest = Break.vulnerable() ? FVector2D(-12.f, 0.f) : FVector2D::ZeroVector;
	const float Stiffness = 120.f;
	const float Damping = 9.f;
	TiltVelocity += ((Rest - Tilt) * Stiffness - TiltVelocity * Damping) * DeltaSeconds;
	Tilt += TiltVelocity * DeltaSeconds;
	Tilt.X = FMath::Clamp(Tilt.X, -40.f, 40.f);
	Tilt.Y = FMath::Clamp(Tilt.Y, -40.f, 40.f);
	SetActorRotation(FRotator(-Tilt.X, FacingYaw, Tilt.Y));
}

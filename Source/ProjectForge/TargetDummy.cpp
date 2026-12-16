#include "TargetDummy.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ATargetDummy::ATargetDummy()
{
	PrimaryActorTick.bCanEverTick = true;
	Tags.Add(TEXT("Fijable"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Body);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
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
}

void ATargetDummy::ReceiveHit(const forge::HitOutcome& Outcome, const FVector& FromDirection)
{
	Health = FMath::Max(0.0, Health - Outcome.damage);
	SinceHit = 0.f;
	if (Outcome.finisher)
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

void ATargetDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Break.tick(DeltaSeconds);

	SinceHit += DeltaSeconds;
	if (SinceHit >= RecoverDelay)
	{
		Health = MaxHealth;
	}

	// Muelle amortiguado hacia la posición vertical; roto, se queda inclinado.
	const FVector2D Rest = Break.vulnerable() ? FVector2D(-12.f, 0.f) : FVector2D::ZeroVector;
	const float Stiffness = 120.f;
	const float Damping = 9.f;
	TiltVelocity += ((Rest - Tilt) * Stiffness - TiltVelocity * Damping) * DeltaSeconds;
	Tilt += TiltVelocity * DeltaSeconds;
	Tilt.X = FMath::Clamp(Tilt.X, -40.f, 40.f);
	Tilt.Y = FMath::Clamp(Tilt.Y, -40.f, 40.f);
	SetActorRelativeRotation(FRotator(-Tilt.X, GetActorRotation().Yaw, Tilt.Y));
}

#include "ForgeCritter.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"

AForgeCritter::AForgeCritter()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	Walk = CreateDefaultSubobject<USceneComponent>(TEXT("Paseo"));
	Walk->SetupAttachment(RootComponent);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cuerpo"));
	Body->SetupAttachment(Walk);
	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cabeza"));
	Head->SetupAttachment(Body);
	LimbA = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MiembroA"));
	LimbA->SetupAttachment(Body);
	LimbB = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MiembroB"));
	LimbB->SetupAttachment(Body);
	for (UStaticMeshComponent* Part : {Body.Get(), Head.Get(), LimbA.Get(), LimbB.Get()})
	{
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
	}
}

void AForgeCritter::Dress()
{
	Body->SetStaticMesh(BodyMesh);
	Head->SetStaticMesh(HeadMesh);
	LimbA->SetStaticMesh(LimbMesh);
	LimbB->SetStaticMesh(Kind == EForgeCritter::Cat ? nullptr : LimbMesh.Get());  // El gato solo tiene una cola
	Head->SetRelativeLocation(HeadAt);
	LimbA->SetRelativeLocation(LimbAt);
	LimbB->SetRelativeLocation(FVector(LimbAt.X, -LimbAt.Y, LimbAt.Z));
	if (Kind == EForgeCritter::Bird)
	{
		LimbB->SetRelativeScale3D(FVector(1.0, -1.0, 1.0));
	}
	for (UStaticMeshComponent* Part : {Body.Get(), Head.Get(), LimbA.Get(), LimbB.Get()})
	{
		Part->SetCullDistance(Kind == EForgeCritter::Bird ? 0.f : ShowDistance);
		Part->SetCastShadow(Kind != EForgeCritter::Bird);
	}
}

void AForgeCritter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Dress();
}

void AForgeCritter::BeginPlay()
{
	Super::BeginPlay();
	Dress();
	Clock = Phase;
	if (Kind == EForgeCritter::Hen)
	{
		forge::HenConfig Config;
		Config.roam = Roam / 100.0;
		Config.speed = HenSpeed / 100.0;
		Brain.Emplace(GetTypeHash(GetName()), Config);
	}
}

void AForgeCritter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	switch (Kind)
	{
	case EForgeCritter::Hen: TickHen(DeltaSeconds); break;
	case EForgeCritter::Cat: TickCat(DeltaSeconds); break;
	case EForgeCritter::Bird: TickBird(); break;
	}
}

void AForgeCritter::TickHen(float DeltaSeconds)
{
	if (!Brain)
	{
		return;
	}
	Brain->update(DeltaSeconds);
	const float Neck = static_cast<float>(Brain->neck()), Stride = static_cast<float>(Brain->stride());
	Walk->SetRelativeLocationAndRotation(FVector(Brain->x() * 100.0, Brain->y() * 100.0, 0.0), FRotator(0.0, FMath::RadiansToDegrees(Brain->yaw()), 0.0));
	Body->SetRelativeRotation(FRotator(-24.f * Neck, 0.f, 3.f * Stride));
	// Al andar, la cabeza va a golpes; al picotear, baja hasta el suelo.
	Head->SetRelativeLocation(HeadAt + FVector(2.2f * FMath::Abs(Stride), 0.f, 0.f));
	Head->SetRelativeRotation(FRotator(-78.f * Neck, 0.f, 0.f));
	LimbA->SetRelativeRotation(FRotator(24.f * Neck + 34.f * Stride, 0.f, 0.f));
	LimbB->SetRelativeRotation(FRotator(24.f * Neck - 34.f * Stride, 0.f, 0.f));
}

void AForgeCritter::TickCat(float DeltaSeconds)
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	float Wanted = 18.f * FMath::Sin(Clock * 0.35f) * FMath::Sin(Clock * 0.13f);
	if (Hero && FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) < CatLookDistance)
	{
		const float To = static_cast<float>((Hero->GetActorLocation() - GetActorLocation()).Rotation().Yaw - GetActorRotation().Yaw);
		Wanted = FMath::Clamp(FRotator::NormalizeAxis(To), -80.f, 80.f);
	}
	Look = FMath::FInterpTo(Look, Wanted, DeltaSeconds, 3.f);
	Head->SetRelativeRotation(FRotator(0.f, Look, 0.f));
	LimbA->SetRelativeRotation(FRotator(0.f, 16.f * FMath::Sin(Clock * 1.1f) + 7.f * FMath::Sin(Clock * 2.7f), 0.f));
	Body->SetRelativeScale3D(FVector(1.f, 1.f, 1.f + 0.012f * FMath::Sin(Clock * 1.8f)));  // Respira
}

void AForgeCritter::TickBird()
{
	const float Angle = Clock * BirdSpeed / FMath::Max(100.f, Roam);
	const float Wide = Roam * (1.f + 0.16f * FMath::Sin(Clock * 0.31f + Phase));
	const FVector At(FMath::Cos(Angle) * Wide, FMath::Sin(Angle) * Wide * 0.8f, 160.f * FMath::Sin(Clock * 0.23f + Phase * 2.f));
	Walk->SetRelativeLocationAndRotation(At, FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(0.8f * FMath::Cos(Angle), -FMath::Sin(Angle))), 22.f));
	// Aletea a rachas y planea entre medias.
	const float Effort = FMath::SmoothStep(-0.1f, 0.5f, FMath::Sin(Clock * 0.7f + Phase * 3.f));
	const float Flap = 12.f + (38.f * FMath::Sin(Clock * 15.f) - 6.f) * Effort;
	LimbA->SetRelativeRotation(FRotator(0.f, 0.f, -Flap));
	LimbB->SetRelativeRotation(FRotator(0.f, 0.f, Flap));
}

#include "ForgeEnemyProjectile.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "ForgeCharacter.h"

#include "forge/EnemySounds.h"
#include "ForgeOutfitVisual.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

AForgeEnemyProjectile::AForgeEnemyProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(true);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Cube.Succeeded())
	{
		Mesh->SetStaticMesh(Cube.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
	}
}

void AForgeEnemyProjectile::Launch(AActor* InThrower, AForgeCharacter* InHero, const forge::IncomingAttack& InAttack,
	const FVector& InDirection, float InSpeed, float InMaxRange, float InHitRadius, float Length, const FLinearColor& Color)
{
	Thrower = InThrower;
	Hero = InHero;
	Attack = InAttack;
	Attack.inReach = true;
	const FVector Dir = InDirection.IsNearlyZero() ? FVector::ForwardVector : InDirection.GetSafeNormal();
	// Un pelín hacia arriba para compensar la caída a media distancia.
	Velocity = (Dir + FVector(0.f, 0.f, 0.04f)).GetSafeNormal() * InSpeed;
	MaxRange = InMaxRange;
	HitRadius = InHitRadius;
	Mesh->SetRelativeScale3D(FVector(FMath::Max(40.f, Length) / 100.f, 0.04f, 0.04f));  // Asta larga y fina
	if (UMaterialInterface* Base = Mesh->GetMaterial(0))
	{
		Material = UMaterialInstanceDynamic::Create(Base, this);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Mesh->SetMaterial(0, Material);
	}
	SetActorRotation(Velocity.Rotation());
	bLaunched = true;
}

void AForgeEnemyProjectile::Dress(forge::OutfitKind Kind)
{
	const FVector Stick = Mesh->GetRelativeScale3D();
	Mesh->SetRelativeScale3D(FVector::OneVector);  // La escala fina era para el cubo
	if (UProceduralMeshComponent* Model = FForgeOutfitVisual::MakeWeapon(Mesh, Kind))
	{
		// El modelo se mide desde la empuñadura; el proyectil, desde su centro.
		Model->SetRelativeLocation(FVector(-Model->CalcBounds(FTransform::Identity).Origin.X, 0.0, 0.0));
		Mesh->SetStaticMesh(nullptr);
	}
	else
	{
		Mesh->SetRelativeScale3D(Stick);
	}
}

void AForgeEnemyProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bLaunched)
	{
		return;
	}
	if (bStuck)
	{
		StuckLeft -= DeltaSeconds;
		if (StuckLeft <= 0.f)
		{
			Destroy();
		}
		return;
	}
	Velocity.Z -= Gravity * DeltaSeconds;
	const FVector From = GetActorLocation();
	const FVector To = From + Velocity * DeltaSeconds;
	SetActorRotation(Velocity.Rotation());

	// ¿Pasa cerca del jugador en este tramo? (punto más cercano del segmento al centro de su cápsula)
	if (AForgeCharacter* Target = Hero.Get())
	{
		if (!Target->IsDead())
		{
			const FVector P = FMath::ClosestPointOnSegment(Target->GetActorLocation(), From, To);
			const FVector D = Target->GetActorLocation() - P;
			if (D.Size2D() <= HitRadius + 34.f && FMath::Abs(D.Z) <= 95.f)
			{
				// La defensa del jugador decide: esquiva, bloqueo, parry o golpe. El golpe viene de la jabalina.
				Target->ReceiveEnemyAttack(Attack, this, forge::hitSound(forge::OutfitKind::Javelineer));
				Destroy();
				return;
			}
		}
	}
	// Choca con el escenario: se queda clavada un rato.
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeJavelin), false, this);
	if (Thrower.IsValid())
	{
		Params.AddIgnoredActor(Thrower.Get());
	}
	if (Hero.IsValid())
	{
		Params.AddIgnoredActor(Hero.Get());
	}
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params))
	{
		SetActorLocation(Hit.ImpactPoint - Velocity.GetSafeNormal() * 30.f);
		bStuck = true;
		StuckLeft = StuckSeconds;
		return;
	}
	SetActorLocation(To);
	Travelled += FVector::Dist(From, To);
	if (Travelled >= MaxRange)
	{
		Destroy();
	}
}

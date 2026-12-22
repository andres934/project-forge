#include "ForgeProjectile.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "ForgeCharacter.h"
#include "ForgeCombatant.h"
#include "ForgeFeel.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AForgeProjectile::AForgeProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Sphere.Succeeded())
	{
		SphereMesh = Sphere.Object;
	}
	if (Cube.Succeeded())
	{
		CubeMesh = Cube.Object;
	}
	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
	}
}

void AForgeProjectile::Launch(AForgeCharacter* InHero, const forge::AttackAction& InAction, const forge::ProjectileSpec& InSpec,
	const FVector& InDirection, bool bWide, const FLinearColor& Color)
{
	Hero = InHero;
	Action = InAction;
	Spec = InSpec;
	Direction = InDirection.GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		Direction = FVector::ForwardVector;
	}
	SetActorRotation(Direction.Rotation());
	const float Size = static_cast<float>(Spec.radius) / 50.f;  // Las formas bÃ¡sicas miden 100 cm
	if (bWide && CubeMesh)
	{
		Mesh->SetStaticMesh(CubeMesh);
		BaseScale = FVector(0.12f, 1.3f * Size, 0.06f);  // Media luna plana provisional
	}
	else if (SphereMesh)
	{
		Mesh->SetStaticMesh(SphereMesh);
		BaseScale = FVector(1.2f * Size, 0.8f * Size, 0.8f * Size);
	}
	SetActorScale3D(BaseScale);
	if (UMaterialInterface* Base = Mesh->GetMaterial(0))
	{
		Material = UMaterialInstanceDynamic::Create(Base, this);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Mesh->SetMaterial(0, Material);
	}
	const AForgeFeel* Feel = AForgeFeel::Get(this);
	bGlow = !bWide && Feel && Feel->HasVisuals();
	Mesh->SetVisibility(!bGlow);
	bLaunched = true;
}

void AForgeProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bLaunched || !Hero.IsValid())
	{
		Destroy();
		return;
	}

	const FVector From = GetActorLocation();
	const float Step = static_cast<float>(Spec.speed) * DeltaSeconds;
	const FVector To = From + Direction * Step;

	// El escenario la deshace; los muÃ±ecos y enemigos no la paran aquÃ­ (se golpean abajo).
	FHitResult Wall;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeProjectile), false, this);
	Params.AddIgnoredActor(Hero.Get());
	if (GetWorld()->LineTraceSingleByChannel(Wall, From, To, ECC_Visibility, Params) && !Cast<IForgeCombatant>(Wall.GetActor()))
	{
		if (bGlow)
		{
			AForgeFeel::Fx(this, "onda_choque", Wall.ImpactPoint, -Direction);
			AForgeFeel::Sound(this, "onda_choque", Wall.ImpactPoint, 0.7f);
		}
		Destroy();
		return;
	}
	SetActorLocation(To);
	Travelled += Step;
	if (bGlow)
	{
		GlowTimer -= DeltaSeconds;
		if (GlowTimer <= 0.f)
		{
			GlowTimer = 0.028f;
			const float Fade = FMath::Clamp((static_cast<float>(Spec.range) - Travelled) / 300.f, 0.3f, 1.f);
			AForgeFeel::Fx(this, "onda_vuelo", To, Direction, Fade * static_cast<float>(Spec.radius) / 40.f);
		}
	}

	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	const float Radius = static_cast<float>(Spec.radius);
	GetWorld()->OverlapMultiByObjectType(Overlaps, To, FQuat::Identity, Objects, FCollisionShape::MakeCapsule(Radius, Radius + 60.f), Params);
	for (const FOverlapResult& O : Overlaps)
	{
		AActor* Victim = O.GetActor();
		IForgeCombatant* Target = Cast<IForgeCombatant>(Victim);
		if (!Target || !Target->IsAlive() || AlreadyHit.Contains(Victim))
		{
			continue;
		}
		AlreadyHit.Add(Victim);
		Hero->ApplyProjectileHit(Victim, Action, Direction);
		if (!Spec.pierce)
		{
			Destroy();
			return;
		}
	}

	// Se desvanece en el Ãºltimo tramo de su alcance.
	const float Left = static_cast<float>(Spec.range) - Travelled;
	if (Left <= 0.f)
	{
		Destroy();
		return;
	}
	if (Left < 300.f)
	{
		SetActorScale3D(BaseScale * FMath::Max(0.2f, Left / 300.f));
	}
}

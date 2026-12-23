#include "ForgeStation.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ForgeCharacter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AForgeStation::AForgeStation()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	InteractRadius = 230.f;

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Resplandor"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetLightColor(FLinearColor(1.f, 0.45f, 0.12f));
	Glow->SetAttenuationRadius(500.f);
	Glow->SetCastShadows(false);
	Glow->SetIntensity(0.f);

	Embers = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Brasas"));
	Embers->SetupAttachment(RootComponent);
	Embers->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Embers->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Embers->SetStaticMesh(Cube.Object);
	}
}

void AForgeStation::BeginPlay()
{
	Super::BeginPlay();
	Glow->SetRelativeLocation(GlowOffset + FVector(0.f, 0.f, 30.f));
	const bool bFurnace = GetKind() == forge::CraftStation::Furnace;
	Embers->SetVisibility(bFurnace);
	if (bFurnace)
	{
		Embers->SetRelativeLocation(GlowOffset);
		Embers->SetRelativeScale3D(EmberSize / 100.f);
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Base, this);
			Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.22f, 0.02f));
			Embers->SetMaterial(0, Paint);
		}
	}
}

forge::CraftStation AForgeStation::GetKind() const
{
	if (StationId == TEXT("horno")) return forge::CraftStation::Furnace;
	if (StationId == TEXT("banco")) return forge::CraftStation::Bench;
	return forge::CraftStation::Anvil;
}

FString AForgeStation::GetInteractPrompt() const
{
	switch (GetKind())
	{
	case forge::CraftStation::Furnace: return TEXT("fundir en el horno");
	case forge::CraftStation::Anvil: return TEXT("forjar en el yunque");
	case forge::CraftStation::Bench: return PromptOr(TEXT("trabajar en el banco de carpintero"));
	}
	return TEXT("usar");
}

void AForgeStation::Interact(AActor* User)
{
	if (AForgeCharacter* Hero = Cast<AForgeCharacter>(User))
	{
		Hero->OpenStation(this);
		if (Hero->GetMenuTab() != EForgeMenuTab::None)
		{
			AttendantTalks(*Hero);  // Al cerrar con E no repite la frase
		}
	}
}

void AForgeStation::OnHammer()
{
	if (GetKind() == forge::CraftStation::Anvil)
	{
		Heat = 1.f;
	}
}

void AForgeStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetKind() == forge::CraftStation::Furnace)
	{
		// Siempre encendido; al fundir se aviva. El parpadeo es provisional hasta las partículas (hito 15).
		Heat = FMath::FInterpTo(Heat, bBusy ? 1.f : 0.35f, DeltaSeconds, 2.5f);
		Phase += DeltaSeconds;
		const float Flicker = 1.f + 0.12f * FMath::Sin(Phase * 11.f) + 0.08f * FMath::Sin(Phase * 23.f);
		Glow->SetIntensity(5000.f * Heat * Flicker);
	}
	else if (Heat > 0.f)
	{
		Heat = FMath::Max(0.f, Heat - DeltaSeconds * 7.f);
		Glow->SetIntensity(6000.f * Heat);
	}
}

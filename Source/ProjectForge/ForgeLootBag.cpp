#include "ForgeLootBag.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AForgeLootBag::AForgeLootBag()
{
	PrimaryActorTick.bCanEverTick = true;

	Sack = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sack"));
	RootComponent = Sack;
	Sack->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// Columna de luz alta para encontrarla de lejos.
	Beacon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beacon"));
	Beacon->SetupAttachment(Sack);
	Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beacon->SetCastShadow(false);
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Sack);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(40.f);
	Label->SetTextRenderColor(FColor(255, 220, 120));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Sphere.Succeeded())
	{
		Sack->SetStaticMesh(Sphere.Object);
		Sack->SetWorldScale3D(FVector(0.6f, 0.6f, 0.45f));
	}
	if (Cylinder.Succeeded())
	{
		Beacon->SetStaticMesh(Cylinder.Object);
		Beacon->SetAbsolute(false, false, true);
		Beacon->SetRelativeLocation(FVector(0.f, 0.f, 600.f / 0.45f * 0.5f));
		Beacon->SetWorldScale3D(FVector(0.08f, 0.08f, 6.f));
	}
	if (ShapeMaterial.Succeeded())
	{
		Sack->SetMaterial(0, ShapeMaterial.Object);
		Beacon->SetMaterial(0, ShapeMaterial.Object);
	}
	Label->SetAbsolute(false, false, true);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 90.f / 0.45f));
	Label->SetWorldScale3D(FVector(1.f));
}

void AForgeLootBag::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Base = Sack->GetMaterial(0))
	{
		Material = UMaterialInstanceDynamic::Create(Base, this);
		Sack->SetMaterial(0, Material);
		Beacon->SetMaterial(0, Material);
		Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.75f, 0.1f));
	}
}

void AForgeLootBag::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// Pulso suave para que se vea en el gris.
	if (Material)
	{
		const float Pulse = 0.75f + 0.25f * FMath::Sin(Age * 3.f);
		Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.75f, 0.1f) * Pulse);
	}
	// El texto mira siempre a la cámara.
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (PC->PlayerCameraManager)
		{
			const FVector ToCamera = PC->PlayerCameraManager->GetCameraLocation() - Label->GetComponentLocation();
			Label->SetWorldRotation(FRotator(0.f, ToCamera.Rotation().Yaw, 0.f));
		}
	}
}

void AForgeLootBag::SetInfo(int32 Materials, double SecondsLeft)
{
	const int32 Total = FMath::Max(0, static_cast<int32>(SecondsLeft));
	Label->SetText(FText::FromString(FString::Printf(TEXT("Tu bolsa: %d materiales\nCaduca en %02d:%02d:%02d de juego"),
		Materials, Total / 3600, (Total / 60) % 60, Total % 60)));
}

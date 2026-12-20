#include "ForgeDoor.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float PostWidth = 20.f;  // Ancho de cada poste del marco y alto del dintel (cm)
constexpr float LeafThickness = 10.f;
}

AForgeDoor::AForgeDoor()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	PostLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PostLeft"));
	PostRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PostRight"));
	Lintel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lintel"));
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Handle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Handle"));
	PostLeft->SetupAttachment(Root);
	PostRight->SetupAttachment(Root);
	Lintel->SetupAttachment(Root);
	Hinge->SetupAttachment(Root);
	Leaf->SetupAttachment(Hinge);
	Handle->SetupAttachment(Hinge);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	for (UStaticMeshComponent* Part : {PostLeft.Get(), PostRight.Get(), Lintel.Get(), Leaf.Get(), Handle.Get()})
	{
		if (Cube.Succeeded())
		{
			Part->SetStaticMesh(Cube.Object);
		}
		if (ShapeMaterial.Succeeded())
		{
			Part->SetMaterial(0, ShapeMaterial.Object);
		}
		Part->SetCollisionProfileName(TEXT("BlockAll"));
	}
	// El pomo es solo decoración: sin colisión para no engancharse al pasar.
	Handle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ApplySize();
}

void AForgeDoor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplySize();
	ApplyColors();
}

void AForgeDoor::BeginPlay()
{
	Super::BeginPlay();
	forge::DoorConfig Config;
	Config.openSeconds = OpenSeconds;
	Config.autoCloseSeconds = AutoCloseSeconds;
	Config.startsOpen = bStartsOpen;
	Door = forge::Door(Config);
	ApplySize();
	ApplyColors();
}

void AForgeDoor::ApplySize()
{
	// Ejes locales: X atraviesa la puerta (fondo), Y es el ancho del hueco, Z hacia arriba. Origen = centro del
	// hueco a ras de suelo. Los cubos básicos miden 100 cm: la escala es el tamaño / 100.
	const float W = DoorWidth, H = DoorHeight, T = FrameThickness;
	PostLeft->SetRelativeLocation(FVector(0.f, -(W + PostWidth) * 0.5f, (H + PostWidth) * 0.5f));
	PostLeft->SetRelativeScale3D(FVector(T, PostWidth, H + PostWidth) / 100.f);
	PostRight->SetRelativeLocation(FVector(0.f, (W + PostWidth) * 0.5f, (H + PostWidth) * 0.5f));
	PostRight->SetRelativeScale3D(PostLeft->GetRelativeScale3D());
	Lintel->SetRelativeLocation(FVector(0.f, 0.f, H + PostWidth * 0.5f));
	Lintel->SetRelativeScale3D(FVector(T, W, PostWidth) / 100.f);

	// La bisagra va en el borde izquierdo del hueco; la hoja cuelga de ella con 1 cm de holgura por lado.
	Hinge->SetRelativeLocation(FVector(0.f, -W * 0.5f, 0.f));
	Leaf->SetRelativeLocation(FVector(0.f, W * 0.5f, H * 0.5f + 0.5f));
	Leaf->SetRelativeScale3D(FVector(LeafThickness, W - 2.f, H - 1.f) / 100.f);
	Handle->SetRelativeLocation(FVector(0.f, W - 22.f, H * 0.36f));
	Handle->SetRelativeScale3D(FVector(LeafThickness + 12.f, 6.f, 6.f) / 100.f);
	Hinge->SetRelativeRotation(FRotator(0.f, SwingSign * OpenAngle * Door.openFraction(), 0.f));
}

void AForgeDoor::ApplyColors()
{
	auto Paint = [](UStaticMeshComponent* Part, const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
		if (!Material)
		{
			Material = Part->CreateAndSetMaterialInstanceDynamic(0);
		}
		if (Material)
		{
			Material->SetVectorParameterValue(TEXT("Color"), Color);
		}
	};
	Paint(PostLeft, FrameColor);
	Paint(PostRight, FrameColor);
	Paint(Lintel, FrameColor);
	Paint(Leaf, LeafColor);
	Paint(Handle, FLinearColor(0.55f, 0.45f, 0.2f));
}

void AForgeDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const forge::DoorState Before = Door.state();
	Door.update(DeltaSeconds);
	if (Before == forge::DoorState::Closed && Door.state() == forge::DoorState::Closed)
	{
		return;
	}
	// Suavizado de entrada y salida para que la hoja no arranque ni frene en seco.
	const float Eased = FMath::InterpEaseInOut(0.f, 1.f, static_cast<float>(Door.openFraction()), 2.f);
	// Sin barrido: la hoja no empuja al personaje, lo atraviesa mientras gira (evita que se quede atascado).
	Hinge->SetRelativeRotation(FRotator(0.f, SwingSign * OpenAngle * Eased, 0.f));
}

FString AForgeDoor::GetInteractPrompt() const
{
	return Door.isOpenOrOpening() ? TEXT("cerrar la puerta") : TEXT("abrir la puerta");
}

void AForgeDoor::Interact(AActor* User)
{
	if (!Door.isOpenOrOpening() && Door.openFraction() <= 0.0 && User)
	{
		// Desde cerrada, se abre hacia el lado contrario a quien la empuja.
		const FVector Local = GetActorTransform().InverseTransformPosition(User->GetActorLocation());
		SwingSign = Local.X < 0.f ? -1.f : 1.f;  // Con giro positivo la hoja va hacia -X
	}
	Door.interact();
}

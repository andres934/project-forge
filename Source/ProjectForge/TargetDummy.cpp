#include "TargetDummy.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ATargetDummy::ATargetDummy()
{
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
		// Relativo al cuerpo escalado: queda encima del cilindro.
		Head->SetRelativeLocation(FVector(0.f, 0.f, 75.f));
		Head->SetRelativeScale3D(FVector(0.7f, 0.7f, 0.35f));
	}
}

#include "ForgeInstanceGroup.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"

namespace
{
	// Nombre estable del componente: identifica malla, colisión y visibilidad.
	FName ComponentName(const UStaticMesh* Mesh, bool bCollision, bool bVisible)
	{
		return FName(*FString::Printf(TEXT("HISM_%s_%s%s"), *Mesh->GetName(), bCollision ? TEXT("C") : TEXT("N"),
			bVisible ? TEXT("V") : TEXT("O")));
	}
}

AForgeInstanceGroup::AForgeInstanceGroup()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	RootComponent = Root;
}

UHierarchicalInstancedStaticMeshComponent* AForgeInstanceGroup::FindOrCreateComponent(UStaticMesh* Mesh, bool bCollision,
	bool bVisible)
{
	const FName Name = ComponentName(Mesh, bCollision, bVisible);
	TArray<UHierarchicalInstancedStaticMeshComponent*> Existing;
	GetComponents(Existing);
	for (UHierarchicalInstancedStaticMeshComponent* Component : Existing)
	{
		if (Component->GetFName() == Name)
		{
			return Component;
		}
	}

	auto* Component = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, Name, RF_Transactional);
	Component->SetMobility(EComponentMobility::Static);
	Component->SetStaticMesh(Mesh);
	Component->SetupAttachment(Root);
	if (bCollision)
	{
		Component->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	}
	else
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Component->SetVisibility(bVisible);
	Component->SetHiddenInGame(!bVisible);
	Component->SetCastShadow(bVisible && bCastShadows);
	if (bVisible && CullDistance > 0.0f)
	{
		Component->SetCullDistances(0, static_cast<int32>(CullDistance));
	}
	AddInstanceComponent(Component);
	Component->RegisterComponent();
	return Component;
}

int32 AForgeInstanceGroup::AddMeshInstance(UStaticMesh* Mesh, const FTransform& WorldTransform, bool bCollision,
	bool bVisible)
{
	if (!Mesh)
	{
		return -1;
	}
	UHierarchicalInstancedStaticMeshComponent* Component = FindOrCreateComponent(Mesh, bCollision, bVisible);
	return Component->AddInstance(WorldTransform, /*bWorldSpace=*/true);
}

void AForgeInstanceGroup::SetCullDistance(float Distance)
{
	CullDistance = FMath::Max(0.0f, Distance);
}

void AForgeInstanceGroup::SetCastShadows(bool bCast)
{
	bCastShadows = bCast;
}

int32 AForgeInstanceGroup::GetInstanceCount() const
{
	int32 Total = 0;
	TArray<UHierarchicalInstancedStaticMeshComponent*> Components;
	GetComponents(Components);
	for (const UHierarchicalInstancedStaticMeshComponent* Component : Components)
	{
		Total += Component->GetInstanceCount();
	}
	return Total;
}

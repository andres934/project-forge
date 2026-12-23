#include "ForgeHandPose.h"

#include "AnimationRuntime.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"

bool ForgeComputeHandGripPose(const USkeletalMesh* Mesh, FQuat& OutRotation, FVector& OutLocation, bool bLeft)
{
	OutRotation = FQuat::Identity;
	OutLocation = FVector::ZeroVector;
	if (!Mesh)
	{
		return false;
	}
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	const int32 HandIdx = Ref.FindBoneIndex(bLeft ? TEXT("hand_l") : TEXT("hand_r"));
	const int32 IndexIdx = Ref.FindBoneIndex(bLeft ? TEXT("index_01_l") : TEXT("index_01_r"));
	const int32 PinkyIdx = Ref.FindBoneIndex(bLeft ? TEXT("pinky_01_l") : TEXT("pinky_01_r"));
	const int32 MiddleIdx = Ref.FindBoneIndex(bLeft ? TEXT("middle_01_l") : TEXT("middle_01_r"));
	if (HandIdx == INDEX_NONE || IndexIdx == INDEX_NONE || PinkyIdx == INDEX_NONE || MiddleIdx == INDEX_NONE)
	{
		return false;
	}
	// Postura de referencia del esqueleto: los nudillos no cambian respecto a la mano aunque los dedos se cierren.
	const FTransform HandT = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, HandIdx);
	const FVector Index = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, IndexIdx).GetLocation();
	const FVector Pinky = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, PinkyIdx).GetLocation();
	const FVector Middle = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, MiddleIdx).GetLocation();
	const FVector BladeDir = HandT.InverseTransformVectorNoScale((Index - Pinky).GetSafeNormal());
	const FVector FingerDir = HandT.InverseTransformVectorNoScale((Middle - HandT.GetLocation()).GetSafeNormal());
	OutRotation = FRotationMatrix::MakeFromXY(BladeDir, FingerDir).ToQuat();
	// El mango pasa por dentro del puño: entre la muñeca y los nudillos, algo más cerca de estos.
	const FVector Knuckles = (Index + Pinky) * 0.5f;
	OutLocation = HandT.InverseTransformPosition(FMath::Lerp(HandT.GetLocation(), Knuckles, 0.6f));
	// El mango empieza por debajo del meñique.
	OutLocation -= OutRotation.RotateVector(FVector(FVector::Dist(Index, Pinky) * 0.9f + 4.f, 0.f, 0.f));
	return true;
}

UStaticMesh* ForgeFindCraftToolMesh(EForgeCraftTool Tool)
{
	const TCHAR* Name = Tool == EForgeCraftTool::Hammer ? TEXT("SM_Util_Martillo") : Tool == EForgeCraftTool::Saw ? TEXT("SM_Util_Sierra")
						: Tool == EForgeCraftTool::Tongs ? TEXT("SM_Util_Tenazas") : nullptr;
	if (!Name)
	{
		return nullptr;
	}
	const FString Package = FString(TEXT("/Game/Local/Pueblo/")) + Name;
	return FPackageName::DoesPackageExist(Package) ? LoadObject<UStaticMesh>(nullptr, *(Package + TEXT(".") + Name)) : nullptr;
}

void ForgeResetToolParts(UStaticMeshComponent& Handle, UStaticMeshComponent& Head)
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	for (UStaticMeshComponent* Part : {&Handle, &Head})
	{
		if (Part->GetStaticMesh() != Cube)
		{
			Part->SetStaticMesh(Cube);
			Part->SetMaterial(0, Paint);
		}
	}
}

void ForgeShapeCraftTool(UStaticMeshComponent& Handle, UStaticMeshComponent& Head, EForgeCraftTool Tool)
{
	if (UStaticMesh* Own = ForgeFindCraftToolMesh(Tool))
	{
		Handle.EmptyOverrideMaterials();
		Handle.SetStaticMesh(Own);
		Handle.SetRelativeTransform(FTransform::Identity);
		Head.SetStaticMesh(nullptr);
		return;
	}
	ForgeResetToolParts(Handle, Head);
	if (Tool == EForgeCraftTool::Saw)
	{
		// Sierra: mango corto dentro del puño y hoja larga hacia delante.
		Handle.SetRelativeScale3D(FVector(0.13f, 0.035f, 0.03f));
		Handle.SetRelativeLocation(FVector(10.3f, 0.f, -2.f));
		Head.SetRelativeScale3D(FVector(0.11f, 0.56f, 0.006f));
		Head.SetRelativeLocation(FVector(6.5f, 29.5f, -2.f));
	}
	else
	{
		// Martillo de forja o maza de carpintero, a una mano.
		Handle.SetRelativeScale3D(FVector(0.36f, 0.03f, 0.03f));
		Handle.SetRelativeLocation(FVector(11.f, 0.f, 0.f));
		Head.SetRelativeScale3D(Tool == EForgeCraftTool::Mallet ? FVector(0.09f, 0.15f, 0.08f) : FVector(0.055f, 0.16f, 0.055f));
		Head.SetRelativeLocation(FVector(27.f, 1.f, 0.f));
	}
	const auto Paint = [](UStaticMeshComponent& Piece, const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* Made = Cast<UMaterialInstanceDynamic>(Piece.GetMaterial(0));
		Made = Made ? Made : Piece.CreateAndSetMaterialInstanceDynamic(0);
		if (Made)
		{
			Made->SetVectorParameterValue(TEXT("Color"), Color);
		}
	};
	Paint(Handle, FLinearColor(0.25f, 0.14f, 0.06f));
	Paint(Head, Tool == EForgeCraftTool::Mallet ? FLinearColor(0.42f, 0.27f, 0.13f) : FLinearColor(0.30f, 0.31f, 0.33f));
}

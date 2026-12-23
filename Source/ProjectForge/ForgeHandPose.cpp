#include "ForgeHandPose.h"

#include "AnimationRuntime.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

bool ForgeComputeHandGripPose(const USkeletalMesh* Mesh, FQuat& OutRotation, FVector& OutLocation)
{
	OutRotation = FQuat::Identity;
	OutLocation = FVector::ZeroVector;
	if (!Mesh)
	{
		return false;
	}
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	const int32 HandIdx = Ref.FindBoneIndex(TEXT("hand_r"));
	const int32 IndexIdx = Ref.FindBoneIndex(TEXT("index_01_r"));
	const int32 PinkyIdx = Ref.FindBoneIndex(TEXT("pinky_01_r"));
	const int32 MiddleIdx = Ref.FindBoneIndex(TEXT("middle_01_r"));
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

void ForgeShapeCraftTool(UStaticMeshComponent& Handle, UStaticMeshComponent& Head, EForgeCraftTool Tool)
{
	if (Tool == EForgeCraftTool::Saw)
	{
		// Sierra: mango corto en la mano y hoja larga hacia delante.
		Handle.SetRelativeScale3D(FVector(0.13f, 0.06f, 0.03f));
		Handle.SetRelativeLocation(FVector::ZeroVector);
		Head.SetRelativeScale3D(FVector(0.11f, 0.58f, 0.006f));
		Head.SetRelativeLocation(FVector(0.f, 32.f, 0.f));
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

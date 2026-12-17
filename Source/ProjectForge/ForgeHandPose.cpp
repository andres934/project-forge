#include "ForgeHandPose.h"

#include "AnimationRuntime.h"
#include "Engine/SkeletalMesh.h"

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

#include "ForgeAnimInstance.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ForgeCharacter.h"

// ---------------------------------------------------------------- Instancia (hilo de juego)

FAnimInstanceProxy* UForgeAnimInstance::CreateAnimInstanceProxy()
{
	return new FForgeAnimInstanceProxy(this);
}

void UForgeAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}

void UForgeAnimInstance::UpdateChargeOverlay(float DeltaSeconds)
{
	const AForgeCharacter* Character = Cast<AForgeCharacter>(TryGetPawnOwner());
	UAnimSequence* Anim = nullptr;
	float Time = 0.f;
	const bool bCharging = Character && Character->GetChargePose(Anim, Time);
	if (bCharging)
	{
		OverlayAnim = Anim;
		OverlayTime = Time;
		OverlayWeight = FMath::Min(1.f, OverlayWeight + DeltaSeconds / FMath::Max(0.01f, ChargeBlendIn));
	}
	else
	{
		// Al soltar se mantiene el último tiempo mientras se desvanece: la descarga entra desde esa pose.
		OverlayWeight = FMath::Max(0.f, OverlayWeight - DeltaSeconds / FMath::Max(0.01f, ChargeBlendOut));
		if (OverlayWeight <= 0.f)
		{
			OverlayAnim = nullptr;
		}
	}
	// Golpe con pasos (animación con movimiento raíz): sus piernas mandan sobre el ajuste de pies al suelo.
	LegAnim = nullptr;
	LegWeight = 0.f;
	if (Character && Character->WantsAttackLegs())
	{
		if (const FAnimMontageInstance* Instance = GetActiveMontageInstance())
		{
			const UAnimMontage* Montage = Instance->Montage;
			if (Montage && Montage->SlotAnimTracks.Num() > 0 && Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.Num() > 0)
			{
				const FAnimSegment& Segment = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
				UAnimSequence* Sequence = Cast<UAnimSequence>(Segment.GetAnimReference());
				if (Sequence && Sequence->HasRootMotion())
				{
					LegAnim = Sequence;
					LegTime = Segment.ConvertTrackPosToAnimPos(Instance->GetPosition());
					LegWeight = Instance->GetWeight();
				}
			}
		}
	}

	const float Speed = Character ? static_cast<float>(Character->GetVelocity().Size2D()) : 0.f;
	const float WantLower = 1.f - FMath::Clamp((Speed - StillSpeed) / FMath::Max(1.f, MoveSpeed - StillSpeed), 0.f, 1.f);
	LowerFactor = FMath::FInterpTo(LowerFactor, WantLower, DeltaSeconds, 10.f);
}

void UForgeAnimInstance::SetGrip(bool bClosed)
{
	if (!bClosed || Grip.Num() > 0)
	{
		if (!bClosed)
		{
			Grip.Reset();
		}
		return;
	}
	const USkeletalMeshComponent* Component = GetSkelMeshComponent();
	const USkeletalMesh* Mesh = Component ? Component->GetSkeletalMeshAsset() : nullptr;
	if (!Mesh)
	{
		return;
	}
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	bool bFound = true;
	auto Rest = [&](const FString& Bone)
	{
		const int32 Index = Ref.FindBoneIndex(FName(*Bone));
		bFound &= Index != INDEX_NONE;
		return Index == INDEX_NONE ? FTransform::Identity : FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Index);
	};
	// Los mismos ejes que Tools/Editor/forge_pose.py: la palma mira al cuerpo y el giro positivo dobla hacia ella.
	const FVector Hand = Rest(TEXT("hand_r")).GetLocation();
	const FVector Fingers = (Rest(TEXT("middle_01_r")).GetLocation() - Hand).GetSafeNormal();
	const FVector Knuckles = (Rest(TEXT("index_01_r")).GetLocation() - Rest(TEXT("pinky_01_r")).GetLocation()).GetSafeNormal();
	FVector Palm = FVector::CrossProduct(Fingers, Knuckles).GetSafeNormal();
	if (Palm.X * (Rest(TEXT("spine_01")).GetLocation().X - Hand.X) < 0.0)
	{
		Palm = -Palm;
	}
	auto Bend = [&](const FVector& Along)
	{
		const FVector Axis = FVector::CrossProduct(Palm, Along).GetSafeNormal();
		return (FQuat(Axis, 0.5).RotateVector(Along) | Palm) < (Along | Palm) ? -Axis : Axis;
	};
	const FVector FingerAxis = Bend(Fingers);
	// El pulgar cruza por delante del índice y el corazón: hacia dónde apunta cada falange (dedos, índice, palma).
	static const FVector ThumbAim[3] = {FVector(0.49, 0.53, 0.69), FVector(0.80, -0.30, 0.50), FVector(0.15, -0.95, 0.25)};
	const FVector ThumbRest[2] = {(Rest(TEXT("thumb_02_r")).GetLocation() - Rest(TEXT("thumb_01_r")).GetLocation()).GetSafeNormal(),
		(Rest(TEXT("thumb_03_r")).GetLocation() - Rest(TEXT("thumb_02_r")).GetLocation()).GetSafeNormal()};
	FQuat ThumbTurn[3], ThumbBefore = FQuat::Identity;
	for (int32 Joint = 0; Joint < 3; ++Joint)
	{
		const FVector Aim = (Fingers * ThumbAim[Joint].X + Knuckles * ThumbAim[Joint].Y + Palm * ThumbAim[Joint].Z).GetSafeNormal();
		const FQuat Total = FQuat::FindBetweenNormals(ThumbRest[FMath::Min(Joint, 1)], Aim);
		ThumbTurn[Joint] = ThumbBefore.Inverse() * Total;
		ThumbBefore = Total;
	}
	// Grados por falange: algo menos que un puño, porque dentro va el mango.
	static const double FingerCurl[3] = {72.0, 86.0, 48.0};
	for (const TCHAR* Finger : {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky"), TEXT("thumb")})
	{
		const bool bThumb = FCString::Strcmp(Finger, TEXT("thumb")) == 0;
		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			const FName Bone(*FString::Printf(TEXT("%s_%02d_r"), Finger, Joint + 1));
			const int32 Index = Ref.FindBoneIndex(Bone);
			if (Index == INDEX_NONE)
			{
				continue;
			}
			const FQuat Own = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Index).GetRotation();
			const FQuat Parent = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Ref.GetParentIndex(Index)).GetRotation();
			const FQuat Turn = bThumb ? ThumbTurn[Joint] : FQuat(FingerAxis, FMath::DegreesToRadians(FingerCurl[Joint]));
			Grip.Emplace(Bone, (Parent.Inverse() * Turn * Own).GetNormalized());
		}
	}
	if (!bFound)
	{
		Grip.Reset();
	}
}

// ---------------------------------------------------------------- Proxy (evaluación)

void FForgeAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (UForgeAnimInstance* Instance = Cast<UForgeAnimInstance>(InAnimInstance))
	{
		Instance->UpdateChargeOverlay(DeltaSeconds);
		OverlayAnim = Instance->GetOverlayAnim();
		OverlayTime = Instance->GetOverlayTime();
		UpperWeight = Instance->GetOverlayWeight();
		LowerWeight = Instance->GetOverlayWeight() * Instance->GetLowerBodyFactor();
		LegAnim = Instance->GetLegAnim();
		LegTime = Instance->GetLegTime();
		LegWeight = Instance->GetLegWeight();
		Grip = Instance->GetGrip();
	}
}

namespace
{
FTransform ComponentSpaceOf(const FCompactPose& Pose, FCompactPoseBoneIndex Bone)
{
	const FBoneContainer& Bones = Pose.GetBoneContainer();
	FTransform Result = Pose[Bone];
	for (FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Bone); Parent.GetInt() != INDEX_NONE;
		 Parent = Bones.GetParentBoneIndex(Parent))
	{
		Result = Result * Pose[Parent];
	}
	return Result;
}
} // namespace

bool FForgeAnimInstanceProxy::Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode)
{
	// Primero el Animation Blueprint (locomoción y golpes) tal cual.
	EvaluateAnimationNode_WithRoot(Output, InRootNode);

	FCompactPose& Pose = Output.Pose;
	const FBoneContainer& Bones = Pose.GetBoneContainer();
	const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
	for (const TPair<FName, FQuat>& Finger : Grip)
	{
		const int32 MeshIndex = Ref.FindBoneIndex(Finger.Key);
		const FCompactPoseBoneIndex Bone = MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
		if (Bone.GetInt() != INDEX_NONE)  // Falta de lejos, con menos huesos
		{
			Pose[Bone].SetRotation(Finger.Value);
		}
	}
	const int32 SpineMesh = Ref.FindBoneIndex(TEXT("spine_01"));
	if (SpineMesh == INDEX_NONE)
	{
		return true;
	}

	// Pasos del golpe: pelvis y piernas tal cual las trae la animación (el pie que despega no vuelve al suelo).
	if (LegAnim && LegWeight > 0.f)
	{
		const int32 PelvisMesh = Ref.FindBoneIndex(TEXT("pelvis"));
		FPoseContext Legs(Output);
		FAnimationPoseData LegData(Legs);
		LegAnim->GetAnimationPose(LegData, FAnimExtractContext(static_cast<double>(LegTime)));
		for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
		{
			if (Bone.GetInt() == 0)
			{
				continue;
			}
			const int32 MeshIndex = Bones.MakeMeshPoseIndex(Bone).GetInt();
			const bool bLeg = PelvisMesh != INDEX_NONE && (MeshIndex == PelvisMesh || Ref.BoneIsChildOf(MeshIndex, PelvisMesh)) &&
				MeshIndex != SpineMesh && !Ref.BoneIsChildOf(MeshIndex, SpineMesh);
			if (bLeg)
			{
				Pose[Bone].BlendWith(Legs.Pose[Bone], LegWeight);
				Pose[Bone].NormalizeRotation();
			}
		}
	}

	if (!OverlayAnim || UpperWeight <= 0.f)
	{
		return true;
	}
	const FCompactPoseBoneIndex Spine = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(SpineMesh));
	if (Spine.GetInt() == INDEX_NONE)
	{
		return true;
	}

	// Pose de carga en el instante pedido.
	FPoseContext Overlay(Output);
	FAnimationPoseData OverlayData(Overlay);
	OverlayAnim->GetAnimationPose(OverlayData, FAnimExtractContext(static_cast<double>(OverlayTime)));

	// Torso hacia arriba y piernas, en espacio local. La raíz no se toca (la mueve el personaje).
	for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
	{
		if (Bone.GetInt() == 0 || Bone == Spine)
		{
			continue;
		}
		const int32 MeshIndex = Bones.MakeMeshPoseIndex(Bone).GetInt();
		const bool bUpper = Ref.BoneIsChildOf(MeshIndex, SpineMesh);
		const float Weight = bUpper ? UpperWeight : LowerWeight;
		if (Weight > 0.f)
		{
			Pose[Bone].BlendWith(Overlay.Pose[Bone], Weight);
			Pose[Bone].NormalizeRotation();
		}
	}

	// La base de la columna se orienta como en la pose de carga en espacio de componente: el torso mira donde se
	// diseñó aunque la pelvis venga de la locomoción (que no está girada como la guardia).
	const FCompactPoseBoneIndex SpineParent = Bones.GetParentBoneIndex(Spine);
	if (SpineParent.GetInt() != INDEX_NONE)
	{
		const FTransform Wanted = ComponentSpaceOf(Overlay.Pose, Spine);
		const FTransform Parent = ComponentSpaceOf(Pose, SpineParent);
		FTransform Local = Wanted.GetRelativeTransform(Parent);
		Local.SetTranslation(Pose[Spine].GetTranslation());
		Local.SetScale3D(Pose[Spine].GetScale3D());
		Pose[Spine].BlendWith(Local, UpperWeight);
		Pose[Spine].NormalizeRotation();
	}
	return true;
}

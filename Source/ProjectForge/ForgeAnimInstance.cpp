#include "ForgeAnimInstance.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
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

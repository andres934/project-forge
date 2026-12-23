#include "ForgeAnimInstance.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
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

	UpdateGround(DeltaSeconds);

	// Golpe a un enemigo bajo: al acabar se mantiene la última medida mientras se incorpora.
	forge::LowReach Wanted;
	const bool bLow = Character && Character->GetLowReach(Wanted);
	if (bLow)
	{
		// Si cambia de objetivo o el enemigo se mueve, sin saltos.
		const double Step = LowWeight <= 0.f ? 1.0 : 1.0 - FMath::Exp(-18.0 * DeltaSeconds);
		Low.active = true;
		Low.aim = FMath::Lerp(Low.aim, Wanted.aim, Step);
		Low.drop = FMath::Lerp(Low.drop, Wanted.drop, Step);
		Low.bend = FMath::Lerp(Low.bend, Wanted.bend, Step);
		Low.shift = FMath::Lerp(Low.shift, Wanted.shift, Step);
		Low.hipMin = Wanted.hipMin;
		Low.ankleAngle = Wanted.ankleAngle;
	}
	LowWeight = FMath::Clamp(LowWeight + (bLow ? DeltaSeconds / FMath::Max(0.01f, LowBlendIn) : -DeltaSeconds / FMath::Max(0.01f, LowBlendOut)), 0.f, 1.f);

	const float Speed = Character ? static_cast<float>(Character->GetVelocity().Size2D()) : 0.f;
	const float WantLower = 1.f - FMath::Clamp((Speed - StillSpeed) / FMath::Max(1.f, MoveSpeed - StillSpeed), 0.f, 1.f);
	LowerFactor = FMath::FInterpTo(LowerFactor, WantLower, DeltaSeconds, 10.f);
}

void UForgeAnimInstance::UpdateGround(float DeltaSeconds)
{
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	if (!bPlantFeet || LegWeight <= 0.f || !Mesh || !Mesh->GetWorld())
	{
		Ground[0] = Ground[1] = forge::GroundSpot();
		return;
	}
	const FTransform ToWorld = Mesh->GetComponentTransform();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeFeet), false, TryGetPawnOwner());
	static const FName Balls[2] = {TEXT("ball_l"), TEXT("ball_r")};
	for (int32 i = 0; i < 2; ++i)
	{
		// Donde estaba el pie en el fotograma anterior: el núcleo sigue el plano hasta donde esté en este.
		const FVector Foot = Mesh->GetSocketLocation(Balls[i]);
		FHitResult Hit;
		if (!Mesh->GetWorld()->LineTraceSingleByChannel(Hit, FVector(Foot.X, Foot.Y, ToWorld.GetLocation().Z + FootTraceUp),
				FVector(Foot.X, Foot.Y, ToWorld.GetLocation().Z - FootTraceDown), ECC_Visibility, Params) || Hit.ImpactNormal.Z < FootMinNormalZ)
		{
			Ground[i].found = false;
			continue;
		}
		const FVector At = ToWorld.InverseTransformPosition(Hit.ImpactPoint), Normal = ToWorld.InverseTransformVectorNoScale(Hit.ImpactNormal);
		// Sin saltos al pisar un escalón o una junta entre rocas; al empezar el golpe, directo.
		const double Step = Ground[i].found ? 1.0 - FMath::Exp(-FootGroundRate * DeltaSeconds) : 1.0;
		Ground[i].found = true;
		Ground[i].at = {At.Y, At.X, FMath::Lerp(Ground[i].at.z, At.Z, Step)};
		Ground[i].normal = {FMath::Lerp(Ground[i].normal.x, Normal.Y, Step), FMath::Lerp(Ground[i].normal.y, Normal.X, Step), FMath::Lerp(Ground[i].normal.z, Normal.Z, Step)};
	}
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
		Ground[0] = Instance->GetGround(0);
		Ground[1] = Instance->GetGround(1);
		Grip = Instance->GetGrip();
		Low = Instance->GetLow();
		LowWeight = Instance->GetLowWeight();
	}
}

namespace
{
// El maniquí mira a +Y; las cuentas del núcleo van con x hacia delante.
forge::RigPoint Core(const FVector& V)
{
	return {V.Y, V.X, V.Z};
}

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

// Huesos de la pose por su nombre y giros en el espacio de la malla.
struct FPoseRig
{
	FCompactPose& Pose;
	const FBoneContainer& Bones;

	struct FLeg
	{
		FCompactPoseBoneIndex Thigh = FCompactPoseBoneIndex(INDEX_NONE), Calf = FCompactPoseBoneIndex(INDEX_NONE), Foot = FCompactPoseBoneIndex(INDEX_NONE), Ball = FCompactPoseBoneIndex(INDEX_NONE);
		FTransform Hip, Knee, Ankle, Toes;  // Como estaban al pedirla
		bool IsValid() const { return Has(Thigh) && Has(Calf) && Has(Foot); }
	};

	explicit FPoseRig(FCompactPose& InPose) : Pose(InPose), Bones(InPose.GetBoneContainer()) {}

	static bool Has(FCompactPoseBoneIndex Bone) { return Bone.GetInt() != INDEX_NONE; }
	FCompactPoseBoneIndex Find(const TCHAR* Name) const
	{
		const int32 MeshIndex = Bones.GetReferenceSkeleton().FindBoneIndex(Name);
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	}
	void Turn(FCompactPoseBoneIndex Bone, const FQuat& Delta)
	{
		const FQuat Parent = ComponentSpaceOf(Pose, Bones.GetParentBoneIndex(Bone)).GetRotation();
		Pose[Bone].SetRotation((Parent.Inverse() * Delta * Parent * Pose[Bone].GetRotation()).GetNormalized());
	}
	FLeg GetLeg(bool bLeft) const
	{
		FLeg Leg;
		Leg.Thigh = Find(bLeft ? TEXT("thigh_l") : TEXT("thigh_r"));
		Leg.Calf = Find(bLeft ? TEXT("calf_l") : TEXT("calf_r"));
		Leg.Foot = Find(bLeft ? TEXT("foot_l") : TEXT("foot_r"));
		Leg.Ball = Find(bLeft ? TEXT("ball_l") : TEXT("ball_r"));
		if (Leg.IsValid())
		{
			Leg.Hip = ComponentSpaceOf(Pose, Leg.Thigh);
			Leg.Knee = ComponentSpaceOf(Pose, Leg.Calf);
			Leg.Ankle = ComponentSpaceOf(Pose, Leg.Foot);
			if (Has(Leg.Ball))
			{
				Leg.Toes = ComponentSpaceOf(Pose, Leg.Ball);
			}
		}
		return Leg;
	}
	// Lleva el tobillo a su sitio desde donde esté ya la cadera, sin cambiar el largo de los huesos. Los giros se suman a
	// los que tenían el pie y los dedos.
	void MoveLeg(const FLeg& Leg, const FVector& Ankle, const FQuat& FootTurn, const FQuat& ToesTurn)
	{
		const FVector Hip = ComponentSpaceOf(Pose, Leg.Thigh).GetLocation();
		const forge::RigPoint Bent = forge::bentJoint(Core(Leg.Hip.GetLocation()), Core(Leg.Knee.GetLocation()), Core(Leg.Ankle.GetLocation()), Core(Hip), Core(Ankle));
		const FVector Knee(Bent.y, Bent.x, Bent.z);
		Turn(Leg.Thigh, FQuat::FindBetweenVectors(ComponentSpaceOf(Pose, Leg.Calf).GetLocation() - Hip, Knee - Hip));
		const FVector Placed = ComponentSpaceOf(Pose, Leg.Calf).GetLocation();
		Turn(Leg.Calf, FQuat::FindBetweenVectors(ComponentSpaceOf(Pose, Leg.Foot).GetLocation() - Placed, Ankle - Placed));
		const FQuat Shin = ComponentSpaceOf(Pose, Leg.Calf).GetRotation();
		Pose[Leg.Foot].SetRotation((Shin.Inverse() * FootTurn * Leg.Ankle.GetRotation()).GetNormalized());
		if (Has(Leg.Ball))
		{
			Pose[Leg.Ball].SetRotation((ComponentSpaceOf(Pose, Leg.Foot).GetRotation().Inverse() * ToesTurn * Leg.Toes.GetRotation()).GetNormalized());
		}
	}
};
} // namespace

bool FForgeAnimInstanceProxy::Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode)
{
	Evaluate_Base(Output, InRootNode);
	const double GroundDrop = LegAnim && LegWeight > 0.f ? PlantFeet(Output.Pose) : 0.0;
	if (LowWeight > 0.f && Low.active)
	{
		BendDown(Output.Pose, GroundDrop);
	}
	return true;
}

double FForgeAnimInstanceProxy::PlantFeet(FCompactPose& Pose) const
{
	FPoseRig Rig(Pose);
	const FCompactPoseBoneIndex Pelvis = Rig.Find(TEXT("pelvis"));
	const FPoseRig::FLeg Legs[2] = {Rig.GetLeg(true), Rig.GetLeg(false)};
	if (!FPoseRig::Has(Pelvis))
	{
		return 0.0;
	}
	forge::GroundedFoot Feet[2];
	bool bFlat = true;
	for (int32 i = 0; i < 2; ++i)
	{
		if (!Legs[i].IsValid() || !FPoseRig::Has(Legs[i].Ball))
		{
			return 0.0;  // De lejos, con menos huesos
		}
		Feet[i] = forge::groundFoot(Core(Legs[i].Ankle.GetLocation()), Core(Legs[i].Toes.GetLocation()), Ground[i], LegWeight);
		bFlat &= FMath::Abs(Feet[i].rise) < 0.2 && Feet[i].degrees < 0.5;
	}
	if (bFlat)
	{
		return 0.0;
	}
	const double Drop = forge::groundHip(Feet[0], Feet[1]);
	const FTransform Root = ComponentSpaceOf(Pose, Rig.Bones.GetParentBoneIndex(Pelvis));
	Pose[Pelvis].AddToTranslation(Root.InverseTransformVector(FVector(0.0, 0.0, Drop)));
	for (int32 i = 0; i < 2; ++i)
	{
		// El núcleo va en ejes cambiados (x ↔ y): el mismo giro tiene el signo contrario.
		const FQuat Tilt(FVector(Feet[i].axis.y, Feet[i].axis.x, Feet[i].axis.z), -FMath::DegreesToRadians(Feet[i].degrees));
		Rig.MoveLeg(Legs[i], FVector(Feet[i].ankle.y, Feet[i].ankle.x, Feet[i].ankle.z), Tilt, Tilt);
	}
	return Drop;
}

void FForgeAnimInstanceProxy::BendDown(FCompactPose& Pose, double GroundDrop) const
{
	FPoseRig Rig(Pose);
	const FBoneContainer& Bones = Rig.Bones;
	auto Find = [&](const TCHAR* Name) { return Rig.Find(Name); };
	auto Turn = [&](FCompactPoseBoneIndex Bone, const FQuat& Delta) { Rig.Turn(Bone, Delta); };
	auto Has = [](FCompactPoseBoneIndex Bone) { return FPoseRig::Has(Bone); };
	// Grados positivos: hacia delante y abajo.
	auto Forward = [](double Degrees) { return FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-Degrees)); };

	const FCompactPoseBoneIndex Pelvis = Find(TEXT("pelvis"));
	if (!Has(Pelvis))
	{
		return;
	}
	const double Weight = FMath::SmoothStep(0.f, 1.f, LowWeight);

	struct FArm
	{
		FCompactPoseBoneIndex Shoulder = FCompactPoseBoneIndex(INDEX_NONE), Elbow = FCompactPoseBoneIndex(INDEX_NONE), Hand = FCompactPoseBoneIndex(INDEX_NONE);
		double Length = 0.0, Reach = 0.0, Forward = 0.0;  // En la animación: largo, 0–1 de estirado y cm por delante
	};
	FArm Arms[2];
	FPoseRig::FLeg Legs[2] = {Rig.GetLeg(true), Rig.GetLeg(false)};
	for (int32 i = 0; i < 2; ++i)
	{
		const bool bLeft = i == 0;
		FArm& Arm = Arms[i];
		Arm.Shoulder = Find(bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r"));
		Arm.Hand = Find(bLeft ? TEXT("hand_l") : TEXT("hand_r"));
		Arm.Elbow = Find(bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r"));
		if (Has(Arm.Shoulder) && Has(Arm.Hand) && Has(Arm.Elbow))
		{
			Arm.Length = Pose[Arm.Elbow].GetTranslation().Size() + Pose[Arm.Hand].GetTranslation().Size();
			Arm.Forward = ComponentSpaceOf(Pose, Arm.Hand).GetLocation().Y;
			Arm.Reach = (Arm.Forward - ComponentSpaceOf(Pose, Arm.Shoulder).GetLocation().Y) / FMath::Max(1.0, Arm.Length);
		}
	}

	// 1. La cadera baja y avanza hacia el enemigo, como un paso largo. Las bolas de los pies no se mueven del suelo; si la
	// espinilla se tumba más de lo que da el tobillo, el talón se levanta.
	const FTransform Root = ComponentSpaceOf(Pose, Bones.GetParentBoneIndex(Pelvis));
	const double Drop = forge::hipDrop(Low, ComponentSpaceOf(Pose, Pelvis).GetLocation().Z - GroundDrop);
	Pose[Pelvis].AddToTranslation(Root.InverseTransformVector(FVector(0.0, Low.shift, -Drop) * Weight));
	for (const FPoseRig::FLeg& Leg : Legs)
	{
		if (!Leg.IsValid())
		{
			continue;
		}
		const FVector Hip = ComponentSpaceOf(Pose, Leg.Thigh).GetLocation();
		FVector Ankle = Leg.Ankle.GetLocation();
		FQuat Lift = FQuat::Identity;
		if (Has(Leg.Ball))
		{
			const forge::FootLift Heel = forge::footLift(Core(Leg.Hip.GetLocation()), Core(Leg.Knee.GetLocation()), Core(Ankle), Core(Leg.Toes.GetLocation()), Core(Hip), Low.ankleAngle * Weight);
			Ankle = FVector(Heel.ankle.y, Heel.ankle.x, Heel.ankle.z);
			// El núcleo va en ejes cambiados (x ↔ y): el mismo giro tiene el signo contrario.
			Lift = FQuat(FVector(Heel.axis.y, Heel.axis.x, Heel.axis.z), -FMath::DegreesToRadians(Heel.degrees));
		}
		Rig.MoveLeg(Leg, Ankle, Lift, FQuat::Identity);
	}

	// 2. El torso se inclina repartido por la columna y la cabeza sigue mirando al enemigo.
	static const TPair<const TCHAR*, double> Spine[] = {{TEXT("spine_01"), 0.3}, {TEXT("spine_02"), 0.25}, {TEXT("spine_03"), 0.2}, {TEXT("spine_04"), 0.15}, {TEXT("spine_05"), 0.1},
		{TEXT("neck_01"), -0.25}, {TEXT("head"), -0.25}};
	for (const TPair<const TCHAR*, double>& Part : Spine)
	{
		const FCompactPoseBoneIndex Bone = Find(Part.Key);
		if (Has(Bone))
		{
			Turn(Bone, Forward(Low.bend * Part.Value * Weight));
		}
	}

	// 3. El brazo que golpea lleva el puño a la altura del enemigo, tan adelante como en la animación.
	for (const FArm& Arm : Arms)
	{
		if (!Has(Arm.Shoulder) || !Has(Arm.Elbow) || !Has(Arm.Hand))
		{
			continue;
		}
		const FVector Shoulder = ComponentSpaceOf(Pose, Arm.Shoulder).GetLocation(), Hand = ComponentSpaceOf(Pose, Arm.Hand).GetLocation();
		const forge::RigPoint Wanted = forge::lowHand(Core(Shoulder), Core(Hand), Arm.Reach, Arm.Forward, Low.aim, Arm.Length);
		const FVector Goal = FMath::Lerp(Hand, FVector(Wanted.y, Wanted.x, Wanted.z), Weight);
		if (Goal.Equals(Hand, 0.01))
		{
			continue;
		}
		// Primero gira el brazo entero y luego el codo se abre o se cierra lo que haga falta.
		Turn(Arm.Shoulder, FQuat::FindBetweenVectors(Hand - Shoulder, Goal - Shoulder));
		const forge::RigPoint Bent = forge::bentJoint(Core(Shoulder), Core(ComponentSpaceOf(Pose, Arm.Elbow).GetLocation()),
			Core(ComponentSpaceOf(Pose, Arm.Hand).GetLocation()), Core(Shoulder), Core(Goal));
		Turn(Arm.Shoulder, FQuat::FindBetweenVectors(ComponentSpaceOf(Pose, Arm.Elbow).GetLocation() - Shoulder, FVector(Bent.y, Bent.x, Bent.z) - Shoulder));
		const FVector Elbow = ComponentSpaceOf(Pose, Arm.Elbow).GetLocation();
		Turn(Arm.Elbow, FQuat::FindBetweenVectors(ComponentSpaceOf(Pose, Arm.Hand).GetLocation() - Elbow, Goal - Elbow));
	}
}

void FForgeAnimInstanceProxy::Evaluate_Base(FPoseContext& Output, FAnimNode_Base* InRootNode)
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
		return;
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
		return;
	}
	const FCompactPoseBoneIndex Spine = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(SpineMesh));
	if (Spine.GetInt() == INDEX_NONE)
	{
		return;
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
}

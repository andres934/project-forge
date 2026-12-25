#include "ForgeAnimInstance.h"

#include "Animation/AnimClassInterface.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "ForgeCharacter.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

// ---------------------------------------------------------------- Instancia (hilo de juego)

FAnimInstanceProxy* UForgeAnimInstance::CreateAnimInstanceProxy()
{
	return new FForgeAnimInstanceProxy(this);
}

void UForgeAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}

void UForgeAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	const USkeletalMeshComponent* Component = GetSkelMeshComponent();
	const USkeletalMesh* Mesh = Component ? Component->GetSkeletalMeshAsset() : nullptr;
	const IAnimClassInterface* Class = IAnimClassInterface::GetFromClass(GetClass());
	if (!bPlantFeet || !Mesh || !Class || !Cast<ACharacter>(TryGetPawnOwner()))
	{
		return;
	}
	// Dos ajustes de pies a la vez se pelean: se apaga el del maniquí (un Control Rig al final de su Animation Blueprint).
	for (const FStructProperty* Node : Class->GetAnimNodeProperties())
	{
		if (Node->Struct->GetFName() == TEXT("AnimNode_ControlRig"))
		{
			if (const FFloatProperty* Alpha = FindFProperty<FFloatProperty>(Node->Struct, TEXT("Alpha")))
			{
				Alpha->SetPropertyValue_InContainer(Node->ContainerPtrToValuePtr<void>(this), 0.f);
			}
		}
	}
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	const TCHAR* const Bones[2][2] = {{TEXT("foot_l"), TEXT("ball_l")}, {TEXT("foot_r"), TEXT("ball_r")}};
	for (int32 i = 0; i < 2; ++i)
	{
		const int32 Foot = Ref.FindBoneIndex(Bones[i][0]), Ball = Ref.FindBoneIndex(Bones[i][1]);
		if (Foot != INDEX_NONE && Ball != INDEX_NONE)
		{
			// cm del maniquí: de la bola del pie a la punta de los dedos y del tobillo al final del talón
			constexpr double ToeLength = 6.0, HeelLength = 5.0;
			const FTransform Ankle = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Foot), Toes = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Ball);
			const FVector Ahead = (Toes.GetLocation() - Ankle.GetLocation()).GetSafeNormal2D();
			const FVector Tip = Toes.GetLocation() + Ahead * ToeLength, Back = Ankle.GetLocation() - Ahead * HeelLength;
			ToeTip[i] = Toes.InverseTransformPosition(FVector(Tip.X, Tip.Y, 0.0));
			Heel[i] = Ankle.InverseTransformPosition(FVector(Back.X, Back.Y, 0.0));
		}
	}
}

forge::GroundFeetConfig UForgeAnimInstance::GetFeetConfig() const
{
	forge::GroundFeetConfig Config;
	Config.climbMax = FootClimbMax;
	Config.tiltMax = FootTiltMax;
	Config.hipMax = FootHipMax;
	Config.liftFrom = FootLiftFrom;
	Config.liftTo = FootLiftTo;
	return Config;
}

forge::GuardFitConfig UForgeAnimInstance::GetGuardConfig() const
{
	forge::GuardFitConfig Config;
	Config.fist = GuardFist;
	Config.thumb = GuardThumb;
	Config.forearm = GuardForearm;
	Config.gap = GuardGap;
	Config.sideAngle = GuardSideAngle;
	Config.maxMove = GuardMaxMove;
	Config.cross = GuardCross;
	Config.bracerShare = GuardBracerShare;
	Config.crossAngle = GuardCrossAngle;
	Config.crossElbowSide = GuardCrossElbowSide;
	Config.crossElbow = GuardCrossElbowHeight;
	Config.bracer = Bracer;
	return Config;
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
	// La guardia entra y sale a la vez que su pose.
	const bool bGuard = bFitGuard && bCharging && Character->IsGuardPose();
	Head = Character ? Character->GetHeadShape() : nullptr;
	Bracer = Character ? Character->GetBracerThickness() : 0.0;
	GuardWeight = FMath::Clamp(GuardWeight + (bGuard ? DeltaSeconds / FMath::Max(0.01f, ChargeBlendIn) : -DeltaSeconds / FMath::Max(0.01f, ChargeBlendOut)), 0.f, 1.f);
	// Golpe con pasos (animación con movimiento raíz): sus piernas mandan sobre el ajuste de pies del maniquí, si está puesto.
	LegAnim = nullptr;
	LegWeight = 0.f;
	if (!bPlantFeet && Character && Character->WantsAttackLegs())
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

	UpdateLean(DeltaSeconds);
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
		Low.lower = FMath::Lerp(Low.lower, Wanted.lower, Step);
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

void UForgeAnimInstance::UpdateLean(float DeltaSeconds)
{
	Lean = forge::GroundLean();
	const AForgeCharacter* Character = Cast<AForgeCharacter>(TryGetPawnOwner());
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	if (!Character || !Mesh || !bPlantFeet)
	{
		return;
	}
	FVector Normal;
	const bool bSlide = Character->IsSlidePose(Normal);
	if (bSlide)
	{
		LeanNormal = LeanWeight <= 0.f ? Normal : FMath::Lerp(LeanNormal, Normal, 1.0 - FMath::Exp(-FootGroundRate * DeltaSeconds)).GetSafeNormal();
	}
	LeanWeight = FMath::Clamp(LeanWeight + (bSlide ? DeltaSeconds / FMath::Max(0.01f, SlideLeanIn) : -DeltaSeconds / FMath::Max(0.01f, SlideLeanOut)), 0.f, 1.f);
	const FVector Local = Mesh->GetComponentTransform().InverseTransformVectorNoScale(LeanNormal);
	Lean = forge::leanOnGround({Local.Y, Local.X, Local.Z}, LeanWeight, SlideLeanMax);
}

void UForgeAnimInstance::UpdateGround(float DeltaSeconds)
{
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());  // El jugador y los enemigos con cuerpo de persona
	const bool bOnGround = Character && Character->GetCharacterMovement()->IsMovingOnGround();
	PlantWeight = bPlantFeet ? FMath::FInterpConstantTo(PlantWeight, bOnGround ? 1.f : 0.f, DeltaSeconds, FootPlantRate) : 0.f;
	if (PlantWeight <= 0.f || !Mesh || !Mesh->GetWorld())
	{
		Ground[0] = Ground[1] = WorldGround[0] = WorldGround[1] = forge::GroundSpot();
		SpotWeight[0] = SpotWeight[1] = 0.f;
		return;
	}
	const FTransform ToWorld = Mesh->GetComponentTransform();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeFeet), false, TryGetPawnOwner());
	static const FName Balls[2] = {TEXT("ball_l"), TEXT("ball_r")};
	for (int32 i = 0; i < 2; ++i)
	{
		// Donde estaba el pie en el fotograma anterior: el núcleo sigue el plano hasta donde esté en este.
		const FVector Foot = Mesh->GetSocketLocation(Balls[i]);
		// Tumbado cuesta arriba, el suelo del pie estirado queda más alto de lo normal.
		const FVector Out = Foot - ToWorld.GetLocation();
		const double Uphill = LeanWeight > 0.f ? FMath::Max(0.0, -(LeanNormal.X * Out.X + LeanNormal.Y * Out.Y) / FMath::Max(0.3, LeanNormal.Z)) : 0.0;
		FHitResult Hit;
		const bool bGround = Mesh->GetWorld()->LineTraceSingleByChannel(Hit, FVector(Foot.X, Foot.Y, ToWorld.GetLocation().Z + FootTraceUp + Uphill),
				FVector(Foot.X, Foot.Y, ToWorld.GetLocation().Z - FootTraceDown), ECC_Visibility, Params) && Hit.ImpactNormal.Z >= FootMinNormalZ;
		// Sin suelo (un borde, o demasiado abajo) el pie vuelve a la animación poco a poco, no de un tirón.
		SpotWeight[i] = FMath::FInterpConstantTo(SpotWeight[i], bGround ? 1.f : 0.f, DeltaSeconds, FootPlantRate);
		forge::GroundSpot& Spot = WorldGround[i];
		if (bGround)
		{
			// Sin saltos al pisar un escalón o una junta entre rocas; recién encontrado, directo.
			const forge::GroundSpot Now{true, {Hit.ImpactPoint.X, Hit.ImpactPoint.Y, Hit.ImpactPoint.Z}, {Hit.ImpactNormal.X, Hit.ImpactNormal.Y, Hit.ImpactNormal.Z}};
			Spot = forge::followGround(Spot, Now, 1.0 - FMath::Exp(-FootGroundRate * DeltaSeconds));
		}
		else if (SpotWeight[i] <= 0.f)
		{
			Spot.found = false;
		}
		if (!Spot.found)
		{
			Ground[i].found = false;
			continue;
		}
		const FVector At = ToWorld.InverseTransformPosition(FVector(Spot.at.x, Spot.at.y, Spot.at.z));
		const FVector Normal = ToWorld.InverseTransformVectorNoScale(FVector(Spot.normal.x, Spot.normal.y, Spot.normal.z));
		Ground[i] = {true, {At.Y, At.X, At.Z}, {Normal.Y, Normal.X, Normal.Z}};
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
		Feet = Instance->GetFeetConfig();
		Lean = Instance->GetLean();
		ToeTip[0] = Instance->GetToeTip(0);
		ToeTip[1] = Instance->GetToeTip(1);
		Heel[0] = Instance->GetHeel(0);
		Heel[1] = Instance->GetHeel(1);
		PlantWeight = Instance->GetPlantWeight();
		FootWeight[0] = Instance->GetFootWeight(0);
		FootWeight[1] = Instance->GetFootWeight(1);
		HipRate = Instance->FootHipRate;
		LegStretch = Instance->FootLegStretch;
		Grip = Instance->GetGrip();
		Low = Instance->GetLow();
		LowWeight = Instance->GetLowWeight();
		Head = Instance->GetHead();
		Guard = Instance->GetGuardConfig();
		GuardWeight = Instance->GetGuardWeight();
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
	// Lleva el codo y la muñeca a su sitio; la mano sigue al antebrazo.
	void AimArm(FCompactPoseBoneIndex Shoulder, FCompactPoseBoneIndex Elbow, FCompactPoseBoneIndex Hand, const FVector& ElbowAt, const FVector& HandAt)
	{
		const FVector From = ComponentSpaceOf(Pose, Shoulder).GetLocation();
		Turn(Shoulder, FQuat::FindBetweenVectors(ComponentSpaceOf(Pose, Elbow).GetLocation() - From, ElbowAt - From));
		const FVector Bend = ComponentSpaceOf(Pose, Elbow).GetLocation();
		Turn(Elbow, FQuat::FindBetweenVectors(ComponentSpaceOf(Pose, Hand).GetLocation() - Bend, HandAt - Bend));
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
	if (GuardWeight > 0.f && Head)
	{
		FitGuard(Output.Pose);
	}
	const double HighFoot = PlantWeight > 0.f ? PlantFeet(Output.Pose) : 0.0;
	if (LowWeight > 0.f && Low.active)
	{
		BendDown(Output.Pose, HighFoot);
	}
	return true;
}

double FForgeAnimInstanceProxy::PlantFeet(FCompactPose& Pose)
{
	FPoseRig Rig(Pose);
	const FCompactPoseBoneIndex Pelvis = Rig.Find(TEXT("pelvis"));
	const FPoseRig::FLeg Legs[2] = {Rig.GetLeg(true), Rig.GetLeg(false)};
	if (!FPoseRig::Has(Pelvis))
	{
		return 0.0;
	}
	forge::GroundedFoot Placed[2];
	double Bend[2] = {0.0, 0.0};
	bool bFlat = true;
	for (int32 i = 0; i < 2; ++i)
	{
		if (!Legs[i].IsValid() || !FPoseRig::Has(Legs[i].Ball))
		{
			return 0.0;  // De lejos, con menos huesos
		}
		const forge::RigPoint Ball = Core(Legs[i].Toes.GetLocation());
		Placed[i] = forge::groundFoot(Core(Legs[i].Ankle.GetLocation()), Ball, Core(Legs[i].Ankle.TransformPosition(Heel[i])), forge::seenFrom(Lean, Ground[i]), FootWeight[i], Feet);
		Bend[i] = Ground[i].found ? forge::toeBend(Ball, Core(Legs[i].Toes.TransformPosition(ToeTip[i])), Feet) * FootWeight[i] : 0.0;
		bFlat &= FMath::Abs(Placed[i].rise) < 0.2 && Placed[i].degrees < 0.5 && Bend[i] < 1.0;
	}
	// El cuerpo entero gira alrededor del punto del suelo que tiene debajo; piernas y brazos van con la cadera.
	const auto LieOnSlope = [&]()
	{
		if (Lean.degrees > 0.1)
		{
			const FQuat Turn(FVector(Lean.axis.y, Lean.axis.x, Lean.axis.z), -FMath::DegreesToRadians(Lean.degrees));
			const FVector At = Turn.RotateVector(ComponentSpaceOf(Pose, Pelvis).GetLocation());
			Rig.Turn(Pelvis, Turn);
			Pose[Pelvis].SetTranslation(ComponentSpaceOf(Pose, Rig.Bones.GetParentBoneIndex(Pelvis)).InverseTransformPosition(At));
		}
	};
	double WantedHip = 0.0;
	for (int32 i = 0; !bFlat && i < 2; ++i)
	{
		// La cadera baja lo justo para que la pierna del pie de abajo llegue sin quedar recta.
		const double Leg = FMath::Max((Pose[Legs[i].Calf].GetTranslation().Size() + Pose[Legs[i].Foot].GetTranslation().Size()) * LegStretch,
			FVector::Dist(Legs[i].Hip.GetLocation(), Legs[i].Ankle.GetLocation()));
		forge::RigPoint Hip = Core(Legs[i].Hip.GetLocation());
		Hip.z += WantedHip;
		WantedHip = FMath::Max(-Feet.hipMax, WantedHip + forge::hipReach(Hip, Placed[i].ankle, Leg));
	}
	HipOffset = FMath::FInterpTo(HipOffset, WantedHip, static_cast<double>(GetDeltaSeconds()), static_cast<double>(HipRate));
	if (bFlat && HipOffset > -0.1)
	{
		LieOnSlope();
		return 0.0;
	}
	const double Drop = HipOffset;
	const FTransform Root = ComponentSpaceOf(Pose, Rig.Bones.GetParentBoneIndex(Pelvis));
	Pose[Pelvis].AddToTranslation(Root.InverseTransformVector(FVector(0.0, 0.0, Drop)));
	for (int32 i = 0; i < 2; ++i)
	{
		// El núcleo va en ejes cambiados (x ↔ y): el mismo giro tiene el signo contrario.
		const FQuat Tilt(FVector(Placed[i].axis.y, Placed[i].axis.x, Placed[i].axis.z), -FMath::DegreesToRadians(Placed[i].degrees));
		// Los dedos se doblan hacia arriba alrededor de la bola del pie, hacia donde apunte.
		const FVector Ahead = (Legs[i].Toes.TransformPosition(ToeTip[i]) - Legs[i].Toes.GetLocation()).GetSafeNormal2D();
		const FQuat Up(FVector::CrossProduct(Ahead, FVector::UpVector), FMath::DegreesToRadians(Bend[i]));
		Rig.MoveLeg(Legs[i], FVector(Placed[i].ankle.y, Placed[i].ankle.x, Placed[i].ankle.z), Tilt, Ahead.IsNearlyZero() ? Tilt : Tilt * Up);
	}
	LieOnSlope();
	return FMath::Max3(0.0, Placed[0].rise, Placed[1].rise);
}

void FForgeAnimInstanceProxy::BendDown(FCompactPose& Pose, double HighFoot) const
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
		double Length = 0.0, Reach = 0.0, Forward = 0.0, Height = 0.0;  // En la animación: largo, 0–1 de estirado, cm por delante y altura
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
			const FVector Hand = ComponentSpaceOf(Pose, Arm.Hand).GetLocation();
			Arm.Forward = Hand.Y;
			Arm.Height = Hand.Z;
			Arm.Reach = (Arm.Forward - ComponentSpaceOf(Pose, Arm.Shoulder).GetLocation().Y) / FMath::Max(1.0, Arm.Length);
		}
	}

	// 1. La cadera baja y avanza hacia el enemigo, como un paso largo. Las bolas de los pies no se mueven del suelo; si la
	// espinilla se tumba más de lo que da el tobillo, el talón se levanta.
	const FTransform Root = ComponentSpaceOf(Pose, Bones.GetParentBoneIndex(Pelvis));
	// Lo poco que puede quedar la cadera sobre el suelo se cuenta desde el pie más alto: en cuesta, el de arriba.
	const double Drop = forge::hipDrop(Low, ComponentSpaceOf(Pose, Pelvis).GetLocation().Z - HighFoot);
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
			const forge::FootLift Raised = forge::footLift(Core(Leg.Hip.GetLocation()), Core(Leg.Knee.GetLocation()), Core(Ankle), Core(Leg.Toes.GetLocation()), Core(Hip), Low.ankleAngle * Weight);
			Ankle = FVector(Raised.ankle.y, Raised.ankle.x, Raised.ankle.z);
			// El núcleo va en ejes cambiados (x ↔ y): el mismo giro tiene el signo contrario.
			Lift = FQuat(FVector(Raised.axis.y, Raised.axis.x, Raised.axis.z), -FMath::DegreesToRadians(Raised.degrees));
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
		const forge::RigPoint Wanted = forge::lowHand(Core(Shoulder), Core(Hand), Arm.Reach, Arm.Forward, forge::handAim(Low, Arm.Height), Arm.Length);
		const FVector Goal = FMath::Lerp(Hand, FVector(Wanted.y, Wanted.x, Wanted.z), Weight);
		if (Goal.Equals(Hand, 0.01))
		{
			continue;
		}
		// Primero gira el brazo entero y luego el codo se abre o se cierra lo que haga falta.
		Turn(Arm.Shoulder, FQuat::FindBetweenVectors(Hand - Shoulder, Goal - Shoulder));
		const forge::RigPoint Bent = forge::bentJoint(Core(Shoulder), Core(ComponentSpaceOf(Pose, Arm.Elbow).GetLocation()),
			Core(ComponentSpaceOf(Pose, Arm.Hand).GetLocation()), Core(Shoulder), Core(Goal));
		Rig.AimArm(Arm.Shoulder, Arm.Elbow, Arm.Hand, FVector(Bent.y, Bent.x, Bent.z), Goal);
	}
}

void FForgeAnimInstanceProxy::FitGuard(FCompactPose& Pose) const
{
	FPoseRig Rig(Pose);
	const FCompactPoseBoneIndex HeadBone = Rig.Find(TEXT("head"));
	if (!FPoseRig::Has(HeadBone))
	{
		return;
	}
	// Las cuentas van en la cabeza sin girar, que es como están hechos los cascos.
	const FReferenceSkeleton& Ref = Rig.Bones.GetReferenceSkeleton();
	const FTransform Rest = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Ref.FindBoneIndex(TEXT("head")));
	const FTransform Now = ComponentSpaceOf(Pose, HeadBone);
	auto ToHead = [&](const FVector& At) { return Core(Rest.TransformPosition(Now.InverseTransformPosition(At))); };
	auto FromHead = [&](const forge::RigPoint& At) { return Now.TransformPosition(Rest.InverseTransformPosition(FVector(At.y, At.x, At.z))); };
	struct FArm
	{
		FCompactPoseBoneIndex Shoulder = FCompactPoseBoneIndex(INDEX_NONE), Elbow = FCompactPoseBoneIndex(INDEX_NONE), Hand = FCompactPoseBoneIndex(INDEX_NONE);
		FVector ShoulderAt, ElbowAt, HandAt;
	};
	FArm Arms[2];
	forge::GuardPair Pair;
	for (int32 i = 0; i < 2; ++i)
	{
		const bool bLeft = i == 0;
		FArm& Arm = Arms[i];
		Arm.Shoulder = Rig.Find(bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r"));
		Arm.Elbow = Rig.Find(bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r"));
		Arm.Hand = Rig.Find(bLeft ? TEXT("hand_l") : TEXT("hand_r"));
		const FCompactPoseBoneIndex Knuckles = Rig.Find(bLeft ? TEXT("middle_01_l") : TEXT("middle_01_r")), Thumb = Rig.Find(bLeft ? TEXT("thumb_03_l") : TEXT("thumb_03_r"));
		if (!FPoseRig::Has(Arm.Shoulder) || !FPoseRig::Has(Arm.Elbow) || !FPoseRig::Has(Arm.Hand) || !FPoseRig::Has(Knuckles) || !FPoseRig::Has(Thumb))
		{
			return;  // De lejos, con menos huesos
		}
		Arm.ShoulderAt = ComponentSpaceOf(Pose, Arm.Shoulder).GetLocation();
		Arm.ElbowAt = ComponentSpaceOf(Pose, Arm.Elbow).GetLocation();
		Arm.HandAt = ComponentSpaceOf(Pose, Arm.Hand).GetLocation();
		(bLeft ? Pair.left : Pair.right) = {ToHead(Arm.ShoulderAt), ToHead(Arm.ElbowAt), ToHead(Arm.HandAt),
			ToHead(ComponentSpaceOf(Pose, Knuckles).GetLocation()), ToHead(ComponentSpaceOf(Pose, Thumb).GetLocation())};
	}
	const forge::GuardPair Fit = forge::fitGuards(*Head, Pair, Guard);
	const double Weight = FMath::SmoothStep(0.f, 1.f, GuardWeight);
	for (int32 i = 0; i < 2; ++i)
	{
		const FArm& Arm = Arms[i];
		const FVector Goal = FMath::Lerp(Arm.HandAt, FromHead((i == 0 ? Fit.left : Fit.right).wrist), Weight);
		if (!Goal.Equals(Arm.HandAt, 0.01))
		{
			const FVector Hint = FMath::Lerp(Arm.ElbowAt, FromHead((i == 0 ? Fit.left : Fit.right).elbow), Weight);
			const forge::RigPoint Bent = forge::elbowToward(Core(Arm.ShoulderAt), Core(Goal), FVector::Dist(Arm.ShoulderAt, Arm.ElbowAt), FVector::Dist(Arm.ElbowAt, Arm.HandAt), Core(Hint));
			Rig.AimArm(Arm.Shoulder, Arm.Elbow, Arm.Hand, FVector(Bent.y, Bent.x, Bent.z), Goal);
		}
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

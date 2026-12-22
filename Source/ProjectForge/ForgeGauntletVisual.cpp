#include "ForgeGauntletVisual.h"

#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
const TCHAR* const FingerNames[4] = {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")};

UMaterialInterface* LoadMetal()
{
	// Lo crea Tools/Editor/create_gear_assets.py; sin él, el gris del motor teñido.
	UMaterialInterface* Found = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Local/Equipo/M_Metal.M_Metal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	return Found ? Found : LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
}

forge::ModelPoint ToPoint(const FVector& V)
{
	return {V.X, V.Y, V.Z};
}

FVector ToVector(const forge::ModelPoint& P)
{
	return FVector(P.x, P.y, P.z);
}
} // namespace

void FForgeGauntletVisual::Clear()
{
	for (UProceduralMeshComponent* Piece : Pieces)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	Pieces.Reset();
}

bool FForgeGauntletVisual::Build(USkeletalMeshComponent* Body, const forge::GauntletStyle& Style)
{
	Clear();
	if (!Body || !Body->GetSkeletalMeshAsset())
	{
		return false;
	}
	if (!MetalPaint)
	{
		UMaterialInterface* Base = LoadMetal();
		MetalPaint = UMaterialInstanceDynamic::Create(Base, Body);
		TrimPaint = UMaterialInstanceDynamic::Create(Base, Body);
	}
	if (!BuildHand(Body, TEXT("_r"), Style) || !BuildHand(Body, TEXT("_l"), Style))
	{
		Clear();
		return false;
	}
	return true;
}

bool FForgeGauntletVisual::BuildHand(USkeletalMeshComponent* Body, const FString& Side, const forge::GauntletStyle& Style)
{
	const FReferenceSkeleton& Ref = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	TArray<FName> BoneNames;
	BoneNames.SetNum(forge::kGauntletBones);
	// El puño sigue al giro del antebrazo junto a la muñeca, si el esqueleto lo tiene.
	const FName Twist(*(TEXT("lowerarm_twist_01") + Side));
	const FName Forearm(*(TEXT("lowerarm") + Side));
	BoneNames[forge::kGauntletForearm] = Ref.FindBoneIndex(Twist) != INDEX_NONE ? Twist : Forearm;
	BoneNames[forge::kGauntletHand] = FName(*(TEXT("hand") + Side));
	for (int32 Joint = 0; Joint < 3; ++Joint)
	{
		for (int32 Finger = 0; Finger < 4; ++Finger)
		{
			BoneNames[forge::gauntletFingerBone(Finger, Joint)] = FName(*FString::Printf(TEXT("%s_0%d%s"), FingerNames[Finger], Joint + 1, *Side));
		}
		BoneNames[forge::kGauntletThumb + Joint] = FName(*FString::Printf(TEXT("thumb_0%d%s"), Joint + 1, *Side));
	}
	TArray<FTransform> Rest;
	for (const FName& Bone : BoneNames)
	{
		const int32 Index = Ref.FindBoneIndex(Bone);
		if (Index == INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Forge] Guanteletes: falta el hueso %s"), *Bone.ToString());
			return false;
		}
		Rest.Add(FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Index));
	}
	const int32 ElbowIndex = Ref.FindBoneIndex(Forearm);
	if (ElbowIndex == INDEX_NONE)
	{
		return false;
	}

	forge::HandJoints Joints;
	Joints.elbow = ToPoint(FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, ElbowIndex).GetLocation());
	Joints.wrist = ToPoint(Rest[forge::kGauntletHand].GetLocation());
	for (int32 Joint = 0; Joint < 3; ++Joint)
	{
		for (int32 Finger = 0; Finger < 4; ++Finger)
		{
			Joints.fingers[Finger][Joint] = ToPoint(Rest[forge::gauntletFingerBone(Finger, Joint)].GetLocation());
		}
		Joints.thumb[Joint] = ToPoint(Rest[forge::kGauntletThumb + Joint].GetLocation());
	}

	TMap<int32, UProceduralMeshComponent*> ByBone;
	for (const forge::GauntletPiece& Piece : forge::buildArticulatedGauntlet(Joints, Style))
	{
		UProceduralMeshComponent*& Part = ByBone.FindOrAdd(Piece.bone);
		if (!Part)
		{
			Part = NewObject<UProceduralMeshComponent>(Body->GetOwner());
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetGenerateOverlapEvents(false);
			Part->SetCanEverAffectNavigation(false);
			Part->SetCastShadow(Piece.bone == forge::kGauntletForearm || Piece.bone == forge::kGauntletHand);
			Part->SetupAttachment(Body, BoneNames[Piece.bone]);
			Part->RegisterComponent();
			Pieces.Add(Part);
		}
		const FTransform& Bone = Rest[Piece.bone];
		TArray<FVector> Vertices, Normals;
		TArray<FLinearColor> Colors;
		TArray<int32> Triangles;
		for (std::size_t i = 0; i < Piece.vertices.size(); ++i)
		{
			Vertices.Add(Bone.InverseTransformPosition(ToVector(Piece.vertices[i])));
			Normals.Add(Bone.InverseTransformVectorNoScale(ToVector(Piece.normals[i])));
			const float Wear = static_cast<float>(Piece.wear[i]);
			Colors.Add(FLinearColor(Wear, Wear, Wear));
		}
		// Unreal ve por delante los triángulos en el sentido contrario al del núcleo.
		for (std::size_t i = 0; i + 2 < Piece.triangles.size(); i += 3)
		{
			Triangles.Add(Piece.triangles[i]);
			Triangles.Add(Piece.triangles[i + 2]);
			Triangles.Add(Piece.triangles[i + 1]);
		}
		const int32 Section = Part->GetNumSections();
		Part->CreateMeshSection_LinearColor(Section, Vertices, Triangles, Normals, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>(), false, false);
		Part->SetMaterial(Section, Piece.paint == forge::GauntletPaint::Trim ? TrimPaint : MetalPaint);
	}
	return true;
}

void FForgeGauntletVisual::Paint(const FLinearColor& Metal, const FLinearColor& Trim, float Roughness)
{
	const TPair<UMaterialInstanceDynamic*, FLinearColor> Paints[] = {{MetalPaint.Get(), Metal}, {TrimPaint.Get(), Trim}};
	for (const TPair<UMaterialInstanceDynamic*, FLinearColor>& Entry : Paints)
	{
		if (Entry.Key)
		{
			Entry.Key->SetVectorParameterValue(TEXT("Color"), Entry.Value);
			Entry.Key->SetScalarParameterValue(TEXT("Rugosidad"), Roughness);
		}
	}
}

void FForgeGauntletVisual::SetVisible(bool bVisible)
{
	for (UProceduralMeshComponent* Piece : Pieces)
	{
		if (Piece)
		{
			Piece->SetVisibility(bVisible);
		}
	}
}

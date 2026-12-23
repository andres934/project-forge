#include "ForgeCreatureVisual.h"

#include "Components/SceneComponent.h"
#include "ForgeModelPart.h"
#include "ForgeOutfitVisual.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
// Cada modelo se calcula una vez y vale para todas las de su especie.
const std::vector<forge::CreaturePiece>& CreaturePiecesOf(forge::CreatureKind Kind)
{
	static std::vector<forge::CreaturePiece> Models[static_cast<int32>(forge::CreatureKind::Count)];
	std::vector<forge::CreaturePiece>& Model = Models[static_cast<int32>(Kind)];
	if (Model.empty())
	{
		Model = forge::buildCreature(Kind);
	}
	return Model;
}
} // namespace

bool FForgeCreatureVisual::Build(USceneComponent* Root, forge::CreatureKind InKind, const TArray<FString>& Colors)
{
	UMaterialInterface* Cloth = FForgeOutfitVisual::LoadCloth();
	if (!Cloth || !Root)
	{
		UE_CLOG(!Cloth, LogTemp, Warning, TEXT("[Forge] Falta M_Ropa: ejecuta Tools/Editor/create_enemy_assets.py"));
		return false;
	}
	Kind = InKind;
	AActor* Owner = Root->GetOwner();
	Paint = UMaterialInstanceDynamic::Create(Cloth, Owner);
	const auto& Joints = forge::creatureJoints(Kind);
	const std::vector<forge::CreaturePiece>& Pieces = CreaturePiecesOf(Kind);
	Bones.SetNum(static_cast<int32>(Joints.size()));
	RestAt.Init(FVector::ZeroVector, Bones.Num());
	Top = 0.f;
	for (int32 i = 0; i < Bones.Num(); ++i)
	{
		const forge::CreatureJoint& Joint = Joints[i];
		if (!Joint.used)
		{
			continue;
		}
		const FVector At(Joint.at.x, Joint.at.y, Joint.at.z);
		USceneComponent* Parent = Root;
		if (i > 0)
		{
			const int32 Up = static_cast<int32>(Joint.parent);
			Parent = Bones[Up];
			RestAt[i] = At - FVector(Joints[Up].at.x, Joints[Up].at.y, Joints[Up].at.z);
		}
		USceneComponent* Bone = NewObject<USceneComponent>(Owner);
		Bone->SetupAttachment(Parent);
		Bone->SetRelativeLocation(RestAt[i]);
		Bone->RegisterComponent();
		Bones[i] = Bone;

		TArray<FForgeModelPiece> Mine;
		for (const forge::CreaturePiece& Piece : Pieces)
		{
			if (static_cast<int32>(Piece.bone) != i)
			{
				continue;
			}
			const forge::CreatureLook Look = forge::creatureLook(Kind, Piece.paint);
			Mine.Add({&Piece, ForgeModelTint(Look.name, Look.rgb, Colors), static_cast<float>(Look.roughness), static_cast<float>(Look.glow)});
			for (const forge::ModelPoint& P : Piece.vertices)
			{
				Top = FMath::Max(Top, static_cast<float>(P.z));
			}
		}
		ForgeMakeModelPart(Owner, Bone, NAME_None, Mine, FTransform(At), Paint);
	}
	return true;
}

void FForgeCreatureVisual::SetPose(const forge::CreatureState& State)
{
	const forge::CreaturePose Pose = forge::creaturePose(Kind, State);
	for (int32 i = 0; i < Bones.Num(); ++i)
	{
		if (Bones[i])
		{
			const forge::BonePose& P = Pose[i];
			Bones[i]->SetRelativeLocationAndRotation(RestAt[i] + FVector(P.x, P.y, P.z), FRotator(P.pitch, P.yaw, P.roll));
		}
	}
}

void FForgeCreatureVisual::SetSignal(const FLinearColor& Color, float Strength)
{
	if (Paint)
	{
		Paint->SetVectorParameterValue(TEXT("Aviso"), Color);
		Paint->SetScalarParameterValue(TEXT("FuerzaAviso"), Strength);
	}
}

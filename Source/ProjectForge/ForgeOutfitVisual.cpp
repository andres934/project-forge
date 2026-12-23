#include "ForgeOutfitVisual.h"

#include "AnimationRuntime.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
constexpr int32 BoneCount = static_cast<int32>(forge::OutfitBone::Count);
constexpr int32 WeaponBone = static_cast<int32>(forge::OutfitBone::Weapon);

// Cada modelo se calcula una vez y vale para toda la banda.
const std::vector<forge::OutfitPiece>& PiecesOf(forge::OutfitKind Kind)
{
	static std::vector<forge::OutfitPiece> Models[static_cast<int32>(forge::OutfitKind::Count)];
	std::vector<forge::OutfitPiece>& Model = Models[static_cast<int32>(Kind)];
	if (Model.empty())
	{
		Model = forge::buildOutfit(Kind);
	}
	return Model;
}

FName BoneName(int32 Bone)
{
	return FName(UTF8_TO_TCHAR(forge::outfitBoneName(static_cast<forge::OutfitBone>(Bone))));
}

// Junta en una malla todas las piezas de un hueso. nullptr si no lleva ninguna.
UProceduralMeshComponent* MakePart(AActor* Owner, USceneComponent* Parent, FName Socket, forge::OutfitKind Kind, int32 Bone, const FTransform& Rest,
	const TArray<FString>& Colors, UMaterialInterface* Material)
{
	TArray<FVector> Vertices, Normals;
	TArray<FLinearColor> VertexColors;
	TArray<FVector2D> Surface;  // Rugosidad y resplandor
	TArray<int32> Triangles;
	for (const forge::OutfitPiece& Piece : PiecesOf(Kind))
	{
		if (static_cast<int32>(Piece.bone) != Bone)
		{
			continue;
		}
		const int32 First = Vertices.Num();
		const forge::OutfitLook Look = forge::outfitLook(Kind, Piece.paint);
		FLinearColor Tint(FColor((Look.rgb >> 16) & 255, (Look.rgb >> 8) & 255, Look.rgb & 255));
		for (const FString& Entry : Colors)
		{
			FString Name, Hex;
			if (Entry.Split(TEXT("|"), &Name, &Hex) && Name.TrimStartAndEnd().Equals(UTF8_TO_TCHAR(Look.name), ESearchCase::IgnoreCase))
			{
				Tint = FLinearColor(FColor::FromHex(Hex.TrimStartAndEnd()));
			}
		}
		for (std::size_t i = 0; i < Piece.vertices.size(); ++i)
		{
			const forge::ModelPoint& P = Piece.vertices[i];
			const forge::ModelPoint& N = Piece.normals[i];
			Vertices.Add(Rest.InverseTransformPosition(FVector(P.x, P.y, P.z)));
			Normals.Add(Rest.InverseTransformVectorNoScale(FVector(N.x, N.y, N.z)));
			Tint.A = static_cast<float>(Piece.wear[i]);
			VertexColors.Add(Tint);
			Surface.Add(FVector2D(Look.roughness, Look.glow));
		}
		// Unreal ve por delante los triángulos en el sentido contrario al del núcleo.
		for (std::size_t i = 0; i + 2 < Piece.triangles.size(); i += 3)
		{
			Triangles.Add(First + Piece.triangles[i]);
			Triangles.Add(First + Piece.triangles[i + 2]);
			Triangles.Add(First + Piece.triangles[i + 1]);
		}
	}
	if (Vertices.Num() == 0)
	{
		return nullptr;
	}
	UProceduralMeshComponent* Part = NewObject<UProceduralMeshComponent>(Owner);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->SetupAttachment(Parent, Socket);
	Part->RegisterComponent();
	Part->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, Surface, VertexColors, TArray<FProcMeshTangent>(), false, false);
	Part->SetMaterial(0, Material);
	return Part;
}
} // namespace

UMaterialInterface* FForgeOutfitVisual::LoadCloth()
{
	return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Local/Enemigos/M_Ropa.M_Ropa"), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

UProceduralMeshComponent* FForgeOutfitVisual::MakeWeapon(USceneComponent* Parent, forge::OutfitKind Kind)
{
	UMaterialInterface* Cloth = LoadCloth();
	return Cloth && Parent ? MakePart(Parent->GetOwner(), Parent, NAME_None, Kind, WeaponBone, FTransform::Identity, {}, Cloth) : nullptr;
}

bool FForgeOutfitVisual::Build(USkeletalMeshComponent* Body, USceneComponent* WeaponPivot, forge::OutfitKind InKind, const TArray<FString>& Colors)
{
	UMaterialInterface* Cloth = LoadCloth();
	if (!Cloth || !Body || !Body->GetSkeletalMeshAsset() || !WeaponPivot)
	{
		UE_CLOG(!Cloth, LogTemp, Warning, TEXT("[Forge] Falta M_Ropa: ejecuta Tools/Editor/create_enemy_assets.py"));
		return false;
	}
	const FReferenceSkeleton& Ref = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	TArray<FTransform> Rest;
	for (int32 Bone = 0; Bone < BoneCount; ++Bone)
	{
		const int32 Index = Bone == WeaponBone ? INDEX_NONE : Ref.FindBoneIndex(BoneName(Bone));
		if (Bone != WeaponBone && Index == INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Forge] Ropa: falta el hueso %s"), *BoneName(Bone).ToString());
			return false;
		}
		Rest.Add(Bone == WeaponBone ? FTransform::Identity : FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Index));
	}

	Kind = InKind;
	Paint = UMaterialInstanceDynamic::Create(Cloth, Body);
	for (int32 Bone = 0; Bone < BoneCount; ++Bone)
	{
		const bool bWeapon = Bone == WeaponBone;
		if (UProceduralMeshComponent* Part = MakePart(Body->GetOwner(), bWeapon ? WeaponPivot : Body, bWeapon ? NAME_None : BoneName(Bone), Kind, Bone, Rest[Bone], Colors, Paint))
		{
			Parts.Add(Part);
			if (bWeapon)
			{
				WeaponPart = Part;
			}
		}
	}
	return Parts.Num() > 0;
}

void FForgeOutfitVisual::SetWeaponVisible(bool bVisible)
{
	if (WeaponPart)
	{
		WeaponPart->SetVisibility(bVisible);
	}
}

void FForgeOutfitVisual::SetSignal(const FLinearColor& Color, float Strength)
{
	if (Paint)
	{
		Paint->SetVectorParameterValue(TEXT("Aviso"), Color);
		Paint->SetScalarParameterValue(TEXT("FuerzaAviso"), Strength);
	}
}

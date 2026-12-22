#include "ForgeOutfitVisual.h"

#include "AnimationRuntime.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

UMaterialInterface* FForgeOutfitVisual::LoadCloth()
{
	return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Local/Enemigos/M_Ropa.M_Ropa"), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

bool FForgeOutfitVisual::Build(USkeletalMeshComponent* Body, USceneComponent* WeaponPivot, const std::vector<forge::OutfitPiece>& Pieces, const TArray<FString>& Colors)
{
	UMaterialInterface* Cloth = LoadCloth();
	if (!Cloth || !Body || !Body->GetSkeletalMeshAsset() || !WeaponPivot)
	{
		UE_CLOG(!Cloth, LogTemp, Warning, TEXT("[Forge] Falta M_Ropa: ejecuta Tools/Editor/create_enemy_assets.py"));
		return false;
	}
	const FReferenceSkeleton& Ref = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	constexpr int32 BoneCount = static_cast<int32>(forge::OutfitBone::Count);
	const int32 WeaponBone = static_cast<int32>(forge::OutfitBone::Weapon);
	TArray<FTransform> Rest;
	for (int32 Bone = 0; Bone < BoneCount; ++Bone)
	{
		const int32 Index = Bone == WeaponBone ? INDEX_NONE : Ref.FindBoneIndex(FName(UTF8_TO_TCHAR(forge::outfitBoneName(static_cast<forge::OutfitBone>(Bone)))));
		if (Bone != WeaponBone && Index == INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Forge] Ropa: falta el hueso %s"), UTF8_TO_TCHAR(forge::outfitBoneName(static_cast<forge::OutfitBone>(Bone))));
			return false;
		}
		Rest.Add(Bone == WeaponBone ? FTransform::Identity : FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Index));
	}

	constexpr int32 PaintCount = static_cast<int32>(forge::OutfitPaint::Count);
	TArray<FLinearColor> Tints;
	for (int32 i = 0; i < PaintCount; ++i)
	{
		const forge::OutfitLook& Look = forge::outfitLook(static_cast<forge::OutfitPaint>(i));
		FLinearColor Tint(FColor((Look.rgb >> 16) & 255, (Look.rgb >> 8) & 255, Look.rgb & 255));
		for (const FString& Entry : Colors)
		{
			FString Name, Hex;
			if (Entry.Split(TEXT("|"), &Name, &Hex) && Name.TrimStartAndEnd().Equals(UTF8_TO_TCHAR(Look.name), ESearchCase::IgnoreCase))
			{
				Tint = FLinearColor(FColor::FromHex(Hex.TrimStartAndEnd()));
			}
		}
		Tints.Add(Tint);
	}

	Paint = UMaterialInstanceDynamic::Create(Cloth, Body);
	for (int32 Bone = 0; Bone < BoneCount; ++Bone)
	{
		TArray<FVector> Vertices, Normals;
		TArray<FLinearColor> VertexColors;
		TArray<FVector2D> Surface;  // Rugosidad y resplandor
		TArray<int32> Triangles;
		for (const forge::OutfitPiece& Piece : Pieces)
		{
			if (static_cast<int32>(Piece.bone) != Bone)
			{
				continue;
			}
			const int32 First = Vertices.Num();
			const forge::OutfitLook& Look = forge::outfitLook(Piece.paint);
			FLinearColor Tint = Tints[static_cast<int32>(Piece.paint)];
			for (std::size_t i = 0; i < Piece.vertices.size(); ++i)
			{
				const forge::ModelPoint& P = Piece.vertices[i];
				const forge::ModelPoint& N = Piece.normals[i];
				Vertices.Add(Rest[Bone].InverseTransformPosition(FVector(P.x, P.y, P.z)));
				Normals.Add(Rest[Bone].InverseTransformVectorNoScale(FVector(N.x, N.y, N.z)));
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
			continue;
		}
		UProceduralMeshComponent* Part = NewObject<UProceduralMeshComponent>(Body->GetOwner());
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		if (Bone == WeaponBone)
		{
			Part->SetupAttachment(WeaponPivot);
		}
		else
		{
			Part->SetupAttachment(Body, FName(UTF8_TO_TCHAR(forge::outfitBoneName(static_cast<forge::OutfitBone>(Bone)))));
		}
		Part->RegisterComponent();
		Part->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, Surface, VertexColors, TArray<FProcMeshTangent>(), false, false);
		Part->SetMaterial(0, Paint);
		Parts.Add(Part);
	}
	return Parts.Num() > 0;
}

void FForgeOutfitVisual::SetSignal(const FLinearColor& Color, float Strength)
{
	if (Paint)
	{
		Paint->SetVectorParameterValue(TEXT("Aviso"), Color);
		Paint->SetScalarParameterValue(TEXT("FuerzaAviso"), Strength);
	}
}

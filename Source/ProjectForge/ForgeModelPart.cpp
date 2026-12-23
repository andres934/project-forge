#include "ForgeModelPart.h"

#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

FLinearColor ForgeModelTint(const char* Name, uint32 Rgb, const TArray<FString>& Colors)
{
	for (const FString& Entry : Colors)
	{
		FString Piece, Hex;
		if (Entry.Split(TEXT("|"), &Piece, &Hex) && Piece.TrimStartAndEnd().Equals(UTF8_TO_TCHAR(Name), ESearchCase::IgnoreCase))
		{
			return FLinearColor(FColor::FromHex(Hex.TrimStartAndEnd()));
		}
	}
	return FLinearColor(FColor((Rgb >> 16) & 255, (Rgb >> 8) & 255, Rgb & 255));
}

UProceduralMeshComponent* ForgeMakeModelPart(AActor* Owner, USceneComponent* Parent, FName Socket, const TArray<FForgeModelPiece>& Pieces, const FTransform& Rest,
	UMaterialInterface* Material, bool bWearOnly)
{
	TArray<FVector> Vertices, Normals;
	TArray<FLinearColor> VertexColors;
	TArray<FVector2D> Surface;  // Rugosidad y resplandor
	TArray<int32> Triangles;
	for (const FForgeModelPiece& Piece : Pieces)
	{
		const int32 First = Vertices.Num();
		const forge::ModelMesh& Mesh = *Piece.Mesh;
		FLinearColor Tint = Piece.Tint;
		for (std::size_t i = 0; i < Mesh.vertices.size(); ++i)
		{
			const forge::ModelPoint& P = Mesh.vertices[i];
			const forge::ModelPoint& N = Mesh.normals[i];
			Vertices.Add(Rest.InverseTransformPosition(FVector(P.x, P.y, P.z)));
			Normals.Add(Rest.InverseTransformVectorNoScale(FVector(N.x, N.y, N.z)));
			const float Wear = static_cast<float>(Mesh.wear[i]);
			Tint = bWearOnly ? FLinearColor(Wear, Wear, Wear) : FLinearColor(Piece.Tint.R, Piece.Tint.G, Piece.Tint.B, Wear);
			VertexColors.Add(Tint);
			Surface.Add(FVector2D(Piece.Roughness, Piece.Glow));
		}
		// Unreal ve por delante los triángulos en el sentido contrario al del núcleo.
		for (std::size_t i = 0; i + 2 < Mesh.triangles.size(); i += 3)
		{
			Triangles.Add(First + Mesh.triangles[i]);
			Triangles.Add(First + Mesh.triangles[i + 2]);
			Triangles.Add(First + Mesh.triangles[i + 1]);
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

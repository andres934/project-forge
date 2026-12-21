#include "ForgeDungeonLook.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
UMaterialInterface* LoadLook(const TCHAR* Path)
{
	UMaterialInterface* Found = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	return Found ? Found : LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
}
} // namespace

namespace ForgeDungeonLook
{
UMaterialInstanceDynamic* Stone(UObject* Outer, const FLinearColor& Color)
{
	UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(LoadLook(TEXT("/Game/Local/Mazmorra/M_MazmorraPiedra.M_MazmorraPiedra")), Outer);
	if (Paint)
	{
		Paint->SetVectorParameterValue(TEXT("Color"), Color);
	}
	return Paint;
}

UMaterialInstanceDynamic* Glow(UObject* Outer, const FLinearColor& Color, float Strength)
{
	UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(LoadLook(TEXT("/Game/Local/Mazmorra/M_MazmorraBrillo.M_MazmorraBrillo")), Outer);
	if (Paint)
	{
		Paint->SetVectorParameterValue(TEXT("Color"), Color);
		Paint->SetScalarParameterValue(TEXT("Fuerza"), Strength);
	}
	return Paint;
}

void Dress(UStaticMeshComponent* Part, const TCHAR* Shape, UMaterialInstanceDynamic* Material, const FVector& Size)
{
	Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
	Part->SetMaterial(0, Material);
	Part->SetRelativeScale3D(Size / 100.0);  // Las formas básicas miden 100 cm
}
} // namespace ForgeDungeonLook

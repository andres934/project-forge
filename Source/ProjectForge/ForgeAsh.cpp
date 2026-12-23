#include "ForgeAsh.h"

#include "Algo/BinarySearch.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

#include "ForgeFeel.h"

namespace
{
// Cuánto manda el ruido frente al avance recto. El mismo valor que MEZCLA en create_enemy_assets.py.
constexpr float AshNoiseShare = 0.4f;
// Con el ruido, el primer y el último tramo del frente no tocan nada: se saltan para que empiece y acabe a su hora.
constexpr float AshFrontStart = 0.18f;
constexpr float AshFrontEnd = 0.94f;

// Un punto al azar de la malla, en el mundo.
FVector RandomPointOn(const UMeshComponent* Mesh)
{
	if (const UProceduralMeshComponent* Model = Cast<UProceduralMeshComponent>(Mesh))
	{
		FProcMeshSection* Section = const_cast<UProceduralMeshComponent*>(Model)->GetProcMeshSection(0);
		if (Section && Section->ProcVertexBuffer.Num() > 0)
		{
			return Model->GetComponentTransform().TransformPosition(Section->ProcVertexBuffer[FMath::RandHelper(Section->ProcVertexBuffer.Num())].Position);
		}
	}
	if (const USkeletalMeshComponent* Person = Cast<USkeletalMeshComponent>(Mesh))
	{
		static const FName Limbs[][2] = {{TEXT("pelvis"), TEXT("spine_04")}, {TEXT("spine_03"), TEXT("head")}, {TEXT("clavicle_l"), TEXT("clavicle_r")},
			{TEXT("upperarm_l"), TEXT("lowerarm_l")}, {TEXT("lowerarm_l"), TEXT("hand_l")}, {TEXT("upperarm_r"), TEXT("lowerarm_r")}, {TEXT("lowerarm_r"), TEXT("hand_r")},
			{TEXT("thigh_l"), TEXT("calf_l")}, {TEXT("calf_l"), TEXT("foot_l")}, {TEXT("thigh_r"), TEXT("calf_r")}, {TEXT("calf_r"), TEXT("foot_r")}};
		const FName* Limb = Limbs[FMath::RandHelper(UE_ARRAY_COUNT(Limbs))];
		return FMath::Lerp(Person->GetSocketLocation(Limb[0]), Person->GetSocketLocation(Limb[1]), FMath::FRand()) + FMath::VRand() * 9.f;
	}
	if (const UStaticMeshComponent* Piece = Cast<UStaticMeshComponent>(Mesh))
	{
		if (Piece->GetStaticMesh())
		{
			const FBox Box = Piece->GetStaticMesh()->GetBoundingBox();
			return Piece->GetComponentTransform().TransformPosition(FMath::RandPointInBox(Box));
		}
	}
	return Mesh->Bounds.Origin;
}
} // namespace

bool FForgeAsh::Begin(AActor* Owner, const FVector& Along, const FVector& InWind, int32 Flakes, float Grain, const FString& InEffect)
{
	Restore();
	UMaterialInterface* Ash = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Local/Enemigos/M_Ceniza.M_Ceniza"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Ash || !Owner)
	{
		UE_CLOG(!Ash, LogTemp, Warning, TEXT("[Forge] Falta M_Ceniza: ejecuta Tools/Editor/create_enemy_assets.py"));
		return false;
	}

	TArray<UMeshComponent*> All;
	Owner->GetComponents(All);
	FBox Bounds(ForceInit);
	TArray<UMeshComponent*> Bodies;
	TArray<float> Reach;  // Área aproximada acumulada: las piezas grandes sueltan más ceniza
	float Total = 0.f;
	for (UMeshComponent* Mesh : All)
	{
		if (Mesh->IsRegistered() && Mesh->IsVisible() && Mesh->GetNumMaterials() > 0)
		{
			Bodies.Add(Mesh);
			Bounds += Mesh->Bounds.GetBox();
			Total += FMath::Max(1.f, static_cast<float>(FMath::Square(Mesh->Bounds.SphereRadius)));
			Reach.Add(Total);
		}
	}
	if (Bodies.Num() == 0)
	{
		return false;
	}

	Body = Owner;
	Effect = InEffect;
	Wind = InWind.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Dir = Along.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Half = Bounds.GetExtent();
	const float Span = FMath::Max(20.f, static_cast<float>(2.0 * (FMath::Abs(Dir.X) * Half.X + FMath::Abs(Dir.Y) * Half.Y + FMath::Abs(Dir.Z) * Half.Z)));
	const FVector Start = Bounds.GetCenter() - Dir * (Span * 0.5f);
	Size = FMath::Clamp(static_cast<float>(Half.Size()) / 95.f, 0.55f, 2.2f);

	TMap<UMaterialInterface*, UMaterialInstanceDynamic*> Made;
	for (UMeshComponent* Mesh : Bodies)
	{
		FForgeAshMesh& Entry = Meshes.AddDefaulted_GetRef();
		Entry.Mesh = Mesh;
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			UMaterialInterface* Old = Mesh->GetMaterial(Slot);
			Entry.Before.Add(Old);
			UMaterialInstanceDynamic*& Paint = Made.FindOrAdd(Old);
			if (!Paint)
			{
				Paint = UMaterialInstanceDynamic::Create(Ash, Owner);
				Paints.Add(Paint);
				// Lo que el material de antes no tenga se queda apagado.
				for (const TCHAR* Name : {TEXT("Color"), TEXT("Aviso")})
				{
					FLinearColor Value;
					if (Old && Old->GetVectorParameterValue(FHashedMaterialParameterInfo(FName(Name)), Value))
					{
						Paint->SetVectorParameterValue(Name, Value);
					}
				}
				for (const TCHAR* Name : {TEXT("Detalle"), TEXT("FuerzaAviso"), TEXT("Fuerza")})
				{
					float Value = 0.f;
					if (Old)
					{
						Old->GetScalarParameterValue(FHashedMaterialParameterInfo(FName(Name)), Value);
					}
					Paint->SetScalarParameterValue(Name, Value);
				}
				Paint->SetVectorParameterValue(TEXT("Desde"), FLinearColor(Start));
				Paint->SetVectorParameterValue(TEXT("Rumbo"), FLinearColor(Dir / Span));
				Paint->SetScalarParameterValue(TEXT("Grano"), FMath::Max(2.f, Grain * Size));
				Paint->SetScalarParameterValue(TEXT("Ceniza"), 0.f);
			}
			Mesh->SetMaterial(Slot, Paint);
		}
	}

	Pending.Reset();
	Next = 0;
	for (int32 i = 0; i < Flakes; ++i)
	{
		const float Pick = FMath::FRandRange(0.f, Total);
		const int32 Index = FMath::Clamp(Algo::LowerBound(Reach, Pick), 0, Bodies.Num() - 1);
		FFlake Flake;
		Flake.At = RandomPointOn(Bodies[Index]);
		const float Along01 = FMath::Clamp(static_cast<float>((Flake.At - Start) | Dir) / Span, 0.f, 1.f);
		Flake.When = FMath::Lerp(Along01, FMath::FRandRange(0.25f, 0.75f), AshNoiseShare);
		Pending.Add(Flake);
	}
	Pending.Sort([](const FFlake& A, const FFlake& B) { return A.When < B.When; });
	return true;
}

void FForgeAsh::Advance(float Progress)
{
	Progress = FMath::Lerp(AshFrontStart, AshFrontEnd, FMath::Clamp(Progress, 0.f, 1.f));
	for (UMaterialInstanceDynamic* Paint : Paints)
	{
		Paint->SetScalarParameterValue(TEXT("Ceniza"), Progress);
	}
	for (; Next < Pending.Num() && Pending[Next].When <= Progress; ++Next)
	{
		AForgeFeel::Fx(Body.Get(), TCHAR_TO_UTF8(*Effect), Pending[Next].At, Wind, Size);
		if (Next % 6 == 0)
		{
			AForgeFeel::Fx(Body.Get(), "ceniza_velo", Pending[Next].At, Wind, Size);
		}
	}
}

void FForgeAsh::Restore()
{
	for (const FForgeAshMesh& Entry : Meshes)
	{
		for (int32 Slot = 0; Entry.Mesh && Slot < Entry.Before.Num(); ++Slot)
		{
			Entry.Mesh->SetMaterial(Slot, Entry.Before[Slot]);
		}
	}
	Meshes.Reset();
	Paints.Reset();
	Pending.Reset();
	Next = 0;
}

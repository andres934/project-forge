#include "ForgeArmourVisual.h"

#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ForgeModelPart.h"
#include "ForgeOutfitVisual.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
bool IsMetal(forge::OutfitPaint Paint)
{
	return Paint == forge::OutfitPaint::Metal || Paint == forge::OutfitPaint::Brass;
}
} // namespace

void FForgeArmourVisual::Refresh(USkeletalMeshComponent* Body, const forge::GearBag& Gear, const forge::Loadout& Worn)
{
	if (!Body || !Body->GetSkeletalMeshAsset())
	{
		return;
	}
	for (std::size_t s = 0; s < forge::kGearSlotCount; ++s)
	{
		const forge::GearSlot Slot = static_cast<forge::GearSlot>(s);
		if (!forge::isArmour(Slot))
		{
			continue;
		}
		const forge::GearItem* Item = Gear.find(Worn[Slot]);
		const forge::GearDef* Def = Item ? forge::findGear(Item->def) : nullptr;
		const int32 Wanted = Def ? Def->tier * 10 + static_cast<int32>(Def->style) : 0;
		if (Slot == forge::GearSlot::Head && (!Head || Looks[s] != Wanted))
		{
			Head = MakeShared<forge::HeadShape>(Def ? forge::headShape(Def->style) : forge::bareHeadShape());
		}
		if (Slot == forge::GearSlot::Arms && Looks[s] != Wanted)
		{
			Bracer = Def ? forge::armThickness(Def->style) : 0.0;
		}
		if (Looks[s] == Wanted)
		{
			continue;
		}
		for (int32 i = Parts.Num() - 1; i >= 0; --i)
		{
			if (PartSlots[i] == static_cast<int32>(s))
			{
				if (Parts[i])
				{
					Parts[i]->DestroyComponent();
				}
				Parts.RemoveAt(i);
				PartSlots.RemoveAt(i);
			}
		}
		Looks[s] = Wanted == 0 || Build(Body, Slot, Def->tier, Def->style) ? Wanted : 0;
	}
}

bool FForgeArmourVisual::Build(USkeletalMeshComponent* Body, forge::GearSlot Slot, int32 Tier, forge::ArmourStyle Style)
{
	// El metal, el mismo de los guanteletes; correas y acolchado, la tela de la ropa.
	UMaterialInterface* Metal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Local/Equipo/M_Metal.M_Metal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Cloth = FForgeOutfitVisual::LoadCloth();
	if (!Metal || !Cloth)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Forge] Armadura sin aspecto: ejecuta Tools/Editor/create_gear_assets.py y create_enemy_assets.py"));
		return false;
	}
	const FReferenceSkeleton& Ref = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const std::vector<forge::OutfitPiece> Model = forge::buildArmour(Slot, Style);
	UMaterialInstanceDynamic* Paints[2] = {};
	// Primero se comprueban los huesos, para no dejar una pieza a medias.
	for (const forge::OutfitPiece& Piece : Model)
	{
		const FName Bone(UTF8_TO_TCHAR(forge::outfitBoneName(Piece.bone)));
		if (Ref.FindBoneIndex(Bone) == INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Forge] Armadura: falta el hueso %s"), *Bone.ToString());
			return false;
		}
	}
	for (int32 b = 0; b < static_cast<int32>(forge::OutfitBone::Count); ++b)
	{
		const FName Bone(UTF8_TO_TCHAR(forge::outfitBoneName(static_cast<forge::OutfitBone>(b))));
		TArray<FForgeModelPiece> Soft;
		auto Hang = [&](const TArray<FForgeModelPiece>& Pieces, UMaterialInterface* Material, bool bWearOnly, bool bShadow)
		{
			const FTransform Rest = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Ref.FindBoneIndex(Bone));
			if (UProceduralMeshComponent* Part = ForgeMakeModelPart(Body->GetOwner(), Body, Bone, Pieces, Rest, Material, bWearOnly))
			{
				Part->SetCastShadow(bShadow);
				Parts.Add(Part);
				PartSlots.Add(static_cast<int32>(Slot));
			}
		};
		for (const forge::OutfitPiece& Piece : Model)
		{
			if (static_cast<int32>(Piece.bone) != b)
			{
				continue;
			}
			const forge::OutfitLook Look = forge::armourLook(Tier, Piece.paint, Style);
			const FLinearColor Tint = ForgeModelTint(Look.name, Look.rgb, {});
			if (!IsMetal(Piece.paint))
			{
				Soft.Add({&Piece, Tint, static_cast<float>(Look.roughness), static_cast<float>(Look.glow)});
				continue;
			}
			const bool bTrim = Piece.paint == forge::OutfitPaint::Brass;
			UMaterialInstanceDynamic*& Paint = Paints[bTrim ? 1 : 0];
			if (!Paint)
			{
				Paint = UMaterialInstanceDynamic::Create(Metal, Body);
				Paint->SetVectorParameterValue(TEXT("Color"), Tint);
				Paint->SetScalarParameterValue(TEXT("Rugosidad"), static_cast<float>(Look.roughness));
			}
			TArray<FForgeModelPiece> Hard;
			Hard.Add({&Piece, Tint, 0.f, 0.f});
			Hang(Hard, Paint, true, !bTrim);
		}
		if (Soft.Num() > 0)
		{
			Hang(Soft, Cloth, false, true);
		}
	}
	return true;
}

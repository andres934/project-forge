// Armadura puesta en el personaje (23 dic): cuelga de cada hueso las láminas de forge/ArmourModel.h, ranura a ranura, para
// que solo se vea lo que se lleva. Solo aspecto: no colisiona ni cambia el combate.
#pragma once

#include "CoreMinimal.h"
#include "forge/ArmourModel.h"
#include "forge/GuardFit.h"

#include "ForgeArmourVisual.generated.h"

class UProceduralMeshComponent;
class USkeletalMeshComponent;

USTRUCT()
struct FForgeArmourVisual
{
	GENERATED_BODY()

	// Monta, cambia o quita cada pieza según lo que se lleva puesto.
	void Refresh(USkeletalMeshComponent* Body, const forge::GearBag& Gear, const forge::Loadout& Worn);
	// Lo que ocupa la cabeza con lo que lleva puesto: la guardia se aparta de ello.
	const TSharedPtr<const forge::HeadShape>& GetHead() const { return Head; }
	// Grosor de los brazales puestos (0 sin ellos): lo que separa los brazos en la guardia en X.
	double GetBracer() const { return Bracer; }

private:
	bool Build(USkeletalMeshComponent* Body, forge::GearSlot Slot, int32 Tier, forge::ArmourStyle Style);

	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Parts;
	TArray<int32> PartSlots;                    // Ranura de cada componente de Parts
	TSharedPtr<const forge::HeadShape> Head;
	double Bracer = 0.0;
	int32 Looks[forge::kGearSlotCount] = {};    // Tier y peso montados en cada ranura; 0 = nada
};

// Guanteletes puestos en las manos (22 dic): cuelga de cada hueso su pieza del modelo de forge/GauntletModel.h, hecho a
// la medida del esqueleto. Solo aspecto: no colisiona ni cambia el combate.
#pragma once

#include "CoreMinimal.h"
#include "forge/GauntletModel.h"

#include "ForgeGauntletVisual.generated.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class USkeletalMeshComponent;

USTRUCT()
struct FForgeGauntletVisual
{
	GENERATED_BODY()

	// Construye (o rehace) las piezas de las dos manos. false si al esqueleto le falta algún hueso.
	bool Build(USkeletalMeshComponent* Body, const forge::GauntletStyle& Style);
	void Paint(const FLinearColor& Metal, const FLinearColor& Trim, float Roughness);
	void SetVisible(bool bVisible);
	bool IsBuilt() const { return Pieces.Num() > 0; }
	void Clear();

private:
	bool BuildHand(USkeletalMeshComponent* Body, const FString& Side, const forge::GauntletStyle& Style);

	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Pieces;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MetalPaint;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> TrimPaint;
};

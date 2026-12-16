// HUD provisional de pruebas: vida, estamina, estado, carga del golpe, objetivo con vida y ruptura,
// números de daño y panel de pruebas (F10). La interfaz definitiva llega en el hito 15.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"

#include "ForgeHUD.generated.h"

class AForgeCharacter;

UCLASS()
class PROJECTFORGE_API AForgeHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	void AddDamageNumber(const FVector& WorldLocation, double Damage, bool bCritical, bool bFinisher, bool bBrokeGuard);

private:
	struct FDamageNumber
	{
		FVector Location;
		FString Text;
		FLinearColor Color;
		float Scale = 1.f;
		double SpawnTime = 0.0;
	};

	void DrawBar(float X, float Y, float Width, float Fraction, const FLinearColor& Color, const FString& Label);
	void DrawTargetInfo(const AForgeCharacter* Hero);
	void DrawDamageNumbers();
	void DrawPanel(const AForgeCharacter* Hero);

	TArray<FDamageNumber> DamageNumbers;
};

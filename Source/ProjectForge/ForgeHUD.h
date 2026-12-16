// HUD provisional de pruebas: vida, estamina, estado de movimiento, objetivo fijado y Resistencia.
// La interfaz definitiva llega en el hito 15.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"

#include "ForgeHUD.generated.h"

UCLASS()
class PROJECTFORGE_API AForgeHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawBar(float X, float Y, float Width, float Fraction, const FLinearColor& Color, const FString& Label);
};

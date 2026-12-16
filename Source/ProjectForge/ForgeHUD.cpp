#include "ForgeHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "ForgeCharacter.h"

void AForgeHUD::DrawBar(float X, float Y, float Width, float Fraction, const FLinearColor& Color, const FString& Label)
{
	const float Height = 14.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X - 2.f, Y - 2.f, Width + 4.f, Height + 4.f);
	DrawRect(Color, X, Y, Width * FMath::Clamp(Fraction, 0.f, 1.f), Height);
	DrawText(Label, FLinearColor::White, X + Width + 10.f, Y - 2.f, GEngine->GetSmallFont());
}

void AForgeHUD::DrawHUD()
{
	Super::DrawHUD();

	const AForgeCharacter* Hero = Cast<AForgeCharacter>(GetOwningPawn());
	if (!Hero || !Canvas)
	{
		return;
	}

	const float X = 40.f;
	float Y = Canvas->ClipY - 120.f;

	const double Health = Hero->GetHealth();
	const double MaxHealth = Hero->GetMaxHealth();
	DrawBar(X, Y, 300.f, static_cast<float>(Health / MaxHealth), FLinearColor(0.75f, 0.1f, 0.1f),
		FString::Printf(TEXT("Vida %.0f / %.0f"), Health, MaxHealth));
	Y += 24.f;

	const forge::Stamina& Stamina = Hero->GetStamina();
	const FLinearColor StaminaColor = Stamina.exhausted() ? FLinearColor(0.5f, 0.5f, 0.5f) : FLinearColor(0.85f, 0.7f, 0.1f);
	DrawBar(X, Y, 300.f, static_cast<float>(Stamina.fraction()), StaminaColor,
		FString::Printf(TEXT("Estamina %.0f / %.0f"), Stamina.current(), Stamina.max()));
	Y += 28.f;

	const forge::Progression& Progression = Hero->GetProgression();
	const TCHAR* Weight = TEXT("ligera (dash)");
	if (Hero->GetWeightClass() == forge::WeightClass::Medium) Weight = TEXT("media (rodada)");
	if (Hero->GetWeightClass() == forge::WeightClass::Heavy) Weight = TEXT("pesada (salto corto)");
	DrawText(FString::Printf(TEXT("%s   |   Clase de peso: %s   |   Resistencia nivel %d (%.0f XP)%s"),
				 *Hero->GetMoveStateName(), Weight, Progression.level(forge::Skill::Endurance),
				 Progression.xp(forge::Skill::Endurance), Hero->IsInvulnerable() ? TEXT("   |   INVULNERABLE") : TEXT("")),
		FLinearColor::White, X, Y, GEngine->GetSmallFont());

	if (Hero->IsClimbableAhead())
	{
		DrawText(TEXT("Pared escalable: salta hacia ella (Espacio) para agarrarte"), FLinearColor(0.6f, 0.9f, 1.f),
			Canvas->ClipX * 0.5f - 200.f, Canvas->ClipY * 0.6f, GEngine->GetSmallFont());
	}

	if (const AActor* Target = Hero->GetLockedTarget())
	{
		FVector2D Screen;
		if (GetOwningPlayerController()->ProjectWorldLocationToScreen(Target->GetActorLocation(), Screen))
		{
			DrawRect(FLinearColor(1.f, 0.85f, 0.2f), Screen.X - 6.f, Screen.Y - 6.f, 12.f, 12.f);
		}
		DrawText(FString::Printf(TEXT("Objetivo: %s"), *Target->GetActorNameOrLabel()), FLinearColor(1.f, 0.85f, 0.2f),
			Canvas->ClipX * 0.5f - 60.f, 40.f, GEngine->GetSmallFont());
	}
}

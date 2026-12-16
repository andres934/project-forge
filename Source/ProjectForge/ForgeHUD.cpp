#include "ForgeHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "ForgeCharacter.h"
#include "EngineUtils.h"
#include "TargetDummy.h"

#include "forge/Experience.h"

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

	// Contraataque listo tras parry o esquiva perfecta.
	const forge::DefenseState& Defense = Hero->GetDefense();
	if (Defense.counterReady())
	{
		DrawText(FString::Printf(TEXT("CONTRAATAQUE LISTO (%.1f s)"), Defense.counterLeft()), FLinearColor(0.3f, 1.f, 1.f),
			Canvas->ClipX * 0.5f - 90.f, Canvas->ClipY * 0.74f, GEngine->GetMediumFont());
	}

	const float Charge = Hero->GetChargeFraction();
	if (Charge > 0.f)
	{
		DrawBar(Canvas->ClipX * 0.5f - 100.f, Canvas->ClipY * 0.65f, 200.f, Charge,
			Charge >= 1.f ? FLinearColor(1.f, 0.4f, 0.1f) : FLinearColor(1.f, 0.8f, 0.3f), TEXT("Carga"));
	}
	if (!Hero->GetCurrentAttackName().IsEmpty())
	{
		DrawText(Hero->GetCurrentAttackName(), FLinearColor::White, Canvas->ClipX * 0.5f - 50.f, Canvas->ClipY * 0.7f, GEngine->GetSmallFont());
	}

	DrawTargetInfo(Hero);
	DrawEnemyWarnings();
	DrawDamageNumbers();
	if (Hero->IsPanelVisible())
	{
		DrawPanel(Hero);
	}
	else
	{
		DrawText(TEXT("F10: panel de pruebas"), FLinearColor(1.f, 1.f, 1.f, 0.5f), Canvas->ClipX - 170.f, 20.f, GEngine->GetSmallFont());
	}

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
	}
}

void AForgeHUD::AddFloatingText(const FVector& WorldLocation, const FString& Text, const FLinearColor& Color, float Scale)
{
	FDamageNumber Number;
	Number.Location = WorldLocation;
	Number.Text = Text;
	Number.Color = Color;
	Number.Scale = Scale;
	Number.SpawnTime = GetWorld()->GetRealTimeSeconds();
	DamageNumbers.Add(Number);
}

void AForgeHUD::DrawEnemyWarnings()
{
	// Aviso sobre cada muñeco que prepara un golpe: forma y texto además del color (accesibilidad, 13).
	for (TActorIterator<ATargetDummy> It(GetWorld()); It; ++It)
	{
		const ATargetDummy* Dummy = *It;
		if (!Dummy->IsTelegraphing())
		{
			continue;
		}
		FVector2D Screen;
		if (!GetOwningPlayerController()->ProjectWorldLocationToScreen(Dummy->GetActorLocation() + FVector(0.f, 0.f, 200.f), Screen))
		{
			continue;
		}
		const float T = Dummy->GetTelegraphFraction();
		FString Text = TEXT("!");
		FLinearColor Color(1.f, 0.55f, 0.f);
		if (Dummy->IsCurrentUnblockable())
		{
			Text = TEXT("<< IMPARABLE: ESQUIVA >>");
			Color = FLinearColor(1.f, 0.1f, 0.1f);
		}
		else if (Dummy->IsCurrentFast())
		{
			Text = TEXT("! !");
			Color = FLinearColor(1.f, 0.9f, 0.1f);
		}
		const float Scale = 1.6f + 0.8f * T;
		const float W = Text.Len() * 9.f * Scale;
		DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.85f), Screen.X - W * 0.5f + 2.f, Screen.Y + 2.f, GEngine->GetMediumFont(), Scale);
		DrawText(Text, Color, Screen.X - W * 0.5f, Screen.Y, GEngine->GetMediumFont(), Scale);
		// Barra que se llena hasta el golpe.
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), Screen.X - 42.f, Screen.Y - 12.f, 84.f, 8.f);
		DrawRect(Color, Screen.X - 40.f, Screen.Y - 10.f, 80.f * T, 4.f);
	}
}

void AForgeHUD::AddDamageNumber(const FVector& WorldLocation, double Damage, bool bCritical, bool bFinisher, bool bBrokeGuard, bool bCounter)
{
	FDamageNumber Number;
	Number.Location = WorldLocation + FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), 0.f);
	Number.Text = FString::Printf(TEXT("%.0f%s"), Damage, bFinisher ? TEXT("  REMATE") : (bCounter ? TEXT("  CONTRA") : (bCritical ? TEXT("!") : TEXT(""))));
	// Colores saturados con sombra para destacar sobre el entorno gris.
	Number.Color = bFinisher ? FLinearColor(1.f, 0.15f, 0.05f) : (bCritical ? FLinearColor(1.f, 0.55f, 0.f) : FLinearColor(1.f, 0.95f, 0.35f));
	Number.Scale = bFinisher ? 2.8f : (bCritical ? 2.2f : 1.7f);
	Number.SpawnTime = GetWorld()->GetRealTimeSeconds();
	DamageNumbers.Add(Number);
	if (bBrokeGuard)
	{
		FDamageNumber Broken = Number;
		Broken.Text = TEXT("RUPTURA");
		Broken.Color = FLinearColor(0.4f, 0.8f, 1.f);
		Broken.Scale = 1.6f;
		Broken.Location += FVector(0.f, 0.f, 50.f);
		DamageNumbers.Add(Broken);
	}
}

void AForgeHUD::DrawDamageNumbers()
{
	const double Now = GetWorld()->GetRealTimeSeconds();
	const double Lifetime = 1.6;
	DamageNumbers.RemoveAll([Now, Lifetime](const FDamageNumber& N) { return Now - N.SpawnTime > Lifetime; });
	for (const FDamageNumber& N : DamageNumbers)
	{
		const float Age = static_cast<float>(Now - N.SpawnTime);
		FVector2D Screen;
		if (!GetOwningPlayerController()->ProjectWorldLocationToScreen(N.Location + FVector(0.f, 0.f, Age * 80.f), Screen))
		{
			continue;
		}
		// Visible entero la primera mitad y se desvanece en la segunda.
		const float Alpha = FMath::Clamp(2.f - 2.f * Age / static_cast<float>(Lifetime), 0.f, 1.f);
		FLinearColor Color = N.Color;
		Color.A = Alpha;
		const FLinearColor Shadow(0.f, 0.f, 0.f, Alpha * 0.85f);
		DrawText(N.Text, Shadow, Screen.X + 2.f, Screen.Y + 2.f, GEngine->GetMediumFont(), N.Scale);
		DrawText(N.Text, Color, Screen.X, Screen.Y, GEngine->GetMediumFont(), N.Scale);
	}
}

void AForgeHUD::DrawTargetInfo(const AForgeCharacter* Hero)
{
	// Barras pequeñas de vida y ruptura del enemigo fijado o del último golpeado (13.2).
	const ATargetDummy* Dummy = Cast<ATargetDummy>(Hero->GetLockedTarget());
	if (!Dummy)
	{
		Dummy = Hero->GetLastHitTarget();
	}
	if (!Dummy)
	{
		return;
	}
	FVector2D Screen;
	if (!GetOwningPlayerController()->ProjectWorldLocationToScreen(Dummy->GetActorLocation() + FVector(0.f, 0.f, 150.f), Screen))
	{
		return;
	}
	const forge::BreakMeter& Break = Dummy->GetBreak();
	const float W = 120.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), Screen.X - W * 0.5f - 2.f, Screen.Y - 2.f, W + 4.f, 20.f);
	DrawRect(FLinearColor(0.75f, 0.1f, 0.1f), Screen.X - W * 0.5f, Screen.Y, W * static_cast<float>(Dummy->GetHealth() / Dummy->GetMaxHealth()), 8.f);
	const FLinearColor BreakColor = Break.vulnerable() ? FLinearColor(0.4f, 0.8f, 1.f) : FLinearColor(0.9f, 0.9f, 0.9f);
	DrawRect(BreakColor, Screen.X - W * 0.5f, Screen.Y + 10.f, W * static_cast<float>(Break.vulnerable() ? 1.0 : Break.fraction()), 6.f);
	DrawText(FString::Printf(TEXT("Nv %d"), Dummy->GetLevel()), FLinearColor::White, Screen.X - W * 0.5f, Screen.Y - 16.f, GEngine->GetSmallFont());
	if (Break.vulnerable())
	{
		DrawText(TEXT("VULNERABLE: remata"), FLinearColor(0.4f, 0.8f, 1.f), Screen.X - 55.f, Screen.Y + 20.f, GEngine->GetSmallFont());
	}
}

void AForgeHUD::DrawPanel(const AForgeCharacter* Hero)
{
	const forge::Progression& P = Hero->GetProgression();
	float X = Canvas->ClipX - 430.f;
	float Y = 20.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), X - 10.f, Y - 10.f, 420.f, 560.f);
	auto Line = [&](const FString& Text, const FLinearColor& Color = FLinearColor::White)
	{
		DrawText(Text, Color, X, Y, GEngine->GetSmallFont());
		Y += 16.f;
	};
	Line(TEXT("PANEL DE PRUEBAS (F10)"), FLinearColor(1.f, 0.85f, 0.2f));
	Line(FString::Printf(TEXT("Perfil de XP: %s   |   Nivel de combate: %.1f"),
		UTF8_TO_TCHAR(forge::profileName(P.config().profile)), forge::combatLevel(P)));
	Line(FString::Printf(TEXT("Dano por golpe base: %.1f   |   Nivel total: %d"), Hero->GetMeleeDamage(), P.totalLevel()));
	Y += 6.f;
	for (std::size_t i = 0; i < forge::kSkillCount; ++i)
	{
		const forge::Skill Skill = static_cast<forge::Skill>(i);
		if (!forge::isInMvp1(Skill))
		{
			continue;
		}
		const int Level = P.level(Skill);
		const forge::CurveConfig& Curve = P.config().curves[i];
		const double From = forge::xpForLevel(Curve, Level);
		const double To = forge::xpForLevel(Curve, FMath::Min(Level + 1, Curve.maxLevel));
		const double Frac = To > From ? (P.xp(Skill) - From) / (To - From) : 1.0;
		Line(FString::Printf(TEXT("%-22s Nv %2d  (%3.0f %% al siguiente, %.0f XP)"), UTF8_TO_TCHAR(forge::skillName(Skill)), Level, Frac * 100.0, P.xp(Skill)));
	}
	Y += 6.f;
	const forge::MetricsLog& M = Hero->GetMetrics();
	Line(FString::Printf(TEXT("Sesion: %d golpes, %.0f de dano, %d remates, %d esquivas"), M.count("golpe"), M.sum("golpe", "dano"),
		static_cast<int>(M.sum("golpe", "remate")), M.count("esquiva")));
	// Defensa por resultado (hito 4).
	int Blocks = 0, Perfect = 0, Parries = 0, PerfectDodges = 0, Dodges = 0, Taken = 0;
	for (const forge::MetricEvent& E : M.events())
	{
		if (E.type != "defensa" || E.tags.empty())
		{
			continue;
		}
		const std::string& R = E.tags[0].second;
		if (R == "bloqueo") ++Blocks;
		else if (R == "bloqueo_perfecto") ++Perfect;
		else if (R == "parry") ++Parries;
		else if (R == "esquiva_perfecta") ++PerfectDodges;
		else if (R == "esquiva") ++Dodges;
		else if (R == "golpe_recibido") ++Taken;
	}
	Line(FString::Printf(TEXT("Defensa: %d bloqueos, %d perfectos, %d parries (%d fallidos)"), Blocks, Perfect, Parries, M.count("parry_fallido")));
	Line(FString::Printf(TEXT("         %d esquivas (%d perfectas), %d golpes recibidos, %d contraataques"), Dodges + PerfectDodges, PerfectDodges, Taken,
		static_cast<int>(M.sum("golpe", "contraataque"))));
	Y += 6.f;
	Line(TEXT("Consola (tecla º): ForgeNivel Ataque 30 | ForgePerfil x5"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgePeso 12 (clase media) | ForgeExportar"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeMunecos 0/1 (atacan o no) | ForgePatron NNRI"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("Patron: N normal, R rapido, I imparable"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("Las metricas se guardan solas en Saved/Metricas al salir."), FLinearColor(0.7f, 0.9f, 1.f));
}

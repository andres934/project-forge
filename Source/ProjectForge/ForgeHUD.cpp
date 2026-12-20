#include "ForgeHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "ForgeCharacter.h"
#include "EngineUtils.h"
#include "ForgeCombatant.h"
#include "ForgeGameMode.h"
#include "ForgeLootBag.h"
#include "Kismet/GameplayStatics.h"

#include "forge/Abilities.h"
#include "forge/Experience.h"
#include "forge/Weapons.h"

namespace
{
FString Utf8(const std::string& Text)
{
	return FString(UTF8_TO_TCHAR(Text.c_str()));
}
} // namespace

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

	if (Hero->IsDead())
	{
		DrawDamageNumbers();
		DrawDeathScreen(Hero);
		return;
	}

	const float X = 40.f;
	float Y = Canvas->ClipY - 120.f;
	DrawOuting(Hero, X, Y - 60.f);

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

	DrawAbilityBar(Hero);
	DrawTargetInfo(Hero);
	DrawEnemyWarnings();
	DrawDungeon(Hero);
	if (Hero->IsNearBag())
	{
		DrawCentered(TEXT("E: recoger tu bolsa"), FLinearColor(1.f, 0.8f, 0.3f), Canvas->ClipY * 0.58f, 1.4f);
	}
	DrawDamageNumbers();
	DrawProgressNotices(Hero);
	if (Hero->IsSkillMenuOpen())
	{
		DrawSkillMenu(Hero);
	}
	else if (Hero->IsPanelVisible())
	{
		DrawPanel(Hero);
	}
	else
	{
		DrawText(TEXT("F10: panel de pruebas   |   K: habilidades"), FLinearColor(1.f, 1.f, 1.f, 0.5f), Canvas->ClipX - 270.f, 20.f, GEngine->GetSmallFont());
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
	const AForgeCharacter* Hero = Cast<AForgeCharacter>(GetOwningPawn());
	const bool bDebug = Hero && Hero->IsPanelVisible();
	TArray<AActor*> Actors;
	UGameplayStatics::GetAllActorsWithInterface(GetWorld(), UForgeCombatant::StaticClass(), Actors);
	// Aviso sobre cada enemigo que prepara un golpe: forma y texto además del color (accesibilidad, 13).
	for (AActor* Actor : Actors)
	{
		const IForgeCombatant* Enemy = Cast<IForgeCombatant>(Actor);
		if (!Enemy || !Enemy->IsAlive() || Actor->IsHidden())
		{
			continue;
		}
		FVector2D Screen;
		if (!GetOwningPlayerController()->ProjectWorldLocationToScreen(Actor->GetActorLocation() + FVector(0.f, 0.f, 200.f), Screen))
		{
			continue;
		}
		if (bDebug)
		{
			// Panel de pruebas: estado de la IA y quién tiene ficha de ataque.
			const FString State = Enemy->GetDebugState();
			if (!State.IsEmpty())
			{
				DrawText(State, FLinearColor(0.7f, 0.9f, 1.f), Screen.X - 40.f, Screen.Y - 34.f, GEngine->GetSmallFont());
			}
		}
		if (Enemy->IsAlerting())
		{
			DrawText(TEXT("!"), FLinearColor(0.f, 0.f, 0.f, 0.85f), Screen.X - 4.f, Screen.Y + 2.f, GEngine->GetMediumFont(), 2.2f);
			DrawText(TEXT("!"), FLinearColor(1.f, 0.9f, 0.2f), Screen.X - 6.f, Screen.Y, GEngine->GetMediumFont(), 2.2f);
			continue;
		}
		if (!Enemy->IsTelegraphing())
		{
			continue;
		}
		const float T = Enemy->GetTelegraphFraction();
		FString Text = TEXT("!");
		FLinearColor Color(1.f, 0.55f, 0.f);
		if (Enemy->IsCurrentUnblockable())
		{
			Text = TEXT("<< IMPARABLE: ESQUIVA >>");
			Color = FLinearColor(1.f, 0.1f, 0.1f);
		}
		else if (Enemy->IsCurrentFast())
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

void AForgeHUD::DrawProgressNotices(const AForgeCharacter* Hero)
{
	// Subidas de nivel (hito 7): arriba en el centro, la más nueva abajo; se desvanecen al final.
	float Y = Canvas->ClipY * 0.12f;
	for (const AForgeCharacter::FLevelBanner& Banner : Hero->GetLevelBanners())
	{
		FLinearColor Color(1.f, 0.85f, 0.25f, FMath::Clamp(Banner.TimeLeft / 0.6f, 0.f, 1.f));
		DrawCentered(Banner.Text, Color, Y, 1.6f);
		Y += 34.f;
	}
	// Aviso discreto de autoguardado, abajo a la derecha.
	float Alpha = 0.f;
	const FString& Notice = Hero->GetSaveNotice(Alpha);
	if (Alpha > 0.f && !Notice.IsEmpty())
	{
		DrawText(Notice, FLinearColor(0.6f, 1.f, 0.7f, Alpha), Canvas->ClipX - 260.f, Canvas->ClipY - 40.f, GEngine->GetSmallFont());
	}
}

void AForgeHUD::DrawCentered(const FString& Text, const FLinearColor& Color, float Y, float Scale)
{
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, GEngine->GetMediumFont(), Scale);
	const float X = (Canvas->ClipX - W) * 0.5f;
	DrawText(Text, FLinearColor(0.f, 0.f, 0.f, Color.A * 0.85f), X + 2.f, Y + 2.f, GEngine->GetMediumFont(), Scale);
	DrawText(Text, Color, X, Y, GEngine->GetMediumFont(), Scale);
}

void AForgeHUD::DrawOuting(const AForgeCharacter* Hero, float X, float Y)
{
	// Lo recogido sin asegurar y la bolsa pendiente (2.6).
	const forge::Expedition& Outing = Hero->GetExpedition();
	const int Unsecured = Outing.unsecuredCount();
	if (Unsecured > 0)
	{
		DrawText(FString::Printf(TEXT("Llevas %d materiales sin asegurar%s"), Unsecured,
					 Outing.inDungeon() ? TEXT(" (se aseguran al salir de la mazmorra)") : TEXT(" (se aseguran al volver al pueblo)")),
			FLinearColor(1.f, 0.8f, 0.3f), X, Y, GEngine->GetSmallFont());
	}
	else if (Hero->IsInSafeZone())
	{
		DrawText(TEXT("En el pueblo: punto seguro"), FLinearColor(0.4f, 1.f, 0.5f), X, Y, GEngine->GetSmallFont());
	}
	if (const AForgeLootBag* Bag = Hero->GetBagActor())
	{
		if (Outing.bag())
		{
			const int32 Left = FMath::Max(0, static_cast<int32>(Outing.bag()->timeLeft));
			const float Meters = FVector::Dist(Bag->GetActorLocation(), Hero->GetActorLocation()) / 100.f;
			DrawText(FString::Printf(TEXT("Tu bolsa: %d materiales a %.0f m, caduca en %02d:%02d:%02d de juego"), Outing.bag()->total(), Meters,
						 Left / 3600, (Left / 60) % 60, Left % 60),
				FLinearColor(1.f, 0.75f, 0.1f), X, Y + 18.f, GEngine->GetSmallFont());
		}
	}
	if (forge::totalCount(Outing.secured()) > 0)
	{
		DrawText(FString::Printf(TEXT("Asegurado en el pueblo: %d materiales"), forge::totalCount(Outing.secured())),
			FLinearColor(0.7f, 0.9f, 0.7f), X, Y + 36.f, GEngine->GetSmallFont());
	}
}

void AForgeHUD::DrawDungeon(const AForgeCharacter* Hero)
{
	const forge::Expedition& Outing = Hero->GetExpedition();
	if (!Outing.inDungeon())
	{
		return;
	}
	// Minimapa provisional (hito 13) con el botón de salida siempre visible al lado (2.6, 13.1).
	const float X = 20.f, Y = 20.f, Size = 150.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X, Y, Size, Size);
	DrawText(TEXT("Mazmorra (prueba)"), FLinearColor(0.8f, 0.8f, 0.8f), X + 8.f, Y + 6.f, GEngine->GetSmallFont());
	DrawRect(FLinearColor(1.f, 0.85f, 0.2f), X + Size * 0.5f - 3.f, Y + Size * 0.5f - 3.f, 6.f, 6.f);

	const float BX = X + Size + 10.f;
	const float Hold = Hero->GetExitHoldFraction();
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), BX, Y, 150.f, 40.f);
	DrawRect(FLinearColor(0.3f, 0.9f, 0.4f, 0.8f), BX, Y + 36.f, 150.f * Hold, 4.f);
	DrawText(TEXT("SALIR  (mantener G)"), FLinearColor(0.6f, 1.f, 0.6f), BX + 10.f, Y + 6.f, GEngine->GetSmallFont());
	DrawText(TEXT("Asegura el botin"), FLinearColor(0.7f, 0.7f, 0.7f), BX + 10.f, Y + 20.f, GEngine->GetSmallFont());

	FString Attempts = TEXT("Intentos: ");
	for (int i = 0; i < Outing.attemptsMax(); ++i)
	{
		Attempts += i < Outing.attemptsLeft() ? TEXT("O ") : TEXT("x ");
	}
	DrawText(Attempts, FLinearColor::White, BX + 10.f, Y + 50.f, GEngine->GetSmallFont());
	if (Outing.reachedBossDoor())
	{
		DrawText(TEXT("Puerta del jefe alcanzada"), FLinearColor(1.f, 0.6f, 0.3f), BX + 10.f, Y + 66.f, GEngine->GetSmallFont());
	}
}

void AForgeHUD::DrawDeathScreen(const AForgeCharacter* Hero)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	float Y = Canvas->ClipY * 0.32f;
	DrawCentered(TEXT("HAS CAIDO"), FLinearColor(0.9f, 0.15f, 0.1f), Y, 3.f);
	Y += 80.f;
	for (const FString& Line : Hero->GetDeathSummary())
	{
		DrawCentered(Line, FLinearColor(0.95f, 0.95f, 0.95f), Y, 1.1f);
		Y += 30.f;
	}
	Y += 20.f;
	DrawCentered(FString::Printf(TEXT("Reapareces en %.0f s"), FMath::Max(0.f, FMath::CeilToFloat(Hero->GetDeathTimeLeft()))),
		FLinearColor(0.7f, 0.7f, 0.7f), Y, 1.f);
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
	const AActor* Actor = Hero->GetLockedTarget();
	if (!Cast<IForgeCombatant>(Actor))
	{
		Actor = Hero->GetLastHitTarget();
	}
	const IForgeCombatant* Target = Cast<IForgeCombatant>(Actor);
	if (!Target || !Target->IsAlive() || Actor->IsHidden())
	{
		return;
	}
	FVector2D Screen;
	if (!GetOwningPlayerController()->ProjectWorldLocationToScreen(Actor->GetActorLocation() + FVector(0.f, 0.f, 150.f), Screen))
	{
		return;
	}
	const forge::BreakMeter& Break = Target->GetBreak();
	const float W = 120.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), Screen.X - W * 0.5f - 2.f, Screen.Y - 2.f, W + 4.f, 20.f);
	DrawRect(FLinearColor(0.75f, 0.1f, 0.1f), Screen.X - W * 0.5f, Screen.Y, W * static_cast<float>(Target->GetHealth() / Target->GetMaxHealth()), 8.f);
	const FLinearColor BreakColor = Break.vulnerable() ? FLinearColor(0.4f, 0.8f, 1.f) : FLinearColor(0.9f, 0.9f, 0.9f);
	DrawRect(BreakColor, Screen.X - W * 0.5f, Screen.Y + 10.f, W * static_cast<float>(Break.vulnerable() ? 1.0 : Break.fraction()), 6.f);
	DrawText(FString::Printf(TEXT("%s  Nv %d"), *Target->GetCombatantName(), Target->GetLevel()), FLinearColor::White, Screen.X - W * 0.5f, Screen.Y - 16.f, GEngine->GetSmallFont());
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
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), X - 10.f, Y - 10.f, 420.f, 930.f);
	auto Line = [&](const FString& Text, const FLinearColor& Color = FLinearColor::White)
	{
		DrawText(Text, Color, X, Y, GEngine->GetSmallFont());
		Y += 16.f;
	};
	Line(TEXT("PANEL DE PRUEBAS (F10)"), FLinearColor(1.f, 0.85f, 0.2f));
	Line(FString::Printf(TEXT("Partida: ranura %s, %d guardados, ultimo hace %.0f s, %.2f h jugadas"), *Hero->GetSaveSlot(),
		static_cast<int32>(Hero->GetSaveCount()), Hero->GetSecondsSinceSave(), Hero->GetPlayedSeconds() / 3600.0), FLinearColor(0.6f, 1.f, 0.7f));
	Line(FString::Printf(TEXT("Perfil de XP: %s   |   Nivel de combate: %.1f"),
		UTF8_TO_TCHAR(forge::profileName(P.config().profile)), forge::combatLevel(P)));
	Line(FString::Printf(TEXT("Dano por golpe base: %.1f   |   Nivel total: %d"), Hero->GetMeleeDamage(), P.totalLevel()));
	{
		const forge::Weapon& W = Hero->GetActiveWeapon();
		Line(FString::Printf(TEXT("Arma: %s"), *Utf8(W.name)));
		Line(FString::Printf(TEXT("  dano %.1f, velocidad x%.2f, impacto x%.2f, estabilidad %.0f %%, parry %.0f ms, peso %.1f"),
			W.profile.damage, W.speed, W.impact, W.profile.stability * 100.0, Hero->GetDefense().config().parryWindow * 1000.0, W.weight));
	}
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
	// Combate real y muerte (hito 5).
	int Kills = 0;
	for (const forge::MetricEvent& E : M.events())
	{
		if (E.type == "enemigo_derrotado") ++Kills;
	}
	FString Tokens = TEXT("?");
	if (const AForgeGameMode* Mode = Cast<AForgeGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		Tokens = FString::Printf(TEXT("%d de %d en uso, %d esperando"), Mode->GetDirector().inUse(), Mode->GetDirector().capacity(), Mode->GetDirector().queued());
	}
	Line(FString::Printf(TEXT("Fichas de ataque: %s"), *Tokens));
	Line(FString::Printf(TEXT("Enemigos derrotados: %d   |   Muertes: %d"), Kills, M.count("muerte")));
	// Habilidades (hito 6): cuántas veces se usa cada una en la sesión.
	{
		TMap<FString, int32> Uses;
		for (const forge::MetricEvent& E : M.events())
		{
			if (E.type == "habilidad" && !E.tags.empty())
			{
				Uses.FindOrAdd(Utf8(E.tags[0].second))++;
			}
		}
		Uses.ValueSort([](int32 A, int32 B) { return A > B; });
		FString Text;
		int32 Shown = 0;
		for (const TPair<FString, int32>& Use : Uses)
		{
			if (Shown++ == 4)
			{
				break;
			}
			Text += FString::Printf(TEXT("%s%s x%d"), Text.IsEmpty() ? TEXT("") : TEXT(", "), *Use.Key, Use.Value);
		}
		Line(FString::Printf(TEXT("Habilidades usadas: %s   |   cambios de arma: %d"), Text.IsEmpty() ? TEXT("ninguna") : *Text, M.count("cambio_arma")));
	}
	Y += 6.f;
	Line(TEXT("Consola (tecla º): ForgeNivel Ataque 30 | ForgePerfil x5"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgePeso 12 (clase media) | ForgeExportar"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeMunecos 0/1 (atacan o no) | ForgePatron NNRI"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("Patron: N normal, R rapido, I imparable"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeFichas 3 | ForgeEnemigos 0/1 | ForgeReaparecer"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeMorir | ForgeMateriales 5 | ForgeBolsaTiempo 30"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeMazmorra 1/0 (entrada aqui) | ForgeJefe"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeArma espada | ForgeAfinidad 30 | ForgeImpetu 100"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeEspada hierro dosmanos (hoja + empunadura)"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeHabilidad 3 remolino | ForgeEnfriamientos 0/1"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeVerHitboxes 1/0 (dibuja el arma al golpear)"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgePartida | ForgeRanura Personaje1 | ForgeBuild tanque 10"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeNivel, ForgeAfinidad, ForgePerfil y ForgeBuild pasan a la ranura Pruebas."), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("Las metricas se guardan solas en Saved/Metricas al salir."), FLinearColor(0.7f, 0.9f, 1.f));
}

void AForgeHUD::DrawAbilityBar(const AForgeCharacter* Hero)
{
	// Barra de habilidades (1.6): 4 ranuras (1–4) y la definitiva (R) con el ímpetu; arma activa encima.
	const forge::WeaponFamily Family = Hero->GetActiveFamily();
	const forge::AbilityBook& Book = Hero->GetAbilityBook();
	const forge::Cooldowns& Cooldowns = Hero->GetCooldowns();
	const int32 Level = Hero->GetAffinityLevel();
	const float BoxW = 118.f, BoxH = 46.f, Gap = 8.f;
	const float TotalW = 5.f * BoxW + 4.f * Gap;
	const float X0 = (Canvas->ClipX - TotalW) * 0.5f;
	const float Y0 = Canvas->ClipY - BoxH - 24.f;

	const forge::Weapon& Weapon = Hero->GetActiveWeapon();
	FString WeaponLine = FString::Printf(TEXT("%s   |   Afinidad %d   |   X: cambiar de arma"), *Utf8(Weapon.name), Level);
	if (Hero->GetSwapFraction() > 0.f)
	{
		WeaponLine = FString::Printf(TEXT("Cambiando a %s..."), *Hero->GetSwapTargetName());
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X0, Y0 - 30.f, TotalW, 6.f);
		DrawRect(FLinearColor(1.f, 0.85f, 0.4f), X0, Y0 - 30.f, TotalW * Hero->GetSwapFraction(), 6.f);
	}
	DrawText(WeaponLine, FLinearColor(1.f, 0.92f, 0.7f), X0, Y0 - 22.f, GEngine->GetSmallFont());

	for (int32 i = 0; i < 4; ++i)
	{
		const float X = X0 + i * (BoxW + Gap);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X, Y0, BoxW, BoxH);
		const forge::AbilityDef* Def = Book.slot(Family, i);
		if (!Def)
		{
			DrawText(FString::Printf(TEXT("%d  (vacia)"), i + 1), FLinearColor(0.5f, 0.5f, 0.5f), X + 6.f, Y0 + 4.f, GEngine->GetSmallFont());
			continue;
		}
		const double Left = Cooldowns.remaining(Def->id);
		const bool bReady = Left <= 0.0;
		const int32 Rank = Book.rank(*Def, Level);
		const double Full = forge::rankedCooldown(*Def, FMath::Max(1, Rank), Book.config());
		if (!bReady && Full > 0.0)
		{
			DrawRect(FLinearColor(0.25f, 0.25f, 0.3f, 0.8f), X, Y0, BoxW * static_cast<float>(Left / Full), BoxH);
		}
		const FLinearColor Color = bReady ? FLinearColor(0.95f, 0.95f, 0.95f) : FLinearColor(0.55f, 0.55f, 0.55f);
		DrawText(FString::Printf(TEXT("%d  %s"), i + 1, *Utf8(Def->name)), Color, X + 6.f, Y0 + 4.f, GEngine->GetSmallFont());
		DrawText(bReady ? FString::Printf(TEXT("rango %d"), Rank) : FString::Printf(TEXT("%.1f s"), Left),
			bReady ? FLinearColor(0.6f, 0.9f, 0.6f) : FLinearColor(0.8f, 0.8f, 0.8f), X + 6.f, Y0 + 24.f, GEngine->GetSmallFont());
	}

	// Definitiva e ímpetu.
	const float RX = X0 + 4.f * (BoxW + Gap);
	const forge::Momentum& Momentum = Hero->GetMomentum();
	const forge::AbilityDef* Ultimate = forge::ultimateOf(Family);
	const bool bUnlocked = Ultimate && forge::AbilityBook::unlocked(*Ultimate, Level);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), RX, Y0, BoxW, BoxH);
	const FLinearColor Fill = Momentum.full() ? FLinearColor(1.f, 0.55f, 0.1f, 0.85f) : FLinearColor(0.7f, 0.45f, 0.15f, 0.6f);
	DrawRect(Fill, RX, Y0 + BoxH - 8.f, BoxW * static_cast<float>(Momentum.fraction()), 8.f);
	const FString UltName = Ultimate ? Utf8(Ultimate->name) : FString(TEXT("Definitiva"));
	DrawText(FString::Printf(TEXT("R  %s"), *UltName), bUnlocked ? FLinearColor(1.f, 0.8f, 0.4f) : FLinearColor(0.5f, 0.5f, 0.5f),
		RX + 6.f, Y0 + 4.f, GEngine->GetSmallFont());
	DrawText(bUnlocked ? (Momentum.full() ? FString(TEXT("LISTA")) : FString::Printf(TEXT("impetu %.0f %%"), Momentum.fraction() * 100.0))
					   : FString::Printf(TEXT("afinidad %d"), Ultimate ? Ultimate->unlockLevel : 30),
		Momentum.full() && bUnlocked ? FLinearColor(1.f, 0.6f, 0.1f) : FLinearColor(0.75f, 0.75f, 0.75f), RX + 6.f, Y0 + 22.f, GEngine->GetSmallFont());

	if (Hero->GetStanceLeft() > 0.f)
	{
		DrawCentered(FString::Printf(TEXT("POSTURA (%.1f s)"), Hero->GetStanceLeft()), FLinearColor(0.3f, 1.f, 1.f), Canvas->ClipY * 0.78f, 1.2f);
	}
	if (Hero->IsUltimateActive())
	{
		DrawCentered(TEXT("DEFINITIVA"), FLinearColor(1.f, 0.6f, 0.1f), Canvas->ClipY * 0.2f, 2.f);
	}
}

void AForgeHUD::DrawSkillMenu(const AForgeCharacter* Hero)
{
	// Menú de habilidades (K): lista de la familia del arma activa, rangos, puntos y ranuras.
	const forge::WeaponFamily Family = Hero->GetActiveFamily();
	const forge::AbilityBook& Book = Hero->GetAbilityBook();
	const int32 Level = Hero->GetAffinityLevel();
	const std::vector<const forge::AbilityDef*> List = forge::abilitiesOf(Family);
	const float W = 560.f;
	float X = Canvas->ClipX - W - 20.f;
	float Y = 20.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.78f), X - 10.f, Y - 10.f, W, 120.f + 34.f * List.size());
	DrawText(FString::Printf(TEXT("HABILIDADES: %s   (afinidad %d, %d puntos libres)"), UTF8_TO_TCHAR(forge::familyTitle(Family)), Level,
				 Book.pointsAvailable(Family, Level)),
		FLinearColor(1.f, 0.85f, 0.2f), X, Y, GEngine->GetSmallFont());
	Y += 18.f;
	DrawText(TEXT("Flechas: elegir  |  1-4: poner en ranura  |  Intro: subir rango  |  Retroceso: devolver puntos  |  K: cerrar"),
		FLinearColor(0.7f, 0.9f, 1.f), X, Y, GEngine->GetSmallFont());
	Y += 16.f;
	DrawText(Hero->CanEditAbilities() ? TEXT("Fuera de combate: puedes reasignar") : TEXT("En combate: solo subir rangos"),
		Hero->CanEditAbilities() ? FLinearColor(0.5f, 1.f, 0.5f) : FLinearColor(1.f, 0.6f, 0.3f), X, Y, GEngine->GetSmallFont());
	Y += 22.f;
	for (int32 i = 0; i < static_cast<int32>(List.size()); ++i)
	{
		const forge::AbilityDef& Def = *List[static_cast<std::size_t>(i)];
		const int32 Rank = Book.rank(Def, Level);
		const bool bSelected = i == Hero->GetSkillMenuIndex();
		if (bSelected)
		{
			DrawRect(FLinearColor(0.3f, 0.3f, 0.1f, 0.8f), X - 6.f, Y - 2.f, W - 8.f, 32.f);
		}
		int32 InSlot = -1;
		for (int32 s = 0; s < 4; ++s)
		{
			if (Book.slot(Family, s) == &Def)
			{
				InSlot = s;
			}
		}
		FString Tag = UTF8_TO_TCHAR(forge::abilityKindName(Def.kind));
		if (Def.behavior == forge::AbilityBehavior::Held)
		{
			Tag += TEXT(", clic izq.");
		}
		else if (Def.kind == forge::AbilityKind::Ultimate)
		{
			Tag += TEXT(", R");
		}
		else if (InSlot >= 0)
		{
			Tag += FString::Printf(TEXT(", ranura %d"), InSlot + 1);
		}
		const FString Status = Rank > 0 ? FString::Printf(TEXT("rango %d/%d"), Rank, Def.maxRank) : FString::Printf(TEXT("nivel %d"), Def.unlockLevel);
		const FLinearColor Color = Rank > 0 ? (bSelected ? FLinearColor(1.f, 1.f, 0.6f) : FLinearColor::White) : FLinearColor(0.5f, 0.5f, 0.5f);
		DrawText(FString::Printf(TEXT("%s  (%s)  -  %s"), *Utf8(Def.name), *Tag, *Status), Color, X, Y, GEngine->GetSmallFont());
		DrawText(Utf8(Def.description), FLinearColor(0.7f, 0.7f, 0.7f, Rank > 0 ? 1.f : 0.6f), X + 14.f, Y + 14.f, GEngine->GetSmallFont());
		Y += 34.f;
	}
}

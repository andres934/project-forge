#include "ForgeHUD.h"
#include "ForgeFeel.h"
#include "Engine/Texture2D.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "ForgeBoss.h"
#include "ForgeCharacter.h"
#include "EngineUtils.h"
#include "ForgeCombatant.h"
#include "ForgeDungeon.h"
#include "ForgeEnemy.h"
#include "ForgeEnemyCamp.h"
#include "ForgeGameMode.h"
#include "ForgeInteractable.h"
#include "ForgeLootBag.h"
#include "ForgeSmith.h"
#include "ForgeVillager.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameViewportClient.h"
#include "ForgeMenu.h"
#include "ForgePauseMenu.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SWeakWidget.h"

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

void AForgeHUD::BeginPlay()
{
	Super::BeginPlay();
	if (GEngine && GEngine->GameViewport && PlayerOwner)
	{
		const TWeakObjectPtr<APlayerController> OwnerPC(PlayerOwner);
		UiRoot = SNew(SOverlay)
			.Visibility(EVisibility::SelfHitTestInvisible)
			// Menú anclado a la izquierda; deja libre abajo la vida y la estamina.
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill).Padding(20.f, 20.f, 0.f, 200.f)[ForgeUi::MakeMenu(OwnerPC)]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 18.f)[ForgeUi::MakeAbilityBar(OwnerPC)];
		GEngine->GameViewport->AddViewportWidgetContent(SNew(SWeakWidget).PossiblyNullContent(UiRoot), 10);
		Pause = MakeShared<FForgePause>(OwnerPC);
	}
}

void AForgeHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	Pause.Reset();
	if (UiRoot.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(UiRoot.ToSharedRef());
	}
	UiRoot.Reset();
	Super::EndPlay(Reason);
}

void AForgeHUD::DrawHUD()
{
	Super::DrawHUD();

	const AForgeCharacter* Hero = Cast<AForgeCharacter>(GetOwningPawn());
	if (!Hero || !Canvas)
	{
		return;
	}

	// Borde rojo al recibir daño, debajo de todo lo demás.
	const AForgeFeel* Feel = AForgeFeel::Get(this);
	if (Feel && Feel->GetVignette() && Hero->GetHurtGlow() > 0.01f && Feel->VignetteStrength > 0.f)
	{
		const float Alpha = FMath::Min(1.f, Hero->GetHurtGlow() * Feel->VignetteStrength);
		DrawTexture(Feel->GetVignette(), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY, 0.f, 0.f, 1.f, 1.f, FLinearColor(0.75f, 0.02f, 0.03f, Alpha), BLEND_Translucent);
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

	// Poción y alimentos (hito 11): tomándolo, en espera o cuántas pociones quedan.
	if (Hero->GetDrinkFraction() > 0.f)
	{
		DrawBar(Canvas->ClipX * 0.5f - 100.f, Canvas->ClipY * 0.65f, 200.f, Hero->GetDrinkFraction(), FLinearColor(0.3f, 0.85f, 0.4f), Hero->GetDrinkName());
	}
	{
		const int32 Potions = Hero->GetSupplyCount(forge::kMinorPotion);
		const float Wait = static_cast<float>(Hero->GetRecovery().cooldown(forge::RecoveryKind::Potion));
		DrawText(Wait > 0.f ? FString::Printf(TEXT("Z: pocion x%d (%.0f s)"), Potions, FMath::CeilToFloat(Wait)) : FString::Printf(TEXT("Z: pocion x%d"), Potions),
			Potions > 0 && Wait <= 0.f ? FLinearColor(0.5f, 1.f, 0.6f) : FLinearColor(0.6f, 0.6f, 0.6f), X, Canvas->ClipY - 216.f, GEngine->GetSmallFont());
		if (Hero->GetRecovery().recovering())
		{
			DrawText(FString::Printf(TEXT("%s: recuperando (%.0f s)"), *Hero->GetDrinkName(), FMath::CeilToDouble(Hero->GetRecovery().effectLeft())),
				FLinearColor(0.5f, 1.f, 0.6f), X + 150.f, Canvas->ClipY - 216.f, GEngine->GetSmallFont());
		}
	}

	DrawAbilityBar(Hero);
	DrawDifficultyIcons(Hero);
	DrawBossBar(Hero);
	DrawTargetInfo(Hero);
	DrawEnemyWarnings();
	DrawDungeon(Hero);
	if (Hero->IsNearBag())
	{
		DrawCentered(TEXT("E: recoger tu bolsa"), FLinearColor(1.f, 0.8f, 0.3f), Canvas->ClipY * 0.58f, 1.4f);
	}
	else if (Hero->IsGathering())
	{
		DrawGathering(Hero);
	}
	else if (Hero->IsCrafting())
	{
		DrawCrafting(Hero);
	}
	else if (!Hero->IsDead() && Hero->GetMenuTab() != EForgeMenuTab::Station &&
		Hero->GetMenuTab() != EForgeMenuTab::Merchant && Hero->GetMenuTab() != EForgeMenuTab::Storage && Hero->GetMenuTab() != EForgeMenuTab::Smith)
	{
		if (const AForgeInteractable* Target = Hero->FindInteractable())
		{
			DrawCentered(TEXT("E: ") + Target->GetInteractPromptFor(Hero), FLinearColor(0.85f, 0.9f, 1.f), Canvas->ClipY * 0.58f, 1.4f);
		}
	}
	DrawDamageNumbers();
	DrawProgressNotices(Hero);
	DrawQuest(Hero);
	DrawVillagers(Hero);
	if (Hero->IsPanelVisible())
	{
		DrawPanel(Hero);
	}
	else
	{
		DrawText(TEXT("Esc: pausa   |   Tab: menu   |   K: habilidades   |   F10: pruebas"), FLinearColor(1.f, 1.f, 1.f, 0.5f), Canvas->ClipX - 350.f, 20.f, GEngine->GetSmallFont());
	}

	if (Hero->IsClimbableAhead() && !Hero->IsGathering() && !Hero->IsCrafting() && !Hero->FindInteractable())
	{
		DrawText(TEXT("Pared escalable: salta hacia ella (Espacio) para agarrarte"), FLinearColor(0.6f, 0.9f, 1.f),
			Canvas->ClipX * 0.5f - 200.f, Canvas->ClipY * 0.63f, GEngine->GetSmallFont());  // Debajo del aviso de E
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
		if (Enemy->IsBoss())
		{
			continue;  // Sus avisos salen bajo su barra, siempre a la vista aunque llene la pantalla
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
		FLinearColor Color = ForgeSignal::Warn;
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

FLinearColor AForgeHUD::DifficultyColor(const AForgeCharacter* Hero, int32 EnemyLevel)
{
	switch (forge::relativeDifficulty(forge::combatLevel(Hero->GetProgression()), EnemyLevel))
	{
	case forge::Difficulty::Gray: return FLinearColor(0.55f, 0.55f, 0.55f);
	case forge::Difficulty::Green: return FLinearColor(0.35f, 0.95f, 0.35f);
	case forge::Difficulty::White: return FLinearColor(0.95f, 0.95f, 0.95f);
	case forge::Difficulty::Orange: return FLinearColor(1.f, 0.55f, 0.1f);
	case forge::Difficulty::Red: return FLinearColor(1.f, 0.15f, 0.15f);
	}
	return FLinearColor::White;
}

void AForgeHUD::DrawDifficultyIcons(const AForgeCharacter* Hero)
{
	// Icono de dificultad sobre cada enemigo cercano (5.2): cuadrado del color de su dificultad relativa a tu nivel de
	// combate y su nivel al lado; los élites llevan además «ELITE». Así se lee antes de entrar en combate.
	const AForgeGameMode* Mode = Cast<AForgeGameMode>(UGameplayStatics::GetGameMode(this));
	const float Range = Mode ? Mode->DifficultyIconRange : 4500.f;
	for (TActorIterator<AForgeEnemy> It(GetWorld()); It; ++It)
	{
		const AForgeEnemy* Enemy = *It;
		if (!Enemy->IsAlive() || Enemy->IsHidden() || Enemy->IsDormant() || Enemy->IsBoss() || Enemy == Hero->GetLockedTarget())
		{
			continue;
		}
		const float Distance = FVector::Dist(Enemy->GetActorLocation(), Hero->GetActorLocation());
		if (Distance > Range)
		{
			continue;
		}
		FVector2D Screen;
		const float Height = Enemy->GetSimpleCollisionHalfHeight() * 2.f + 45.f;
		if (!GetOwningPlayerController()->ProjectWorldLocationToScreen(Enemy->GetActorLocation() + FVector(0.f, 0.f, Height), Screen))
		{
			continue;
		}
		const FLinearColor Color = DifficultyColor(Hero, Enemy->GetLevel());
		const float Fade = FMath::Clamp((Range - Distance) / (Range * 0.25f), 0.25f, 1.f);
		FLinearColor C = Color;
		C.A = Fade;
		// Cuadrado de color con borde oscuro.
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f * Fade), Screen.X - 7.f, Screen.Y - 7.f, 14.f, 14.f);
		DrawRect(C, Screen.X - 5.f, Screen.Y - 5.f, 10.f, 10.f);
		const FString Label = Enemy->IsElite() ? FString::Printf(TEXT("Nv %d ELITE"), Enemy->GetLevel()) : FString::Printf(TEXT("Nv %d"), Enemy->GetLevel());
		DrawText(Label, FLinearColor(0.f, 0.f, 0.f, 0.8f * Fade), Screen.X + 10.f, Screen.Y - 7.f, GEngine->GetSmallFont());
		DrawText(Label, C, Screen.X + 9.f, Screen.Y - 8.f, GEngine->GetSmallFont());
	}
}

void AForgeHUD::DrawProgressNotices(const AForgeCharacter* Hero)
{
	// Subidas de nivel (hito 7): arriba en el centro, la más nueva abajo; se desvanecen al final.
	float Y = Canvas->ClipY * (bBossBar ? 0.2f : 0.12f);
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
	const int32 Slots = Hero->GetInventoryConfig().slots;
	const int32 Used = forge::usedSlots(Hero->GetBelongings(), Hero->GetInventoryConfig());
	DrawText(FString::Printf(TEXT("%d monedas   |   Inventario %d/%d%s"), Hero->GetTrade().coins, Used, Slots, Used >= Slots ? TEXT(" LLENO") : TEXT("")),
		Used >= Slots ? FLinearColor(1.f, 0.5f, 0.35f) : FLinearColor(1.f, 0.88f, 0.5f), X, Y - 18.f, GEngine->GetSmallFont());
}

void AForgeHUD::DrawGathering(const AForgeCharacter* Hero)
{
	// Avance de la extracción y, debajo, el golpe en curso: una marca recorre la barra y el clic dentro de la franja
	// verde (cuando la herramienta toca) es un golpe preciso. No acertar no penaliza (1.2.3).
	const float W = 260.f;
	const float X = Canvas->ClipX * 0.5f - W * 0.5f;
	float Y = Canvas->ClipY * 0.62f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X - 2.f, Y - 2.f, W + 4.f, 14.f);
	DrawRect(FLinearColor(0.95f, 0.7f, 0.2f), X, Y, W * Hero->GetGatherProgress(), 10.f);
	if (Hero->IsProcessingTrunk())
	{
		DrawCentered(TEXT("Procesando el tronco"), FLinearColor(1.f, 0.85f, 0.4f), Y + 18.f, 1.f);
		return;
	}
	DrawStrikeBar(Hero, Hero->GetGatherRun(), X, Y + 20.f, W);
}

void AForgeHUD::DrawCrafting(const AForgeCharacter* Hero)
{
	// Unidad en curso y lote; procesar es automático, forjar y tallar tienen golpe preciso opcional (1.2.4.1).
	const forge::CraftRun& Run = Hero->GetCraftRun();
	const float W = 260.f;
	const float X = Canvas->ClipX * 0.5f - W * 0.5f;
	const float Y = Canvas->ClipY * 0.62f;
	DrawCentered(Hero->GetCraftTitle(), FLinearColor(1.f, 0.85f, 0.4f), Y - 26.f, 1.f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X - 2.f, Y - 2.f, W + 4.f, 14.f);
	DrawRect(FLinearColor(1.f, 0.5f, 0.15f), X, Y, W * static_cast<float>(Run.progress()), 10.f);
	if (Run.processing())
	{
		DrawCentered(TEXT("E o moverte: dejarlo (no pierdes los materiales que falten)"), FLinearColor(1.f, 1.f, 1.f, 0.6f), Y + 18.f, 0.8f);
		return;
	}
	DrawStrikeBar(Hero, Run.strikes(), X, Y + 20.f, W);
}

void AForgeHUD::DrawVillagers(const AForgeCharacter* Hero)
{
	// Nombre de cada vecino sobre su cabeza y, si está hablando, su frase encima.
	const float Middle = GEngine->GetMediumFont()->GetMaxCharHeight();
	for (TActorIterator<AForgeVillager> It(GetWorld()); It; ++It)
	{
		FVector2D Screen;
		if (FVector::Dist(It->GetActorLocation(), Hero->GetActorLocation()) > It->NameDistance ||
			!GetOwningPlayerController()->ProjectWorldLocationToScreen(It->GetNamePoint(), Screen))
		{
			continue;
		}
		float W = 0.f, H = 0.f;
		const FString Name = It->GetVillagerName();
		GetTextSize(Name, W, H, GEngine->GetSmallFont());
		DrawText(Name, FLinearColor(0.f, 0.f, 0.f, 0.85f), Screen.X - W * 0.5f + 1.f, Screen.Y + 1.f, GEngine->GetSmallFont());
		DrawText(Name, FLinearColor(1.f, 0.9f, 0.65f), Screen.X - W * 0.5f, Screen.Y, GEngine->GetSmallFont());
		if (It->GetLine().IsEmpty())
		{
			continue;
		}
		GetTextSize(It->GetLine(), W, H, GEngine->GetMediumFont());
		// Entera en pantalla aunque el vecino quede en un borde.
		const float X = FMath::Clamp(Screen.X - W * 0.5f, 12.f, FMath::Max(12.f, Canvas->ClipX - W - 12.f));
		const float Y = FMath::Max(12.f, Screen.Y - Middle - 46.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.65f), X - 10.f, Y - 6.f, W + 20.f, H + 12.f);
		DrawText(It->GetLine(), FLinearColor::White, X, Y, GEngine->GetMediumFont());
	}
}

void AForgeHUD::DrawQuest(const AForgeCharacter* Hero)
{
	// Encargo del herrero (4.1): siempre a la vista cuando está en marcha; sin aceptar, solo se anuncia en el pueblo.
	const FString Text = Hero->GetQuestText();
	const bool bNews = Hero->SmithHasNews();
	if (!Text.IsEmpty() && (!bNews || Hero->IsInSafeZone()) && !Hero->IsPanelVisible())
	{
		float TextW = 0.f, TextH = 0.f;
		GetTextSize(Text, TextW, TextH, GEngine->GetSmallFont());
		const float W = FMath::Max(TextW, 170.f) + 20.f;
		const float X = Canvas->ClipX - W - 20.f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), X, 44.f, W, 44.f);
		DrawText(TEXT("Encargo del herrero"), FLinearColor(1.f, 0.8f, 0.4f), X + 10.f, 49.f, GEngine->GetSmallFont());
		DrawText(Text, FLinearColor::White, X + 10.f, 66.f, GEngine->GetSmallFont());
	}
	if (!bNews)
	{
		return;
	}
	for (TActorIterator<AForgeSmith> It(GetWorld()); It; ++It)
	{
		FVector2D Screen;
		if (FVector::Dist(It->GetActorLocation(), Hero->GetActorLocation()) < 4000.f &&
			GetOwningPlayerController()->ProjectWorldLocationToScreen(It->GetActorLocation() + FVector(0.f, 0.f, 230.f), Screen))
		{
			DrawText(TEXT("!"), FLinearColor(0.f, 0.f, 0.f, 0.85f), Screen.X - 4.f, Screen.Y + 2.f, GEngine->GetMediumFont(), 2.4f);
			DrawText(TEXT("!"), FLinearColor(1.f, 0.8f, 0.2f), Screen.X - 6.f, Screen.Y, GEngine->GetMediumFont(), 2.4f);
		}
	}
}

void AForgeHUD::DrawStrikeBar(const AForgeCharacter* Hero, const forge::GatherRun& Run, float X, float Y, float W)
{
	const float From = static_cast<float>(Run.windowStart());
	const float To = static_cast<float>(Run.windowEnd());
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X - 2.f, Y - 2.f, W + 4.f, 18.f);
	DrawRect(Run.pressedThisStrike() ? FLinearColor(0.35f, 0.4f, 0.35f, 0.8f) : FLinearColor(0.25f, 0.85f, 0.35f, 0.9f), X + W * From, Y, W * (To - From), 14.f);
	DrawRect(FLinearColor::White, X + W * static_cast<float>(Run.strikeFraction()) - 2.f, Y - 3.f, 4.f, 20.f);
	bool bHit = false;
	if (Hero->GetGatherFlash(bHit) > 0.f)
	{
		DrawCentered(bHit ? TEXT("PRECISO") : TEXT("Casi"), bHit ? FLinearColor(0.4f, 1.f, 0.5f) : FLinearColor(0.7f, 0.7f, 0.7f), Y + 22.f, bHit ? 1.5f : 1.1f);
	}
	else
	{
		DrawCentered(TEXT("Clic en la franja verde: golpe preciso   |   E o moverte: dejarlo"), FLinearColor(1.f, 1.f, 1.f, 0.6f), Y + 22.f, 0.8f);
	}
}

void AForgeHUD::DrawDungeon(const AForgeCharacter* Hero)
{
	const forge::Expedition& Outing = Hero->GetExpedition();
	if (!Outing.inDungeon())
	{
		return;
	}
	// Plano de lo recorrido con el botón de salida siempre visible al lado (2.6, 13.1).
	const float X = 20.f, Y = 20.f, Size = 150.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X, Y, Size, Size);
	const forge::DungeonRun& Run = Hero->GetDungeonRun();
	const forge::DungeonLayout& Layout = Run.dungeon().layout;
	DrawText(FString::Printf(TEXT("Anomalia nivel %d"), Run.level()), FLinearColor(0.8f, 0.8f, 0.8f), X + 8.f, Y + 6.f, GEngine->GetSmallFont());
	if (const AForgeDungeon* Place = Hero->GetDungeonActor(); Place && !Layout.rooms.empty())
	{
		// Las salas pisadas, con su color, y en gris las que se sabe que están al otro lado de un pasillo.
		TSet<int32> Known;
		for (const forge::PlacedPassage& Passage : Layout.passages)
		{
			if (Run.visited(Passage.from) || Run.visited(Passage.to))
			{
				Known.Add(Passage.from);
				Known.Add(Passage.to);
			}
		}
		FBox2D Box(ForceInit);
		for (const forge::PlacedRoom& Room : Layout.rooms)
		{
			if (Known.Contains(Room.id))
			{
				Box += FVector2D(Room.x - Room.width * 0.5, Room.y - Room.depth * 0.5);
				Box += FVector2D(Room.x + Room.width * 0.5, Room.y + Room.depth * 0.5);
			}
		}
		const FVector2D Extent = Box.GetSize();
		const float Scale = static_cast<float>(FMath::Min(0.012, (Size - 40.0) / FMath::Max3(1.0, Extent.X, Extent.Y)));
		const FVector2D Middle = Box.GetCenter();
		auto Mark = [&](double WX, double WY, double SX, double SY, const FLinearColor& Color)
		{
			const float W = static_cast<float>(SX) * Scale, H = static_cast<float>(SY) * Scale;
			DrawRect(Color, X + Size * 0.5f + static_cast<float>(WX - Middle.X) * Scale - W * 0.5f,
				Y + 10.f + Size * 0.5f + static_cast<float>(WY - Middle.Y) * Scale - H * 0.5f, W, H);
		};
		for (int32 i = 0; i < static_cast<int32>(Layout.passages.size()); ++i)
		{
			const forge::PlacedPassage& Passage = Layout.passages[i];
			if (Run.visited(Passage.from) || Run.visited(Passage.to))
			{
				const bool bAlongX = FMath::Abs(FMath::Cos(FMath::DegreesToRadians(Passage.yaw))) > 0.5;
				const FLinearColor Color = Run.passageOpen(i) ? FLinearColor(0.6f, 0.6f, 0.65f) : FLinearColor(0.55f, 0.25f, 0.9f);
				Mark(Passage.x, Passage.y, bAlongX ? Passage.length : Passage.width, bAlongX ? Passage.width : Passage.length, Color);
			}
		}
		for (const forge::PlacedRoom& Room : Layout.rooms)
		{
			if (!Known.Contains(Room.id))
			{
				continue;
			}
			FLinearColor Color(0.25f, 0.25f, 0.28f);
			if (Run.visited(Room.id))
			{
				Color = Room.type == forge::RoomType::Boss ? FLinearColor(0.8f, 0.2f, 0.25f)
					: Room.type == forge::RoomType::Treasure ? FLinearColor(0.85f, 0.7f, 0.25f)
					: Room.type == forge::RoomType::Rest     ? FLinearColor(0.3f, 0.7f, 0.5f)
															 : FLinearColor(0.6f, 0.6f, 0.65f);
				if (!Run.cleared(Room.id))
				{
					Color = FLinearColor(0.9f, 0.45f, 0.15f);
				}
			}
			Mark(Room.x, Room.y, Room.width, Room.depth, Color);
		}
		const FVector At = Hero->GetActorLocation() - Place->GetActorLocation();
		Mark(At.X, At.Y, 5.0 / Scale, 5.0 / Scale, FLinearColor::White);
	}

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

void AForgeHUD::AddDamageNumber(const FVector& WorldLocation, double Damage, bool bCritical, bool bFinisher, bool bBrokeGuard, bool bCounter, bool bWeakPoint)
{
	FDamageNumber Number;
	Number.Location = WorldLocation + FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), 0.f);
	Number.Text = FString::Printf(TEXT("%.0f%s"), Damage, bFinisher ? TEXT("  REMATE") : (bWeakPoint ? TEXT("  NUCLEO") : bCounter ? TEXT("  CONTRA") : (bCritical ? TEXT("!") : TEXT(""))));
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

void AForgeHUD::DrawBossBar(const AForgeCharacter* Hero)
{
	// Barra grande arriba (2.7, 13.2): icono propio, nombre, nivel, vida con las marcas de cambio de fase, ruptura y,
	// debajo, qué hacer ante el ataque que prepara.
	bBossBar = false;
	const AForgeBoss* Boss = nullptr;
	for (TActorIterator<AForgeBoss> It(GetWorld()); It; ++It)
	{
		if (It->IsFighting())
		{
			Boss = *It;
			break;
		}
	}
	if (!Boss)
	{
		return;
	}
	bBossBar = true;
	const forge::BossBrain& Brain = Boss->GetBrain();
	const float W = FMath::Clamp(Canvas->ClipX * 0.4f, 320.f, 720.f);
	const float X = (Canvas->ClipX - W) * 0.5f + 24.f;
	const float Y = 46.f;

	// Icono: tres zarpazos de anomalía.
	const float IX = X - 52.f, IY = Y - 20.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), IX, IY, 44.f, 44.f);
	for (int32 i = 0; i < 3; ++i)
	{
		DrawLine(IX + 16.f + i * 10.f, IY + 7.f, IX + 7.f + i * 10.f, IY + 37.f, FLinearColor(0.72f, 0.3f, 1.f), 4.f);
	}

	const TCHAR* Names[] = {TEXT("I. Acecho"), TEXT("II. Grieta"), TEXT("III. Desgarro")};
	DrawText(FString::Printf(TEXT("%s   Nv %d"), *Boss->GetCombatantName(), Boss->GetLevel()), DifficultyColor(Hero, Boss->GetLevel()), X, Y - 20.f, GEngine->GetSmallFont(), 1.2f);
	const FString Phase = Names[FMath::Clamp(Brain.phase(), 1, 3) - 1];
	float TW = 0.f, TH = 0.f;
	GetTextSize(Phase, TW, TH, GEngine->GetSmallFont(), 1.2f);
	DrawText(Phase, FLinearColor(0.8f, 0.6f, 1.f), X + W - TW, Y - 20.f, GEngine->GetSmallFont(), 1.2f);

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), X - 2.f, Y - 2.f, W + 4.f, 28.f);
	DrawRect(Boss->CanBeHurt() ? FLinearColor(0.75f, 0.08f, 0.12f) : FLinearColor(0.45f, 0.42f, 0.5f), X, Y, W * static_cast<float>(Brain.health() / FMath::Max(1.0, Brain.maxHealth())), 14.f);
	for (std::size_t i = 1; i < Brain.config().phases.size(); ++i)
	{
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.85f), X + W * static_cast<float>(Brain.config().phases[i].from) - 1.f, Y - 2.f, 2.f, 18.f);
	}
	const forge::BreakMeter& Break = Brain.breakMeter();
	const FLinearColor BreakColor = Break.vulnerable() ? FLinearColor(0.4f, 0.8f, 1.f) : (Brain.breakBoosted() ? FLinearColor(1.f, 0.8f, 0.25f) : FLinearColor(0.9f, 0.9f, 0.9f));
	DrawRect(BreakColor, X, Y + 17.f, W * static_cast<float>(Break.vulnerable() ? 1.0 : Break.fraction()), 7.f);
	if (Brain.breakBoosted() && !Break.vulnerable())
	{
		DrawText(TEXT("Ruptura x2"), FLinearColor(1.f, 0.8f, 0.25f), X + W + 10.f, Y + 12.f, GEngine->GetSmallFont());
	}

	const FString Advice = Boss->GetAdvice();
	if (Advice.IsEmpty())
	{
		return;
	}
	const bool bWarning = Boss->IsTelegraphing();
	const FLinearColor Color = !bWarning ? ForgeSignal::Broken
		: Boss->IsCurrentUnblockable()   ? ForgeSignal::Unblock
		: Boss->IsCurrentFast()          ? ForgeSignal::Fast
										 : ForgeSignal::Warn;
	DrawCentered(Advice, Color, Y + 34.f, bWarning ? 1.4f + 0.4f * Boss->GetTelegraphFraction() : 1.4f);
	if (bWarning)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), Canvas->ClipX * 0.5f - 82.f, Y + 68.f, 164.f, 8.f);
		DrawRect(Color, Canvas->ClipX * 0.5f - 80.f, Y + 70.f, 160.f * Boss->GetTelegraphFraction(), 4.f);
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
	if (!Target || !Target->IsAlive() || Actor->IsHidden() || Target->IsBoss())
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
	DrawText(FString::Printf(TEXT("%s  Nv %d"), *Target->GetCombatantName(), Target->GetLevel()), DifficultyColor(Hero, Target->GetLevel()),
		Screen.X - W * 0.5f, Screen.Y - 16.f, GEngine->GetSmallFont());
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
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), X - 10.f, Y - 10.f, 420.f, 1106.f);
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
	Line(FString::Printf(TEXT("Recoleccion: %d operaciones, %.0f unidades   |   %s"), M.count("recoleccion"), M.sum("recoleccion", "unidades"), *Hero->GetToolSummary()));
	Line(FString::Printf(TEXT("Fabricacion: %d unidades   |   defensa %.0f, critico %.0f %%"), M.count("fabricacion"), Hero->GetTotalDefence(),
		(Hero->StatCritChance + Hero->GetEquipStats()[forge::PropertyType::CritChance]) * 100.0));
	Line(FString::Printf(TEXT("Comercio: %d monedas, cobrado %.0f, gastado %.0f   |   equipo encontrado %d, pociones %d"), Hero->GetTrade().coins, M.sum("venta", "monedas"),
		M.sum("compra", "monedas"), M.count("equipo_encontrado"), M.count("pocion")));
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
	// Zonas de enemigos (hito 8): cuántos quedan y cuándo vuelven.
	for (TActorIterator<AForgeEnemyCamp> It(GetWorld()); It; ++It)
	{
		Line(It->DescribeState(), FLinearColor(1.f, 0.8f, 0.6f));
	}
	Y += 6.f;
	Line(TEXT("Consola (tecla º): ForgeNivel Ataque 30 | ForgePerfil x5"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgePeso 12 (clase media) | ForgeExportar"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeMunecos 0/1 (atacan o no) | ForgePatron NNRI"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("Patron: N normal, R rapido, I imparable"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeFichas 3 | ForgeEnemigos 0/1 | ForgeReaparecer (todas las zonas)"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeIrA rompemuros | lanzadores | campamento | duelistas | jabalies | lobos | ciervos | larvas | fuera"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeRecolectar cobre | pino... | ForgeHerramienta acero | ForgeDesgaste 40 | ForgeRecursos"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeMorir | ForgeMateriales 5 | ForgeBolsaTiempo 30"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeMazmorra 1/0 | ForgeJefe | ForgeLimpiar | ForgeSemilla 7 | ForgeGrieta"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeFase 2 | ForgeAtaqueJefe S (Z zarpazos, E embestida, I invocar, S suelo, M mixto, D salto)"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeArma espada | ForgeAfinidad 30 | ForgeImpetu 100"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeEspada acero dosmanos (hoja + empunadura)"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeDar cobre 10 | ForgeDar hoja_acero 1 | ForgeEquipar hoja_acero | ForgePlano hoja_anomalia"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeFabricar lingote_bronce 3 (va a su estacion) | ForgeHerrero | ForgePrimerArma guanteletes"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeVecino vigia | ForgeComerciante | ForgeAlmacen | ForgeMonedas 200 | ForgeReponer | ForgePocion"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeComprar pocion 2 | ForgeVender hueso 1 | ForgeBotin espada 1 | ForgeConjunto 1 guardar"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeAcceso 5 pan | ForgeUsar 5 | ForgeQuitar cabeza | ForgeTirar hueso 3"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeHabilidad 3 remolino | ForgeEnfriamientos 0/1"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeVerHitboxes 1/0 (dibuja el arma al golpear)"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgePartida | ForgeRanura Personaje1 | ForgeBuild tanque 10"), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("ForgeNivel, ForgeAfinidad, ForgePerfil y ForgeBuild pasan a la ranura Pruebas."), FLinearColor(0.7f, 0.9f, 1.f));
	Line(TEXT("Las metricas se guardan solas en Saved/Metricas al salir."), FLinearColor(0.7f, 0.9f, 1.f));
}

void AForgeHUD::DrawAbilityBar(const AForgeCharacter* Hero)
{
	// La barra 1–8 y R es de Slate (ForgeMenu.cpp, se arrastran habilidades y objetos); aquí quedan los avisos grandes.
	if (Hero->GetStanceLeft() > 0.f)
	{
		DrawCentered(FString::Printf(TEXT("POSTURA (%.1f s)"), Hero->GetStanceLeft()), FLinearColor(0.3f, 1.f, 1.f), Canvas->ClipY * 0.78f, 1.2f);
	}
	if (Hero->IsUltimateActive())
	{
		DrawCentered(TEXT("DEFINITIVA"), FLinearColor(1.f, 0.6f, 0.1f), Canvas->ClipY * 0.2f, 2.f);
	}
}


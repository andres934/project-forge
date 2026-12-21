// Muerte del personaje (hito 5, GDD 2.6): bolsa recuperable con lo recogido en la salida durante 24 h de juego
// jugado, reaparición en el último punto seguro sin perder equipo ni XP, y mazmorra de prueba con 3 intentos y
// botón de salida. Las reglas viven en forge::Expedition (núcleo); aquí solo entrada, efectos, HUD y métricas.
#include "ForgeCharacter.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ForgeCombatant.h"
#include "ForgeEnemy.h"
#include "ForgeEnemyCamp.h"
#include "ForgeGameMode.h"
#include "ForgeInteractable.h"
#include "ForgeLootBag.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
const FLinearColor LootColor(1.f, 0.8f, 0.3f);
const FLinearColor SafeColor(0.4f, 1.f, 0.5f);
const FLinearColor LossColor(1.f, 0.35f, 0.25f);

forge::WorldPoint ToPoint(const FVector& V)
{
	return {V.X, V.Y, V.Z};
}
} // namespace

bool AForgeCharacter::IsValidTarget(const AActor* Actor) const
{
	if (!Actor || Actor->IsHidden())
	{
		return false;
	}
	const IForgeCombatant* Combatant = Cast<IForgeCombatant>(Actor);
	return !Combatant || Combatant->IsAlive();
}

bool AForgeCharacter::IsInSafeZone() const
{
	return !Expedition.inDungeon() && FVector::Dist2D(GetActorLocation(), SafePoint) <= SafeZoneRadius;
}

bool AForgeCharacter::IsNearBag() const
{
	return BagActor.IsValid() && FVector::Dist2D(BagActor->GetActorLocation(), GetActorLocation()) <= BagPickupRadius &&
		FMath::Abs(BagActor->GetActorLocation().Z - GetActorLocation().Z) < 200.f;
}

float AForgeCharacter::GetExitHoldFraction() const
{
	return bExitHeld && Expedition.inDungeon() ? FMath::Clamp(ExitHeldTime / FMath::Max(0.05f, DungeonExitHoldSeconds), 0.f, 1.f) : 0.f;
}

// ---------------------------------------------------------------- Salida y bolsa

void AForgeCharacter::OnEnemyKilled(AActor* Enemy, const TArray<TPair<FString, int32>>& Loot)
{
	const IForgeCombatant* Combatant = Cast<IForgeCombatant>(Enemy);
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "enemigo_derrotado");
	const std::string EnemyName = Combatant ? std::string(TCHAR_TO_UTF8(*Combatant->GetCombatantName())) : std::string("?");
	Event.tags.push_back({"enemigo", EnemyName});
	int32 Total = 0;
	float Rise = 0.f;
	for (const TPair<FString, int32>& Item : Loot)
	{
		if (Item.Value <= 0 || Item.Key.IsEmpty())
		{
			continue;
		}
		Expedition.collect(TCHAR_TO_UTF8(*Item.Key), Item.Value);
		Total += Item.Value;
		if (Enemy)
		{
			// Una línea por objeto, apiladas hacia arriba.
			ShowFloatingText(Enemy->GetActorLocation() + FVector(0.f, 0.f, 60.f + Rise), FString::Printf(TEXT("+%d %s"), Item.Value, *Item.Key), LootColor, 1.4f);
			Rise += 35.f;
		}
	}
	if (Total > 0)
	{
		Event.values.push_back({"botin", static_cast<double>(Total)});
	}
}

void AForgeCharacter::UpdateDeathAndOuting(float DeltaSeconds)
{
	// La bolsa caduca solo mientras se juega (el tiempo de juego de Unreal se detiene en pausa).
	if (Expedition.tick(DeltaSeconds))
	{
		DestroyBag();
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Tu bolsa ha caducado"), LossColor, 1.6f);
		Metrics.add(SessionTime(), "bolsa_caducada");
	}
	if (AForgeLootBag* Bag = BagActor.Get())
	{
		if (Expedition.bag())
		{
			Bag->SetInfo(Expedition.bag()->total(), Expedition.bag()->timeLeft);
		}
	}

	if (IsDead())
	{
		DeathTimeLeft -= DeltaSeconds;
		if (DeathTimeLeft <= 0.f)
		{
			Respawn();
		}
		return;
	}

	if (IsInSafeZone())
	{
		RefillBasicTools();
	}
	// Llegar al pueblo pone a salvo lo recogido.
	if (IsInSafeZone() && forge::totalCount(Expedition.carried()) > 0)
	{
		const int Secured = Expedition.secure();
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), FString::Printf(TEXT("A salvo en el pueblo: %d materiales"), Secured), SafeColor, 1.6f);
		forge::MetricEvent& Event = Metrics.add(SessionTime(), "asegurado");
		Event.values.push_back({"materiales", static_cast<double>(Secured)});
		RequestSave(forge::SaveTrigger::Secured);
	}

	// Botón de salida de la mazmorra: mantener G para no salir por accidente.
	if (bExitHeld && Expedition.inDungeon())
	{
		ExitHeldTime += DeltaSeconds;
		if (ExitHeldTime >= DungeonExitHoldSeconds)
		{
			bExitHeld = false;
			ExitHeldTime = 0.f;
			ExitDungeon();
		}
	}
}

AForgeInteractable* AForgeCharacter::FindInteractable() const
{
	AForgeInteractable* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<AForgeInteractable> It(GetWorld()); It; ++It)
	{
		if (It->IsInReach(this))
		{
			const float Distance = FVector::Dist2D(It->GetInteractPointFor(this), GetActorLocation());
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				Best = *It;
			}
		}
	}
	return Best;
}

void AForgeCharacter::InteractPressed()
{
	if (IsDead())
	{
		return;
	}
	if (IsGathering())
	{
		InterruptGather();  // E otra vez la deja a medias
		return;
	}
	// La bolsa tiene prioridad: si no hay bolsa cerca, E usa lo más cercano (puertas y demás).
	if (!IsNearBag())
	{
		if (AForgeInteractable* Target = FindInteractable())
		{
			Target->Interact(this);
			Metrics.add(SessionTime(), "interaccion");
		}
		return;
	}
	const int Recovered = Expedition.recoverBag();
	DestroyBag();
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), FString::Printf(TEXT("Bolsa recuperada: %d materiales"), Recovered), LootColor, 1.8f);
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "bolsa_recuperada");
	Event.values.push_back({"materiales", static_cast<double>(Recovered)});
	RequestSave(forge::SaveTrigger::BagRecovered);
}

void AForgeCharacter::SpawnBag(const FVector& Location)
{
	DestroyBag();
	// Al suelo bajo el punto de muerte.
	FVector Ground = Location - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 25.f);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeBagGround), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Location, Location - FVector(0.f, 0.f, 2000.f), ECC_Visibility, Params))
	{
		Ground = Hit.ImpactPoint + FVector(0.f, 0.f, 25.f);
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	BagActor = GetWorld()->SpawnActor<AForgeLootBag>(AForgeLootBag::StaticClass(), Ground, FRotator::ZeroRotator, Spawn);
}

void AForgeCharacter::DestroyBag()
{
	if (AForgeLootBag* Bag = BagActor.Get())
	{
		Bag->Destroy();
	}
	BagActor.Reset();
}

// ---------------------------------------------------------------- Muerte

void AForgeCharacter::Die()
{
	if (IsDead())
	{
		return;
	}
	if (MoveState == EForgeMoveState::Attacking)
	{
		CancelAttack();
	}
	InterruptGather();
	Health = 0.0;
	MoveState = EForgeMoveState::Dead;
	bSprinting = false;
	bQueuedLight = false;
	bDashStrikePending = false;
	StanceLeft = 0.f;
	Defense.endParryStance();
	UltimateLeft = 0.f;
	SwapLeft = 0.f;
	bBlockHeld = false;
	bExitHeld = false;
	Defense.releaseBlock();
	SetDashBraking(false);
	LockedTarget.Reset();
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	DeathPose = 0.f;

	const bool bWasInDungeon = Expedition.inDungeon();
	const forge::DeathReport Report = Expedition.die(ToPoint(GetActorLocation()));
	PendingRespawn = Report.respawn;
	DeathTimeLeft = DeathScreenSeconds;

	DeathSummary.Reset();
	if (Report.bagCreated)
	{
		SpawnBag(GetActorLocation());
		DeathSummary.Add(FString::Printf(TEXT("Tu bolsa con %d materiales queda donde caiste (%d h de juego para recuperarla)."),
			Report.bagMaterials, FMath::RoundToInt(BagLifetimeHours)));
	}
	else
	{
		DestroyBag();
		DeathSummary.Add(TEXT("No llevabas materiales sin asegurar."));
	}
	if (Report.previousBagLost)
	{
		DeathSummary.Add(FString::Printf(TEXT("Tu bolsa anterior (%d materiales) se ha perdido."), Report.previousBagMaterials));
	}
	if (bWasInDungeon)
	{
		if (Report.expelled)
		{
			DeathSummary.Add(FString::Printf(TEXT("Tercera muerte: sales de la mazmorra y desaparece. Pierdes %d materiales de dentro."), Report.dungeonLootLost));
		}
		else
		{
			DeathSummary.Add(FString::Printf(TEXT("Intentos que quedan: %d de %d."), Report.attemptsLeft, Expedition.attemptsMax()));
		}
	}
	switch (Report.respawn)
	{
	case forge::RespawnPlace::SafePoint: DeathSummary.Add(TEXT("Reapareces en el pueblo sin perder equipo, XP ni niveles.")); break;
	case forge::RespawnPlace::DungeonEntry: DeathSummary.Add(TEXT("Reapareces en la entrada de la mazmorra.")); break;
	case forge::RespawnPlace::BossDoor: DeathSummary.Add(TEXT("Reapareces en la puerta del jefe; el jefe recupera toda su vida.")); break;
	}

	forge::MetricEvent& Event = Metrics.add(SessionTime(), "muerte");
	Event.tags.push_back({"lugar", bWasInDungeon ? "mazmorra" : "mundo"});
	Event.values.push_back({"bolsa", static_cast<double>(Report.bagMaterials)});
	Event.values.push_back({"bolsa_perdida", static_cast<double>(Report.previousBagMaterials)});
	Event.values.push_back({"expulsado", Report.expelled ? 1.0 : 0.0});
	Event.values.push_back({"intentos", static_cast<double>(Report.attemptsLeft)});
	if (Report.expelled)
	{
		Metrics.add(SessionTime(), "mazmorra_expulsado");
	}
	RequestSave(forge::SaveTrigger::Death);
}

void AForgeCharacter::UpdateDeathPose(float DeltaSeconds)
{
	// Sin animación de muerte hasta el hito 15: el cuerpo cae de espaldas.
	DeathPose = FMath::FInterpTo(DeathPose, 1.f, DeltaSeconds, 4.f);
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, -80.f * DeathPose));
	PlaceholderBody->SetRelativeRotation(FRotator(0.f, 0.f, -80.f * DeathPose));
}

void AForgeCharacter::Respawn()
{
	FVector Where = SafePoint;
	FRotator Facing = SafeRotation;
	if (PendingRespawn == forge::RespawnPlace::DungeonEntry)
	{
		Where = DungeonEntry;
	}
	else if (PendingRespawn == forge::RespawnPlace::BossDoor)
	{
		Where = BossDoor;
	}
	SetActorLocationAndRotation(Where, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	if (Controller)
	{
		Controller->SetControlRotation(Facing);
	}

	Health = GetMaxHealth();
	StaminaModel = forge::Stamina(forge::maxStamina(ProgressionModel, AttributeSettings).value(),
		forge::staminaRegen(ProgressionModel, AttributeSettings).value());
	Defense = forge::DefenseState(Defense.config());
	StaggerTimeLeft = 0.f;
	ParryPoseLeft = 0.f;
	SinceCombat = 1e6f;
	InvulnerableTime = 0.f;
	DeathPose = 0.f;
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	PlaceholderBody->SetRelativeRotation(FRotator::ZeroRotator);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	MoveState = EForgeMoveState::Walking;
	UpdateSpeed();
	DeathSummary.Reset();
	Metrics.add(SessionTime(), "reaparicion");
}

// ---------------------------------------------------------------- Mazmorra de prueba

void AForgeCharacter::ExitPressed()
{
	bExitHeld = Expedition.inDungeon() && !IsDead();
	ExitHeldTime = 0.f;
}

void AForgeCharacter::ExitReleased()
{
	bExitHeld = false;
	ExitHeldTime = 0.f;
}

void AForgeCharacter::ExitDungeon()
{
	const forge::DungeonExitReport Report = Expedition.exitDungeon();
	if (Report.bagLostWithDungeon > 0)
	{
		DestroyBag();
	}
	FString Text = FString::Printf(TEXT("Sales de la mazmorra: %d materiales asegurados"), Report.securedLoot);
	if (Report.bagLostWithDungeon > 0)
	{
		Text += FString::Printf(TEXT(" (tu bolsa de dentro, %d, desaparece con ella)"), Report.bagLostWithDungeon);
	}
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), Text, SafeColor, 1.5f);
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "mazmorra_salida");
	Event.values.push_back({"asegurado", static_cast<double>(Report.securedLoot)});
	Event.values.push_back({"bolsa_perdida", static_cast<double>(Report.bagLostWithDungeon)});
	RequestSave(forge::SaveTrigger::DungeonExit);
}

// ---------------------------------------------------------------- Panel de pruebas

void AForgeCharacter::ForgeMorir()
{
	if (!IsDead())
	{
		Health = 0.0;
		Die();
	}
}

void AForgeCharacter::ForgeMateriales(int32 Cantidad)
{
	Expedition.collect("Mineral de cobre", FMath::Max(0, Cantidad));
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), FString::Printf(TEXT("+%d Mineral de cobre"), Cantidad), LootColor, 1.4f);
}

void AForgeCharacter::ForgeBolsaTiempo(float Segundos)
{
	Expedition.setBagTimeLeft(FMath::Max(0.f, Segundos));
}

void AForgeCharacter::ForgeMazmorra(int32 Dentro)
{
	if (Dentro != 0 && !Expedition.inDungeon())
	{
		// Mazmorra de prueba: la entrada es donde estás al escribir la orden (la mazmorra real llega en el hito 13).
		Expedition.enterDungeon();
		DungeonEntry = GetActorLocation();
		BossDoor = DungeonEntry;
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Mazmorra de prueba: entrada fijada aqui"), SafeColor, 1.5f);
		Metrics.add(SessionTime(), "mazmorra_entrada");
		RequestSave(forge::SaveTrigger::DungeonEnter);
	}
	else if (Dentro == 0 && Expedition.inDungeon())
	{
		ExitDungeon();
	}
}

void AForgeCharacter::ForgeJefe()
{
	if (Expedition.inDungeon())
	{
		Expedition.reachBossDoor();
		BossDoor = GetActorLocation();
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Puerta del jefe fijada aqui"), SafeColor, 1.5f);
	}
}

void AForgeCharacter::ForgeReaparecer()
{
	// Las zonas reponen a los suyos (las de oleadas vuelven a dormir); los enemigos sueltos, cada uno.
	for (TActorIterator<AForgeEnemyCamp> It(GetWorld()); It; ++It)
	{
		It->ResetCamp();
	}
	for (TActorIterator<AForgeEnemy> It(GetWorld()); It; ++It)
	{
		if (!It->GetOwner() || !Cast<AForgeEnemyCamp>(It->GetOwner()))
		{
			It->Respawn();
		}
	}
}

void AForgeCharacter::ForgeIrA(const FString& Zona)
{
	// Te deja a 25 m de la zona, del lado del pueblo, mirando hacia ella. Sin argumento, lista las zonas.
	const FString Want = Zona.TrimStartAndEnd().ToLower();
	FString Names;
	for (TActorIterator<AForgeEnemyCamp> It(GetWorld()); It; ++It)
	{
		const FString Name = It->ZoneName.ToLower();
		Names += (Names.IsEmpty() ? TEXT("") : TEXT(", ")) + It->ZoneName;
		if (Want.IsEmpty() || !Name.Contains(Want))
		{
			continue;
		}
		const FVector Center = It->GetActorLocation();
		const FVector Back = (-Center).GetSafeNormal2D();
		const FVector Where = Center + Back * 2500.f + FVector(0.f, 0.f, 200.f);
		SetActorLocation(Where, false, nullptr, ETeleportType::TeleportPhysics);
		if (Controller)
		{
			Controller->SetControlRotation((Center - Where).GetSafeNormal2D().Rotation());
		}
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), It->ZoneName, SafeColor, 1.5f);
		return;
	}
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Zonas: ") + Names, LossColor, 1.2f);
}

void AForgeCharacter::ForgeFichas(int32 Fichas)
{
	if (AForgeGameMode* Mode = Cast<AForgeGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		Mode->GetDirector().setCapacity(FMath::Max(0, Fichas));
		Mode->GetDirector().update();
	}
}

void AForgeCharacter::ForgeEnemigos(int32 Activos)
{
	for (TActorIterator<AForgeEnemy> It(GetWorld()); It; ++It)
	{
		It->SetAIEnabled(Activos != 0);
	}
}

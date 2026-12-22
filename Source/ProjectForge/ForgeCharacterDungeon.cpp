// Mazmorra de anomalía (hito 13, GDD 2.6, 2.8 y bloque 7): entrar y salir por la grieta, cofres, recompensas y órdenes
// de prueba, y el combate con el jefe (hito 14). Qué salas hay y qué está abierto lo decide forge::DungeonRun; lo construye AForgeDungeon.
#include "ForgeCharacter.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ForgeBoss.h"
#include "ForgeDungeon.h"
#include "ForgeRift.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"

namespace
{
const FLinearColor GoodColor(0.4f, 1.f, 0.5f);
const FLinearColor RiftColor(0.75f, 0.5f, 1.f);
const FLinearColor BadColor(1.f, 0.35f, 0.25f);
} // namespace

// ---------------------------------------------------------------- Preparación

void AForgeCharacter::SetupDungeon()
{
	forge::DungeonRunConfig Config;
	Config.level = FMath::Max(1, DungeonLevel);
	Config.reopenSeconds = DungeonReopenSeconds;
	Config.abandonedSeconds = DungeonAbandonedSeconds;
	Config.plan.minRooms = FMath::Clamp(DungeonMinRooms, 6, 20);  // Con menos no cabe un jefe a cuatro salas de la entrada
	Config.plan.maxRooms = FMath::Clamp(DungeonMaxRooms, Config.plan.minRooms, 24);
	Config.layout.trapChance = DungeonTrapChance;
	DungeonState = forge::DungeonRun(Config);
	DungeonRewards.gearChance = RewardGearChance;
	DungeonRewards.weaponChance = RewardWeaponChance;
	DungeonRewards.planChance = RewardPlanChance;
}

void AForgeCharacter::EnsureDungeonSeed()
{
	if (DungeonState.state().seed == 0)
	{
		DungeonState.seedNext(forge::Random(FPlatformTime::Cycles64()).next() | 1ull);
	}
}

void AForgeCharacter::MoveHeroTo(const FVector& Where, float Yaw, bool bFade)
{
	if (MoveState == EForgeMoveState::Attacking)
	{
		CancelAttack();
	}
	if (MoveState == EForgeMoveState::Climbing)
	{
		StopClimb(false);
	}
	InterruptGather();
	LockedTarget.Reset();
	SetMenuTab(EForgeMenuTab::None);
	GetCharacterMovement()->StopMovementImmediately();
	const FRotator Facing(0.f, Yaw, 0.f);
	SetActorLocationAndRotation(Where, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		PC->SetControlRotation(Facing);
		if (bFade && PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.7f, FLinearColor(0.05f, 0.f, 0.1f));
		}
	}
}

void AForgeCharacter::RaiseDungeon()
{
	RemoveDungeon();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AForgeDungeon* Place = GetWorld()->SpawnActor<AForgeDungeon>(AForgeDungeon::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!Place)
	{
		return;
	}
	DungeonActor = Place;
	Place->Build(this);
	const forge::DungeonLayout& Layout = DungeonState.dungeon().layout;
	const double Up = GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0;
	DungeonEntry = Place->ToWorld(Layout.entry.x, Layout.entry.y, Up);
	DungeonEntryYaw = static_cast<float>(Layout.entry.yaw);
	BossDoor = Place->ToWorld(Layout.bossDoor.x, Layout.bossDoor.y, Up);
	BossDoorYaw = static_cast<float>(Layout.bossDoor.yaw);
}

void AForgeCharacter::RemoveDungeon()
{
	if (AForgeDungeon* Place = DungeonActor.Get())
	{
		Place->Destroy();
	}
	DungeonActor.Reset();
}

// ---------------------------------------------------------------- Entrar y salir

void AForgeCharacter::UseRift(const AForgeRift* Rift)
{
	if (IsDead() || !Rift)
	{
		return;
	}
	if (Rift->bExit)
	{
		if (Expedition.inDungeon())
		{
			ExitDungeon();
		}
		return;
	}
	EnterDungeon();
}

bool AForgeCharacter::EnterDungeon()
{
	EnsureDungeonSeed();
	if (IsDead() || Expedition.inDungeon() || !DungeonState.enter())
	{
		return false;
	}
	Expedition.enterDungeon();
	RaiseDungeon();
	if (!DungeonActor.IsValid())
	{
		Expedition.exitDungeon();
		DungeonState.leave();
		return false;
	}
	MoveHeroTo(DungeonEntry, DungeonEntryYaw, true);
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), FString::Printf(TEXT("Anomalia de nivel %d: %d intentos"),
		DungeonState.level(), Expedition.attemptsLeft()), RiftColor, 1.8f);
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "mazmorra_entrada");
	Event.values.push_back({"salas", static_cast<double>(DungeonState.dungeon().plan.rooms.size())});
	Event.values.push_back({"nivel", static_cast<double>(DungeonState.level())});
	RequestSave(forge::SaveTrigger::DungeonEnter);
	return true;
}

void AForgeCharacter::ExitDungeon()
{
	const bool bCompleted = DungeonState.completed();
	const double Elapsed = DungeonState.state().elapsed;
	const forge::DungeonExitReport Report = Expedition.exitDungeon();
	if (Report.bagLostWithDungeon > 0)
	{
		DestroyBag();
	}
	DungeonState.leave();
	RemoveDungeon();

	// Junto a la grieta del mundo, del lado del pueblo; sin grieta en el mapa, al punto seguro.
	FVector Where = SafePoint;
	float Yaw = SafeRotation.Yaw;
	for (TActorIterator<AForgeRift> It(GetWorld()); It; ++It)
	{
		if (!It->bExit)
		{
			const FVector ToTown = (SafePoint - It->GetActorLocation()).GetSafeNormal2D();
			Where = It->GetActorLocation() + ToTown * 400.f + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 10.f);
			Yaw = static_cast<float>(ToTown.Rotation().Yaw);
			break;
		}
	}
	MoveHeroTo(Where, Yaw, true);

	FString Text = FString::Printf(TEXT("Sales de la mazmorra: %d materiales asegurados"), Report.securedLoot);
	if (Report.bagLostWithDungeon > 0)
	{
		Text += FString::Printf(TEXT(" (tu bolsa de dentro, %d, desaparece con ella)"), Report.bagLostWithDungeon);
	}
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), Text, GoodColor, 1.5f);
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "mazmorra_salida");
	Event.values.push_back({"asegurado", static_cast<double>(Report.securedLoot)});
	Event.values.push_back({"bolsa_perdida", static_cast<double>(Report.bagLostWithDungeon)});
	Event.values.push_back({"completada", bCompleted ? 1.0 : 0.0});
	Event.values.push_back({"segundos", Elapsed});
	RequestSave(forge::SaveTrigger::DungeonExit);
}

bool AForgeCharacter::RestoreDungeonPose(const forge::SaveData& Data)
{
	// Donde estaba, si ese punto sigue dentro; en la arena sin terminar, a la puerta del jefe.
	const AForgeDungeon* Place = DungeonActor.Get();
	if (!Place)
	{
		return false;
	}
	const forge::DungeonLayout& Layout = DungeonState.dungeon().layout;
	FVector Where = Expedition.reachedBossDoor() ? BossDoor : DungeonEntry;
	float Yaw = Expedition.reachedBossDoor() ? BossDoorYaw : DungeonEntryYaw;
	if (Data.pose.valid && bRestoreSavedPosition)
	{
		const FVector Local = FVector(Data.pose.location.x, Data.pose.location.y, Data.pose.location.z) - Place->GetActorLocation();
		const int32 Room = Layout.roomAt(Local.X, Local.Y);
		const int32 Corridor = Layout.passageAt(Local.X, Local.Y);
		const bool bBossSide = Room == DungeonState.bossRoom() || (Corridor >= 0 && Layout.passages[Corridor].boss);
		if ((Room >= 0 || Corridor >= 0) && FMath::Abs(Local.Z) < 1000.0 && (!bBossSide || DungeonState.completed()))
		{
			Where = Place->ToWorld(Local.X, Local.Y, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0);
			Yaw = static_cast<float>(Data.pose.yaw);
		}
	}
	MoveHeroTo(Where, Yaw, false);
	return true;
}

void AForgeCharacter::ReturnToDungeonEntry()
{
	UE_LOG(LogTemp, Warning, TEXT("[Mazmorra] El personaje se salio del suelo en %s; vuelve a la entrada"), *GetActorLocation().ToString());
	MoveHeroTo(DungeonEntry, DungeonEntryYaw, true);
}

// ---------------------------------------------------------------- Dentro

void AForgeCharacter::OnDungeonRoomEntered(int32 Room)
{
	const forge::PlacedRoom& Place = DungeonState.dungeon().layout.rooms[Room];
	FString Text;
	switch (Place.type)
	{
	case forge::RoomType::Treasure: Text = TEXT("Sala del tesoro"); break;
	case forge::RoomType::Rest: Text = TEXT("Un respiro: delante espera el jefe"); break;
	default: Text = UTF8_TO_TCHAR(Place.encounter.c_str()); break;
	}
	if (!Text.IsEmpty())
	{
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 130.f), Text, RiftColor, 1.6f);
	}
}

void AForgeCharacter::OnDungeonRoomCleared(int32 Room, bool bCompleted)
{
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 150.f),
		bCompleted ? TEXT("Anomalia vencida: abre el cofre y sal por la grieta") : TEXT("Sala limpia: los sellos se abren"), GoodColor, bCompleted ? 2.2f : 1.6f);
	forge::MetricEvent& Event = Metrics.add(SessionTime(), bCompleted ? "mazmorra_completada" : "mazmorra_sala");
	Event.tags.push_back({"encuentro", DungeonState.dungeon().layout.rooms[Room].encounter});
	Event.values.push_back({"segundos", DungeonState.state().elapsed});
	Event.values.push_back({"intentos", static_cast<double>(Expedition.attemptsLeft())});
	RequestSave(forge::SaveTrigger::ZoneChange);
}

void AForgeCharacter::ReachBossDoor()
{
	if (!Expedition.reachedBossDoor())
	{
		Expedition.reachBossDoor();
		RequestSave(forge::SaveTrigger::ZoneChange);
	}
}

void AForgeCharacter::OpenDungeonChest(int32 Room, const FVector& Where)
{
	const bool bFinal = Room == DungeonState.bossRoom();
	if (!DungeonState.openChest(Room))
	{
		return;
	}
	const std::vector<forge::LootItem> Loot = bFinal ? forge::rollDungeonReward(Rng, CraftTotals, DungeonRewards) : forge::rollTreasureChest(Rng, DungeonRewards);
	CollectLoot(Loot, bFinal, Where);  // El de la arena usa las rarezas de élite
	forge::MetricEvent& Event = Metrics.add(SessionTime(), bFinal ? "mazmorra_recompensa" : "mazmorra_cofre");
	for (const forge::LootItem& Item : Loot)
	{
		Event.values.push_back({Item.item, static_cast<double>(Item.count)});
	}
	RequestSave(forge::SaveTrigger::ZoneChange);
}

void AForgeCharacter::ReceiveTrapHit(double HealthShare, const FVector& From, const TCHAR* Label, bool bStagger)
{
	if (IsDead() || UltimateLeft > 0.f)
	{
		return;
	}
	const double Taken = GetMaxHealth() * FMath::Max(0.0, HealthShare);
	Health = FMath::Max(0.0, Health - Taken);
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 110.f), FString::Printf(TEXT("-%.0f %s"), Taken, Label), BadColor, 1.8f);
	InterruptHands();
	FeelHurt(HealthShare, (GetActorLocation() - From).GetSafeNormal2D());
	ShakeStrength = FMath::Max(ShakeStrength, 0.35f * CameraShakeScale);
	SinceCombat = 0.f;
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "trampa");
	Event.tags.push_back({"tipo", TCHAR_TO_UTF8(Label)});
	Event.values.push_back({"recibido", Taken});
	if (Health <= 0.0)
	{
		Die();
		return;
	}
	if (bStagger)
	{
		StartStagger(StaggerSeconds, (GetActorLocation() - From).GetSafeNormal2D());
	}
}

// ---------------------------------------------------------------- Jefe (hito 14)

void AForgeCharacter::OnBossPhase(const AForgeBoss* Boss, int32 Phase)
{
	if (Phase <= 1)
	{
		BossStartTime = SessionTime();
	}
	const TCHAR* Texts[] = {TEXT("La bestia despierta"), TEXT("Se abre la grieta"), TEXT("Desgarro")};
	ShowFloatingText(Boss->GetActorLocation() + FVector(0.f, 0.f, 170.f), Texts[FMath::Clamp(Phase, 1, 3) - 1], RiftColor, 2.4f);
	AddCameraShake(0.8f);
	forge::MetricEvent& Event = Metrics.add(SessionTime(), Phase <= 1 ? "jefe_inicio" : "jefe_fase");
	Event.values.push_back({"fase", static_cast<double>(Phase)});
	Event.values.push_back({"segundos", SessionTime() - BossStartTime});
	Event.values.push_back({"vida", Health});
	Event.values.push_back({"intentos", static_cast<double>(Expedition.attemptsLeft())});
}

void AForgeCharacter::OnBossDefeated(const AForgeBoss* Boss)
{
	AddCameraShake(1.f);
	ShowFloatingText(Boss->GetActorLocation() + FVector(0.f, 0.f, 300.f), TEXT("BESTIA VENCIDA"), FLinearColor(1.f, 0.8f, 0.25f), 2.8f);
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "jefe_derrotado");
	Event.values.push_back({"segundos", SessionTime() - BossStartTime});
	Event.values.push_back({"vida", Health});
	Event.values.push_back({"intentos", static_cast<double>(Expedition.attemptsLeft())});
}

// ---------------------------------------------------------------- Panel de pruebas

void AForgeCharacter::ForgeMazmorra(int32 Dentro)
{
	if (Dentro != 0 && !Expedition.inDungeon())
	{
		DungeonState.reopen();  // Desde cualquier sitio y sin esperar a que se abra la grieta
		EnterDungeon();
	}
	else if (Dentro == 0 && Expedition.inDungeon() && !IsDead())
	{
		ExitDungeon();
	}
}

void AForgeCharacter::ForgeJefe()
{
	AForgeDungeon* Place = DungeonActor.Get();
	if (!Place || IsDead())
	{
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Primero entra: ForgeMazmorra 1"), BadColor, 1.4f);
		return;
	}
	const int32 Count = static_cast<int32>(DungeonState.dungeon().plan.rooms.size());
	for (int32 Room = 0; Room < Count; ++Room)
	{
		if (Room != DungeonState.bossRoom())
		{
			Place->ForceClear(Room);
		}
	}
	ReachBossDoor();
	MoveHeroTo(BossDoor, BossDoorYaw, false);
}

void AForgeCharacter::ForgeFase(int32 Fase)
{
	for (TActorIterator<AForgeBoss> It(GetWorld()); It; ++It)
	{
		It->ForcePhase(Fase);
	}
}

void AForgeCharacter::ForgeAtaqueJefe(const FString& Letra)
{
	forge::BossAttack Attack = forge::BossAttack::None;
	const FString Text = Letra.TrimStartAndEnd().ToUpper();
	if (Text.IsEmpty() || !forge::parseBossAttack(static_cast<char>(Text[0]), Attack))
	{
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Z zarpazos, E embestida, I invocar, S suelo, M mixto, D salto"), BadColor, 1.2f);
		return;
	}
	for (TActorIterator<AForgeBoss> It(GetWorld()); It; ++It)
	{
		It->ForceAttack(Attack);
	}
}

void AForgeCharacter::ForgeLimpiar()
{
	if (AForgeDungeon* Place = DungeonActor.Get())
	{
		const FVector Local = GetActorLocation() - Place->GetActorLocation();
		Place->ForceClear(DungeonState.dungeon().layout.roomAt(Local.X, Local.Y));
	}
}

void AForgeCharacter::ForgeSemilla(const FString& Semilla)
{
	const uint64 Seed = FCString::Strtoui64(*Semilla.TrimStartAndEnd(), nullptr, 10);
	if (Seed == 0 || DungeonState.active())
	{
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), DungeonState.active()
			? FString::Printf(TEXT("Semilla en curso: %llu"), static_cast<unsigned long long>(DungeonState.state().seed)) : FString(TEXT("Ejemplo: ForgeSemilla 7")), BadColor, 1.4f);
		return;
	}
	DungeonState.seedNext(Seed);
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), FString::Printf(TEXT("Proxima mazmorra: semilla %llu"), static_cast<unsigned long long>(Seed)), RiftColor, 1.4f);
}

void AForgeCharacter::ForgeGrieta()
{
	DungeonState.reopen();
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("La grieta esta abierta"), RiftColor, 1.4f);
}

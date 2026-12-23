// Partida del personaje (hito 7, GDD 14.4 y 14.5): solo autoguardado continuo, sin guardado manual ni recarga.
// Se guarda en eventos clave (subir de nivel, morir, entrar o salir de la mazmorra, recuperar la bolsa, asegurar
// lo recogido), cada pocos minutos y siempre al salir. El núcleo (forge/Save.h) decide qué y cuándo se guarda y
// cómo se migra; aquí solo se escribe el archivo de forma atómica (temporal + renombrar) con copias rotativas
// para recuperar un archivo dañado, nunca para recargar.
#include "ForgeCharacter.h"

#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "ForgeLootBag.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include "forge/Simulation.h"

namespace
{
const FLinearColor LevelColor(1.f, 0.85f, 0.25f);
const FColor NoticeColor(120, 230, 140);
const FColor WarningColor(255, 170, 60);

// Versión de la configuración de balance: cambia cuando cambian curvas o tasas (sirve para las métricas, 14.5).
const char* kConfigVersion = "curva-lineal-0.015-dic20";
const char* kGameVersion = "hito14";

FString Utf8(const std::string& Text)
{
	return FString(UTF8_TO_TCHAR(Text.c_str()));
}

void Notify(const FString& Text, const FColor& Color, float Seconds = 6.f)
{
	UE_LOG(LogTemp, Log, TEXT("[Partida] %s"), *Text);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, Seconds, Color, Text);
	}
}

bool ReadUtf8(const FString& Path, std::string& Out)
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
	{
		return false;
	}
	Out.assign(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<std::size_t>(Bytes.Num()));
	return true;
}

FString SanitizeSlot(const FString& In)
{
	FString Out;
	for (TCHAR C : In)
	{
		Out.AppendChar(FChar::IsAlnum(C) || C == TEXT('_') || C == TEXT('-') ? C : TEXT('_'));
	}
	return Out.IsEmpty() ? FString(TEXT("Personaje1")) : Out;
}
} // namespace

// ---------------------------------------------------------------- Archivo

FString AForgeCharacter::SaveFilePath(const FString& Slot) const
{
	return FPaths::ProjectSavedDir() / TEXT("Partidas") / (SanitizeSlot(Slot) + TEXT(".partida"));
}

const FString& AForgeCharacter::GetSaveNotice(float& OutAlpha) const
{
	OutAlpha = FMath::Clamp(SaveNoticeLeft, 0.f, 1.f);
	return SaveNoticeText;
}

void AForgeCharacter::ShowSaveNotice(const FString& Text)
{
	SaveNoticeText = Text;
	SaveNoticeLeft = 2.5f;
}

bool AForgeCharacter::LoadGame()
{
	bSaveBlocked = false;
	const FString Path = SaveFilePath(SaveSlot);
	// El archivo principal y, si está dañado, las copias rotativas de la más nueva a la más vieja.
	TArray<FString> Candidates = {Path};
	for (int32 i = 1; i <= SaveBackupCount; ++i)
	{
		Candidates.Add(FString::Printf(TEXT("%s.%d"), *Path, i));
	}

	bool bAnyFile = false;
	for (int32 i = 0; i < Candidates.Num(); ++i)
	{
		std::string Text;
		if (!ReadUtf8(Candidates[i], Text))
		{
			continue;
		}
		bAnyFile = true;
		const forge::LoadResult Result = forge::parseSave(Text);
		if (Result.status == forge::LoadStatus::TooNew)
		{
			// Partida de una versión posterior del juego: no se toca ni se sobrescribe.
			bSaveBlocked = true;
			Notify(FString::Printf(TEXT("La partida %s es de una version posterior (formato %d). No se guardara en esta sesion."),
				*SaveSlot, Result.formatFound), WarningColor, 12.f);
			return false;
		}
		if (!Result.usable())
		{
			Notify(FString::Printf(TEXT("Archivo de partida danado: %s"), *FPaths::GetCleanFilename(Candidates[i])), WarningColor, 10.f);
			continue;
		}
		ApplySave(Result.data);
		for (const std::string& Warning : Result.warnings)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Partida] %s"), *Utf8(Warning));
		}
		if (i > 0)
		{
			// Se recuperó de una copia: el principal dañado se aparta con otro nombre en vez de pisarlo.
			IFileManager::Get().Move(*(Path + TEXT(".danada")), *Path, true, true);
			Notify(FString::Printf(TEXT("Partida recuperada de la copia %d (el archivo principal estaba danado)."), i), WarningColor, 10.f);
		}
		Notify(FString::Printf(TEXT("Partida %s %s: %d guardados, %.1f h jugadas"), *SaveSlot,
			UTF8_TO_TCHAR(forge::loadStatusName(Result.status)), static_cast<int32>(SaveCount), PlayedSeconds / 3600.0), NoticeColor);
		forge::MetricEvent& Event = Metrics.add(SessionTime(), "partida_cargada");
		Event.tags.push_back({"estado", forge::loadStatusName(Result.status)});
		Event.values.push_back({"formato", static_cast<double>(Result.formatFound)});
		Event.values.push_back({"avisos", static_cast<double>(Result.warnings.size())});
		return true;
	}

	if (bAnyFile)
	{
		// Todo dañado: se empieza de cero, pero sin borrar nada (el principal se aparta).
		IFileManager::Get().Move(*(Path + TEXT(".danada")), *Path, true, true);
		Notify(TEXT("No se pudo leer ninguna copia de la partida: personaje nuevo (los archivos danados quedan en Saved/Partidas)."), WarningColor, 12.f);
	}
	else
	{
		Notify(FString::Printf(TEXT("Partida nueva en la ranura %s"), *SaveSlot), NoticeColor);
	}
	return false;
}

bool AForgeCharacter::SaveGame(forge::SaveTrigger Why)
{
	if (bSaveBlocked || !bSaveReady)
	{
		return false;
	}
	const double Start = FPlatformTime::Seconds();
	++SaveCount;
	const forge::SaveData Data = CaptureSave();
	const std::string Text = forge::serializeSave(Data);

	const FString Path = SaveFilePath(SaveSlot);
	IFileManager& Files = IFileManager::Get();
	Files.MakeDirectory(*FPaths::GetPath(Path), true);
	const FString Temp = Path + TEXT(".tmp");
	TArray<uint8> Bytes;
	Bytes.Append(reinterpret_cast<const uint8*>(Text.data()), static_cast<int32>(Text.size()));
	if (!FFileHelper::SaveArrayToFile(Bytes, *Temp))
	{
		--SaveCount;
		Notify(FString::Printf(TEXT("No se pudo escribir la partida en %s"), *Temp), WarningColor);
		return false;
	}
	// Copias rotativas: .1 es el guardado anterior, .2 el de antes… (solo para recuperar archivos dañados).
	for (int32 i = SaveBackupCount; i >= 1; --i)
	{
		const FString From = i == 1 ? Path : FString::Printf(TEXT("%s.%d"), *Path, i - 1);
		if (Files.FileExists(*From))
		{
			Files.Move(*FString::Printf(TEXT("%s.%d"), *Path, i), *From, true, true);
		}
	}
	// Renombrar es atómico: un cierre a mitad deja el guardado anterior o el nuevo, nunca uno a medias.
	if (!Files.Move(*Path, *Temp, true, true))
	{
		--SaveCount;
		Notify(TEXT("No se pudo cerrar el guardado (se conserva la copia anterior)."), WarningColor);
		return false;
	}
	Autosave.saved();

	const double Ms = (FPlatformTime::Seconds() - Start) * 1000.0;
	if (Why != forge::SaveTrigger::Interval && Why != forge::SaveTrigger::Quit)
	{
		ShowSaveNotice(FString::Printf(TEXT("Guardado (%s)"), UTF8_TO_TCHAR(forge::saveTriggerName(Why))));
	}
	else if (Why == forge::SaveTrigger::Interval)
	{
		ShowSaveNotice(TEXT("Guardado"));
	}
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "guardado");
	Event.tags.push_back({"motivo", forge::saveTriggerName(Why)});
	Event.values.push_back({"bytes", static_cast<double>(Text.size())});
	Event.values.push_back({"ms", Ms});
	return true;
}

// ---------------------------------------------------------------- Estado

forge::SaveData AForgeCharacter::CaptureSave() const
{
	forge::SaveData Data;
	Data.configVersion = kConfigVersion;
	Data.gameVersion = kGameVersion;
	Data.saveCount = SaveCount;
	Data.playedSeconds = PlayedSeconds;
	forge::storeProgression(Data, ProgressionModel);

	Data.activeFamily = forge::familyName(ActiveFamily);
	Data.abilityRanks = Abilities.boughtRanks();
	for (int32 f = 0; f < 2; ++f)
	{
		const forge::WeaponFamily Family = f == 0 ? forge::WeaponFamily::Gauntlets : forge::WeaponFamily::Sword;
		for (int32 i = 0; i < 8; ++i)
		{
			Data.abilitySlots[f][i] = Abilities.slotId(Family, i);
		}
	}

	Data.hasTools = true;
	Data.tools = GatherTools.items();
	Data.gathered = GatherTotals;

	Data.hasGear = true;
	Data.gear = Gear.items();
	Data.loadout = Equipped;
	Data.crafting = CraftTotals;
	Data.smith = SmithState;
	Data.supplies = SupplyStock;
	Data.trade = Trade;
	Data.presets = Presets;

	Data.expedition = Expedition.snapshot();
	Data.dungeon = DungeonState.state();

	// Caído, se guarda donde va a reaparecer: cargar no deshace la muerte (14.4).
	FVector Where = GetActorLocation();
	float Yaw = GetActorRotation().Yaw;
	if (IsDead())
	{
		Where = PendingRespawn == forge::RespawnPlace::DungeonEntry ? DungeonEntry
			: PendingRespawn == forge::RespawnPlace::BossDoor     ? BossDoor
																	: SafePoint;
		Yaw = SafeRotation.Yaw;
	}
	Data.pose = {true, {Where.X, Where.Y, Where.Z}, Yaw};
	return Data;
}

void AForgeCharacter::ApplySave(const forge::SaveData& Data)
{
	SaveCount = Data.saveCount;
	PlayedSeconds = Data.playedSeconds;
	forge::loadProgression(Data, ProgressionModel);

	// Habilidades: lo que ya no existe en el catálogo se avisa (no se pierde en silencio, 14.5).
	const std::vector<std::string> Dropped = Abilities.restore(Data.abilityRanks, Data.abilitySlots);
	for (const std::string& Id : Dropped)
	{
		const std::string Item = forge::itemOfSlotId(Id);
		if (!Item.empty())
		{
			Notify(FString::Printf(TEXT("Objeto de los accesos directos que ya no existe: %s"), *Utf8(Item)), WarningColor, 10.f);
			continue;
		}
		Notify(FString::Printf(TEXT("Habilidad guardada que ya no existe: %s (sus puntos vuelven a estar libres)"), *Utf8(Id)), WarningColor, 10.f);
	}
	SavedWeaponFamily = Utf8(Data.activeFamily);

	// Herramientas y registro de recolección (hito 9); las partidas anteriores empiezan con pico y hacha de bronce.
	GatherTools = forge::ToolBelt::starting();
	if (Data.hasTools)
	{
		GatherTools.restore(Data.tools);
	}
	GatherTotals = Data.gathered;

	// Equipo, recetas y encargo del herrero (hito 10).
	ResetEquipment();
	if (Data.hasGear)
	{
		Gear.restore(Data.gear);
		Equipped = Data.loadout;
		forge::sanitizeLoadout(Gear, Equipped);
	}
	CraftTotals = Data.crafting;
	SmithState = Data.smith;
	SupplyStock = Data.supplies;
	Trade = Data.trade;
	Presets = Data.presets;

	Expedition.restore(Data.expedition);
	DestroyBag();
	// Mazmorra en curso (7.5): la misma semilla la vuelve a levantar igual, con sus salas limpias y sus intentos.
	RemoveDungeon();
	DungeonState.restore(Data.dungeon);
	if (Expedition.inDungeon() && DungeonState.active())
	{
		RaiseDungeon();
	}
	else if (DungeonState.active())
	{
		DungeonState.leave();
	}
	const bool bInside = DungeonActor.IsValid();
	if (Expedition.bag() && (bInside || !Expedition.bag()->inDungeon))
	{
		const forge::WorldPoint& P = Expedition.bag()->location;
		SpawnBag(FVector(P.x, P.y, P.z));
	}
	if (bInside)
	{
		RestoreDungeonPose(Data);
		return;
	}
	// Partida anterior al hito 13 guardada en la mazmorra de prueba: cuenta como el botón de salida.
	if (Expedition.inDungeon())
	{
		ExitDungeon();
	}

	if (bRestoreSavedPosition && Data.pose.valid)
	{
		// Solo si debajo hay suelo: si el mapa cambió (zona más pequeña), se empieza en el punto seguro.
		const FVector Where(Data.pose.location.x, Data.pose.location.y, Data.pose.location.z);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeLoadGround), false, this);
		// Primero justo debajo de donde estaba: desde más arriba, bajo techo se encontraba antes el tejado (hito 10).
		// Desde 5 m por encima solo si ahí no hay suelo, por si el terreno del mapa ha cambiado de altura.
		const bool bNear = GetWorld()->LineTraceSingleByChannel(Hit, Where + FVector(0.f, 0.f, 60.f), Where - FVector(0.f, 0.f, 250.f), ECC_Visibility, Params) &&
			!Hit.bStartPenetrating;
		if (bNear || GetWorld()->LineTraceSingleByChannel(Hit, Where + FVector(0.f, 0.f, 500.f), Where - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params))
		{
			const FVector Standing = Hit.ImpactPoint + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f);
			const FRotator Facing(0.f, static_cast<float>(Data.pose.yaw), 0.f);
			SetActorLocationAndRotation(Standing, Facing, false, nullptr, ETeleportType::TeleportPhysics);
			if (Controller)
			{
				Controller->SetControlRotation(Facing);
			}
		}
	}
}

void AForgeCharacter::ResetToNewCharacter()
{
	ProgressionModel = forge::Progression(forge::defaultProgressionConfig());
	Abilities = forge::AbilityBook(Abilities.config());
	Expedition = forge::Expedition(Expedition.config());
	DestroyBag();
	RemoveDungeon();
	SetupDungeon();
	EnsureDungeonSeed();
	InterruptGather();
	GatherTools = forge::ToolBelt::starting();
	GatherTotals.clear();
	ResetEquipment();
	ActiveStation.Reset();
	SaveCount = 0;
	PlayedSeconds = 0.0;
	SavedWeaponFamily.Reset();
	SetActorLocationAndRotation(SafePoint, SafeRotation, false, nullptr, ETeleportType::TeleportPhysics);
}

void AForgeCharacter::RefreshAfterProgressChange(bool bAutoEquip)
{
	if (bAutoEquip)
	{
		Abilities.autoEquip(forge::WeaponFamily::Gauntlets, ProgressionModel.level(forge::Skill::AffinityGauntlets));
		Abilities.autoEquip(forge::WeaponFamily::Sword, ProgressionModel.level(forge::Skill::AffinitySword));
	}
	RefreshEquipment();
	StaminaModel = forge::Stamina(GetMaxStamina(), GetStaminaRegen());
	Health = GetMaxHealth();
	SyncWatchedLevels();
}

void AForgeCharacter::SyncWatchedLevels()
{
	for (std::size_t i = 0; i < forge::kSkillCount; ++i)
	{
		WatchedLevels[i] = ProgressionModel.level(static_cast<forge::Skill>(i));
	}
}

// ---------------------------------------------------------------- Cada fotograma

void AForgeCharacter::UpdateAutosave(float DeltaSeconds)
{
	// Tiempo de juego jugado (en pausa no corre).
	PlayedSeconds += DeltaSeconds;
	SaveNoticeLeft = FMath::Max(0.f, SaveNoticeLeft - DeltaSeconds);
	MenuMessageLeft = FMath::Max(0.f, MenuMessageLeft - DeltaSeconds);
	for (int32 i = LevelBanners.Num() - 1; i >= 0; --i)
	{
		LevelBanners[i].TimeLeft -= DeltaSeconds;
		if (LevelBanners[i].TimeLeft <= 0.f)
		{
			LevelBanners.RemoveAt(i);
		}
	}

	// Subidas de nivel, vengan de donde vengan (golpes, defensa, estamina): aviso, métrica y guardado (14.4).
	for (std::size_t i = 0; i < forge::kSkillCount; ++i)
	{
		const forge::Skill Skill = static_cast<forge::Skill>(i);
		const int Level = ProgressionModel.level(Skill);
		if (Level > WatchedLevels[i])
		{
			FLevelBanner Banner;
			Banner.Text = FString::Printf(TEXT("%s sube a nivel %d"), UTF8_TO_TCHAR(forge::skillName(Skill)), Level);
			Banner.TimeLeft = LevelBannerSeconds;
			LevelBanners.Add(Banner);
			if (LevelBanners.Num() > 4)
			{
				LevelBanners.RemoveAt(0);
			}
			forge::MetricEvent& Event = Metrics.add(SessionTime(), "nivel");
			Event.tags.push_back({"disciplina", forge::skillName(Skill)});
			Event.values.push_back({"nivel", static_cast<double>(Level)});
			Event.values.push_back({"tiempo_jugado", PlayedSeconds});
			RequestSave(forge::SaveTrigger::LevelUp);
		}
		WatchedLevels[i] = Level;
	}

	Autosave.tick(DeltaSeconds);
	forge::SaveTrigger Why = forge::SaveTrigger::Interval;
	if (Autosave.due(Why))
	{
		SaveGame(Why);
	}
}

// ---------------------------------------------------------------- Panel de pruebas

void AForgeCharacter::EnsureTestSlot()
{
	if (SaveSlot != TestSaveSlot)
	{
		SaveGame(forge::SaveTrigger::ZoneChange);
		const FString From = SaveSlot;
		SaveSlot = TestSaveSlot;
		bSaveBlocked = false;
		SaveGame(forge::SaveTrigger::ZoneChange);  // La ranura de pruebas empieza como copia del personaje
		Notify(FString::Printf(TEXT("Herramienta de pruebas: pasas a la ranura %s; tu partida %s queda intacta (ForgeRanura %s para volver)."),
			*SaveSlot, *From, *From), WarningColor, 10.f);
	}
}

void AForgeCharacter::ForgePartida()
{
	const FString Path = SaveFilePath(SaveSlot);
	Notify(FString::Printf(TEXT("Ranura %s | %d guardados | ultimo hace %.0f s | %.2f h jugadas%s"),
		*SaveSlot, static_cast<int32>(SaveCount), Autosave.sinceLastSave(), PlayedSeconds / 3600.0,
		bSaveBlocked ? TEXT(" | BLOQUEADA (version posterior o danada)") : TEXT("")), NoticeColor, 10.f);
	Notify(FString::Printf(TEXT("Archivo: %s (autoguardado cada %.0f s y al subir de nivel, morir o salir)"),
		*FPaths::ConvertRelativePathToFull(Path), AutosaveIntervalSeconds), NoticeColor, 10.f);
}

void AForgeCharacter::ForgeRanura(const FString& Nombre)
{
	const FString Wanted = SanitizeSlot(Nombre.TrimStartAndEnd());
	if (Wanted == SaveSlot)
	{
		ForgePartida();
		return;
	}
	SaveGame(forge::SaveTrigger::ZoneChange);
	SaveSlot = Wanted;
	ResetToNewCharacter();
	const bool bLoaded = LoadGame();
	EnsureDungeonSeed();
	RefreshAfterProgressChange(!bLoaded);
	EquipFamily(SavedWeaponFamily.ToLower().StartsWith(TEXT("esp")) ? forge::WeaponFamily::Sword : forge::WeaponFamily::Gauntlets);
}

void AForgeCharacter::ForgePartidaNueva(const FString& Confirmar)
{
	if (Confirmar.ToLower() != TEXT("si"))
	{
		Notify(TEXT("Para empezar de cero en esta ranura escribe: ForgePartidaNueva si (la partida actual queda apartada como .reiniciada)"), WarningColor, 10.f);
		return;
	}
	const FString Path = SaveFilePath(SaveSlot);
	if (IFileManager::Get().FileExists(*Path))
	{
		IFileManager::Get().Move(*(Path + TEXT(".reiniciada")), *Path, true, true);
	}
	ResetToNewCharacter();
	RefreshAfterProgressChange(true);
	EquipFamily(forge::WeaponFamily::Gauntlets);
	bSaveBlocked = false;
	SaveGame(forge::SaveTrigger::ZoneChange);
	Notify(FString::Printf(TEXT("Personaje nuevo en la ranura %s"), *SaveSlot), NoticeColor);
}

void AForgeCharacter::ForgeBuild(const FString& Perfil, float Horas)
{
	forge::CombatArchetype Archetype;
	if (!forge::combatArchetypeByName(TCHAR_TO_UTF8(*Perfil.ToLower()), Archetype))
	{
		Notify(TEXT("Builds: equilibrado, esquiva, tanque. Ejemplo: ForgeBuild tanque 10 (10 h de combate simuladas)"), WarningColor);
		return;
	}
	EnsureTestSlot();
	const forge::BalanceProfile Profile = ProgressionModel.config().profile;
	forge::SimulationConfig Sim;
	Sim.experience = ExperienceSettings;
	Sim.attributes = AttributeSettings;
	ProgressionModel = forge::progressionAfterCombat(Archetype, FMath::Clamp(Horas, 0.f, 300.f), Sim);
	ProgressionModel.setProfile(Profile);
	if (Archetype.affinity == forge::Skill::AffinitySword && !Equipped.swordReady())
	{
		Equipped[forge::GearSlot::Blade] = GiveTestGear("hoja_bronce");
		Equipped[forge::GearSlot::Grip] = GiveTestGear("empunadura_pino_mano_y_media");
	}
	RefreshAfterProgressChange(true);
	EquipFamily(Archetype.affinity == forge::Skill::AffinitySword ? forge::WeaponFamily::Sword : forge::WeaponFamily::Gauntlets);
	SaveGame(forge::SaveTrigger::ZoneChange);
	Notify(FString::Printf(TEXT("Build %s tras %.1f h: nivel de combate %.1f, Ataque %d, Fuerza %d, Defensa %d, Agilidad %d, Vitalidad %d"),
		*Perfil, Horas, forge::combatLevel(ProgressionModel), ProgressionModel.level(forge::Skill::Attack),
		ProgressionModel.level(forge::Skill::Strength), ProgressionModel.level(forge::Skill::Defence),
		ProgressionModel.level(forge::Skill::Agility), ProgressionModel.level(forge::Skill::Vitality)), NoticeColor, 10.f);
}

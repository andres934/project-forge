#include "ForgeDungeon.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "ForgeBoss.h"
#include "ForgeCharacter.h"
#include "ForgeDungeonLook.h"
#include "ForgeDungeonParts.h"
#include "ForgeEnemy.h"
#include "ForgeRift.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
UClass* EnemyClassOf(const std::string& Id)
{
	if (Id == "saqueador") return AForgeRaider::StaticClass();
	if (Id == "duelista") return AForgeDuelist::StaticClass();
	if (Id == "lanzador") return AForgeJavelineer::StaticClass();
	if (Id == "rompemuros") return AForgeWallbreaker::StaticClass();
	if (Id == "jabali") return AForgeBoar::StaticClass();
	if (Id == "lobo") return AForgeWolf::StaticClass();
	if (Id == "larva") return AForgeLarva::StaticClass();
	if (Id == "bestia") return AForgeBoss::StaticClass();
	return nullptr;
}

FLinearColor RoomLight(forge::RoomType Type)
{
	switch (Type)
	{
	case forge::RoomType::Entrance: return FLinearColor(0.62f, 0.45f, 1.f);
	case forge::RoomType::Combat: return FLinearColor(0.75f, 0.8f, 1.f);
	case forge::RoomType::Elite: return FLinearColor(1.f, 0.62f, 0.35f);
	case forge::RoomType::Treasure: return FLinearColor(1.f, 0.82f, 0.45f);
	case forge::RoomType::Rest: return FLinearColor(0.45f, 1.f, 0.75f);
	case forge::RoomType::Boss: return FLinearColor(1.f, 0.38f, 0.42f);
	}
	return FLinearColor::White;
}
} // namespace

AForgeDungeon::AForgeDungeon()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
}

template <typename T>
T* AForgeDungeon::SpawnPart(const FVector& Where, float Yaw)
{
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	T* Part = GetWorld()->SpawnActor<T>(T::StaticClass(), Where, FRotator(0.f, Yaw, 0.f), Params);
	if (Part)
	{
		Parts.Add(Part);
	}
	return Part;
}

void AForgeDungeon::BuildPieces(const forge::DungeonLayout& Layout)
{
	const TCHAR* Shapes[] = {TEXT("Cube"), TEXT("Cube"), TEXT("Cube"), TEXT("Cylinder"), TEXT("Cube"), TEXT("Cone")};
	UMaterialInstanceDynamic* Paints[] = {
		ForgeDungeonLook::Stone(this, FLinearColor(0.16f, 0.15f, 0.17f)),
		ForgeDungeonLook::Stone(this, FLinearColor(0.24f, 0.22f, 0.27f)),
		ForgeDungeonLook::Stone(this, FLinearColor(0.12f, 0.11f, 0.14f)),
		ForgeDungeonLook::Stone(this, FLinearColor(0.30f, 0.28f, 0.33f)),
		ForgeDungeonLook::Stone(this, FLinearColor(0.20f, 0.18f, 0.18f)),
		ForgeDungeonLook::Glow(this, ForgeDungeonLook::Anomaly, 4.f)};
	constexpr int32 KindCount = static_cast<int32>(forge::PieceKind::Count);
	static_assert(UE_ARRAY_COUNT(Shapes) == KindCount && UE_ARRAY_COUNT(Paints) == KindCount);

	TArray<TArray<FTransform>> ByKind;
	ByKind.SetNum(KindCount);
	for (const forge::LayoutPiece& Piece : Layout.pieces)
	{
		ByKind[static_cast<int32>(Piece.kind)].Emplace(FRotator(0.0, Piece.yaw, 0.0), FVector(Piece.x, Piece.y, Piece.z), FVector(Piece.sx, Piece.sy, Piece.sz) / 100.0);
	}
	for (int32 Kind = 0; Kind < KindCount; ++Kind)
	{
		UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shapes[Kind], Shapes[Kind])));
		Mesh->SetMaterial(0, Paints[Kind]);
		Mesh->SetCollisionProfileName(TEXT("BlockAll"));
		Mesh->RegisterComponent();
		Mesh->AddInstances(ByKind[Kind], /*bShouldReturnIndices=*/false, /*bWorldSpace=*/false);
		PieceMeshes.Add(Mesh);
	}
}

void AForgeDungeon::AddLight(const FVector& Local, const FLinearColor& Color, float Candelas, float Radius)
{
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetRelativeLocation(Local);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(Candelas);
	Light->SetLightColor(Color);
	Light->SetAttenuationRadius(Radius);
	Light->SetCastShadows(false);
	Light->RegisterComponent();
}

void AForgeDungeon::BuildLights(const forge::DungeonLayout& Layout)
{
	for (const forge::PlacedRoom& Room : Layout.rooms)
	{
		AddLight(FVector(Room.x, Room.y, Room.height * 0.75), RoomLight(Room.type), RoomLightCandelas, static_cast<float>(FMath::Max(Room.width, Room.depth)) * 0.9f);
	}
	for (const forge::PlacedPassage& Passage : Layout.passages)
	{
		AddLight(FVector(Passage.x, Passage.y, Passage.height * 0.8), Passage.boss ? FLinearColor(1.f, 0.4f, 0.4f) : FLinearColor(0.6f, 0.55f, 0.9f),
			CorridorLightCandelas, static_cast<float>(Passage.length) * 0.9f);
	}
}

void AForgeDungeon::SpawnEnemies(const forge::DungeonLayout& Layout)
{
	const forge::DungeonRun& Run = HeroRef->GetDungeonRun();
	for (const forge::EnemySpawn& Spawn : Layout.enemies)
	{
		if (Run.cleared(Spawn.room))
		{
			continue;  // Limpia antes de recargar la partida
		}
		UClass* Class = EnemyClassOf(Spawn.enemy);
		if (!Class)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Mazmorra] Enemigo desconocido: %s"), UTF8_TO_TCHAR(Spawn.enemy.c_str()));
			continue;
		}
		// De pie sobre el suelo aunque sea mayor que una persona (la bestia).
		const double Up = FMath::Max(110.0, GetDefault<AForgeEnemy>(Class)->CapsuleHalfHeight + 20.0);
		const FTransform Where(FRotator(0.0, Spawn.yaw, 0.0), ToWorld(Spawn.x, Spawn.y, Up));
		AForgeEnemy* Enemy = GetWorld()->SpawnActorDeferred<AForgeEnemy>(Class, Where, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Enemy)
		{
			continue;
		}
		Enemy->Level = Spawn.level;
		if (!Spawn.eliteTraits.empty())
		{
			Enemy->bElite = true;
			Enemy->EliteTraits = UTF8_TO_TCHAR(Spawn.eliteTraits.c_str());
		}
		Enemy->SetManagedRespawn(true);
		Enemy->FinishSpawning(Where);
		Enemy->SetDormant(true);
		Parts.Add(Enemy);
		FMember Member;
		Member.Enemy = Enemy;
		Member.Room = Spawn.room;
		Members.Add(Member);
	}
}

void AForgeDungeon::Build(AForgeCharacter* Hero)
{
	if (bBuilt || !Hero)
	{
		return;
	}
	HeroRef = Hero;
	SetActorLocation(Origin);
	const forge::DungeonRun& Run = Hero->GetDungeonRun();
	const forge::DungeonLayout& Layout = Run.dungeon().layout;
	BuildPieces(Layout);
	BuildLights(Layout);

	for (const forge::PlacedPassage& Passage : Layout.passages)
	{
		AForgeDungeonSeal* Seal = SpawnPart<AForgeDungeonSeal>(ToWorld(Passage.sealX, Passage.sealY), static_cast<float>(Passage.yaw));
		if (Seal)
		{
			Seal->Setup(static_cast<float>(Passage.width), static_cast<float>(Passage.height), Passage.boss);
		}
		Seals.Add(Seal);
	}
	for (const forge::ChestSpot& Spot : Layout.chests)
	{
		if (AForgeChest* Chest = SpawnPart<AForgeChest>(ToWorld(Spot.at.x, Spot.at.y), static_cast<float>(Spot.at.yaw)))
		{
			Chest->Setup(Spot.room, Run.state().chests.count(Spot.room) > 0);
			if (Spot.room == Run.bossRoom())
			{
				FinalChest = Chest;
				Chest->SetActorHiddenInGame(true);
				Chest->SetActorEnableCollision(false);
			}
		}
	}
	forge::TrapConfig Traps;
	Traps.safeSeconds = TrapSafeSeconds;
	Traps.warningSeconds = TrapWarningSeconds;
	Traps.activeSeconds = TrapActiveSeconds;
	Traps.damageShare = TrapDamageShare;
	for (const forge::TrapPlate& Plate : Layout.traps)
	{
		if (AForgeDungeonTrap* Trap = SpawnPart<AForgeDungeonTrap>(ToWorld(Plate.x, Plate.y), 0.f))
		{
			Trap->Setup(Plate, Traps);
		}
	}
	if (AForgeRift* Back = SpawnPart<AForgeRift>(ToWorld(Layout.entryRift.x, Layout.entryRift.y), static_cast<float>(Layout.entryRift.yaw)))
	{
		Back->bExit = true;
		Back->InteractRadius = 200.f;  // Que no quede a mano nada más aparecer: otra E sacaría de la mazmorra
	}
	FinalRift = SpawnPart<AForgeRift>(ToWorld(Layout.exitRift.x, Layout.exitRift.y), static_cast<float>(Layout.exitRift.yaw));
	if (FinalRift)
	{
		FinalRift->bExit = true;
		FinalRift->SetActorHiddenInGame(true);
		FinalRift->SetActorEnableCollision(false);
	}
	SpawnEnemies(Layout);
	bBuilt = true;
	UpdateSeals(true);
	if (Run.completed())
	{
		ShowFinish();
	}
	UE_LOG(LogTemp, Log, TEXT("[Mazmorra] Semilla %llu: %d salas, %d piezas, %d enemigos, %d trampas"), static_cast<unsigned long long>(Run.state().seed),
		static_cast<int32>(Layout.rooms.size()), static_cast<int32>(Layout.pieces.size()), Members.Num(), static_cast<int32>(Layout.traps.size()));
}

void AForgeDungeon::EndPlay(const EEndPlayReason::Type Reason)
{
	for (AActor* Part : Parts)
	{
		if (IsValid(Part))
		{
			Part->Destroy();
		}
	}
	Parts.Reset();
	Super::EndPlay(Reason);
}

void AForgeDungeon::ShowFinish()
{
	for (AActor* Thing : {static_cast<AActor*>(FinalChest.Get()), static_cast<AActor*>(FinalRift.Get())})
	{
		if (Thing)
		{
			Thing->SetActorHiddenInGame(false);
			Thing->SetActorEnableCollision(true);
		}
	}
}

void AForgeDungeon::WakeRoom(int32 Room)
{
	if (Awake.Contains(Room) || HeroRef->GetDungeonRun().cleared(Room))
	{
		return;
	}
	Awake.Add(Room);
	for (FMember& Member : Members)
	{
		if (Member.Room == Room && !Member.bFallen && Member.Enemy.IsValid())
		{
			Member.Enemy->Respawn();
		}
	}
}

void AForgeDungeon::ResetEnemies()
{
	const int32 Boss = HeroRef.IsValid() ? HeroRef->GetDungeonRun().bossRoom() : -1;
	for (FMember& Member : Members)
	{
		AForgeEnemy* Enemy = Member.Enemy.Get();
		if (!Enemy || !Awake.Contains(Member.Room) || (HeroRef.IsValid() && HeroRef->GetDungeonRun().cleared(Member.Room)))
		{
			continue;
		}
		Member.bFallen = Member.Room != Boss && (Member.bFallen || !Enemy->IsAlive());
		if (!Member.bFallen)
		{
			Enemy->SetDormant(true);  // Al volver a despertar la sala, Respawn() lo deja entero y en su puesto
		}
	}
	Awake.Reset();
	UpdateSeals(true);
}

void AForgeDungeon::ForceClear(int32 Room)
{
	if (!HeroRef.IsValid() || Room < 0)
	{
		return;
	}
	for (FMember& Member : Members)
	{
		if (Member.Room == Room && Member.Enemy.IsValid())
		{
			Member.bFallen = true;
			Member.Enemy->SetDormant(true);
		}
	}
	forge::DungeonRun& Run = HeroRef->GetDungeonRun();
	Run.visit(Room);
	if (!Run.cleared(Room))
	{
		const bool bDone = Run.clearRoom(Room);
		HeroRef->OnDungeonRoomCleared(Room, bDone);
		if (bDone)
		{
			ShowFinish();
		}
	}
}

void AForgeDungeon::UpdateSeals(bool bInstant)
{
	if (!HeroRef.IsValid())
	{
		return;
	}
	for (int32 i = 0; i < Seals.Num(); ++i)
	{
		if (Seals[i])
		{
			Seals[i]->SetOpen(HeroRef->GetDungeonRun().passageOpen(i), bInstant);
		}
	}
}

void AForgeDungeon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AForgeCharacter* Hero = HeroRef.Get();
	if (!bBuilt || !Hero || !Hero->GetDungeonRun().active())
	{
		return;
	}
	forge::DungeonRun& Run = Hero->GetDungeonRun();
	const forge::DungeonLayout& Layout = Run.dungeon().layout;
	const FVector Local = Hero->GetActorLocation() - GetActorLocation();

	if (!Hero->IsDead())
	{
		if (Local.Z < -600.0)
		{
			Hero->ReturnToDungeonEntry();
			return;
		}
		const int32 Room = Layout.roomAt(Local.X, Local.Y);
		const int32 Corridor = Layout.passageAt(Local.X, Local.Y);
		if (Room >= 0 && Run.visit(Room))
		{
			Hero->OnDungeonRoomEntered(Room);
		}
		for (int32 i = 0; i < static_cast<int32>(Layout.passages.size()); ++i)
		{
			const forge::PlacedPassage& Passage = Layout.passages[i];
			if (Passage.boss && Room == Passage.from)
			{
				Hero->ReachBossDoor();
			}
			// La arena se cierra en cuanto te adentras unos pasos: quien se haya quedado fuera vuelve a su puesto,
			// o no habría forma de acabar el combate.
			if (Passage.boss && Room == Passage.to && !Run.completed() && !Run.bossEngaged() &&
				FVector2D(Local.X - Passage.x, Local.Y - Passage.y).Size() > Passage.length * 0.5 + 300.0)
			{
				Run.engageBoss();
				for (const FMember& Member : Members)
				{
					AForgeEnemy* Enemy = Member.Enemy.Get();
					if (Member.Room != Room || !Enemy || !Enemy->IsAlive() || Enemy->IsDormant())
					{
						continue;
					}
					const FVector At = Enemy->GetActorLocation() - GetActorLocation();
					if (Layout.roomAt(At.X, At.Y) != Room)
					{
						Enemy->Respawn();
					}
				}
			}
			// Se ve a los de la sala siguiente en cuanto su paso está abierto.
			if (Run.passageOpen(i) && (Room == Passage.from || Room == Passage.to || Corridor == i))
			{
				WakeRoom(Passage.from);
				WakeRoom(Passage.to);
			}
		}
		if (Room >= 0)
		{
			WakeRoom(Room);
		}
	}

	// Salas despiertas en las que ya no queda nadie.
	TArray<int32> Done;
	for (const int32 Room : Awake)
	{
		bool bAnyone = false;
		for (const FMember& Member : Members)
		{
			bAnyone = bAnyone || (Member.Room == Room && !Member.bFallen && Member.Enemy.IsValid() && Member.Enemy->IsAlive());
		}
		if (!bAnyone && Run.hasEnemies(Room) && !Run.cleared(Room))
		{
			Done.Add(Room);
		}
	}
	for (const int32 Room : Done)
	{
		const bool bDone = Run.clearRoom(Room);
		Hero->OnDungeonRoomCleared(Room, bDone);
		if (bDone)
		{
			ShowFinish();
		}
	}
	UpdateSeals(false);
}

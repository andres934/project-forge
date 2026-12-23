#include "ForgeEnemyCamp.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "ForgeEnemy.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

AForgeEnemyCamp::AForgeEnemyCamp()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;  // Basta con mirar cuatro veces por segundo
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Centro"));
}

FVector AForgeEnemyCamp::SlotLocation(int32 Index) const
{
	// El primero en el centro (el élite, si lo hay) y el resto en corro alrededor.
	if (Index == 0 || Count <= 1)
	{
		return GetActorLocation();
	}
	const float Angle = 2.f * PI * static_cast<float>(Index - 1) / static_cast<float>(FMath::Max(1, Count - 1)) + GetActorRotation().Yaw * PI / 180.f;
	return GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * SpreadRadius;
}

void AForgeEnemyCamp::BeginPlay()
{
	Super::BeginPlay();
	forge::CampConfig Config;
	Config.members = FMath::Max(1, Count);
	Config.respawnSeconds = RespawnSeconds;
	Config.minPlayerDistance = MinPlayerDistance;
	Config.waves = FMath::Max(1, Waves);
	Config.waveDelay = WaveDelay;
	Config.activationRadius = ActivationRadius;
	Camp = forge::SpawnCamp(Config);
	if (!EnemyClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Forge] Campamento %s sin tipo de enemigo"), *ZoneName);
		return;
	}
	for (int32 i = 0; i < Config.members; ++i)
	{
		const FVector Where = SlotLocation(i) + FVector(0.f, 0.f, 100.f);  // La cápsula cae sola al suelo
		const FTransform Transform(GetActorRotation(), Where);
		AForgeEnemy* Enemy = GetWorld()->SpawnActorDeferred<AForgeEnemy>(EnemyClass, Transform, this, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Enemy)
		{
			continue;
		}
		if (LevelOverride > 0)
		{
			Enemy->Level = LevelOverride;
		}
		if (i < EliteCount)
		{
			Enemy->bElite = true;
			Enemy->EliteTraits = EliteTraits;
		}
		if (bFirstDistracts && i == 0)
		{
			Enemy->bFlanks = false;  // Distrae de frente mientras los demás buscan la espalda
		}
		Enemy->SetCamp(this);
		Enemy->FinishSpawning(Transform);
		if (Camp.wavesMode())
		{
			Enemy->SetDormant(true);
		}
		Members.Add(Enemy);
	}
	bSpawned = true;
}

bool AForgeEnemyCamp::IsCampVisibleToPlayer() const
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FVector View = PC->PlayerCameraManager->GetCameraRotation().Vector();
	if (((GetActorLocation() - Eye).GetSafeNormal() | View) < 0.3f)
	{
		return false;
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeCampSight), false, this);
	Params.AddIgnoredActor(PC->GetPawn());
	for (const AForgeEnemy* Member : Members)
	{
		Params.AddIgnoredActor(Member);
	}
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, GetActorLocation() + FVector(0.f, 0.f, 80.f), ECC_Visibility, Params);
}

void AForgeEnemyCamp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bSpawned)
	{
		return;
	}
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	const double Distance = Hero ? FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) : 1e9;
	const bool bVisible = Hero && Distance < 20000.0 && IsCampVisibleToPlayer();
	switch (Camp.tick(DeltaSeconds, Distance, bVisible))
	{
	case forge::CampEvent::RespawnDead:
		for (AForgeEnemy* Member : Members)
		{
			if (Member && !Member->IsAlive())
			{
				Member->Respawn();
			}
		}
		break;
	case forge::CampEvent::SpawnWave:
		// Oleada: todos salen a la vez de sus puestos (junto a la grieta) y ya saben dónde está el jugador.
		for (AForgeEnemy* Member : Members)
		{
			if (Member)
			{
				Member->Respawn();
				Member->AlertFromAlly();
			}
		}
		break;
	case forge::CampEvent::None:
		break;
	}
}

void AForgeEnemyCamp::OnMemberDied(AForgeEnemy* Member)
{
	Camp.memberDied();
}

void AForgeEnemyCamp::ResetCamp()
{
	Camp.reset();
	for (AForgeEnemy* Member : Members)
	{
		if (!Member)
		{
			continue;
		}
		Member->Respawn();
		if (Camp.wavesMode())
		{
			Member->SetDormant(true);
		}
	}
}

FString AForgeEnemyCamp::DescribeState() const
{
	if (Camp.wavesMode())
	{
		if (Camp.resting())
		{
			return FString::Printf(TEXT("%s: oleadas terminadas, se rearma en %.0f s"), *ZoneName, Camp.respawnLeft());
		}
		return Camp.wave() == 0 ? FString::Printf(TEXT("%s: dormido (acercate a %.0f m)"), *ZoneName, ActivationRadius / 100.f)
								: FString::Printf(TEXT("%s: oleada %d de %d, quedan %d"), *ZoneName, Camp.wave(), Camp.config().waves, Camp.alive());
	}
	const double Left = Camp.respawnLeft();
	return Left > 0.0 ? FString::Printf(TEXT("%s: %d de %d, reaparecen en %.0f s"), *ZoneName, Camp.alive(), Camp.config().members, Left)
					  : FString::Printf(TEXT("%s: %d de %d"), *ZoneName, Camp.alive(), Camp.config().members);
}

int32 AForgeEnemyCamp::CountAlive() const
{
	int32 Alive = 0;
	for (const AForgeEnemy* Member : Members)
	{
		Alive += Member && Member->IsAlive() && !Member->IsDormant() ? 1 : 0;
	}
	return Alive;
}

int32 AForgeEnemyCamp::GetZoneLevel() const
{
	int32 Lowest = 0;
	for (const AForgeEnemy* Member : Members)
	{
		if (Member && (Lowest == 0 || Member->GetLevel() < Lowest))
		{
			Lowest = Member->GetLevel();
		}
	}
	return FMath::Max(1, Lowest);
}

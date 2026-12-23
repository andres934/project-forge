#include "ForgeVillager.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ForgeCharacter.h"
#include "ForgeCounter.h"
#include "ForgeEnemyCamp.h"
#include "ForgeRift.h"
#include "ForgeStation.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

#include "forge/Experience.h"

namespace
{
FString Utf8(const std::string& Text)
{
	return FString(UTF8_TO_TCHAR(Text.c_str()));
}
} // namespace

AForgeVillager::AForgeVillager()
{
	PrimaryActorTick.bCanEverTick = true;
	InteractRadius = 230.f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));  // En los pies

	Turn = CreateDefaultSubobject<USceneComponent>(TEXT("Giro"));
	Turn->SetupAttachment(RootComponent);
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Cuerpo"));
	Body->SetupAttachment(Turn);
	Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));  // El maniquí mira hacia +Y
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	Placeholder = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CuerpoGris"));
	Placeholder->SetupAttachment(Turn);
	Placeholder->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Placeholder->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	Placeholder->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.8f));
	Placeholder->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		Placeholder->SetStaticMesh(Cylinder.Object);
	}

	// No se atraviesa andando. Todo lo demás (cámara, miradas, suelo de los pies) pasa de largo.
	Bulk = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Bulto"));
	Bulk->SetupAttachment(RootComponent);
	Bulk->InitCapsuleSize(34.f, 90.f);
	Bulk->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	Bulk->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Bulk->SetCollisionObjectType(ECC_WorldDynamic);
	Bulk->SetCollisionResponseToAllChannels(ECR_Ignore);
	Bulk->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Bulk->CanCharacterStepUpOn = ECB_No;
	Bulk->SetCanEverAffectNavigation(false);
}

void AForgeVillager::BeginPlay()
{
	Super::BeginPlay();
	if (!forge::findVillager(TCHAR_TO_UTF8(*VillagerId)))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Forge] Vecino desconocido: %s"), *VillagerId);
	}
	// Los pies, en el suelo que haya debajo.
	FHitResult Ground;
	const FVector At = GetActorLocation();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeVillagerGround), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Ground, At + FVector(0.f, 0.f, 100.f), At - FVector(0.f, 0.f, 200.f), ECC_Visibility, Params) && !Ground.bStartPenetrating)
	{
		SetActorLocation(Ground.ImpactPoint);
	}
	if (USkeletalMesh* Loaded = Cast<USkeletalMesh>(MeshPath.TryLoad()))
	{
		Body->SetSkeletalMesh(Loaded);
		if (UAnimSequence* Idle = Cast<UAnimSequence>(IdleAnimPath.TryLoad()))
		{
			Body->PlayAnimation(Idle, true);
			Body->SetPosition(FMath::FRand() * Idle->GetPlayLength(), false);  // Que no respiren todos a la vez
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Forge] Vecino %s sin animacion de reposo: %s"), *VillagerId, *IdleAnimPath.ToString());
		}
	}
	else
	{
		Placeholder->SetVisibility(true);
	}
	FindService();
}

forge::VillagerRole AForgeVillager::GetRole() const
{
	const forge::VillagerDef* Def = forge::findVillager(TCHAR_TO_UTF8(*VillagerId));
	return Def ? Def->role : forge::VillagerRole::Scout;
}

FString AForgeVillager::GetVillagerName() const
{
	const forge::VillagerDef* Def = forge::findVillager(TCHAR_TO_UTF8(*VillagerId));
	return Def ? Utf8(Def->name) : VillagerId;
}

FString AForgeVillager::GetInteractPrompt() const
{
	const forge::VillagerDef* Def = forge::findVillager(TCHAR_TO_UTF8(*VillagerId));
	return Def ? Utf8(Def->prompt) : FString(TEXT("hablar"));
}

void AForgeVillager::FindService()
{
	const forge::VillagerRole MyRole = GetRole();
	if (MyRole == forge::VillagerRole::Merchant || MyRole == forge::VillagerRole::Keeper)
	{
		for (TActorIterator<AForgeCounter> It(GetWorld()); It; ++It)
		{
			if (It->IsMerchant() == (MyRole == forge::VillagerRole::Merchant))
			{
				Service = *It;
			}
		}
	}
	else if (MyRole == forge::VillagerRole::Carpenter)
	{
		for (TActorIterator<AForgeStation> It(GetWorld()); It; ++It)
		{
			if (It->GetKind() == forge::CraftStation::Bench)
			{
				Service = *It;
			}
		}
	}
	if (AForgeInteractable* Place = Service.Get())
	{
		Place->Attendant = this;
	}
}

forge::VillagerNews AForgeVillager::GatherNews(const AForgeCharacter& Hero, TArray<FVector>& OutZones) const
{
	forge::VillagerNews News;
	const forge::Expedition& Bag = Hero.GetExpedition();
	const forge::Progression& Levels = Hero.GetProgression();
	News.smithHasNews = Hero.SmithHasNews();
	News.hasAxe = Hero.GetTools().hasAny(forge::Skill::Woodcutting);
	News.pineLogs = Bag.available("Tronco de pino");
	News.oakLogs = Bag.available("Tronco de roble");
	News.carpentry = Levels.level(forge::Skill::Carpentry);
	News.stored = forge::totalCount(Bag.secured());
	News.coins = Hero.GetTrade().coins;
	News.combatLevel = forge::combatLevel(Levels);
	const forge::DungeonRun& Run = Hero.GetDungeonRun();
	News.riftLevel = Run.level();
	News.riftClosedSeconds = Run.riftOpen() ? 0.0 : FMath::Max(1.0, Run.closedLeft());
	if (GetRole() == forge::VillagerRole::Scout)
	{
		for (TActorIterator<AForgeEnemyCamp> It(GetWorld()); It; ++It)
		{
			forge::VillagerSight Sight;
			Sight.name = TCHAR_TO_UTF8(*It->ZoneName);
			Sight.meters = FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) / 100.0;
			Sight.level = It->GetZoneLevel();
			Sight.alive = It->CountAlive();
			Sight.waves = It->Waves > 1;
			News.zones.push_back(Sight);
			OutZones.Add(It->GetActorLocation());
		}
	}
	return News;
}

void AForgeVillager::Talk(const AForgeCharacter& Hero)
{
	// Solo habla uno a la vez: dos frases juntas se taparían en pantalla.
	for (TActorIterator<AForgeVillager> It(GetWorld()); It; ++It)
	{
		It->LineLeft = 0.f;
		It->Line.Reset();
		It->bLooksAtPoint = false;
	}
	TArray<FVector> Zones;
	const forge::VillagerLine Said = forge::villagerLine(GetRole(), GatherNews(Hero, Zones), Talks++);
	Line = Utf8(Said.text);
	LineLeft = LineSeconds;
	bLooksAtPoint = Zones.IsValidIndex(Said.zone);
	if (bLooksAtPoint)
	{
		LookPoint = Zones[Said.zone];
	}
	else if (Said.rift)
	{
		for (TActorIterator<AForgeRift> It(GetWorld()); It; ++It)
		{
			if (!It->bExit)
			{
				LookPoint = It->GetActorLocation();
				bLooksAtPoint = true;
			}
		}
	}
}

void AForgeVillager::Interact(AActor* User)
{
	if (const AForgeCharacter* Hero = Cast<AForgeCharacter>(User))
	{
		Talk(*Hero);
	}
}

void AForgeVillager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (LineLeft > 0.f)
	{
		LineLeft -= DeltaSeconds;
		if (LineLeft <= 0.f)
		{
			Line.Reset();
			bLooksAtPoint = false;
		}
	}
	// Mira hacia donde señala, a quien tiene cerca o, si no hay nadie, hacia donde lo puso el mapa.
	FRotator Wanted = GetActorRotation();
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (bLooksAtPoint)
	{
		Wanted = (LookPoint - GetActorLocation()).GetSafeNormal2D().Rotation();
	}
	else if (Hero && FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) < LookDistance)
	{
		Wanted = (Hero->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation();
	}
	Turn->SetWorldRotation(FMath::RInterpTo(Turn->GetComponentRotation(), FRotator(0.f, Wanted.Yaw, 0.f), DeltaSeconds, TurnSpeed));
}

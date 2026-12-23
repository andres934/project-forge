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
#include "ForgeFeel.h"
#include "ForgeHandPose.h"
#include "ForgeRift.h"
#include "ForgeSoundSpot.h"
#include "ForgeStation.h"
#include "ForgeVillagerAnim.h"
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

	ToolPivot = CreateDefaultSubobject<USceneComponent>(TEXT("Herramienta"));
	ToolPivot->SetupAttachment(Body);
	ToolHandle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mango"));
	ToolHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cabezal"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ToolMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	for (UStaticMeshComponent* Part : {ToolHandle.Get(), ToolHead.Get()})
	{
		Part->SetupAttachment(ToolPivot);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetVisibility(false);
		if (Cube.Succeeded() && ToolMaterial.Succeeded())
		{
			Part->SetStaticMesh(Cube.Object);
			Part->SetMaterial(0, ToolMaterial.Object);
		}
	}

	LeftTool = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Tenazas"));
	LeftTool->SetupAttachment(Body);
	LeftTool->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LeftTool->SetVisibility(false);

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
			IdleAnim = Idle;
			Body->SetAnimInstanceClass(UForgeVillagerAnim::StaticClass());
			Anim = Cast<UForgeVillagerAnim>(Body->GetAnimInstance());
			if (Anim)
			{
				Anim->Play(Idle, FMath::FRand() * Idle->GetPlayLength(), 0.f);  // Que no respiren todos a la vez
			}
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
	Home = GetActorLocation();
	FindService();
	FindWork();
}

void AForgeVillager::FindWork()
{
	const forge::WorkDef* Work = forge::villagerWork(GetRole());
	if (!bWorks || !Work || !Anim)
	{
		return;
	}
	const forge::CraftStation Wanted = Work->tool == forge::WorkTool::Hammer ? forge::CraftStation::Anvil : forge::CraftStation::Bench;
	for (TActorIterator<AForgeStation> It(GetWorld()); It; ++It)
	{
		if (It->GetKind() == Wanted)
		{
			WorkStation = *It;
		}
	}
	for (const FString& Entry : WorkPlaces)
	{
		TArray<FString> Parts, Offset;
		if (Entry.ParseIntoArray(Parts, TEXT("|")) == 3 && Parts[0] == VillagerId && Parts[2].ParseIntoArray(Offset, TEXT(",")) == 2 && WorkStation.IsValid())
		{
			WorkAnim = Cast<UAnimSequence>(FSoftObjectPath(Parts[1]).TryLoad());
			WorkSpot = WorkStation->GetActorLocation() + FVector(FCString::Atof(*Offset[0]), FCString::Atof(*Offset[1]), 0.f);
			WorkSpot.Z = Home.Z;
		}
	}
	WalkAnim = Cast<UAnimSequence>(WalkAnimPath.TryLoad());
	if (!WorkAnim)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Forge] Vecino %s sin sitio o animacion de trabajo: se queda atendiendo"), *VillagerId);
		return;
	}
	Routine.Emplace(*Work, GetTypeHash(GetName()), CalmSeconds, WorkAnim->GetPlayLength());
	FQuat Rotation;
	FVector Location;
	ForgeComputeHandGripPose(Body->GetSkeletalMeshAsset(), Rotation, Location);
	ToolPivot->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
	ToolPivot->SetRelativeTransform(FTransform(Rotation, Location));
	ForgeShapeCraftTool(*ToolHandle, *ToolHead, Work->tool == forge::WorkTool::Saw ? EForgeCraftTool::Saw : EForgeCraftTool::Hammer);
	if (Work->tool == forge::WorkTool::Hammer)
	{
		ForgeComputeHandGripPose(Body->GetSkeletalMeshAsset(), Rotation, Location, true);
		LeftTool->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_l"));
		LeftTool->SetRelativeTransform(FTransform(Rotation, Location));
		LeftTool->SetStaticMesh(ForgeFindCraftToolMesh(EForgeCraftTool::Tongs));
	}
}

void AForgeVillager::ShowTool(bool bShow)
{
	ToolHandle->SetVisibility(bShow);
	ToolHead->SetVisibility(bShow);
	LeftTool->SetVisibility(bShow);
}

void AForgeVillager::TickWork(float DeltaSeconds, bool bDisturbed)
{
	const FVector Goal = Routine->atWorkSpot() ? WorkSpot : Home;
	const FVector To = Goal - GetActorLocation();
	const bool bArrived = To.SizeSquared2D() < FMath::Square(1.5);
	const int32 Hits = Routine->update(DeltaSeconds, bDisturbed, bArrived);
	const forge::WorkState State = Routine->state();
	const bool bWalking = !bArrived && (State == forge::WorkState::Going || State == forge::WorkState::Returning);
	if (bWalking)
	{
		SetActorLocation(GetActorLocation() + To.GetClampedToMaxSize2D(WalkSpeed * DeltaSeconds));
		Anim->Play(WalkAnim ? WalkAnim : IdleAnim, 0.f, 0.2f);
	}
	else if (State == forge::WorkState::Working)
	{
		Anim->Play(WorkAnim, 0.f, 0.3f);
	}
	else
	{
		Anim->Play(IdleAnim, 0.f, 0.35f);
	}
	if (State == forge::WorkState::Working && !bWalking)
	{
		Anim->SetTime(static_cast<float>(Routine->cycleTime()));
	}
	ShowTool(Routine->atWorkSpot());
	if (Hits > 0)
	{
		Blows += Hits;
		const FVector Piece = WorkStation.IsValid() ? WorkStation->GetActorLocation() + FVector(0.f, 0.f, 90.f) : GetActorLocation();
		AForgeFeel::Sound(this, forge::villagerWork(GetRole())->sound, Piece, GetDefault<AForgeSoundSpot>()->AmbienceVolume);
		if (WorkStation.IsValid() && WorkStation->GetKind() == forge::CraftStation::Anvil)
		{
			WorkStation->OnHammer();
		}
	}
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
	if (Anim)
	{
		Anim->Advance(DeltaSeconds);
	}
	if (Routine)
	{
		TickWork(DeltaSeconds, !Line.IsEmpty() || (Hero && FVector::Dist2D(Hero->GetActorLocation(), Home) < LookDistance));
		if (Routine->atWorkSpot() || Routine->state() == forge::WorkState::Returning)
		{
			const FVector Goal = Routine->atWorkSpot() ? WorkSpot : Home;
			const bool bThere = FVector::DistSquared2D(Goal, GetActorLocation()) < FMath::Square(1.5);
			if (!bThere)
			{
				Wanted = (Goal - GetActorLocation()).Rotation();  // Mira hacia donde anda
			}
			else if (Routine->atWorkSpot() && WorkStation.IsValid())
			{
				Wanted = (WorkStation->GetActorLocation() - WorkSpot).Rotation();
			}
			Turn->SetWorldRotation(FMath::RInterpTo(Turn->GetComponentRotation(), FRotator(0.f, Wanted.Yaw, 0.f), DeltaSeconds, TurnSpeed * 1.6f));
			return;
		}
	}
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

#include "ForgeBoss.h"

#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "ForgeBossHazards.h"
#include "ForgeCharacter.h"
#include "ForgeDungeonLook.h"
#include "ForgeFeel.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr float HeroRadius = 42.f;
constexpr int32 LandingPieces = 36;

const FLinearColor PlateColor(0.23f, 0.21f, 0.27f);
const FLinearColor ClawColor(0.72f, 0.67f, 0.52f);
const FLinearColor CoreColor(1.f, 0.16f, 0.62f);
const FLinearColor EyeColor(1.f, 0.7f, 0.12f);

std::vector<std::string> SplitCombos(const FString& Text)
{
	std::vector<std::string> Out;
	TArray<FString> Parts;
	Text.ParseIntoArray(Parts, TEXT("|"), true);
	for (const FString& Part : Parts)
	{
		Out.push_back(TCHAR_TO_UTF8(*Part.TrimStartAndEnd().ToUpper()));
	}
	return Out;
}

bool ParsePhase(const FString& Line, forge::BossPhaseConfig& Out)
{
	TArray<FString> Parts;
	Line.ParseIntoArray(Parts, TEXT(":"), false);
	if (Parts.Num() != 6)
	{
		return false;
	}
	Out.from = FCString::Atod(*Parts[0]);
	Out.opener = TCHAR_TO_UTF8(*Parts[1].TrimStartAndEnd().ToUpper());
	Out.patterns = SplitCombos(Parts[2]);
	Out.telegraphScale = FCString::Atod(*Parts[3]);
	Out.recoverScale = FCString::Atod(*Parts[4]);
	Out.speedScale = FCString::Atod(*Parts[5]);
	return Out.from > 0.0 && Out.telegraphScale > 0.0 && Out.speedScale > 0.0 && !Out.patterns.empty();
}
} // namespace

AForgeBoss::AForgeBoss()
{
	// Las cifras de verdad están en DefaultGame.ini; esto solo evita una bestia del tamaño de un saqueador si faltan.
	DisplayName = TEXT("Bestia de la anomalia");
	Faction = TEXT("Larvas");
	MaxHealth = 5200.f;
	BreakMaximum = 420.f;
	Combos = TEXT("NNN|RRN|NRN");
	CapsuleRadius = 130.f;
	CapsuleHalfHeight = 130.f;
	Equipment = {TEXT("Nucleo = Nucleo de anomalia:1:1")};
	GetCharacterMovement()->MaxAcceleration = 4096.f;
	GetCapsuleComponent()->CanCharacterStepUpOn = ECB_No;

	LandingRing = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Caida"));
	LandingRing->SetupAttachment(RootComponent);
	LandingRing->SetUsingAbsoluteLocation(true);
	LandingRing->SetUsingAbsoluteRotation(true);
	LandingRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LandingRing->SetCanEverAffectNavigation(false);
	LandingRing->SetCastShadow(false);
	LandingRing->SetVisibility(false);
}

void AForgeBoss::BeginPlay()
{
	Super::BeginPlay();
	for (UStaticMeshComponent* Unused : {Body.Get(), Head.Get(), Weapon.Get()})
	{
		Unused->SetVisibility(false);
	}
}

void AForgeBoss::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearFight();
	Super::EndPlay(Reason);
}

void AForgeBoss::BuildBrain()
{
	forge::BossConfig C;
	C.maxHealth = MaxHealth;
	C.level = Level;
	C.tier = Tier;
	C.breakConfig = {BreakMaximum, BreakDecayDelay, BreakDecayPerSecond, VulnerableSeconds, BreakResistance};
	C.introSeconds = IntroSeconds;
	C.roarSeconds = RoarSeconds;
	C.parriedStun = ParriedStun;
	C.normal = {NormalTelegraph, NormalDamage, NormalImpact};
	C.fast = {FastTelegraph, FastDamage, FastImpact};
	C.unblockable = {UnblockableTelegraph, UnblockableDamage, UnblockableImpact};
	C.lunge = {ChargeTelegraph, ChargeDamage, ChargeImpact};
	C.slam = {SlamTelegraph, SlamDamage, SlamImpact};
	C.leap = {LeapTelegraph, LeapDamage, LeapImpact};
	C.summonTelegraph = SummonTelegraph;
	C.clawCombos = SplitCombos(Combos);
	C.mixedCombos = SplitCombos(MixedCombos);
	C.strikeGap = StrikeGap;
	C.recoverTime = RecoverTime;
	C.clawRange = AttackRange;
	C.slamRange = SlamRange;
	C.approachTimeout = ApproachTimeout;
	C.lungeSeconds = ChargeSeconds;
	C.lungeStuckSeconds = LungeStuckSeconds;
	C.exposedSeconds = ExposedSeconds;
	C.leapSeconds = LeapSeconds;
	C.leapStuckSeconds = LeapStuckSeconds;
	C.breakBoost = BreakBoost;
	C.breakBoostSeconds = BreakBoostSeconds;
	C.broodSize = BroodSize;
	C.broodMax = BroodMax;
	C.tokenCost = TokenCost;
	C.tokenPatience = TokenPatience;
	if (Phases.Num() == static_cast<int32>(C.phases.size()))
	{
		for (int32 i = 0; i < Phases.Num(); ++i)
		{
			forge::BossPhaseConfig Phase;
			if (ParsePhase(Phases[i], Phase))
			{
				C.phases[i] = Phase;
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("[Jefe] Fase %d mal escrita, se usa la de serie: %s"), i + 1, *Phases[i]);
			}
		}
	}
	else if (Phases.Num() > 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Jefe] Hacen falta 3 lineas Phases y hay %d: se usan las de serie"), Phases.Num());
	}
	Beast = forge::BossBrain(C, 6151ull * static_cast<uint64>(EnemyId) + 29ull);
}

// ---------------------------------------------------------------- Cuerpo

void AForgeBoss::ApplyBodyShape()
{
	GetCapsuleComponent()->SetCapsuleSize(CapsuleRadius, CapsuleHalfHeight);
	Visual->SetRelativeLocation(FVector(RigOffset, 0.f, -CapsuleHalfHeight));
	GetMesh()->SetVisibility(false);

	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	auto Flat = [this, Plain](const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Plain, this);
		Paint->SetVectorParameterValue(TEXT("Color"), Color);
		return Paint;
	};
	Paints = {Flat(BodyColor), Flat(PlateColor), Flat(ClawColor), ForgeDungeonLook::Glow(this, ForgeDungeonLook::Anomaly, 3.f),
		ForgeDungeonLook::Glow(this, CoreColor, 5.f), ForgeDungeonLook::Glow(this, EyeColor, 4.f)};

	// El esqueleto y las piezas de forge::bossJoints / bossParts, tal cual.
	for (const forge::RigJoint& Joint : forge::bossJoints())
	{
		USceneComponent* Bone = NewObject<USceneComponent>(this);
		Bone->SetupAttachment(Bones.Num() == 0 ? Visual.Get() : Bones[static_cast<int32>(Joint.parent)].Get());
		Bone->SetRelativeLocation(FVector(Joint.x, Joint.y, Joint.z));
		Bone->RegisterComponent();
		Bones.Add(Bone);
	}
	UStaticMesh* Shapes[] = {CubeMeshRef, SphereMeshRef, CylinderMeshRef, ConeMeshRef};
	for (const forge::RigPart& Part : forge::bossParts())
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
		Piece->SetupAttachment(Bones[static_cast<int32>(Part.bone)]);
		Piece->SetStaticMesh(Shapes[static_cast<int32>(Part.shape)]);
		Piece->SetMaterial(0, Paints[static_cast<int32>(Part.paint)]);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetRelativeLocationAndRotation(FVector(Part.x, Part.y, Part.z), FRotator(Part.pitch, Part.yaw, Part.roll));
		Piece->SetRelativeScale3D(FVector(Part.sx, Part.sy, Part.sz) / 100.0);
		Piece->RegisterComponent();
	}

	LandingRing->SetStaticMesh(CubeMeshRef);
	LandingRing->SetMaterial(0, ForgeDungeonLook::Glow(this, ForgeBossRing::Hazard, 0.5f));
	ForgeBossRing::Fill(LandingRing, LandingPieces);
	ForgeBossRing::Lay(LandingRing, LeapRadius, 18.f, 4.f);
	Pose = forge::bossPose({});
}

double AForgeBoss::ModeLength() const
{
	switch (Beast.mode())
	{
	case forge::BossMode::Roar: return bIntro ? IntroSeconds : RoarSeconds;
	case forge::BossMode::Follow: return StrikeGap;
	case forge::BossMode::Lunge: return ChargeSeconds;
	case forge::BossMode::Leaping: return LeapSeconds;
	case forge::BossMode::Stuck: return Beast.attack() == forge::BossAttack::Leap ? LeapStuckSeconds : LungeStuckSeconds;
	case forge::BossMode::Exposed: return ExposedSeconds;
	case forge::BossMode::Stunned: return ParriedStun;
	case forge::BossMode::Broken: return VulnerableSeconds;
	default: return 1.0;
	}
}

void AForgeBoss::Animate(float DeltaSeconds)
{
	const float Speed = GetVelocity().Size2D();
	Gait = FMath::Fmod(Gait + Speed * DeltaSeconds / FMath::Max(50.f, StrideLength) * UE_TWO_PI, UE_TWO_PI);
	forge::BossPoseInput In;
	In.mode = Beast.mode();
	In.attack = Beast.attack();
	In.strikeKind = Beast.strikeKind();
	In.strikeIndex = Beast.strikeIndex();
	In.telegraph = Beast.telegraphFraction();
	In.modeTime = Beast.alive() ? Beast.modeTime() : DeadTime;
	In.modeLength = ModeLength();
	In.time = GetWorld()->GetTimeSeconds();
	In.gait = Gait;
	In.speed = FMath::Clamp(Speed / 900.f, 0.f, 1.f);
	// La mezcla solo suaviza los cambios: en el golpe va casi al ritmo de la postura, o llegaría tarde al contacto.
	const bool bSharp = In.telegraph > 0.6 || In.mode == forge::BossMode::Follow || In.mode == forge::BossMode::Leaping || In.mode == forge::BossMode::Stunned;
	Pose = forge::blendPose(Pose, forge::bossPose(In), 1.0 - FMath::Exp(-(bSharp ? 38.0 : 12.0) * DeltaSeconds));
	const auto& Joints = forge::bossJoints();
	for (int32 i = 0; i < Bones.Num(); ++i)
	{
		const forge::BonePose& P = Pose.bones[i];
		Bones[i]->SetRelativeTransform(FTransform(FRotator(P.pitch, P.yaw, P.roll), FVector(Joints[i].x + P.x, Joints[i].y + P.y, Joints[i].z + P.z), FVector(P.scale)));
	}

	// Mismos colores de aviso que los demás enemigos, sin perder del todo el suyo.
	FLinearColor Hide = BodyColor, Plate = PlateColor;
	auto Tint = [&](const FLinearColor& Color, float Share)
	{
		Hide = FMath::Lerp(Hide, Color, Share);
		Plate = FMath::Lerp(Plate, Color, Share * 0.5f);
	};
	if (!Beast.alive())
	{
		Tint(ForgeSignal::Dead, FMath::Clamp(DeadTime, 0.f, 1.f));
	}
	else if (Beast.breakMeter().vulnerable())
	{
		Tint(ForgeSignal::Broken, 0.6f);
	}
	else if (Beast.telegraphing() && Beast.currentUnblockable())
	{
		Tint(ForgeSignal::Unblock, 0.35f + 0.35f * FMath::Sin(static_cast<float>(In.time) * 25.f));
	}
	else if (Beast.telegraphing() && IsCombo())
	{
		Tint(Beast.strikeKind() == 'R' ? ForgeSignal::Fast : ForgeSignal::Warn, 0.85f * FMath::Min(1.f, static_cast<float>(In.telegraph) * 1.5f));
	}
	else if (Beast.mode() == forge::BossMode::Stunned)
	{
		Tint(ForgeSignal::Stun, 0.6f);
	}
	Flash = FMath::Max(0.f, Flash - DeltaSeconds * 7.f);
	Tint(FLinearColor::White, Flash * 0.5f);
	Paints[static_cast<int32>(forge::RigPaint::Hide)]->SetVectorParameterValue(TEXT("Color"), Hide);
	Paints[static_cast<int32>(forge::RigPaint::Plate)]->SetVectorParameterValue(TEXT("Color"), Plate);
	const float Glow = static_cast<float>(Pose.glow) * (1.f + 0.35f * (Beast.phase() - 1));
	Paints[static_cast<int32>(forge::RigPaint::Crystal)]->SetScalarParameterValue(TEXT("Fuerza"), 2.5f * Glow);
	Paints[static_cast<int32>(forge::RigPaint::Core)]->SetScalarParameterValue(TEXT("Fuerza"), 4.f * Glow);
	Paints[static_cast<int32>(forge::RigPaint::Eye)]->SetScalarParameterValue(TEXT("Fuerza"), Beast.alive() ? 4.f : 0.f);

	const bool bLeapComing = Beast.mode() == forge::BossMode::Leaping || (Beast.telegraphing() && Beast.attack() == forge::BossAttack::Leap);
	LandingRing->SetVisibility(bLeapComing && bAimed);
	if (bLeapComing && bAimed)
	{
		LandingRing->SetWorldLocation(FVector(LeapTo.X, LeapTo.Y, FloorZ()));
	}
}

// ---------------------------------------------------------------- Combate

float AForgeBoss::FloorZ() const
{
	return static_cast<float>(Beast.mode() == forge::BossMode::Leaping ? LeapFrom.Z : GetActorLocation().Z) - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
}

void AForgeBoss::Tick(float DeltaSeconds)
{
	ACharacter::Tick(DeltaSeconds);  // El cerebro del enemigo común no interviene
	if (bDormant)
	{
		return;
	}
	if (!Beast.alive())
	{
		UpdateDeath(DeltaSeconds);
		Animate(DeltaSeconds);
		return;
	}
	AForgeCharacter* Hero = Cast<AForgeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	forge::BossPerception Sees;
	Sees.targetValid = bAIEnabled && Hero && !Hero->IsDead();
	Sees.engaged = Hero && Hero->GetDungeonRun().bossEngaged();
	Sees.distance = Hero ? FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) : 1e9;
	Sees.blocked = Beast.mode() == forge::BossMode::Lunge && Beast.modeTime() > 0.15 && GetVelocity().Size2D() < ChargeSpeed * 0.35f;
	Sees.brood = CountBrood();

	const bool bWasLeaping = Beast.mode() == forge::BossMode::Leaping;
	const forge::BossCommand Command = Beast.tick(DeltaSeconds, Sees, HoldsToken());
	UpdateToken(Command.wantsToken, TokenCost);
	if (Beast.telegraphing() && Beast.attack() == forge::BossAttack::Leap)
	{
		if (!bAimed || Beast.telegraphLeft() > AimLockTime)
		{
			AimLeap(Hero);
		}
	}
	else if (Beast.mode() != forge::BossMode::Leaping)
	{
		bAimed = false;
	}
	if (bWasLeaping && Beast.mode() != forge::BossMode::Leaping)
	{
		EndLeap();
	}
	Act(Command, Hero);
	if (Beast.mode() == forge::BossMode::Leaping)
	{
		UpdateLeap();
	}
	else
	{
		UpdateLunge(Hero);
		Move(Command, Hero, DeltaSeconds);
		Turn(Hero, DeltaSeconds);
	}
	UpdatePassThrough(Hero, DeltaSeconds);
	Animate(DeltaSeconds);
	FeelBeast(Hero);
}

void AForgeBoss::FeelBeast(const AForgeCharacter* Hero)
{
	if (!Hero)
	{
		return;
	}
	const FVector Ground(GetActorLocation().X, GetActorLocation().Y, FloorZ() + 5.0);
	// Cuatro zarpas: cada una suena cuando se apoya y donde se apoya.
	const float Speed = static_cast<float>(GetVelocity().Size2D());
	const unsigned Paws = forge::bossFootfalls(LastGait, Gait, FMath::Clamp(Speed / 900.f, 0.f, 1.f));
	LastGait = Gait;
	if (Speed > 60.f && GetCharacterMovement()->IsMovingOnGround())
	{
		const FVector Spots[] = {FVector(110.f, -65.f, 0.f), FVector(110.f, 65.f, 0.f), FVector(-110.f, -60.f, 0.f), FVector(-110.f, 60.f, 0.f)};
		for (int32 i = 0; i < 4; ++i)
		{
			if (Paws & (1u << i))
			{
				const FVector At = Ground + FRotator(0.f, FacingYaw, 0.f).RotateVector(Spots[i]);
				AForgeFeel::Fx(this, "paso_jefe", At, FVector::UpVector, 0.75f);
				// Las traseras, más flojas: el peso lo llevan los brazos.
				AForgeFeel::Sound(this, "jefe_paso", At, (Beast.mode() == forge::BossMode::Lunge ? 0.85f : 0.6f) * (i < 2 ? 1.f : 0.75f), i < 2 ? 1.f : 1.1f);
			}
		}
	}
	if (!Beast.telegraphing())
	{
		bBeastWarned = bBeastWhooshed = false;
		return;
	}
	if (Beast.currentUnblockable() && !bBeastWarned)
	{
		bBeastWarned = true;
		const FVector Eyes = GetActorLocation() + FRotator(0.f, FacingYaw, 0.f).Vector() * 170.f + FVector(0.f, 0.f, 90.f);
		AForgeFeel::Fx(this, "aviso_imparable", Eyes, FVector::UpVector, 1.7f);
		AForgeFeel::Sound(this, "aviso_imparable", Eyes);
		if (Beast.attack() == forge::BossAttack::Lunge)
		{
			AForgeFeel::Voice(this, {"jefe_furia", 1.0, 1.0});  // Va a embestir
		}
	}
	if (Beast.telegraphLeft() <= 0.12 && !bBeastWhooshed)
	{
		bBeastWhooshed = true;
		AForgeFeel::Sound(this, "enemigo_aire_pesado", GetActorLocation(), 1.f, 0.85f);
	}
}

void AForgeBoss::Act(const forge::BossCommand& Command, AForgeCharacter* Hero)
{
	if (Command.event == forge::BossEvent::None || !Hero)
	{
		return;
	}
	const FVector To = Hero->GetActorLocation() - GetActorLocation();
	if (Beast.attack() != forge::BossAttack::None)
	{
		LastAttack = UTF8_TO_TCHAR(forge::bossAttackName(Beast.attack()));
	}
	auto SpawnOnFloor = [this](UClass* Class) -> AActor*
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector At = GetActorLocation();
		AActor* Hazard = GetWorld()->SpawnActor<AActor>(Class, FVector(At.X, At.Y, FloorZ()), FRotator::ZeroRotator, Params);
		Hazards.RemoveAll([](const TWeakObjectPtr<AActor>& Old) { return !Old.IsValid(); });
		Hazards.Add(Hazard);
		return Hazard;
	};
	switch (Command.event)
	{
	case forge::BossEvent::Intro:
	case forge::BossEvent::PhaseChange:
		bIntro = Command.event == forge::BossEvent::Intro;
		Hero->OnBossPhase(this, Beast.phase());
		AForgeFeel::Fx(this, "rugido", GetActorLocation() + FVector(0.f, 0.f, 60.f));
		AForgeFeel::Sound(this, "jefe_rugido", GetActorLocation());
		break;
	case forge::BossEvent::Strike:
	{
		const FVector Facing = FRotator(0.f, FacingYaw, 0.f).Vector();
		const double Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Facing | To.GetSafeNormal2D(), -1.0, 1.0)));
		Hit(Command.strike, To.Size2D() <= AttackReach + HeroRadius && Angle <= AttackHalfAngle && FMath::Abs(To.Z) < 250.0, Hero);
		break;
	}
	case forge::BossEvent::LungeStart:
		// Recta hacia donde mira; el golpe se resuelve al chocar (UpdateLunge).
		LungeStrike = Command.strike;
		ChargeDir = FRotator(0.f, FacingYaw, 0.f).Vector();
		bChargeHit = false;
		SetPassThrough(true);
		LaunchCharacter(ChargeDir * ChargeSpeed, true, false);
		break;
	case forge::BossEvent::Slam:
		Hero->AddCameraShake(0.7f);
		AForgeFeel::Fx(this, "suelo_enemigo", FVector(GetActorLocation().X, GetActorLocation().Y, FloorZ() + 5.0) + FRotator(0.f, FacingYaw, 0.f).Vector() * 120.f, FVector::UpVector, 1.6f);
		AForgeFeel::Sound(this, "enemigo_suelo", GetActorLocation(), 1.1f, 0.85f);
		if (AForgeShockWave* Wave = Cast<AForgeShockWave>(SpawnOnFloor(AForgeShockWave::StaticClass())))
		{
			forge::ShockWaveConfig C;
			C.speed = WaveSpeed;
			C.maxRadius = WaveRadius;
			C.thickness = WaveThickness;
			C.clearHeight = WaveHeight;
			Wave->Launch(this, Hero, MakeAttack(Command.strike), C);
		}
		break;
	case forge::BossEvent::Summon:
		Summon(Command.summon, Hero);
		break;
	case forge::BossEvent::LeapStart:
		if (!bAimed)
		{
			AimLeap(Hero);
		}
		LeapFrom = GetActorLocation();
		SetPassThrough(true);
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
		break;
	case forge::BossEvent::Land:
		Hero->AddCameraShake(1.f);
		AForgeFeel::Fx(this, "suelo_enemigo", FVector(GetActorLocation().X, GetActorLocation().Y, FloorZ() + 5.0), FVector::UpVector, 2.2f);
		AForgeFeel::Sound(this, "jefe_caida", GetActorLocation());
		Hit(Command.strike, To.Size2D() <= LeapRadius && FMath::Abs(To.Z) < 250.0, Hero);
		if (AForgeCracks* Cracks = Cast<AForgeCracks>(SpawnOnFloor(AForgeCracks::StaticClass())))
		{
			forge::CrackConfig C;
			C.count = CrackCount;
			C.length = CrackLength;
			C.width = CrackWidth;
			C.warningSeconds = CrackWarningSeconds;
			C.activeSeconds = CrackSeconds;
			C.damageShare = CrackDamageShare;
			Cracks->Open(Hero, 389ull * static_cast<uint64>(EnemyId) + static_cast<uint64>(GetWorld()->GetTimeSeconds() * 1000.0), C);
		}
		break;
	case forge::BossEvent::None:
		break;
	}
}

void AForgeBoss::Hit(const forge::EnemyStrike& Spec, bool bInReach, AForgeCharacter* Hero)
{
	forge::IncomingAttack Attack = MakeAttack(Spec);
	Attack.inReach = bInReach;
	const forge::BossAttack Doing = Beast.attack();
	const char* Heard = Doing == forge::BossAttack::Lunge ? "cornada" : (Doing == forge::BossAttack::Leap ? "" : "zarpazo");  // El salto ya suena al caer
	Hero->ReceiveEnemyAttack(Attack, this, Heard);
}

void AForgeBoss::UpdateLunge(AForgeCharacter* Hero)
{
	if (Beast.mode() != forge::BossMode::Lunge || bChargeHit || !Hero || Hero->IsDead())
	{
		return;
	}
	const FVector To = Hero->GetActorLocation() - GetActorLocation();
	if (To.Size2D() <= CapsuleRadius + HeroRadius + ChargeHitRadius && (To.GetSafeNormal2D() | ChargeDir) > 0.1 && FMath::Abs(To.Z) < 250.0)
	{
		bChargeHit = true;
		Hit(LungeStrike, true, Hero);
	}
}

// ---------------------------------------------------------------- Movimiento

void AForgeBoss::Move(const forge::BossCommand& Command, const AForgeCharacter* Hero, float DeltaSeconds)
{
	UCharacterMovementComponent* Walk = GetCharacterMovement();
	const float Haste = static_cast<float>(Beast.speedScale());
	const FVector To = Hero ? Hero->GetActorLocation() - GetActorLocation() : FVector::ZeroVector;
	const FVector Dir = To.GetSafeNormal2D();
	const float Dist = static_cast<float>(To.Size2D());
	FVector Want = FVector::ZeroVector;
	float Speed = CircleSpeed * Haste;
	switch (Command.move)
	{
	case forge::BossMove::Approach:
		Want = Dir;
		Speed = RunSpeed * Haste;
		break;
	case forge::BossMove::Circle:
	{
		// Rodea a su distancia; cambia de lado cada poco, y antes si se topa con un muro.
		CircleTimer -= DeltaSeconds;
		const bool bCornered = CircleTimer < CircleSwitchSeconds - 0.6f && GetVelocity().Size2D() < CircleSpeed * 0.25f;
		if (CircleTimer <= 0.f || bCornered)
		{
			CircleSign = -CircleSign;
			CircleTimer = CircleSwitchSeconds;
		}
		Want = FVector(-Dir.Y, Dir.X, 0.0) * CircleSign * 0.8f + Dir * FMath::Clamp((Dist - EngageRange) / 150.f, -1.f, 1.f);
		break;
	}
	case forge::BossMove::StepIn:
		// Entra en el zarpazo hacia donde mira: tras fijar la dirección ya no corrige.
		if (Dist > AttackReach * 0.75f && Beast.telegraphLeft() > 0.1)
		{
			Want = FRotator(0.f, FacingYaw, 0.f).Vector();
			Speed = StepInSpeed * Haste;
		}
		break;
	case forge::BossMove::Lunge:
		Want = ChargeDir;
		Speed = ChargeSpeed;
		break;
	default:
		break;
	}
	Walk->MaxWalkSpeed = Speed;
	if (!Want.IsNearlyZero())
	{
		AddMovementInput(Want.GetClampedToMaxSize(1.0));
	}
}

void AForgeBoss::Turn(const AForgeCharacter* Hero, float DeltaSeconds)
{
	bool bTurn = false;
	switch (Beast.mode())
	{
	case forge::BossMode::Roar:
	case forge::BossMode::Stalk:
	case forge::BossMode::Follow:
		bTurn = true;
		break;
	case forge::BossMode::Telegraph:
		bTurn = Beast.telegraphLeft() > AimLockTime;
		break;
	default:
		break;
	}
	if (bTurn && Hero && !Hero->IsDead())
	{
		const float Want = static_cast<float>((Hero->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation().Yaw);
		FacingYaw = FMath::FixedTurn(FacingYaw, Want, TurnRate * static_cast<float>(Beast.speedScale()) * DeltaSeconds);
	}
	SetActorRotation(FRotator(0.f, FacingYaw, 0.f));
}

void AForgeBoss::AimLeap(const AForgeCharacter* Hero)
{
	if (!Hero)
	{
		return;
	}
	// Cae con las garras sobre el jugador, no con el vientre; si ahí no cabe (muro o columna), algo antes.
	const FVector From = GetActorLocation();
	const FVector To = Hero->GetActorLocation() - From;
	const FVector Dir = To.GetSafeNormal2D();
	const double Far = FMath::Max(0.0, To.Size2D() - 120.0);
	const FCollisionShape Room = FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight - 10.f);
	const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeBossLanding), false, this);
	LeapTo = From;
	for (int32 Step = 10; Step > 0; --Step)
	{
		const FVector At = From + Dir * Far * (Step / 10.0);
		if (!GetWorld()->OverlapAnyTestByObjectType(At + FVector(0.0, 0.0, 15.0), FQuat::Identity, Walls, Room, Params))
		{
			LeapTo = At;
			break;
		}
	}
	bAimed = true;
}

void AForgeBoss::UpdateLeap()
{
	const double T = FMath::Clamp(Beast.modeTime() / FMath::Max(0.05, static_cast<double>(LeapSeconds)), 0.0, 1.0);
	SetActorLocation(FMath::Lerp(LeapFrom, LeapTo, T) + FVector(0.0, 0.0, 4.0 * T * (1.0 - T) * LeapHeight));
}

void AForgeBoss::EndLeap()
{
	SetActorLocation(LeapTo);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

void AForgeBoss::SetPassThrough(bool bPass)
{
	bPassThrough = bPass;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, bPass ? ECR_Ignore : ECR_Block);
}

void AForgeBoss::UpdatePassThrough(AForgeCharacter* Hero, float DeltaSeconds)
{
	// Embistiendo o cayendo atraviesa al jugador; después lo aparta antes de volver a ser sólida, para no encerrarlo.
	if (!bPassThrough || Beast.mode() == forge::BossMode::Lunge || Beast.mode() == forge::BossMode::Leaping)
	{
		return;
	}
	if (Hero)
	{
		const FVector To = Hero->GetActorLocation() - GetActorLocation();
		const double Missing = CapsuleRadius + HeroRadius + 3.0 - To.Size2D();
		if (Missing > 0.0 && FMath::Abs(To.Z) < CapsuleHalfHeight + 100.0)
		{
			const FVector Away = To.Size2D() > 1.0 ? To.GetSafeNormal2D() : FRotator(0.f, FacingYaw, 0.f).Vector();
			Hero->AddActorWorldOffset(Away * FMath::Min(Missing, 900.0 * DeltaSeconds), true);
			return;
		}
	}
	SetPassThrough(false);
}

// ---------------------------------------------------------------- Camada

int32 AForgeBoss::CountBrood()
{
	int32 Alive = 0;
	for (int32 i = Brood.Num() - 1; i >= 0; --i)
	{
		AForgeLarva* Larva = Brood[i].Get();
		if (Larva && Larva->IsAlive())
		{
			++Alive;
		}
		else if (!Larva || Larva->IsHidden())
		{
			// Las muertas se ocultan solas al poco; aquí ya no reaparecen.
			if (Larva)
			{
				Larva->Destroy();
			}
			Brood.RemoveAtSwap(i);
		}
	}
	return Alive;
}

void AForgeBoss::Summon(int32 Count, AForgeCharacter* Hero)
{
	const float Half = GetDefault<AForgeLarva>()->CapsuleHalfHeight;
	const FCollisionShape Room = FCollisionShape::MakeSphere(Half);
	const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeBossBrood), false, this);
	for (int32 i = 0; i < Count; ++i)
	{
		// En abanico a su alrededor; junto a un muro, más pegadas.
		const FVector Out = FRotator(0.f, FacingYaw + 360.f * (i + 0.5f) / Count, 0.f).Vector();
		FVector At = GetActorLocation();
		At.Z = FloorZ() + Half + 5.f;
		for (const float Radius : {300.f, 230.f, 180.f})
		{
			const FVector Try = At + Out * Radius;
			if (!GetWorld()->OverlapAnyTestByObjectType(Try + FVector(0.f, 0.f, 5.f), FQuat::Identity, Walls, Room, Params))
			{
				At = Try;
				break;
			}
		}
		const FTransform Where(Out.Rotation(), At);
		AForgeLarva* Larva = GetWorld()->SpawnActorDeferred<AForgeLarva>(AForgeLarva::StaticClass(), Where, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Larva)
		{
			continue;
		}
		Larva->Level = Level;
		Larva->Equipment.Reset();  // Sin botín: si no, alargar el combate daría esquirlas sin fin
		Larva->DropCount = 0;
		Larva->SetManagedRespawn(true);
		Larva->FinishSpawning(Where);
		Larva->SetAIEnabled(bAIEnabled);
		Larva->AlertFromAlly();
		Brood.Add(Larva);
	}
}

void AForgeBoss::ClearFight()
{
	for (const TWeakObjectPtr<AForgeLarva>& Larva : Brood)
	{
		if (Larva.IsValid())
		{
			Larva->Destroy();
		}
	}
	Brood.Reset();
	for (const TWeakObjectPtr<AActor>& Hazard : Hazards)
	{
		if (Hazard.IsValid())
		{
			Hazard->Destroy();
		}
	}
	Hazards.Reset();
}

// ---------------------------------------------------------------- Golpes recibidos y vida

void AForgeBoss::ReceiveHit(const forge::HitOutcome& Outcome, const FVector& FromDirection)
{
	const forge::BossHitReaction R = Beast.receiveHit(Outcome.damage, Outcome.impact, Outcome.finisher, Outcome.releases);
	Flash = Outcome.finisher || Outcome.weakPoint ? 1.f : 0.6f;
	if (R.died)
	{
		ClearFight();
		SetPassThrough(false);
		if (AForgeCharacter* Hero = Cast<AForgeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			Hero->OnBossDefeated(this);
			AForgeFeel::Fx(this, "rugido", GetActorLocation());
			AForgeFeel::Sound(this, "jefe_rugido", GetActorLocation(), 0.9f, 0.72f);
		}
		Die();
	}
}

void AForgeBoss::ReceiveParry(double BreakImpact, const FVector& FromDirection)
{
	Beast.receiveParry(BreakImpact);
	Flash = 1.f;
}

void AForgeBoss::Respawn()
{
	ClearFight();
	Super::Respawn();
	Weapon->SetVisibility(false);
	Beast.reset();
	SetPassThrough(false);
	bAimed = false;
	LastAttack.Reset();
	Flash = 0.f;
	Pose = forge::bossPose({});
}

void AForgeBoss::SetDormant(bool bInDormant)
{
	if (bInDormant)
	{
		ClearFight();
	}
	Super::SetDormant(bInDormant);
}

// ---------------------------------------------------------------- Textos

FString AForgeBoss::GetDebugState() const
{
	return FString::Printf(TEXT("fase %d  %s  %s%s"), Beast.phase(), UTF8_TO_TCHAR(forge::bossModeName(Beast.mode())),
		UTF8_TO_TCHAR(forge::bossAttackName(Beast.attack())), HoldsToken() ? TEXT("  [FICHA]") : TEXT(""));
}

FString AForgeBoss::GetAdvice() const
{
	switch (Beast.mode())
	{
	case forge::BossMode::Telegraph:
		switch (Beast.attack())
		{
		case forge::BossAttack::Lunge: return TEXT("<< EMBESTIDA: A UN LADO >>");
		case forge::BossAttack::Slam: return TEXT("<< ONDA: SALTA >>");
		case forge::BossAttack::Leap: return TEXT("<< SALTO: SAL DEL CIRCULO >>");
		case forge::BossAttack::Summon: return TEXT("Invoca a su camada");
		default: return Beast.currentUnblockable() ? TEXT("<< IMPARABLE: ESQUIVA >>") : (Beast.strikeKind() == 'R' ? TEXT("! !") : TEXT("!"));
		}
	case forge::BossMode::Stuck: return TEXT("CLAVADA: castiga");
	case forge::BossMode::Exposed: return TEXT("NUCLEO EXPUESTO: golpea");
	case forge::BossMode::Broken: return TEXT("VULNERABLE: remata");
	default: return FString();
	}
}

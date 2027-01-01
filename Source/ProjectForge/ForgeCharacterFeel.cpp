// Efectos y sonidos del personaje: qué se ve y qué se oye en cada golpe dado o recibido, esquiva, habilidad y paso.
// Qué efecto y qué sonido toca lo decide el núcleo (forge/Feel.h); aquí solo se coloca en el cuerpo y en la cámara.
// Es puro aspecto: nada de este archivo cambia daño, tiempos ni reglas.
#include "ForgeCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "ForgeCombatant.h"
#include "ForgeFeel.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
const FLinearColor FlowColor(0.10f, 0.72f, 1.f);
const FLinearColor GoldColor(1.f, 0.66f, 0.14f);
const FLinearColor VoltColor(1.f, 0.50f, 0.05f);
const FLinearColor DodgeColor(0.25f, 1.f, 0.45f);
constexpr float WhooshLead = 0.07f;   // s antes del impacto en que suena el silbido
const TCHAR* const StrikeBones[] = {TEXT("hand_r"), TEXT("hand_l"), TEXT("foot_r"), TEXT("foot_l")};
} // namespace

FVector AForgeCharacter::FeelFeet() const
{
	return GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

FVector AForgeCharacter::FeelBone(const TCHAR* Bone) const
{
	const FName Name(Bone);
	return GetMesh()->DoesSocketExist(Name) ? GetMesh()->GetSocketLocation(Name) : GetActorLocation() + GetActorForwardVector() * 45.f + FVector(0.f, 0.f, 30.f);
}

void AForgeCharacter::KickCamera(const FVector& Direction, float Centimeters)
{
	const AForgeFeel* Feel = AForgeFeel::Get(this);
	if (!Feel || Feel->CameraKick <= 0.f || Centimeters <= 0.f)
	{
		return;
	}
	const FVector Local = FollowCamera->GetComponentQuat().UnrotateVector(Direction.GetSafeNormal());
	ShakeAxis = FVector2D(Local.Y, Local.Z);
	ShakeAxisFrame = GFrameCounter;
	const FVector Kick = Local * FVector(0.7f, 1.f, 1.f) * Centimeters * Feel->CameraKick;
	if (Kick.SizeSquared() > CameraKickOffset.SizeSquared())
	{
		CameraKickOffset = Kick;  // El más fuerte manda: dos golpes a la vez no se suman
	}
}

// ---------------------------------------------------------------- Golpes dados

void AForgeCharacter::FeelImpact(AActor* Victim, const forge::AttackAction& Hit, const forge::HitOutcome& Outcome, const FVector& Direction, bool bFromProjectile)
{
	const AForgeFeel* Feel = AForgeFeel::Get(this);
	const IForgeCombatant* Target = Cast<IForgeCombatant>(Victim);
	if (!Feel || !Target || !FeelsFists())
	{
		return;
	}
	// Golpes seguidos: el tono sube mientras no pase más de un segundo y pico sin acertar.
	const double Now = GetWorld()->GetRealTimeSeconds();
	const bool bSameFrame = FeelFrame == GFrameCounter;
	FeelHitsThisFrame = bSameFrame ? FeelHitsThisFrame + 1 : 1;
	FeelFrame = GFrameCounter;
	if (!bSameFrame)
	{
		FeelChain = Now - LastFeelHit < 1.3 ? FeelChain + 1 : 0;
		LastFeelHit = Now;
	}

	forge::ImpactInput In;
	In.action = Hit.id;
	In.impact = Hit.impact / FMath::Max(0.1, ActiveWeapon.impact);
	In.critical = Outcome.critical;
	In.finisher = Outcome.finisher;
	In.brokeGuard = Outcome.brokeGuard;
	In.counter = Outcome.counter;
	In.killed = !Target->IsAlive();
	In.chain = FeelChain;
	In.material = Target->GetHitMaterial();
	In.burst = bChanneling || Hit.hits > 1;
	forge::ImpactFeel Out = forge::impactFeel(In, Feel->GetTiers());
	if (bFromProjectile)
	{
		Out.effects.front() = "onda_choque";
		Out.sounds.front() = {"onda_choque", 1.0, 1.0};
		Out.kick *= 0.4;
		Out.fovPunch *= 0.4;
	}

	// Punto de contacto: el puño o el pie más metido en el enemigo; en giros y ondas, la superficie de su cuerpo.
	const FVector Center = Victim->GetActorLocation();
	const FVector ToHero = (GetActorLocation() - Center).GetSafeNormal2D();
	const float Bulk = 32.f + Target->GetBulk(GetActorLocation());
	FVector Contact = Center + ToHero * Bulk + FVector(0.f, 0.f, 25.f);
	if (!bFromProjectile && UsesWeaponHitbox())
	{
		float Best = FMath::Square(Bulk + 75.f);
		for (const TCHAR* Bone : StrikeBones)
		{
			const FVector At = FeelBone(Bone);
			const float Dist = static_cast<float>(FVector::DistSquared2D(At, Center));
			if (Dist < Best)
			{
				Best = Dist;
				Contact = At + GetActorForwardVector() * 14.f;
			}
		}
	}
	else
	{
		Contact.Z = FMath::Clamp(GetActorLocation().Z + 20.f, Center.Z - 60.f, Center.Z + 60.f);
	}
	const forge::FxVec Local = forge::strikeAxis(Hit.id);
	const FVector Axis = bFromProjectile ? Direction : GetActorRotation().RotateVector(FVector(Local.x, Local.y, Local.z));

	// Un giro que toca a muchos a la vez no los suma todos a pleno volumen ni llena la pantalla.
	const float Share = FeelHitsThisFrame == 1 ? 1.f : 0.75f;
	for (const std::string& Id : Out.effects)
	{
		AForgeFeel::Fx(this, Id, Contact, Axis, static_cast<float>(Out.scale) * Share);
	}
	if (Out.bolt > 0.0 && FeelHitsThisFrame <= 2)
	{
		AForgeFeel::Lightning(this, Contact, Axis, static_cast<float>(Out.bolt));
	}
	if (FeelHitsThisFrame <= 3)
	{
		for (const forge::SoundPlay& Play : Out.sounds)
		{
			AForgeFeel::Sound(this, Play.id, Contact, static_cast<float>(Play.volume) * (FeelHitsThisFrame == 1 ? 1.f : 0.45f), static_cast<float>(Play.pitch));
		}
	}
	AForgeFeel::Flash(this, Victim, static_cast<float>(Out.flash));
	KickCamera(Axis, static_cast<float>(Out.kick));
	FovPunchLeft = FMath::Max(FovPunchLeft, static_cast<float>(Out.fovPunch) * Feel->FovPunch);
}

void AForgeCharacter::FeelRelease()
{
	if (!FeelsFists())
	{
		return;
	}
	const forge::ReleaseFeel Out = forge::releaseFeel(CurrentAttack.id, FeelChargeDone);
	const FVector Forward = GetActorForwardVector();
	AForgeFeel::Fx(this, Out.groundEffect, FeelFeet() + Forward * 55.f + FVector(0.f, 0.f, 4.f), FVector::UpVector, 0.8f + 0.4f * FeelChargeDone);
	// Las palmas y las ondas salen de las manos; los giros, del cuerpo.
	const bool bHands = Out.bodyEffect == "palma" || Out.bodyEffect == "onda_lanzar";
	AForgeFeel::Fx(this, Out.bodyEffect, bHands ? (FeelBone(TEXT("hand_r")) + FeelBone(TEXT("hand_l"))) * 0.5f + Forward * 25.f : GetActorLocation(), Forward);
	AForgeFeel::Sound(this, Out.sound, GetActorLocation(), 0.8f + 0.2f * FeelChargeDone);
	ShakeStrength = FMath::Max(ShakeStrength, static_cast<float>(Out.shake) * CameraShakeScale);
}

void AForgeCharacter::FeelDash(const FVector& Direction, bool bStrike)
{
	if (bStrike && !FeelsFists())
	{
		return;
	}
	AForgeFeel::Fx(this, bStrike ? "embestida" : "esquiva", GetActorLocation(), Direction);
	AForgeFeel::Sound(this, bStrike ? "embestida" : "esquiva", GetActorLocation());
}

void AForgeCharacter::FeelStance()
{
	if (FeelsFists())
	{
		AForgeFeel::Fx(this, "postura", FeelFeet() + FVector(0.f, 0.f, 4.f));
		AForgeFeel::Sound(this, "postura", GetActorLocation());
	}
}

// ---------------------------------------------------------------- Golpes recibidos

void AForgeCharacter::FeelDefense(const forge::DefenseOutcome& Out, double Taken, const FVector& Away, AActor* From, const std::string& HitSound)
{
	const AForgeFeel* Feel = AForgeFeel::Get(this);
	if (!Feel || Out.result == forge::DefenseResult::Missed)
	{
		return;
	}
	const forge::DefenseFeel Look = forge::defenseFeel(Out.result, Out.guardBroken && !bChanneling, Taken / FMath::Max(1.0, GetMaxHealth()));
	const bool bHurt = Out.result == forge::DefenseResult::Hit || Out.guardBroken;
	const bool bDodge = Out.result == forge::DefenseResult::PerfectDodge;
	// Parando, las chispas saltan delante de los puños y hacia el atacante; encajando, salen por la espalda.
	const FVector At = bDodge ? GetActorLocation() : GetActorLocation() - Away * (bHurt ? 18.f : 52.f) + FVector(0.f, 0.f, 32.f);
	AForgeFeel::Fx(this, Look.effect, At, bHurt ? Away : -Away);
	AForgeFeel::Sound(this, Look.sound, At);
	KickCamera(Away, static_cast<float>(Look.kick));
	HurtGlow = FMath::Max(HurtGlow, static_cast<float>(Look.hurt));
	if (Look.freeze > 0.0)
	{
		StartHitstop(static_cast<float>(Look.freeze) * HitstopScale, From);
	}
	if (bHurt)
	{
		AForgeFeel::Sound(this, HitSound, At);
		AForgeFeel::Flash(this, this, 0.6f, FLinearColor(1.f, 0.12f, 0.1f));
	}
	switch (Out.result)
	{
	case forge::DefenseResult::PerfectDodge:
		AuraPulse = 1.3f;
		AuraTint = DodgeColor;
		FovPunchLeft = FMath::Max(FovPunchLeft, 3.f * Feel->FovPunch);
		break;
	case forge::DefenseResult::PerfectBlock:
	case forge::DefenseResult::Parried:
		AuraPulse = 1.f;
		AuraTint = GoldColor;
		FovPunchLeft = FMath::Max(FovPunchLeft, 2.5f * Feel->FovPunch);
		break;
	default:
		break;
	}
}

void AForgeCharacter::FeelHurt(double Severity, const FVector& Away)
{
	// Trampas y grietas: sin atacante al que frenar.
	const forge::DefenseFeel Look = forge::defenseFeel(forge::DefenseResult::Hit, false, Severity);
	AForgeFeel::Fx(this, Look.effect, GetActorLocation(), Away.IsNearlyZero() ? FVector::UpVector : Away);
	AForgeFeel::Sound(this, Look.sound, GetActorLocation());
	KickCamera(Away, static_cast<float>(Look.kick));
	HurtGlow = FMath::Max(HurtGlow, static_cast<float>(Look.hurt));
}

// ---------------------------------------------------------------- Cada fotograma

void AForgeCharacter::UpdateFeel(float DeltaSeconds)
{
	if (!AForgeFeel::Get(this))
	{
		return;
	}
	FeelCharge();
	FeelTrails();
	FeelAura(DeltaSeconds);
	FeelSteps(DeltaSeconds);

	// Silbido del golpe justo antes de llegar.
	if (MoveState == EForgeMoveState::Attacking && FeelsFists() && WhooshesDone <= HitsDone)
	{
		const float Next = bChanneling ? static_cast<float>(ChannelRunState.timeToNextHit())
			: static_cast<float>(CurrentAttack.windup + HitsDone * CurrentAttack.hitInterval) - AttackElapsed;
		if (Next <= WhooshLead && (bChanneling || HitsDone < FMath::Max(1, CurrentAttack.hits)))
		{
			WhooshesDone = HitsDone + 1;
			AForgeFeel::Sound(this, forge::whooshFor(CurrentAttack.impact / FMath::Max(0.1, ActiveWeapon.impact)),
				GetActorLocation() + GetActorForwardVector() * 40.f, bChanneling ? 0.6f : 1.f, 1.f + (bChanneling ? 0.012f * HitsDone : 0.f));
		}
	}
}

void AForgeCharacter::FeelCharge()
{
	UAnimSequence* Pose = nullptr;
	float PoseTime = 0.f;
	const float Charge = GetChargeFraction();
	const bool bCharging = !IsDead() && FeelsFists() && Charge > 0.f && DrinkLeft <= 0.f && GetChargePose(Pose, PoseTime);
	if (!bCharging)
	{
		if (bChargeSounding && IsValid(ChargeSound))
		{
			ChargeSound->FadeOut(0.06f, 0.f);
		}
		ChargeSound = nullptr;
		bChargeSounding = false;
		bChargeReady = false;
		return;
	}
	const FVector Fist = FeelBone(TEXT("hand_r"));
	if (!bChargeSounding)
	{
		// La subida dura 1,2 s: se estira o encoge para acabar justo con la carga completa.
		bChargeSounding = true;
		ChargeMoteTimer = 0.f;
		const float Seconds = static_cast<float>(Moveset.charge.fullCharge - Moveset.charge.minHold);
		ChargeSound = AForgeFeel::Sound(this, "carga", GetActorLocation(), 1.f, FMath::Clamp(1.2f / FMath::Max(0.2f, Seconds), 0.5f, 2.f));
	}
	ChargeMoteTimer -= GetWorld()->GetDeltaSeconds();
	if (ChargeMoteTimer <= 0.f)
	{
		ChargeMoteTimer = FMath::Lerp(0.09f, 0.035f, Charge);
		AForgeFeel::Fx(this, "carga_brasas", Fist, FVector::UpVector, 0.7f + 0.5f * Charge);
	}
	if (Charge >= 1.f && !bChargeReady)
	{
		bChargeReady = true;
		AuraPulse = 1.f;
		AForgeFeel::Fx(this, "carga_lista", Fist, GetActorForwardVector());
		AForgeFeel::Sound(this, "carga_lista", GetActorLocation());
	}
}

void AForgeCharacter::FeelTrails()
{
	const bool bStriking = FeelsFists() && !IsDead() && (MoveState == EForgeMoveState::Attacking || (MoveState == EForgeMoveState::Dodging && bDashStrikePending));
	const float Delta = GetWorld()->GetDeltaSeconds() * CustomTimeDilation;
	if (!bStriking || Delta <= KINDA_SMALL_NUMBER || !GetMesh()->GetSkeletalMeshAsset())
	{
		TrailPoints.Reset();
		return;
	}
	const bool bFirst = TrailPoints.Num() != UE_ARRAY_COUNT(StrikeBones);
	if (bFirst)
	{
		TrailPoints.SetNumZeroed(UE_ARRAY_COUNT(StrikeBones));
	}
	const forge::ImpactInput In{CurrentAttack.id, CurrentAttack.impact / FMath::Max(0.1, ActiveWeapon.impact)};
	const bool bHeavy = forge::impactTier(In) >= forge::ImpactTier::Heavy;
	const bool bLightning = forge::isLightning(CurrentAttack.id);
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(StrikeBones)); ++i)
	{
		const FVector At = FeelBone(StrikeBones[i]);
		const FVector From = bFirst ? At : TrailPoints[i];
		TrailPoints[i] = At;
		// Solo lo que de verdad golpea: rápido respecto al cuerpo (los pies al andar también se mueven).
		const float Speed = static_cast<float>(((At - From) / Delta - GetVelocity()).Size());
		const float Slow = i < 2 ? 330.f : 620.f;
		if (Speed < Slow || FVector::DistSquared(At, From) > FMath::Square(160.0))
		{
			continue;
		}
		const float Force = FMath::Clamp((Speed - Slow) / 700.f, 0.25f, 1.f);
		AForgeFeel::Trail(this, From, At, (bHeavy ? 26.f : 16.f) * (0.6f + 0.4f * Force), bHeavy ? 0.24f : 0.16f,
			bLightning ? VoltColor : FMath::Lerp(FlowColor, GoldColor, bHeavy ? FeelChargeDone : 0.f), (bHeavy ? 3.2f : 2.2f) * Force);
	}
}

void AForgeCharacter::FeelAura(float DeltaSeconds)
{
	const AForgeFeel* Feel = AForgeFeel::Get(this);
	if (!Feel->GetAuraMaterial() || !GetMesh()->GetSkeletalMeshAsset())
	{
		return;
	}
	// El destello de un acierto (parry, esquiva perfecta) se apaga solo; cargar, la postura y la Ráfaga la mantienen.
	AuraPulse = FMath::Max(0.f, AuraPulse - DeltaSeconds * 2.6f);
	float Want = 0.f;
	FLinearColor Tint = AuraPulse > 0.05f ? AuraTint : FlowColor;
	if (!IsDead() && FeelsFists())
	{
		if (bChargeSounding)
		{
			Want = 0.15f + 0.65f * GetChargeFraction();
			Tint = FMath::Lerp(FlowColor, GoldColor, bChargeReady ? 1.f : 0.f);
		}
		else if (MoveState == EForgeMoveState::Stance)
		{
			Want = 0.55f;
		}
		else if (bChanneling && ChannelAbility)
		{
			Want = 0.25f + 0.6f * FMath::Clamp(static_cast<float>(ChannelRunState.elapsed()) / 4.f, 0.f, 1.f);
		}
		else if (UltimateLeft > 0.f)
		{
			Want = 1.f;
		}
	}
	AuraLevel = FMath::FInterpTo(AuraLevel, Want, DeltaSeconds, 12.f);
	const float Power = FMath::Max(AuraLevel, AuraPulse) * Feel->AuraStrength;
	if (Power <= 0.02f)
	{
		if (AuraPaint && GetMesh()->GetOverlayMaterial() == AuraPaint.Get())
		{
			GetMesh()->SetOverlayMaterial(nullptr);
		}
		return;
	}
	if (!AuraPaint)
	{
		AuraPaint = UMaterialInstanceDynamic::Create(Feel->GetAuraMaterial(), this);
	}
	AuraPaint->SetVectorParameterValue(TEXT("Color"), Tint * 1.8f);
	AuraPaint->SetScalarParameterValue(TEXT("Fuerza"), Power);
	if (!GetMesh()->GetOverlayMaterial())
	{
		GetMesh()->SetOverlayMaterial(AuraPaint);  // El destello rojo de un golpe recibido tiene prioridad
	}
}

void AForgeCharacter::FeelSteps(float DeltaSeconds)
{
	AForgeFeel* Feel = AForgeFeel::Get(this);
	const float Speed = static_cast<float>(GetVelocity().Size2D());
	const bool bGrounded = GetCharacterMovement()->IsMovingOnGround() && !IsDead() && MoveState != EForgeMoveState::Dodging;
	const TCHAR* const Feet[] = {TEXT("foot_l"), TEXT("foot_r")};
	for (int32 i = 0; i < 2; ++i)
	{
		if (!bGrounded || !GetMesh()->DoesSocketExist(FName(Feet[i])))
		{
			Footfalls[i].reset();
			continue;
		}
		const FVector At = GetMesh()->GetSocketLocation(FName(Feet[i]));
		const bool bDown = Footfalls[i].tick(DeltaSeconds, At.Z - FeelFeet().Z);
		// Golpeando también se pisa, pero solo si el paso se nota.
		if (bDown && Speed > (MoveState == EForgeMoveState::Attacking ? 25.f : 60.f))
		{
			const float Effort = FMath::GetMappedRangeValueClamped(FVector2f(150.f, SprintSpeed), FVector2f(0.55f, 1.25f), Speed);
			Feel->Step(FVector(At.X, At.Y, FeelFeet().Z + 45.f), this, Effort, 0.7f + 0.3f * Effort);
		}
	}
}

// ---------------------------------------------------------------- Consola

void AForgeCharacter::ForgeEfecto(const FString& Id, float Segundo)
{
	AForgeFeel* Feel = AForgeFeel::Get(this);
	const std::string Name = TCHAR_TO_UTF8(*Id.ToLower());
	if (!Feel || !forge::findFx(Name))
	{
		FString All;
		for (const forge::FxRecipe& Recipe : forge::fxCatalog())
		{
			All += FString(UTF8_TO_TCHAR(Recipe.id.c_str())) + TEXT(" ");
		}
		GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Orange, TEXT("Efectos: ") + All);
		return;
	}
	// Delante del personaje, a la altura del pecho; los de suelo, a los pies.
	const bool bFloor = Name.rfind("paso", 0) == 0 || Name == "pisoton" || Name == "suelo_roto" || Name == "suelo_enemigo" || Name == "aterrizaje" || Name == "postura";
	const FVector At = (bFloor ? FeelFeet() + FVector(0.f, 0.f, 4.f) : GetActorLocation() + FVector(0.f, 0.f, 30.f)) + GetActorForwardVector() * 130.f;
	Feel->Freeze(Name, At, bFloor ? FVector::UpVector : GetActorForwardVector(), Segundo);
}

void AForgeCharacter::ForgeSonido(const FString& Id)
{
	const AForgeFeel* Feel = AForgeFeel::Get(this);
	const std::string Name = TCHAR_TO_UTF8(*Id.ToLower());
	if (Feel && Feel->KnowsSound(Name))
	{
		AForgeFeel::Sound(this, Name, GetActorLocation());
		return;
	}
	FString All;
	for (const forge::SoundCue& Cue : forge::soundCatalog())
	{
		All += FString(UTF8_TO_TCHAR(Cue.id.c_str())) + TEXT(" ");
	}
	GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Orange, FString::Printf(TEXT("%d sonidos cargados: %s"), Feel ? Feel->CountSounds() : 0, *All));
}

void AForgeCharacter::ForgeEfectos(int32 Activos)
{
	if (AForgeFeel* Feel = AForgeFeel::Get(this))
	{
		Feel->SetVisuals(Activos != 0);
	}
}

void AForgeCharacter::ForgeVolumen(float Volumen)
{
	if (AForgeFeel* Feel = AForgeFeel::Get(this))
	{
		Feel->SoundVolume = FMath::Clamp(Volumen, 0.f, 2.f);
	}
}

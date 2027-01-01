// Golpes del personaje (hito 3): combo ligero, golpe cargado, impacto, ruptura, remate,
// micro-pausa, sacudida de cámara, XP, métricas y panel de pruebas.
#include "ForgeCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "ForgeFeel.h"
#include "ForgeHUD.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ForgeCombatant.h"

namespace
{
const FName ForgeSlot(TEXT("DefaultSlot"));

FString Normalize(const FString& In)
{
	FString Out = In.ToLower();
	Out.ReplaceInline(TEXT("á"), TEXT("a"));
	Out.ReplaceInline(TEXT("é"), TEXT("e"));
	Out.ReplaceInline(TEXT("í"), TEXT("i"));
	Out.ReplaceInline(TEXT("ó"), TEXT("o"));
	Out.ReplaceInline(TEXT("ú"), TEXT("u"));
	Out.ReplaceInline(TEXT(" "), TEXT(""));
	return Out;
}
} // namespace

double AForgeCharacter::SessionTime() const
{
	return GetWorld() ? GetWorld()->GetRealTimeSeconds() - SessionStartRealTime : 0.0;
}

double AForgeCharacter::GetMeleeDamage() const
{
	return forge::meleeDamage(ProgressionModel, ActiveWeapon.profile, AttributeSettings).value();
}

float AForgeCharacter::GetChargeFraction() const
{
	if (!bAttackHeld || AttackHeldTime < Moveset.charge.minHold)
	{
		return 0.f;
	}
	return FMath::Max(0.01f, static_cast<float>(forge::chargeFraction(Moveset.charge, AttackHeldTime)));
}

forge::LowReachConfig AForgeCharacter::GetLowReachConfig() const
{
	forge::LowReachConfig Settings;
	Settings.lowTop = LowReachTop;
	Settings.aimShare = LowReachAim;
	Settings.dropMax = LowReachMaxDrop;
	Settings.bendMax = LowReachMaxBend;
	Settings.shiftShare = LowReachShift;
	Settings.hipMin = LowReachMinHip;
	Settings.armShare = LowReachArm;
	Settings.downBend = LowReachDownBend;
	Settings.downHip = LowReachDownHip;
	Settings.downClose = LowReachDownClose;
	Settings.downCloseMax = LowReachDownCloseMax;
	Settings.upMax = LowReachUpMax;
	return Settings;
}

float AForgeCharacter::GetLowCloser(const AActor* Target) const
{
	if (LowReachTop <= 0.f || !Target || ActiveFamily != forge::WeaponFamily::Gauntlets || !GetCharacterMovement()->IsMovingOnGround())
	{
		return 0.f;
	}
	float Radius = 0.f, HalfHeight = 0.f;
	Target->GetSimpleCollisionCylinder(Radius, HalfHeight);
	const double Middle = Target->GetActorLocation().Z - FeelFeet().Z;
	// Un animal que mira cuesta arriba ya te acerca el morro: con el acercamiento entero te meterías en él.
	const IForgeCombatant* Combatant = Cast<IForgeCombatant>(Target);
	const float Share = Combatant && Combatant->GetBulk(GetActorLocation()) > 0.f ? LowReachDownCloseLong : 1.f;
	return static_cast<float>(forge::lowCloser(Middle - HalfHeight, Middle + HalfHeight, GetLowReachConfig())) * Share;
}

bool AForgeCharacter::GetLowReach(forge::LowReach& Out) const
{
	// El combo, el golpe cargado, el contraataque y la Ráfaga con su remate; las demás habilidades tienen su propia postura.
	const AActor* Target = AttackTarget.Get();
	if (LowReachTop <= 0.f || !Target || MoveState != EForgeMoveState::Attacking || ActiveFamily != forge::WeaponFamily::Gauntlets ||
		(CurrentAbility && !bChanneling && CurrentAttack.id != CurrentAbility->channel.finisher.id) || DistanceTo2D(Target) > LowReachRange)
	{
		return false;
	}
	const float LastHit = static_cast<float>(CurrentAttack.windup + FMath::Max(0, CurrentAttack.hits - 1) * CurrentAttack.hitInterval);
	if (!bChanneling && AttackElapsed > LastHit + HitboxTrailSeconds)
	{
		return false;  // Ya ha golpeado: se incorpora durante la recuperación
	}
	float Radius = 0.f, HalfHeight = 0.f;
	Target->GetSimpleCollisionCylinder(Radius, HalfHeight);
	const double Middle = Target->GetActorLocation().Z - FeelFeet().Z;
	const IForgeCombatant* Combatant = Cast<IForgeCombatant>(Target);
	forge::LowReachConfig Settings = GetLowReachConfig();
	const ACharacter* Body = Cast<ACharacter>(Target);
	if (!GetCharacterMovement()->IsMovingOnGround() || (Body && !Body->GetCharacterMovement()->IsMovingOnGround()))
	{
		Settings.upMax = 0.0;  // Subir el puño es para las cuestas: a uno lanzado al aire se le da como siempre
	}
	Out = forge::lowReach(Middle - HalfHeight, Middle + HalfHeight, Settings, Combatant ? Combatant->GetAimHeight(GetActorLocation()) : 0.0);
	return Out.active;
}

bool AForgeCharacter::GetChargePose(UAnimSequence*& OutAnim, float& OutTime) const
{
	OutAnim = nullptr;
	OutTime = 0.f;
	// Beber una poción o comer (hito 11): la mano izquierda se lleva a la boca mientras se sigue andando.
	if (DrinkLeft > 0.f)
	{
		OutAnim = NamedAnim(TEXT("beber"));
		OutTime = OutAnim ? GetDrinkFraction() * OutAnim->GetPlayLength() : 0.f;
		return OutAnim != nullptr;
	}
	if (ActiveFamily == forge::WeaponFamily::Gauntlets)
	{
		// Postura de una habilidad (Lectura: «id_postura») encima de la locomoción.
		if (MoveState == EForgeMoveState::Stance)
		{
			OutAnim = AbilityExtraAnim(StanceAbility, TEXT("_postura"));
			return OutAnim != nullptr;
		}
		// Bloqueo con guanteletes: antebrazos delante de la cara; con Cuerpo endurecido, en X.
		if (MoveState == EForgeMoveState::Blocking)
		{
			OutAnim = Passives.blockStability > 0.0 ? NamedAnim(TEXT("bloqueo_endurecido")) : nullptr;
			if (!OutAnim)
			{
				OutAnim = NamedAnim(TEXT("bloqueo"));
			}
			if (OutAnim && GetWorld())
			{
				OutTime = FMath::Fmod(static_cast<float>(GetWorld()->GetTimeSeconds()), OutAnim->GetPlayLength());
			}
			return OutAnim != nullptr;
		}
	}
	// Solo con guanteletes (la espada no tiene pose propia todavía) y mientras se puede cargar: andando o quieto.
	if (!ChargePoseAnim || ActiveFamily != forge::WeaponFamily::Gauntlets || !bAttackHeld ||
		AttackHeldTime < Moveset.charge.minHold)
	{
		return false;
	}
	if (MoveState != EForgeMoveState::Walking && MoveState != EForgeMoveState::Sprinting &&
		MoveState != EForgeMoveState::Exhausted)
	{
		return false;
	}
	OutAnim = ChargePoseAnim;
	OutTime = static_cast<float>(forge::chargeFraction(Moveset.charge, AttackHeldTime)) * ChargePoseAnim->GetPlayLength();
	return true;
}

// ---------------------------------------------------------------- Entrada

void AForgeCharacter::AttackPressed()
{
	if (IsMenuOpen())
	{
		return;  // El clic es para la interfaz (arrastrar habilidades), no para golpear
	}
	if (MoveState == EForgeMoveState::Gathering || MoveState == EForgeMoveState::Crafting)
	{
		PressPrecise();  // Recolectando o forjando, el clic es el golpe preciso
		return;
	}
	bAttackHeld = true;
	AttackHeldTime = 0.f;
	AttackPress = EAttackPress::None;
	if (bAttackOnPress)
	{
		PressAttack();
	}
}

void AForgeCharacter::PressAttack()
{
	// Los contraataques siguen saliendo al soltar: mantener el clic ahí es elegir el golpe cargado.
	if (IsDead() || HandsBusy() || Defense.counterReady())
	{
		return;
	}
	switch (MoveState)
	{
	case EForgeMoveState::Walking:
	case EForgeMoveState::Sprinting:
	case EForgeMoveState::Exhausted:
	case EForgeMoveState::Blocking:
		FeelChargeDone = 0.f;
		StartComboHit();
		AttackPress = EAttackPress::Started;
		break;
	case EForgeMoveState::Attacking:
		bQueuedLight = true;
		AttackPress = EAttackPress::Queued;
		break;
	case EForgeMoveState::Dodging:
		if (bSliding)
		{
			bQueuedLight = true;
			AttackPress = EAttackPress::Queued;
			BufferedInput = -1;  // Lo último pulsado manda
		}
		break;
	default:
		break;
	}
}

void AForgeCharacter::UpdateAttackPress()
{
	if (!bAttackHeld || AttackPress == EAttackPress::None || AttackHeldTime < Moveset.charge.minHold)
	{
		return;
	}
	// Sigue pulsado: era un golpe cargado. El ligero que esperaba se retira y el combo no cuenta ese paso.
	if (AttackPress == EAttackPress::Queued)
	{
		bQueuedLight = false;
	}
	else if (MoveState == EForgeMoveState::Attacking && !CurrentAbility && HitsDone == 0)
	{
		Combo.undo();
		CancelAttack();
	}
	AttackPress = EAttackPress::None;
}

bool AForgeCharacter::HoldsStrike() const
{
	return AttackPress == EAttackPress::Started && bAttackHeld && !CurrentAbility && !bChanneling && HitsDone == 0;
}

// ---------------------------------------------------------------- Memoria de la entrada

bool AForgeCharacter::CanBufferInput() const
{
	return InputBufferSeconds > 0.f && !IsDead() && !HandsBusy() &&
		(MoveState == EForgeMoveState::Staggered || MoveState == EForgeMoveState::Parrying ||
		(MoveState == EForgeMoveState::Dodging && !bDashStrikePending));
}

void AForgeCharacter::BufferInput(int32 What)
{
	BufferedInput = What;
	BufferedAt = GetWorld()->GetTimeSeconds();
	if (What != BufferClick)
	{
		bQueuedLight = false;
	}
}

void AForgeCharacter::UpdateInputBuffer()
{
	if (BufferedInput == -1)
	{
		return;
	}
	if (IsMenuOpen() || GetWorld()->GetTimeSeconds() - BufferedAt > InputBufferSeconds)
	{
		BufferedInput = -1;
		return;
	}
	if (!CanCastNow() || MoveState == EForgeMoveState::Attacking)
	{
		return;
	}
	const int32 What = BufferedInput;
	BufferedInput = -1;
	if (What == BufferClick)
	{
		if (MoveState == EForgeMoveState::Stance)
		{
			EndStance();
		}
		FeelChargeDone = 0.f;
		LightAttack();
	}
	else if (What == BufferUltimate)
	{
		UltimatePressed();
	}
	else
	{
		SlotPressed(What);
	}
}

void AForgeCharacter::AttackReleased()
{
	if (!bAttackHeld)
	{
		return;  // Pulsado con el menú abierto
	}
	const float Held = AttackHeldTime;
	const bool bAnswered = AttackPress != EAttackPress::None;
	AttackPress = EAttackPress::None;
	bAttackHeld = false;
	AttackHeldTime = 0.f;
	if (bAnswered && Held < Moveset.charge.minHold)
	{
		return;  // Su golpe ya salió al pulsar, o espera turno
	}
	FeelChargeDone = static_cast<float>(forge::chargeFraction(Moveset.charge, Held));

	if (bSliding && MoveState == EForgeMoveState::Dodging && Held < Moveset.charge.minHold && !IsDead() && !HandsBusy())
	{
		bQueuedLight = true;  // Clic mientras se desliza: el golpe sale al llegar
		return;
	}
	if (MoveState == EForgeMoveState::Climbing || MoveState == EForgeMoveState::Dodging ||
		(MoveState == EForgeMoveState::Parrying && !bParryLanded) || MoveState == EForgeMoveState::Staggered || IsDead() || HandsBusy())
	{
		if (Held < Moveset.charge.minHold && CanBufferInput())
		{
			BufferInput(BufferClick);
		}
		return;
	}
	// Atacar desde una postura la termina (Hoja vigilante: el golpe tras el parry es contraataque).
	if (MoveState == EForgeMoveState::Stance)
	{
		EndStance();
	}
	if (Held >= Moveset.charge.minHold)
	{
		if (MoveState == EForgeMoveState::Attacking)
		{
			CancelAttack();
		}
		forge::AttackAction Charged = forge::chargedAction(Moveset, Held);
		// Puñetazo cargado es una núcleo de guanteletes: sus rangos suben el golpe cargado.
		if (ActiveFamily == forge::WeaponFamily::Gauntlets)
		{
			if (const forge::AbilityDef* Def = forge::findAbility("puno_plantado"))
			{
				Charged = forge::rankedAction(Charged, Abilities.rank(*Def, GetAffinityLevel()), Abilities.config());
			}
		}
		StartAttack(Charged, ChargedAnimFor());
		return;
	}
	LightAttack();
}

void AForgeCharacter::LightAttack()
{
	if (MoveState != EForgeMoveState::Attacking && Defense.counterReady() && StartAnswer())
	{
		return;
	}
	// Tras una esquiva perfecta, el golpe básico es el contraataque del arma (acercamiento + golpe).
	if (MoveState != EForgeMoveState::Attacking && Defense.counterFromDodge() && Moveset.counter.gapClose > 0.0)
	{
		forge::AttackAction Strike = Moveset.counter;
		Strike.gapClose = 0.0;
		StartDashStrike(Strike, CounterAnimFor(), Moveset.counter.gapClose, nullptr, false);
		return;
	}
	// Golpe ligero: si hay uno en curso se encadena al terminar (búfer de entrada).
	if (MoveState == EForgeMoveState::Attacking)
	{
		bQueuedLight = true;
		return;
	}
	StartComboHit();
}

void AForgeCharacter::TogglePanel()
{
	bPanelVisible = !bPanelVisible;
}

// ---------------------------------------------------------------- Ataque

float AForgeCharacter::StopDistanceFor(double Reach, const AActor* Target) const
{
	// Cuesta abajo, contra un enemigo bajo, se planta más cerca: el brazo y el torso ya no dan para más.
	return FMath::Max(GapCloseStopDistance, static_cast<float>(Reach) * (ActiveFamily == forge::WeaponFamily::Sword ? SwordAttackSpacing : AttackSpacing)) - GetLowCloser(Target);
}

double AForgeCharacter::GroundSlant(const AActor* Target) const
{
	const double Flat = FVector::Dist2D(Target->GetActorLocation(), GetActorLocation());
	if (Flat < 1.0 || !GetCharacterMovement()->IsMovingOnGround())
	{
		return 1.0;
	}
	float Radius = 0.f, HalfHeight = 0.f;
	Target->GetSimpleCollisionCylinder(Radius, HalfHeight);
	const double Below = FMath::Clamp(FeelFeet().Z - (Target->GetActorLocation().Z - HalfHeight), 0.0, Flat);
	return FMath::Sqrt(Flat * Flat + Below * Below) / Flat;
}

double AForgeCharacter::DistanceTo2D(const AActor* Target) const
{
	// Al borde de su cuerpo: con un jefe, medir hasta el centro dejaría los golpes y acercamientos cortos.
	const IForgeCombatant* Combatant = Cast<IForgeCombatant>(Target);
	// Cuesta abajo se mide por el suelo: en horizontal parecería más cerca y el puño se quedaría por encima.
	const double Distance = FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) * GroundSlant(Target);
	return Distance - (Combatant ? Combatant->GetBulk(GetActorLocation()) : 0.f);
}

AActor* AForgeCharacter::FaceAttackTarget()
{
	AActor* Target = LockedTarget.Get();
	if (!Target)
	{
		// Asistencia suave: el muñeco más cercano hacia donde se mueve o mira el personaje.
		FVector Want = GetLastMovementInputVector().GetSafeNormal2D();
		if (Want.IsNearlyZero())
		{
			Want = GetActorForwardVector();
		}
		float Best = AssistRange;
		TArray<AActor*> Tagged;
		UGameplayStatics::GetAllActorsWithTag(GetWorld(), TEXT("Fijable"), Tagged);
		for (AActor* Candidate : Tagged)
		{
			if (!IsValidTarget(Candidate))
			{
				continue;
			}
			const FVector To = Candidate->GetActorLocation() - GetActorLocation();
			const float Dist = static_cast<float>(DistanceTo2D(Candidate));
			const IForgeCombatant* Combatant = Cast<IForgeCombatant>(Candidate);
			const float Score = Dist - (Combatant && Combatant->GetBreak().vulnerable() ? BrokenTargetBonus : 0.f);
			if (Dist < AssistRange && Score < Best && (To.GetSafeNormal2D() | Want) > 0.5f)
			{
				Best = Score;
				Target = Candidate;
			}
		}
	}
	if (Target)
	{
		TurnTo((Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
	}
	else if (!GetLastMovementInputVector().IsNearlyZero())
	{
		TurnTo(GetLastMovementInputVector().GetSafeNormal2D().Rotation());
	}
	return Target;
}

void AForgeCharacter::TurnTo(const FRotator& Facing)
{
	// El personaje ya mira adonde golpea; solo el cuerpo que se ve tarda un instante en llegar (UpdateExhaustionBreathing).
	if (StrikeTurnRate > 0.f)
	{
		TurnOffset = static_cast<float>(FRotator::NormalizeAxis(GetActorRotation().Yaw + TurnOffset - Facing.Yaw));
	}
	SetActorRotation(Facing);
}

void AForgeCharacter::StartDashStrike(const forge::AttackAction& Strike, UAnimSequence* Anim, double Range,
	const forge::AbilityDef* Ability, bool bDashWithoutTarget)
{
	// Mismo dash que la esquiva, pero automático y hacia el enemigo; al acabar sale el golpe.
	// Va aparte del golpe porque la animación del golpe trae movimiento propio y anulaba el acercamiento.
	AActor* Target = FindGapCloseTarget(Range);
	CounterTarget.Reset();
	FVector Direction = GetActorForwardVector().GetSafeNormal2D();
	float Gap = 0.f;
	if (Target)
	{
		Direction = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		// Se planta a la distancia del arma: la espada no necesita llegar tan cerca como los puños.
		const double StrikeReach = forge::applyWeapon(Strike, ActiveWeapon).reach;
		// El dash corre en horizontal: en cuesta, lo medido por el suelo son menos cm.
		Gap = (DistanceTo2D(Target) - StopDistanceFor(StrikeReach, Target)) / GroundSlant(Target);
	}
	else if (bDashWithoutTarget)
	{
		// Sin objetivo, la habilidad avanza un tramo hacia donde se mueve o mira.
		const FVector Input = GetLastMovementInputVector().GetSafeNormal2D();
		if (!Input.IsNearlyZero())
		{
			Direction = Input;
		}
		Gap = AbilityDashNoTarget;
	}
	if (Gap <= 20.f)
	{
		StartAttack(Strike, Anim, Ability);  // Ya está pegado: golpe directo
		return;
	}
	bSliding = false;
	const float Duration = FMath::Max(0.05f, Ability ? AbilityDashDuration : CounterDashDuration);
	DodgeVelocity = Direction * (Gap / Duration);
	DodgeTimeLeft = Duration;
	MoveState = EForgeMoveState::Dodging;
	bDashStrikePending = true;
	// Acercamiento con animación propia de la habilidad («id_avance», p. ej. la Embestida).
	if (UAnimSequence* DashAnim = AbilityExtraAnim(Ability, TEXT("_avance")))
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			const float Rate = FMath::Clamp(DashAnim->GetPlayLength() / Duration, 0.5f, 4.f);
			SetAnimRootMotionTranslationScale(0.f);
			AnimInstance->PlaySlotAnimationAsDynamicMontage(DashAnim, ForgeSlot, 0.04f, 0.06f, Rate);
		}
	}
	PendingDashStrike = Strike;
	PendingDashAnim = Anim;
	PendingDashAbility = Ability;
	bSprinting = false;
	SetDashBraking(true);
	SetActorRotation(Direction.Rotation());
	FeelDash(Direction, true);
}

void AForgeCharacter::SetDashBraking(bool bDash)
{
	// Sin frenado durante el acercamiento para recorrer la distancia calculada; valores normales al acabar.
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->BrakingFrictionFactor = bDash ? 0.f : 2.f;
	Move->BrakingDecelerationWalking = bDash ? 0.f : 2000.f;
}

AActor* AForgeCharacter::FindGapCloseTarget(double Range) const
{
	auto InRange = [this, Range](const AActor* Actor)
	{
		return IsValidTarget(Actor) && DistanceTo2D(Actor) <= Range;
	};
	// 1) El objetivo fijado; 2) el enemigo cuya embestida se esquivó a la perfección;
	// 3) el más cercano en cualquier dirección (tras esquivar de lado o hacia atrás nunca queda delante).
	if (InRange(LockedTarget.Get()))
	{
		return LockedTarget.Get();
	}
	if (InRange(CounterTarget.Get()))
	{
		return CounterTarget.Get();
	}
	AActor* Best = nullptr;
	double BestDist = Range;
	TArray<AActor*> Tagged;
	UGameplayStatics::GetAllActorsWithTag(GetWorld(), TEXT("Fijable"), Tagged);
	for (AActor* Candidate : Tagged)
	{
		if (!IsValidTarget(Candidate))
		{
			continue;
		}
		const double Dist = DistanceTo2D(Candidate);
		if (Dist < BestDist)
		{
			BestDist = Dist;
			Best = Candidate;
		}
	}
	return Best;
}

void AForgeCharacter::StartAttack(const forge::AttackAction& Action, UAnimSequence* Anim, const forge::AbilityDef* Ability)
{
	// El arma ajusta tiempos, impacto y alcance (empuñadura y hoja, 1.2.4); AttackTimeScale es el ritmo global.
	CurrentAttack = forge::applyWeapon(Action, ActiveWeapon);
	float TimeScale = AttackTimeScale;
	// Ritmo (pasiva de guanteletes): los golpes encadenados del combo van más rápidos.
	if (!Ability && Combo.step() > 1 && Passives.comboSpeed > 0.0)
	{
		TimeScale *= 1.f - FMath::Min(0.3f, static_cast<float>(Passives.comboSpeed));
	}
	CurrentAttack.windup *= TimeScale;
	CurrentAttack.recovery *= TimeScale;
	CurrentAttack.hitInterval *= TimeScale;
	CurrentAttack.chain *= TimeScale;
	CurrentAttack.settle *= TimeScale;
	CurrentAbility = Ability;
	bStrikeHeld = false;
	if (Ability)
	{
		AttackPress = EAttackPress::None;  // El clic a medias ya no tiene golpe
	}
	AttackElapsed = 0.f;
	HitsDone = 0;
	WhooshesDone = 0;
	HitboxIndex = -1;
	HitboxPending.Reset();
	bQueuedLight = false;
	bFinisherStrike = false;
	bLeftForDash = false;
	ChaseAirRoom = 0.f;
	Chase = EChase::None;
	const bool bChained = bChainingHit;
	bChainingHit = false;
	MoveState = EForgeMoveState::Attacking;
	bSprinting = false;
	AActor* Faced = FaceAttackTarget();
	AttackTarget = Faced;
	CurrentLungeSpeed = CurrentAttack.arcDegrees >= 360.0 ? 0.f : LungeSpeed;  // Los giros no avanzan
	// Golpe con pasos propios (movimiento raíz): avanza lo que dan los pies, sin el empuje del código.
	bAttackRootMotion = Anim && Anim->HasRootMotion();
	if (bAttackRootMotion)
	{
		CurrentLungeSpeed = 0.f;
	}
	float StopDistance = StopDistanceFor(CurrentAttack.reach, Faced);
	AttackStopDistance = StopDistance;
	if (Faced && CurrentLungeSpeed > 0.f && !bAttackRootMotion)
	{
		// El avance no mete al personaje encima del enemigo: se para a la distancia de su arma.
		const float Room = DistanceTo2D(Faced) - StopDistance;
		CurrentLungeSpeed = FMath::Clamp(Room / FMath::Max(0.05f, static_cast<float>(CurrentAttack.windup)), 0.f, LungeSpeed);
	}
	if (Action.gapClose > 0.0)
	{
		// Acercamiento: recorre durante la preparación la distancia hasta el objetivo (2.3, contraataque).
		// Una habilidad (remate de la Ráfaga) solo va a por el que ya tiene delante: no se da la vuelta hacia otro.
		AActor* Ahead = Faced && DistanceTo2D(Faced) <= Action.gapClose ? Faced : nullptr;
		if (AActor* Target = Ability ? Ahead : FindGapCloseTarget(Action.gapClose))
		{
			TurnTo((Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
			AttackTarget = Target;
			StopDistance = AttackStopDistance = StopDistanceFor(CurrentAttack.reach, Target);
			const float Gap = (DistanceTo2D(Target) - StopDistance) / GroundSlant(Target);
			CurrentLungeSpeed = FMath::Max(0.f, Gap / FMath::Max(0.05f, static_cast<float>(CurrentAttack.windup)));
			// Que el límite de velocidad al andar no frene el acercamiento; UpdateSpeed lo restaura al acabar.
			GetCharacterMovement()->MaxWalkSpeed = FMath::Max(GetCharacterMovement()->MaxWalkSpeed, CurrentLungeSpeed);
			SetDashBraking(true);
		}
		CounterTarget.Reset();
	}
	if (CurrentAttack.backstep > 0.0)
	{
		Chase = EChase::Cross;
		ChaseAirRoom = static_cast<float>(CurrentAttack.backstep + DramaRules.airDash);
		CurrentLungeSpeed = 0.f;
		SetDashBraking(true);  // El frenado de andar se comía un tercio del salto; se restaura en el impacto o al cancelar
	}
	else if (!Ability && Action.id == Moveset.charged.id && !bAttackRootMotion && UsesDrama())
	{
		const IForgeCombatant* Broken = Cast<IForgeCombatant>(Faced);
		if (Broken && Broken->GetBreak().vulnerable() && DistanceTo2D(Faced) <= StopDistance + ChargedFollowRange)
		{
			Chase = EChase::Follow;
		}
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->Velocity = GetActorForwardVector() * CurrentLungeSpeed;
	SetAnimRootMotionTranslationScale(1.f);
	if (bAttackRootMotion && Faced)
	{
		// Los pasos solo avanzan lo que falta hasta la distancia del arma: si ya está cerca, el paso se acorta
		// (o se queda en el sitio) en vez de meterse encima del enemigo.
		const float Room = DistanceTo2D(Faced) - StopDistance;
		const float Steps = static_cast<float>(Anim->ExtractRootMotionFromRange(0.0, Anim->GetPlayLength(),
			FAnimExtractContext()).GetTranslation().Size2D());
		SetAnimRootMotionTranslationScale(Steps > 1.f ? FMath::Clamp(Room / Steps, 0.f, GetLowCloser(Faced) > 1.f ? FMath::Max(1.f, LowReachStepStretch) : 1.f) : 1.f);
	}
	// La animación se ajusta a la duración del golpe para que encaje con la lógica.
	const float Duration = static_cast<float>(CurrentAttack.windup + CurrentAttack.recovery + CurrentAttack.settle +
		FMath::Max(0, CurrentAttack.hits - 1) * CurrentAttack.hitInterval);
	const float Rate = Anim ? FMath::Clamp(Anim->GetPlayLength() / FMath::Max(0.1f, Duration), 0.3f, 3.f) : 1.f;
	if (bAttackRootMotion && Faced && !Ability && UsesDrama() && CurrentAttack.chain >= 0.0)
	{
		// Combo anime: si el enemigo no está al alcance del paso, el golpe cruza lo que falte y llega con el puño.
		const float Room = DistanceTo2D(Faced) - StopDistance;
		const float Steps = static_cast<float>(Anim->ExtractRootMotionFromRange(0.0, FMath::Min(Anim->GetPlayLength(), static_cast<float>(CurrentAttack.windup) * Rate),
			FAnimExtractContext()).GetTranslation().Size2D());
		const float Stretch = static_cast<float>(forge::stepStretch(Room, Steps, DramaRules));
		SetAnimRootMotionTranslationScale(FMath::Max(GetAnimRootMotionTranslationScale(), Stretch));
		if (Stretch > 1.f && Room - Steps > DashShowDistance)
		{
			LeaveGhost(0.22f, 0.5f, FLinearColor(1.f, 0.66f, 0.14f));
			AForgeFeel::Fx(this, "rayo_salida", FeelFeet() + FVector(0.f, 0.f, 4.f));
		}
	}
	HoldAttackSpacing();
	// El combo anime cruza más de un metro: que no se tire por un borde detrás del enemigo.
	bHoldLedge = !Ability && UsesDrama() && CurrentAttack.chain >= 0.0;
	GetCharacterMovement()->bCanWalkOffLedges = !bHoldLedge;

	ComboMontage.Reset();
	AttackMontage.Reset();
	if (Anim)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			UAnimMontage* Montage = AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, ForgeSlot, bChained ? 0.12f : 0.05f, 0.1f, Rate);
			AttackMontage = Montage;
			if (CurrentAttack.settle > 0.0)
			{
				ComboMontage = Montage;
			}
		}
	}
}

void AForgeCharacter::CancelAttack()
{
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->StopSlotAnimation(0.08f, ForgeSlot);
	}
	SetDashBraking(false);
	bQueuedLight = false;
	bStrikeHeld = false;
	bChanneling = false;
	ChannelAbility = nullptr;
	ChannelMontage.Reset();
	bGroundFinisherPending = false;
	CurrentAbility = nullptr;
	UltimateLeft = 0.f;
	AttackTarget.Reset();
	SetAnimRootMotionTranslationScale(1.f);
	MoveState = StaminaModel.exhausted() ? EForgeMoveState::Exhausted : EForgeMoveState::Walking;
	UpdateSpeed();
}

void AForgeCharacter::UpdateComboPose()
{
	if (bHoldLedge && MoveState != EForgeMoveState::Attacking)
	{
		bHoldLedge = false;
		GetCharacterMovement()->bCanWalkOffLedges = true;
	}
	// Tras un golpe del combo la pose espera al clic siguiente, pero cualquier otra cosa manda: andar, saltar, cargar, cubrirse...
	UAnimMontage* Montage = ComboMontage.Get();
	if (!Montage || MoveState == EForgeMoveState::Attacking)
	{
		return;
	}
	UAnimSequence* Pose = nullptr;
	float PoseTime = 0.f;
	const bool bWaiting = (MoveState == EForgeMoveState::Walking || MoveState == EForgeMoveState::Exhausted) && !IsDead() &&
		GetLastMovementInputVector().IsNearlyZero() && GetPendingMovementInputVector().IsNearlyZero() &&
		!GetCharacterMovement()->IsFalling() && !GetChargePose(Pose, PoseTime);
	if (!bWaiting)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_Stop(0.15f, Montage);
		}
		ComboMontage.Reset();
	}
}

void AForgeCharacter::HoldAttackSpacing()
{
	// Ya a la distancia del arma: ni el avance del golpe ni el de la animación acercan más.
	const AActor* Target = AttackTarget.Get();
	const float Stop = bAttackRootMotion ? FMath::Max(0.f, AttackStopDistance - AttackStepOverlap) : AttackStopDistance;
	// Saltando hacia atrás no hay nada que frenar.
	if (Target && CurrentLungeSpeed >= 0.f && DistanceTo2D(Target) <= Stop)
	{
		SetAnimRootMotionTranslationScale(0.f);
		CurrentLungeSpeed = 0.f;
	}
}

void AForgeCharacter::StepBackFromBody(float DeltaSeconds)
{
	// Un animal largo que se te ha echado encima: durante la preparación el pie retrocede hasta donde el puño le da en el
	// morro, en vez de golpear con su cabeza metida en tu cuerpo.
	AActor* Target = AttackTarget.Get();
	const IForgeCombatant* Combatant = Cast<IForgeCombatant>(Target);
	if (!Combatant || Combatant->IsBoss() || ActiveFamily != forge::WeaponFamily::Gauntlets || AttackElapsed >= CurrentAttack.windup ||
		Combatant->GetBulk(GetActorLocation()) <= 0.f)
	{
		return;
	}
	const float Missing = AttackStopDistance - static_cast<float>(DistanceTo2D(Target));
	if (Missing > 2.f)
	{
		const FVector Away = (GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
		AddActorWorldOffset(Away * FMath::Min(Missing, BodyStepBackSpeed * DeltaSeconds), true);
	}
}

void AForgeCharacter::StepInDownhill(float DeltaSeconds)
{
	// La Ráfaga no da pasos: cuesta abajo, antes del primer puño, se desliza hacia el enemigo bajo lo que el cuerpo no alcanza.
	AActor* Target = AttackTarget.Get();
	if (ChannelStepLeft <= 0.f || HitsDone > 0 || GetLowCloser(Target) <= 1.f)
	{
		return;
	}
	const float Missing = static_cast<float>(DistanceTo2D(Target)) - AttackStopDistance;
	if (Missing > 2.f)
	{
		const float Step = FMath::Min3(Missing, ChannelStepLeft, BodyStepBackSpeed * DeltaSeconds);
		AddActorWorldOffset((Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() * Step, true);
		ChannelStepLeft -= Step;
	}
}

void AForgeCharacter::UpdateAttack(float DeltaSeconds)
{
	if (bChanneling)
	{
		UpdateChannel(DeltaSeconds);
		return;
	}
	// Clic aún pulsado: puede acabar siendo un golpe cargado. El golpe espera preparado, sin llegar a salir.
	const float HoldAt = FMath::Max(0.f, static_cast<float>(CurrentAttack.windup) - StrikeHoldBefore);
	const bool bHold = HoldsStrike() && AttackElapsed + DeltaSeconds > HoldAt;
	if (bHold != bStrikeHeld)
	{
		bStrikeHeld = bHold;
		UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
		if (AnimInstance && AttackMontage.IsValid())
		{
			if (bHold)
			{
				AnimInstance->Montage_Pause(AttackMontage.Get());
			}
			else
			{
				AnimInstance->Montage_Resume(AttackMontage.Get());
			}
		}
	}
	if (bHold)
	{
		GetCharacterMovement()->Velocity = FVector(0.0, 0.0, GetCharacterMovement()->Velocity.Z);
		return;
	}
	AttackElapsed += DeltaSeconds;
	ChaseTarget(DeltaSeconds);
	HoldAttackSpacing();
	StepBackFromBody(DeltaSeconds);
	const int32 Hits = FMath::Max(1, CurrentAttack.hits);
	// Pequeño avance solo durante la preparación del golpe.
	if (AttackElapsed < CurrentAttack.windup)
	{
		GetCharacterMovement()->Velocity = GetActorForwardVector() * CurrentLungeSpeed;
	}
	// Cada impacto a su tiempo: el primero al acabar la preparación y los demás cada hitInterval (ráfagas).
	while (HitsDone < Hits && AttackElapsed >= CurrentAttack.windup + HitsDone * CurrentAttack.hitInterval)
	{
		if (HitsDone == 0)
		{
			SetDashBraking(false);
			GetCharacterMovement()->Velocity = FVector::ZeroVector;
		}
		++HitsDone;
		FeelRelease();
		if (!UsesWeaponHitbox())
		{
			PerformHitCheck();  // Áreas, ondas o sin maniquí: volumen fijo en el momento del impacto
		}
		if (MoveState != EForgeMoveState::Attacking)
		{
			return;  // El golpe acabó la acción (p. ej. el jugador murió)
		}
	}
	if (HoldsStrike())
	{
		// Con el clic aún pulsado el puño no toca: la hitbox se abre antes que la espera y daría un golpe que luego se retira.
		float Unused = 0.f;
		HitboxPrevPoints.Reset();
		GatherHitboxPoints(HitboxPrevPoints, Unused);
	}
	else if (UsesWeaponHitbox())
	{
		UpdateWeaponHitbox();
		if (MoveState != EForgeMoveState::Attacking)
		{
			return;
		}
	}
	const float LastHit = static_cast<float>(CurrentAttack.windup + (Hits - 1) * CurrentAttack.hitInterval);
	const float Total = LastHit + static_cast<float>(CurrentAttack.recovery);
	// Golpe ya pulsado: sale tras una parte de la recuperación, al ritmo de los clics (las habilidades acaban enteras).
	// Los golpes encadenados dicen ellos cuándo: su animación acaba justo en la pose en que empieza la siguiente.
	const float Chain = CurrentAttack.chain >= 0.0 ? static_cast<float>(CurrentAttack.chain)
		: static_cast<float>(CurrentAttack.recovery) * FMath::Clamp(ComboCancelFraction, 0.f, 1.f);
	const bool bCancel = bQueuedLight && !CurrentAbility && HitsDone >= Hits && AttackElapsed >= LastHit + Chain;
	// Remate marcial: el Puño plantado que remató encadena el puño al suelo tras parte de la recuperación.
	if (bGroundFinisherPending && HitsDone >= Hits &&
		AttackElapsed >= LastHit + static_cast<float>(CurrentAttack.recovery) * FMath::Clamp(ComboCancelFraction, 0.f, 1.f))
	{
		bGroundFinisherPending = false;
		if (const forge::AbilityDef* Def = forge::findAbility("remate_marcial"))
		{
			const int32 Rank = FMath::Max(1, Abilities.rank(*Def, GetAffinityLevel()));
			StartAttack(forge::rankedAction(Def->action, Rank, Abilities.config()), NamedAnim(TEXT("remate_marcial")), Def);
			return;
		}
	}
	// Andar corta el final del golpe: lo que queda es recoger el brazo.
	const float LeaveShare = CurrentAbility || bFinisherStrike ? MoveCancelAbility : MoveCancelCombo;
	const bool bLeave = MoveInput.SizeSquared() > 0.04 && !bQueuedLight && !bGroundFinisherPending && HitsDone >= Hits && !IsMenuOpen() &&
		AttackElapsed >= LastHit + FMath::Max(HitboxTrailSeconds, static_cast<float>(CurrentAttack.recovery) * LeaveShare);
	if (AttackElapsed >= Total || bCancel || bLeave)
	{
		const bool bChain = bQueuedLight;
		if (bLeave && AttackElapsed < Total)
		{
			UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
			if (AnimInstance && AttackMontage.IsValid())
			{
				AnimInstance->Montage_Stop(0.18f, AttackMontage.Get());
			}
		}
		CurrentAbility = nullptr;
		AttackTarget.Reset();
		SetAnimRootMotionTranslationScale(1.f);
		MoveState = StaminaModel.exhausted() ? EForgeMoveState::Exhausted : EForgeMoveState::Walking;
		UpdateSpeed();
		if (bChain)
		{
			bChainingHit = Combo.step() == 0;  // Del último golpe al primero hay más cuerpo que recoger
			StartComboHit();
		}
	}
}

void AForgeCharacter::PerformHitCheck()
{
	// Ondas y proyecciones: cada «impacto» de la acción es un lanzamiento.
	if (CurrentAbility && CurrentAbility->behavior == forge::AbilityBehavior::Projectile)
	{
		FireVolley();
		return;
	}

	const FVector Start = GetActorLocation();
	TArray<FHitResult> Hits;
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeAttack), false, this);
	// Muñecos (estáticos con colisión dinámica) y enemigos (cápsula de tipo Pawn, que ignora el canal de visibilidad).
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);

	TArray<AActor*> Candidates;
	const float Reach = static_cast<float>(CurrentAttack.reach);
	if (CurrentAttack.arcDegrees > 0.0)
	{
		// Área alrededor del personaje: todo lo que esté a su alcance dentro del arco.
		GetWorld()->OverlapMultiByObjectType(Overlaps, Start, FQuat::Identity, Objects,
			FCollisionShape::MakeCapsule(Reach, FMath::Max(Reach, HitHeight)), Params);
		const float HalfArcCos = FMath::Cos(FMath::DegreesToRadians(static_cast<float>(FMath::Min(360.0, CurrentAttack.arcDegrees)) * 0.5f));
		for (const FOverlapResult& O : Overlaps)
		{
			AActor* Actor = O.GetActor();
			if (!Actor)
			{
				continue;
			}
			const FVector To = (Actor->GetActorLocation() - Start).GetSafeNormal2D();
			if (CurrentAttack.arcDegrees >= 360.0 || (To | GetActorForwardVector()) >= HalfArcCos ||
				FVector::Dist2D(Actor->GetActorLocation(), Start) < 90.f)
			{
				Candidates.AddUnique(Actor);
			}
		}
	}
	else
	{
		const FVector End = Start + GetActorForwardVector() * Reach;
		const float Radius = static_cast<float>(CurrentAttack.radius);
		// Volumen alto: también alcanza a enemigos lanzados al aire.
		GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Objects,
			FCollisionShape::MakeCapsule(Radius, FMath::Max(Radius, HitHeight)), Params);
		for (const FHitResult& Hit : Hits)
		{
			if (AActor* Actor = Hit.GetActor())
			{
				Candidates.AddUnique(Actor);
			}
		}
	}

	// Tras un parry o una esquiva perfecta, el siguiente golpe es contraataque (crítico por ejecución).
	const bool bCounter = Defense.counterReady();
	int32 Landed = 0;
	for (AActor* Victim : Candidates)
	{
		if (ApplyHitTo(Victim, CurrentAttack, GetActorForwardVector(), bCounter, false))
		{
			++Landed;
		}
	}
	if (Landed > 0)
	{
		LastHitKind = CurrentAttack.thrust ? 1 : 0;
		if (bCounter)
		{
			Defense.consumeCounter();
		}
	}
}

bool AForgeCharacter::UsesWeaponHitbox() const
{
	if (!bWeaponHitboxes || CurrentAttack.arcDegrees > 0.0 || !GetMesh()->GetSkeletalMeshAsset())
	{
		return false;
	}
	if (CurrentAbility && CurrentAbility->behavior == forge::AbilityBehavior::Projectile)
	{
		return false;
	}
	return ActiveFamily != forge::WeaponFamily::Sword || (SwordBladeMesh && SwordBladeMesh->IsVisible());
}

void AForgeCharacter::GatherHitboxPoints(TArray<FVector>& Out, float& Radius) const
{
	Out.Reset();
	if (ActiveFamily == forge::WeaponFamily::Sword)
	{
		// La hoja es un cubo de 100 cm escalado: se recorre de la guarda (-50) a la punta (+50) en su eje X.
		const FTransform Blade = SwordBladeMesh->GetComponentTransform();
		const int32 Samples = FMath::Max(2, SwordHitSamples);
		for (int32 i = 0; i < Samples; ++i)
		{
			const float X = FMath::Lerp(-50.f, 50.f, static_cast<float>(i) / (Samples - 1));
			Out.Add(Blade.TransformPosition(FVector(X, 0.f, 0.f)));
		}
		Radius = SwordHitRadius;
		return;
	}
	for (const FName& Bone : GauntletHitBones)
	{
		if (GetMesh()->DoesSocketExist(Bone))
		{
			Out.Add(GetMesh()->GetSocketLocation(Bone));
		}
	}
	Radius = GauntletHitRadius;
}

void AForgeCharacter::UpdateWeaponHitbox()
{
	// Ventana activa: [impacto - Lead, impacto + Trail] de alguno de los impactos de la acción.
	const int32 Hits = FMath::Max(1, CurrentAttack.hits);
	int32 Active = -1;
	for (int32 i = 0; i < Hits; ++i)
	{
		const float At = static_cast<float>(CurrentAttack.windup + i * CurrentAttack.hitInterval);
		if (AttackElapsed >= At - HitboxLeadSeconds && AttackElapsed <= At + HitboxTrailSeconds)
		{
			Active = i;
		}
	}
	if (Active < 0)
	{
		// Un tirón (fotograma muy largo) puede saltarse la ventana entera: si una ventana ya pasó sin haberse
		// comprobado, se comprueba ahora con el barrido desde la posición anterior y el golpe no se pierde.
		for (int32 i = Hits - 1; i > HitboxIndex; --i)
		{
			const float At = static_cast<float>(CurrentAttack.windup + i * CurrentAttack.hitInterval);
			if (AttackElapsed > At + HitboxTrailSeconds)
			{
				Active = i;
				break;
			}
		}
	}
	TArray<FVector> Points;
	float Radius = 0.f;
	GatherHitboxPoints(Points, Radius);
	if (Active < 0 || Points.Num() == 0)
	{
		HitboxPrevPoints = Points;
		return;
	}
	if (Active != HitboxIndex)
	{
		// Ráfagas con ventanas solapadas: lo que quedaba pendiente de la ventana anterior se aplica ya.
		if (HitboxPending.Num() > 0)
		{
			TArray<AActor*> Due;
			for (const TWeakObjectPtr<AActor>& Victim : HitboxPending)
			{
				if (Victim.IsValid())
				{
					Due.Add(Victim.Get());
				}
			}
			HitboxPending.Reset();
			ApplyHitboxVictims(Due);
			if (MoveState != EForgeMoveState::Attacking)
			{
				return;
			}
		}
		// Nueva ventana: cada impacto puede golpear una vez a cada víctima.
		HitboxIndex = Active;
		HitboxVictims.Reset();
		bHitboxCounter = Defense.counterReady();
		if (HitboxPrevPoints.Num() != Points.Num())
		{
			HitboxPrevPoints = Points;
		}
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeHitbox), false, this);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	// Cuesta abajo el cuerpo no da para más: lo que le falte al puño hasta el centro del enemigo, con un tope, lo pone el hitbox.
	double TargetZ = 0.0;
	forge::LowReach Low;
	const bool bBelow = LowReachSlack > 0.f && GetLowReach(Low);
	if (bBelow)
	{
		float TargetRadius = 0.f, TargetHalf = 0.f;
		AttackTarget->GetSimpleCollisionCylinder(TargetRadius, TargetHalf);
		TargetZ = AttackTarget->GetActorLocation().Z;
		if (FeelFeet().Z - (TargetZ - TargetHalf) < LowReachSlackFrom)
		{
			TargetZ = MAX_dbl;  // En llano, el hitbox va pegado al puño y nada más
		}
	}
	TArray<AActor*> NewVictims;
	for (int32 p = 0; p < Points.Num(); ++p)
	{
		// Barrido del fotograma anterior al actual: un golpe rápido no atraviesa al enemigo sin tocarlo.
		TArray<FHitResult> Found;
		GetWorld()->SweepMultiByObjectType(Found, HitboxPrevPoints[p], Points[p], FQuat::Identity, Objects,
			FCollisionShape::MakeSphere(Radius), Params);
		const double Missing = bBelow ? FMath::Clamp(Points[p].Z - TargetZ, 0.0, static_cast<double>(LowReachSlack)) : 0.0;
		if (Missing > 0.0)
		{
			TArray<FHitResult> Under;
			GetWorld()->SweepMultiByObjectType(Under, Points[p], Points[p] - FVector(0.0, 0.0, Missing), FQuat::Identity, Objects,
				FCollisionShape::MakeSphere(Radius), Params);
			Found.Append(Under);
		}
		for (const FHitResult& H : Found)
		{
			AActor* Actor = H.GetActor();
			if (Actor && Cast<IForgeCombatant>(Actor) && !HitboxVictims.Contains(Actor))
			{
				HitboxVictims.Add(Actor);
				NewVictims.AddUnique(Actor);
			}
		}
		if (bDrawHitboxes)
		{
			DrawDebugSphere(GetWorld(), Points[p], Radius, 8, Found.Num() > 0 ? FColor::Red : FColor::Green, false, 0.6f);
			DrawDebugLine(GetWorld(), HitboxPrevPoints[p], Points[p], FColor::Yellow, false, 0.6f);
		}
	}
	HitboxPrevPoints = Points;

	// Fotograma de impacto: lo tocado antes espera a él (el brazo llega estirado y la micro-pausa se nota).
	const float ImpactAt = static_cast<float>(CurrentAttack.windup + Active * CurrentAttack.hitInterval);
	if (bHitOnContactFrame && AttackElapsed < ImpactAt)
	{
		for (AActor* Victim : NewVictims)
		{
			HitboxPending.AddUnique(Victim);
		}
		return;
	}
	for (const TWeakObjectPtr<AActor>& Victim : HitboxPending)
	{
		if (Victim.IsValid())
		{
			NewVictims.AddUnique(Victim.Get());
		}
	}
	HitboxPending.Reset();
	ApplyHitboxVictims(NewVictims);
}

void AForgeCharacter::ApplyHitboxVictims(const TArray<AActor*>& Victims)
{
	int32 Landed = 0;
	for (AActor* Victim : Victims)
	{
		if (ApplyHitTo(Victim, CurrentAttack, GetActorForwardVector(), bHitboxCounter, false))
		{
			++Landed;
		}
		if (MoveState != EForgeMoveState::Attacking)
		{
			return;
		}
	}
	if (Landed > 0)
	{
		LastHitKind = CurrentAttack.thrust ? 1 : 0;
		if (bHitboxCounter && Defense.counterReady())
		{
			Defense.consumeCounter();
		}
	}
}

void AForgeCharacter::ForgeVerHitboxes(int32 Activo)
{
	bDrawHitboxes = Activo != 0;
}

bool AForgeCharacter::ApplyHitTo(AActor* Victim, const forge::AttackAction& Action, const FVector& Direction, bool bCounter, bool bFromProjectile)
{
	IForgeCombatant* Target = Cast<IForgeCombatant>(Victim);
	if (!Target || !Target->IsAlive())
	{
		return false;
	}
	if (!Target->CanBeHurt())
	{
		ShowFloatingText(Victim->GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Inmune"), FLinearColor(0.75f, 0.75f, 0.8f), 1.3f);
		return false;
	}

	forge::AttackAction Hit = Action;
	forge::HitContext Context;
	Context.baseDamage = GetMeleeDamage();
	Context.statCritChance = StatCritChance + EquipStats[forge::PropertyType::CritChance];
	forge::AttributeConfig CritSettings = AttributeSettings;
	CritSettings.critMultiplier += EquipStats[forge::PropertyType::CritDamage];
	Context.targetVulnerable = Target->GetBreak().vulnerable();
	// Solo remata el combo básico. Una habilidad saca al enemigo del aturdimiento sin el daño extra (Paola, 1 ene); la que lo ha
	// roto no gasta su propia ruptura con los golpes que le quedan.
	const bool bFromAbility = CurrentAbility || bFromProjectile;
	Context.canFinish = !bFromAbility;
	Context.ownBreak = bFromAbility && BrokenThisUse.Contains(Victim);
	Context.counter = bCounter;
	Context.weakPoint = Target->IsWeakPointExposed();
	Context.targetHealth = Target->GetHealth();
	Context.finisherMultiplier = 1.4 + Passives.finisherBonus;
	// Pasivas (1.6.1): Versatilidad, Mano libre, Filo preciso y Puño de hierro.
	double Bonus = 0.0;
	if (Passives.alternateDamage > 0.0 && LastHitKind >= 0 && (Action.thrust ? 1 : 0) != LastHitKind)
	{
		Bonus += Passives.alternateDamage;
	}
	if (ActiveWeapon.grip == forge::GripType::HandAndHalf)
	{
		Bonus += Passives.handAndHalfDamage;
	}
	if (bCounter && !Defense.counterFromDodge())
	{
		Bonus += Passives.parryCounterDamage;
	}
	if (bCounter && Defense.counterFromDodge())
	{
		Hit.impact *= Passives.dodgeCounterImpact;
	}
	Context.damageMultiplier = 1.0 + Bonus;
	forge::HitOutcome Outcome = forge::resolvePlayerHit(Hit, Context, Rng, CritSettings);

	const bool bWasVulnerable = Context.targetVulnerable;
	// Remate marcial (pasiva de guanteletes): un Puño plantado que remata deja pendiente el puño al suelo.
	if (Outcome.finisher && !bFromProjectile && !CurrentAbility && ActiveFamily == forge::WeaponFamily::Gauntlets &&
		Passives.finisherBonus > 0.0 && Hit.id == Moveset.charged.id)
	{
		bGroundFinisherPending = true;
	}
	LastHitTarget = Victim;
	SinceCombat = 0.f;
	const FVector NumberAt = Victim->GetActorLocation() + FVector(0.f, 0.f, 120.f);
	Target->ReceiveHit(Outcome, Direction);
	Outcome.brokeGuard = !bWasVulnerable && Target->GetBreak().vulnerable();
	if (Outcome.brokeGuard && bFromAbility)
	{
		BrokenThisUse.AddUnique(Victim);
	}
	else if (!bFromAbility || Outcome.releases)
	{
		BrokenThisUse.Remove(Victim);
	}
	if (Target->IsAlive() && (Hit.launch > 0.0 || Hit.knockback > 0.0))
	{
		// Lanzamiento al aire y empujón (Patada/Tajo ascendente, Golpe de palma).
		Target->ApplyKnock(Direction.GetSafeNormal2D() * Hit.knockback + FVector(0.f, 0.f, Hit.launch));
	}

	// Sensación de fuerza (2.2): micro-pausa y sacudida proporcionales al golpe. Las ondas lejanas no paran al jugador.
	if (!StageImpact(Victim, Hit, Outcome, Direction, bFromProjectile) && !bFromProjectile)
	{
		const float Hitstop = static_cast<float>(Hit.hitstop) * HitstopScale * (Outcome.finisher ? 2.f : 1.f);
		StartHitstop(Hitstop, Victim, true);
	}
	ShakeStrength = FMath::Max(ShakeStrength, static_cast<float>(Hit.cameraShake) * CameraShakeScale * (Outcome.finisher ? 1.6f : 1.f) * (bFromProjectile ? 0.5f : 1.f));
	FeelImpact(Victim, Hit, Outcome, Direction, bFromProjectile);

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AForgeHUD* Hud = Cast<AForgeHUD>(PC->GetHUD()))
		{
			Hud->AddDamageNumber(NumberAt, Outcome.damage, Outcome.critical, Outcome.finisher, Outcome.brokeGuard, Outcome.counter, Outcome.weakPoint);
		}
	}

	forge::MetricEvent& Event = Metrics.add(SessionTime(), "golpe");
	Event.tags.push_back({"accion", Hit.id});
	Event.tags.push_back({"arma", forge::familyName(ActiveFamily)});
	Event.tags.push_back({"objetivo", TCHAR_TO_UTF8(*Target->GetCombatantName())});
	Event.values.push_back({"dano", Outcome.damage});
	Event.values.push_back({"dano_efectivo", Outcome.effectiveDamage});
	Event.values.push_back({"impacto", Outcome.impact});
	Event.values.push_back({"critico", Outcome.critical ? 1.0 : 0.0});
	Event.values.push_back({"remate", Outcome.finisher ? 1.0 : 0.0});
	Event.values.push_back({"suelta", Outcome.releases ? 1.0 : 0.0});
	Event.values.push_back({"ruptura", Outcome.brokeGuard ? 1.0 : 0.0});
	Event.values.push_back({"contraataque", Outcome.counter ? 1.0 : 0.0});
	Event.values.push_back({"punto_debil", Outcome.weakPoint ? 1.0 : 0.0});
	Event.values.push_back({"habilidad", CurrentAbility || bFromProjectile ? 1.0 : 0.0});

	// Ímpetu (1.6): cada golpe que conecta llena el medidor, salvo los de la propia definitiva.
	const bool bUltimateHit = (CurrentAbility && CurrentAbility->kind == forge::AbilityKind::Ultimate) || UltimateLeft > 0.f;
	if (!bUltimateHit)
	{
		AddMomentum(Abilities.config().momentumPerHit);
	}

	GrantCombatExperience(Outcome, Hit);
	return true;
}

void AForgeCharacter::ApplyProjectileHit(AActor* Victim, const forge::AttackAction& Action, const FVector& Direction)
{
	if (IsDead())
	{
		return;
	}
	ApplyHitTo(Victim, Action, Direction, false, true);
}

void AForgeCharacter::GrantCombatExperience(const forge::HitOutcome& Outcome, const forge::AttackAction& Action)
{
	// El contraataque usa los coeficientes de «contraataque perfecto» de la tabla de 1.3.1.
	const double Technical = Outcome.counter ? Defense.config().counterTechnicalCoef : Action.technicalCoef;
	const double Power = Outcome.counter ? Defense.config().counterPowerCoef : Action.powerCoef;
	const forge::Skill Affinity = forge::affinityOf(ActiveFamily);
	const int32 AffinityBefore = ProgressionModel.level(Affinity);
	const forge::XpAwards Awards = forge::xpForMeleeHit(ProgressionModel,
		{Affinity, Outcome.effectiveDamage, Technical, Power}, ExperienceSettings);
	for (const forge::XpAward& Award : Awards)
	{
		const forge::GrantResult Result = ProgressionModel.grant(Award.skill, Award.amount, Award.source);
		forge::MetricEvent& Event = Metrics.add(SessionTime(), "xp");
		Event.tags.push_back({"disciplina", forge::skillName(Award.skill)});
		Event.tags.push_back({"origen", Action.id});
		Event.values.push_back({"xp", Result.xpGranted});
		Event.values.push_back({"nivel", static_cast<double>(Result.levelAfter)});
	}
	CheckAffinityUnlocks(AffinityBefore, ActiveFamily);
}

// ---------------------------------------------------------------- Sensación de golpe

void AForgeCharacter::StartHitstop(float Seconds, AActor* Other, bool bStruck)
{
	if (Seconds <= 0.f)
	{
		return;
	}
	// Se suman las víctimas del mismo golpe: si solo se recordara la última, las demás se quedarían congeladas.
	CustomTimeDilation = 0.02f;
	if (Other)
	{
		Other->CustomTimeDilation = 0.02f;
		HitstopActors.AddUnique(Other);
		IForgeCombatant* Struck = bStruck && Seconds >= 0.05f ? Cast<IForgeCombatant>(Other) : nullptr;
		if (Struck)
		{
			Struck->Shudder(Seconds, Other->GetActorLocation() - GetActorLocation());
		}
	}
	HitstopEndRealTime = FMath::Max(HitstopEndRealTime, GetWorld()->GetRealTimeSeconds() + Seconds);
}

void AForgeCharacter::UpdateHitstop()
{
	if (HitstopEndRealTime <= 0.0 || GetWorld()->GetRealTimeSeconds() < HitstopEndRealTime)
	{
		return;
	}
	HitstopEndRealTime = 0.0;
	CustomTimeDilation = 1.f;
	for (const TWeakObjectPtr<AActor>& Actor : HitstopActors)
	{
		if (Actor.IsValid())
		{
			Actor->CustomTimeDilation = 1.f;
		}
	}
	HitstopActors.Reset();
}

void AForgeCharacter::UpdateCameraShake(float DeltaSeconds)
{
	// Tiempo real para que la sacudida se vea también durante la micro-pausa.
	const float RealDelta = FMath::Min(static_cast<float>(GetWorld()->DeltaRealTimeSeconds), 0.1f);
	const bool bHeld = HitstopEndRealTime > 0.0;
	if (ShakeStrength > LastShakeStrength + 0.01f)
	{
		// Sacudida nueva: va en la dirección del golpe. Las que no vienen de un golpe son un bote con algo de lado.
		const bool bAimed = ShakeAxisFrame + 2 >= GFrameCounter && ShakeAxis.SizeSquared() > 0.02;
		ShakeMotion.hit(ShakeStrength, bAimed ? ShakeAxis.X : 0.3, bAimed ? ShakeAxis.Y : 1.0);
	}
	ShakeStrength = FMath::Max(0.f, ShakeStrength - RealDelta * 4.f);
	LastShakeStrength = ShakeStrength;
	const forge::ShakeOffset Shake = ShakeMotion.tick(RealDelta, bHeld);
	// Empujón hacia donde va el golpe (o el que se recibe) y golpe de campo de visión: vuelven solos muy deprisa.
	// En la micro-pausa el empujón se queda casi quieto: se ve, y suelta cuando sigue el golpe.
	CameraKickOffset *= FMath::Exp(-RealDelta * (bHeld ? 3.f : 13.f));
	FovPunchLeft *= FMath::Exp(-RealDelta * 9.f);
	HurtGlow = FMath::Max(0.f, HurtGlow - RealDelta * 1.7f);
	CameraBoom->SocketOffset = BaseSocketOffset + CameraKickOffset + FVector(0.0, Shake.side, Shake.up);
	FollowCamera->SetFieldOfView(BaseFov - FovPunchLeft);
	const forge::CameraPose& Pose = DramaCamera.pose();
	CameraBoom->TargetArmLength = CameraDistance - static_cast<float>(Pose.dolly) * DramaCameraMove;
	FollowCamera->SetRelativeRotation(FRotator(0.f, 0.f, static_cast<float>(Pose.roll) * DramaCameraMove + static_cast<float>(Shake.roll)));
}

// ---------------------------------------------------------------- Panel de pruebas

void AForgeCharacter::ForgeNivel(const FString& Disciplina, int32 Nivel)
{
	EnsureTestSlot();
	const FString Wanted = Normalize(Disciplina);
	for (std::size_t i = 0; i < forge::kSkillCount; ++i)
	{
		const forge::Skill Skill = static_cast<forge::Skill>(i);
		const FString Name = Normalize(UTF8_TO_TCHAR(forge::skillName(Skill)));
		if (Name == Wanted || Name.Contains(Wanted))
		{
			ProgressionModel.setLevel(Skill, FMath::Clamp(Nivel, 1, 99));
			Abilities.autoEquip(forge::WeaponFamily::Gauntlets, ProgressionModel.level(forge::Skill::AffinityGauntlets));
			Abilities.autoEquip(forge::WeaponFamily::Sword, ProgressionModel.level(forge::Skill::AffinitySword));
			RefreshWeaponStats();
			StaminaModel.setLimits(GetMaxStamina(), GetStaminaRegen());
			Health = GetMaxHealth();
			SyncWatchedLevels();
			return;
		}
	}
}

void AForgeCharacter::ForgePerfil(const FString& Perfil)
{
	const FString P = Perfil.ToLower();
	if (P != TEXT("x1"))
	{
		EnsureTestSlot();  // Un perfil acelerado no debe inflar la partida real
	}
	forge::BalanceProfile Profile = forge::BalanceProfile::Normal;
	if (P == TEXT("x5")) Profile = forge::BalanceProfile::Development;
	else if (P == TEXT("x2")) Profile = forge::BalanceProfile::Testing;
	else if (P == TEXT("x075")) Profile = forge::BalanceProfile::Extended;
	ProgressionModel.setProfile(Profile);
	Metrics.setSessionInfo("hito14", forge::profileName(Profile));
}

void AForgeCharacter::ForgePeso(float Peso)
{
	TestEquipmentWeight = FMath::Max(0.f, Peso);
}

void AForgeCharacter::ForgeExportar()
{
	const FString Path = ExportMetrics();
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Green, FString::Printf(TEXT("Metricas exportadas: %s"), *Path));
	}
}

FString AForgeCharacter::ExportMetrics()
{
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Metricas");
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString Base = Dir / FString::Printf(TEXT("sesion_%s"), *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
	FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Metrics.toCsv().c_str())), *(Base + TEXT(".csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Metrics.toJson().c_str())), *(Base + TEXT(".json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	return Base + TEXT(".csv");
}

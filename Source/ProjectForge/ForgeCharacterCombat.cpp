// Golpes del personaje (hito 3): combo ligero, golpe cargado, impacto, ruptura, remate,
// micro-pausa, sacudida de cámara, XP, métricas y panel de pruebas.
#include "ForgeCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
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
	forge::WeaponProfile Weapon;
	Weapon.damage = WeaponDamage;
	Weapon.strengthWeight = WeaponStrengthWeight;
	return forge::meleeDamage(ProgressionModel, Weapon, AttributeSettings).value();
}

float AForgeCharacter::GetChargeFraction() const
{
	if (!bAttackHeld || AttackHeldTime < Moveset.charge.minHold)
	{
		return 0.f;
	}
	return FMath::Max(0.01f, static_cast<float>(forge::chargeFraction(Moveset.charge, AttackHeldTime)));
}

// ---------------------------------------------------------------- Entrada

void AForgeCharacter::AttackPressed()
{
	bAttackHeld = true;
	AttackHeldTime = 0.f;
}

void AForgeCharacter::AttackReleased()
{
	const float Held = AttackHeldTime;
	bAttackHeld = false;
	AttackHeldTime = 0.f;

	if (MoveState == EForgeMoveState::Climbing || MoveState == EForgeMoveState::Dodging ||
		MoveState == EForgeMoveState::Parrying || MoveState == EForgeMoveState::Staggered || IsDead())
	{
		return;
	}
	if (Held >= Moveset.charge.minHold)
	{
		if (MoveState == EForgeMoveState::Attacking)
		{
			CancelAttack();
		}
		StartAttack(forge::chargedAction(Moveset, Held), ChargedAnim);
		return;
	}
	// Tras una esquiva perfecta, el golpe básico es el contraataque del arma (guanteletes: acercamiento + uppercut).
	if (MoveState != EForgeMoveState::Attacking && Defense.counterFromDodge() && Moveset.counter.gapClose > 0.0)
	{
		StartCounterDash();
		return;
	}
	// Golpe ligero: si hay uno en curso se encadena al terminar (búfer de entrada).
	if (MoveState == EForgeMoveState::Attacking)
	{
		bQueuedLight = true;
		return;
	}
	const int32 Step = Combo.step();
	const forge::AttackAction& Action = Combo.nextLight();
	StartAttack(Action, ComboAnims.IsValidIndex(Step) ? ComboAnims[Step].Get() : nullptr);
}

void AForgeCharacter::TogglePanel()
{
	bPanelVisible = !bPanelVisible;
}

// ---------------------------------------------------------------- Ataque

void AForgeCharacter::FaceAttackTarget()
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
			const float Dist = To.Size2D();
			if (Dist < Best && (To.GetSafeNormal2D() | Want) > 0.5f)
			{
				Best = Dist;
				Target = Candidate;
			}
		}
	}
	if (Target)
	{
		SetActorRotation((Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
	}
	else if (!GetLastMovementInputVector().IsNearlyZero())
	{
		SetActorRotation(GetLastMovementInputVector().GetSafeNormal2D().Rotation());
	}
}

void AForgeCharacter::StartCounterDash()
{
	// Mismo dash que la esquiva (Shift), pero automático y hacia el enemigo; al acabar sale el uppercut.
	// Va aparte del golpe porque la animación del golpe trae movimiento propio y anulaba el acercamiento.
	forge::AttackAction Uppercut = Moveset.counter;
	Uppercut.gapClose = 0.0;
	AActor* Target = FindGapCloseTarget(Moveset.counter.gapClose);
	CounterTarget.Reset();
	const float Gap = Target ? FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) - GapCloseStopDistance : 0.f;
	if (!Target || Gap <= 20.f)
	{
		StartAttack(Uppercut, CounterAnim);  // Ya está pegado: uppercut directo
		return;
	}
	const FVector Direction = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const float Duration = FMath::Max(0.05f, CounterDashDuration);
	DodgeVelocity = Direction * (Gap / Duration);
	DodgeTimeLeft = Duration;
	MoveState = EForgeMoveState::Dodging;
	bCounterDashPending = true;
	bSprinting = false;
	SetActorRotation(Direction.Rotation());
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
		return IsValidTarget(Actor) && FVector::Dist2D(Actor->GetActorLocation(), GetActorLocation()) <= Range;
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
		const double Dist = FVector::Dist2D(Candidate->GetActorLocation(), GetActorLocation());
		if (Dist < BestDist)
		{
			BestDist = Dist;
			Best = Candidate;
		}
	}
	return Best;
}

void AForgeCharacter::StartAttack(const forge::AttackAction& Action, UAnimSequence* Anim)
{
	CurrentAttack = Action;
	CurrentAttack.windup *= AttackTimeScale;
	CurrentAttack.recovery *= AttackTimeScale;
	AttackElapsed = 0.f;
	bHitDone = false;
	bQueuedLight = false;
	MoveState = EForgeMoveState::Attacking;
	bSprinting = false;
	FaceAttackTarget();
	CurrentLungeSpeed = LungeSpeed;
	if (Action.gapClose > 0.0)
	{
		// Acercamiento: recorre durante la preparación la distancia hasta el objetivo (2.3, contraataque).
		if (AActor* Target = FindGapCloseTarget(Action.gapClose))
		{
			SetActorRotation((Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
			const float Gap = FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) - GapCloseStopDistance;
			CurrentLungeSpeed = FMath::Max(LungeSpeed, Gap / FMath::Max(0.05f, static_cast<float>(CurrentAttack.windup)));
			// Que el límite de velocidad al andar no frene el acercamiento; UpdateSpeed lo restaura al acabar.
			GetCharacterMovement()->MaxWalkSpeed = FMath::Max(GetCharacterMovement()->MaxWalkSpeed, CurrentLungeSpeed);
			SetDashBraking(true);
		}
		CounterTarget.Reset();
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->Velocity = GetActorForwardVector() * CurrentLungeSpeed;

	if (Anim)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			// La animación se ajusta a la duración del golpe para que encaje con la lógica.
			const float Duration = static_cast<float>(CurrentAttack.windup + CurrentAttack.recovery);
			const float Rate = FMath::Clamp(Anim->GetPlayLength() / FMath::Max(0.1f, Duration), 0.5f, 3.f);
			AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, ForgeSlot, 0.05f, 0.1f, Rate);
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
	MoveState = StaminaModel.exhausted() ? EForgeMoveState::Exhausted : EForgeMoveState::Walking;
	UpdateSpeed();
}

void AForgeCharacter::UpdateAttack(float DeltaSeconds)
{
	AttackElapsed += DeltaSeconds;
	// Pequeño avance solo durante la preparación del golpe.
	if (AttackElapsed < CurrentAttack.windup)
	{
		GetCharacterMovement()->Velocity = GetActorForwardVector() * CurrentLungeSpeed;
	}
	else if (!bHitDone)
	{
		bHitDone = true;
		SetDashBraking(false);
		GetCharacterMovement()->Velocity = FVector::ZeroVector;
		PerformHitCheck();
	}
	if (AttackElapsed >= CurrentAttack.windup + CurrentAttack.recovery)
	{
		const bool bChain = bQueuedLight;
		MoveState = StaminaModel.exhausted() ? EForgeMoveState::Exhausted : EForgeMoveState::Walking;
		UpdateSpeed();
		if (bChain)
		{
			const int32 Step = Combo.step();
			const forge::AttackAction& Next = Combo.nextLight();
			StartAttack(Next, ComboAnims.IsValidIndex(Step) ? ComboAnims[Step].Get() : nullptr);
		}
	}
}

void AForgeCharacter::PerformHitCheck()
{
	const FVector Start = GetActorLocation();
	const FVector End = Start + GetActorForwardVector() * CurrentAttack.reach;
	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeAttack), false, this);
	// Muñecos (estáticos con colisión dinámica) y enemigos (cápsula de tipo Pawn, que ignora el canal de visibilidad).
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Objects,
		FCollisionShape::MakeSphere(static_cast<float>(CurrentAttack.radius)), Params);

	TSet<AActor*> Done;
	// Tras un parry o una esquiva perfecta, el siguiente golpe es contraataque (crítico por ejecución).
	const bool bCounter = Defense.counterReady();
	for (const FHitResult& Hit : Hits)
	{
		AActor* Victim = Hit.GetActor();
		IForgeCombatant* Target = Cast<IForgeCombatant>(Victim);
		if (!Target || !Target->IsAlive() || Done.Contains(Victim))
		{
			continue;
		}
		Done.Add(Victim);

		forge::HitContext Context;
		Context.baseDamage = GetMeleeDamage();
		Context.statCritChance = StatCritChance;
		Context.targetVulnerable = Target->GetBreak().vulnerable();
		Context.counter = bCounter;
		Context.targetHealth = Target->GetHealth();
		forge::HitOutcome Outcome = forge::resolvePlayerHit(CurrentAttack, Context, Rng, AttributeSettings);

		const bool bWasVulnerable = Context.targetVulnerable;
		LastHitTarget = Victim;
		SinceCombat = 0.f;
		const FVector NumberAt = Victim->GetActorLocation() + FVector(0.f, 0.f, 120.f);
		Target->ReceiveHit(Outcome, GetActorForwardVector());
		Outcome.brokeGuard = !bWasVulnerable && Target->GetBreak().vulnerable();

		// Sensación de fuerza (2.2): micro-pausa y sacudida proporcionales al golpe.
		const float Hitstop = static_cast<float>(CurrentAttack.hitstop) * HitstopScale * (Outcome.finisher ? 2.f : 1.f);
		StartHitstop(Hitstop, Victim);
		ShakeStrength = FMath::Max(ShakeStrength, static_cast<float>(CurrentAttack.cameraShake) * CameraShakeScale * (Outcome.finisher ? 1.6f : 1.f));

		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (AForgeHUD* Hud = Cast<AForgeHUD>(PC->GetHUD()))
			{
				Hud->AddDamageNumber(NumberAt, Outcome.damage, Outcome.critical, Outcome.finisher, Outcome.brokeGuard, Outcome.counter);
			}
		}

		forge::MetricEvent& Event = Metrics.add(SessionTime(), "golpe");
		Event.tags.push_back({"accion", CurrentAttack.id});
		Event.tags.push_back({"arma", "guanteletes"});
		Event.tags.push_back({"objetivo", TCHAR_TO_UTF8(*Target->GetCombatantName())});
		Event.values.push_back({"dano", Outcome.damage});
		Event.values.push_back({"dano_efectivo", Outcome.effectiveDamage});
		Event.values.push_back({"impacto", Outcome.impact});
		Event.values.push_back({"critico", Outcome.critical ? 1.0 : 0.0});
		Event.values.push_back({"remate", Outcome.finisher ? 1.0 : 0.0});
		Event.values.push_back({"ruptura", Outcome.brokeGuard ? 1.0 : 0.0});
		Event.values.push_back({"contraataque", Outcome.counter ? 1.0 : 0.0});

		GrantCombatExperience(Outcome);
	}
	if (bCounter && Done.Num() > 0)
	{
		Defense.consumeCounter();
	}
}

void AForgeCharacter::GrantCombatExperience(const forge::HitOutcome& Outcome)
{
	// El contraataque usa los coeficientes de «contraataque perfecto» de la tabla de 1.3.1.
	const double Technical = Outcome.counter ? Defense.config().counterTechnicalCoef : CurrentAttack.technicalCoef;
	const double Power = Outcome.counter ? Defense.config().counterPowerCoef : CurrentAttack.powerCoef;
	const forge::XpAwards Awards = forge::xpForMeleeHit(ProgressionModel,
		{forge::Skill::AffinityGauntlets, Outcome.effectiveDamage, Technical, Power}, ExperienceSettings);
	for (const forge::XpAward& Award : Awards)
	{
		const forge::GrantResult Result = ProgressionModel.grant(Award.skill, Award.amount, Award.source);
		forge::MetricEvent& Event = Metrics.add(SessionTime(), "xp");
		Event.tags.push_back({"disciplina", forge::skillName(Award.skill)});
		Event.tags.push_back({"origen", CurrentAttack.id});
		Event.values.push_back({"xp", Result.xpGranted});
		Event.values.push_back({"nivel", static_cast<double>(Result.levelAfter)});
	}
}

// ---------------------------------------------------------------- Sensación de golpe

void AForgeCharacter::StartHitstop(float Seconds, AActor* Other)
{
	if (Seconds <= 0.f)
	{
		return;
	}
	CustomTimeDilation = 0.02f;
	HitstopActors.Reset();
	if (Other)
	{
		Other->CustomTimeDilation = 0.02f;
		HitstopActors.Add(Other);
	}
	HitstopEndRealTime = GetWorld()->GetRealTimeSeconds() + Seconds;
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
	const float RealDelta = CustomTimeDilation > 0.f ? DeltaSeconds / CustomTimeDilation : DeltaSeconds;
	ShakeStrength = FMath::Max(0.f, ShakeStrength - RealDelta * 4.f);
	const float Amount = ShakeStrength * ShakeStrength * 12.f;
	CameraBoom->SocketOffset = BaseSocketOffset + FVector(0.f, FMath::FRandRange(-Amount, Amount), FMath::FRandRange(-Amount, Amount));
}

// ---------------------------------------------------------------- Panel de pruebas

void AForgeCharacter::ForgeNivel(const FString& Disciplina, int32 Nivel)
{
	const FString Wanted = Normalize(Disciplina);
	for (std::size_t i = 0; i < forge::kSkillCount; ++i)
	{
		const forge::Skill Skill = static_cast<forge::Skill>(i);
		const FString Name = Normalize(UTF8_TO_TCHAR(forge::skillName(Skill)));
		if (Name == Wanted || Name.Contains(Wanted))
		{
			ProgressionModel.setLevel(Skill, FMath::Clamp(Nivel, 1, 99));
			StaminaModel.setLimits(forge::maxStamina(ProgressionModel, AttributeSettings).value(),
				forge::staminaRegen(ProgressionModel, AttributeSettings).value());
			Health = GetMaxHealth();
			return;
		}
	}
}

void AForgeCharacter::ForgePerfil(const FString& Perfil)
{
	const FString P = Perfil.ToLower();
	forge::BalanceProfile Profile = forge::BalanceProfile::Normal;
	if (P == TEXT("x5")) Profile = forge::BalanceProfile::Development;
	else if (P == TEXT("x2")) Profile = forge::BalanceProfile::Testing;
	else if (P == TEXT("x075")) Profile = forge::BalanceProfile::Extended;
	ProgressionModel.setProfile(Profile);
	Metrics.setSessionInfo("hito5", forge::profileName(Profile));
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

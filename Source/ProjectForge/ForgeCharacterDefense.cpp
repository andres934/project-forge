// Defensa del personaje (hito 4): bloqueo (mantener clic derecho), bloqueo perfecto (toque sincronizado),
// parry (F), esquiva ante golpes reales, imparables, tambaleo, ruptura de guardia y contraataque.
// Las reglas viven en forge::DefenseState (núcleo); aquí solo entrada, estados, efectos y métricas.
#include "ForgeCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ForgeHUD.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "ForgeCombatant.h"
#include "TargetDummy.h"

// ---------------------------------------------------------------- Entrada

void AForgeCharacter::BlockPressed()
{
	if (IsMenuOpen())
	{
		return;
	}
	bBlockHeld = true;
	InterruptGather();
	if (MoveState == EForgeMoveState::Climbing || MoveState == EForgeMoveState::Dodging ||
		MoveState == EForgeMoveState::Staggered || MoveState == EForgeMoveState::Parrying ||
		MoveState == EForgeMoveState::Stance || IsDead())
	{
		return;
	}
	// El bloqueo cancela el golpe en curso (2.3: defensas cancelables desde combos).
	if (MoveState == EForgeMoveState::Attacking)
	{
		CancelAttack();
	}
	Defense.pressBlock();
	if (Defense.blocking())
	{
		MoveState = EForgeMoveState::Blocking;
		bSprinting = false;
		UpdateSpeed();
	}
}

void AForgeCharacter::BlockReleased()
{
	bBlockHeld = false;
	Defense.releaseBlock();
}

void AForgeCharacter::ParryPressed()
{
	InterruptGather();
	if (MoveState == EForgeMoveState::Climbing || MoveState == EForgeMoveState::Dodging ||
		MoveState == EForgeMoveState::Staggered || MoveState == EForgeMoveState::Parrying ||
		MoveState == EForgeMoveState::Stance || IsDead())
	{
		return;
	}
	if (!Defense.pressParry())
	{
		return;
	}
	if (MoveState == EForgeMoveState::Attacking)
	{
		CancelAttack();
	}
	MoveState = EForgeMoveState::Parrying;
	ParryPoseLeft = static_cast<float>(Defense.config().parryWindow) + 0.05f;
	bParryLanded = false;
	ParryMontage.Reset();
	UAnimSequence* Sweep = UsesDrama() ? NamedAnim(TEXT("parry_gesto")) : nullptr;
	if (UAnimInstance* AnimInstance = Sweep ? GetMesh()->GetAnimInstance() : nullptr)
	{
		SetAnimRootMotionTranslationScale(1.f);
		ParryMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(Sweep, TEXT("DefaultSlot"), 0.03f, 0.12f);
	}
	bSprinting = false;
	GetCharacterMovement()->StopMovementImmediately();
	Metrics.add(SessionTime(), "parry_intento");
}

// ---------------------------------------------------------------- Estado

void AForgeCharacter::ReturnToIdleState()
{
	MoveState = StaminaModel.exhausted() ? EForgeMoveState::Exhausted : EForgeMoveState::Walking;
	UpdateSpeed();
}

void AForgeCharacter::UpdateDefense(float DeltaSeconds)
{
	Defense.tick(DeltaSeconds, IsInvulnerable());
	SinceCombat += DeltaSeconds;

	if (Defense.takeParryFailed())
	{
		// Parry al aire: el personaje queda clavado un instante (2.3).
		bParryLanded = false;
		MoveState = EForgeMoveState::Parrying;
		ParryPoseLeft = static_cast<float>(Defense.config().parryFailRecovery);
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 110.f), TEXT("Parry fallido"), FLinearColor(0.7f, 0.7f, 0.7f), 1.3f);
		Metrics.add(SessionTime(), "parry_fallido");
	}

	// El bloqueo solo se mantiene en estados desde los que se puede guardar.
	const bool bCanGuard = MoveState == EForgeMoveState::Walking || MoveState == EForgeMoveState::Sprinting ||
		MoveState == EForgeMoveState::Exhausted || MoveState == EForgeMoveState::Blocking;
	Defense.holdBlock(bBlockHeld && bCanGuard);

	switch (MoveState)
	{
	case EForgeMoveState::Staggered:
		StaggerTimeLeft -= DeltaSeconds;
		if (StaggerTimeLeft <= 0.f)
		{
			ReturnToIdleState();
		}
		break;
	case EForgeMoveState::Parrying:
		ParryPoseLeft -= DeltaSeconds;
		if (ParryPoseLeft <= 0.f)
		{
			ComboMontage = ParryMontage;  // Al moverse o hacer otra cosa, el gesto se corta
			ReturnToIdleState();
		}
		break;
	case EForgeMoveState::Blocking:
		if (!Defense.blocking())
		{
			ReturnToIdleState();
		}
		break;
	case EForgeMoveState::Walking:
	case EForgeMoveState::Sprinting:
	case EForgeMoveState::Exhausted:
		if (Defense.blocking())
		{
			MoveState = EForgeMoveState::Blocking;
			bSprinting = false;
			UpdateSpeed();
		}
		break;
	default:
		break;
	}

	// La vida se regenera fuera de combate (1.5.4).
	if (SinceCombat >= AttributeSettings.outOfCombatDelay && Health < GetMaxHealth())
	{
		Health = FMath::Min(GetMaxHealth(), Health + GetMaxHealth() * AttributeSettings.healthRegenOutOfCombat * DeltaSeconds);
	}
}

void AForgeCharacter::StartStagger(float Seconds, const FVector& FromDirection)
{
	if (MoveState == EForgeMoveState::Attacking)
	{
		CancelAttack();
	}
	if (MoveState == EForgeMoveState::Stance)
	{
		EndStance();
	}
	InterruptGather();
	bQueuedLight = false;
	bDashStrikePending = false;
	MoveState = EForgeMoveState::Staggered;
	StaggerTimeLeft = Seconds;
	bSprinting = false;
	LaunchCharacter(FromDirection.GetSafeNormal2D() * KnockbackSpeed, true, false);
}

// ---------------------------------------------------------------- Golpe enemigo

void AForgeCharacter::ReceiveEnemyAttack(const forge::IncomingAttack& Attack, AActor* From, const std::string& HitSound)
{
	if (!From || IsDead())
	{
		return;
	}
	SinceCombat = 0.f;
	if (Attack.inReach)
	{
		InterruptGather();  // Un ataque que llega corta la recolección
	}
	if (UltimateLeft > 0.f && Attack.inReach)
	{
		// Definitiva en curso: el jugador no recibe daño (espectáculo, 1.6; configurable).
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 110.f), TEXT("Inmune"), FLinearColor(1.f, 0.85f, 0.3f), 1.2f);
		return;
	}

	const double Def = GetTotalDefence();
	forge::WeaponProfile Guard;
	Guard.stability = FMath::Clamp(ActiveWeapon.profile.stability + Passives.blockStability, 0.0, 0.95);
	const forge::DefenseOutcome Out = Defense.resolve(Attack, StaminaModel, ProgressionModel, Def, Guard, AttributeSettings, ExperienceSettings);

	const FVector Away = (GetActorLocation() - From->GetActorLocation()).GetSafeNormal2D();
	const FVector TextAt = GetActorLocation() + FVector(0.f, 0.f, 110.f);
	// Ráfaga (habilidad de mantener): postura fija con menos daño recibido.
	const double Taken = Out.hit.taken * (bChanneling && ChannelAbility ? 1.0 - FMath::Clamp(ChannelAbility->channel.damageReduction, 0.0, 1.0) : 1.0);
	Health = FMath::Max(0.0, Health - Taken);

	FeelDefense(Out, Taken, Away, From, HitSound);
	switch (Out.result)
	{
	case forge::DefenseResult::Hit:
		ShowFloatingText(TextAt, FString::Printf(TEXT("-%.0f"), Taken), FLinearColor(1.f, 0.2f, 0.2f), 1.8f);
		if (Health > 0.0)
		{
			PlayHitReact(From->GetActorLocation());
		}
		break;
	case forge::DefenseResult::Blocked:
		ShowFloatingText(TextAt, FString::Printf(TEXT("BLOQUEO  -%.0f"), Taken), FLinearColor(0.8f, 0.85f, 1.f), 1.6f);
		break;
	case forge::DefenseResult::PerfectBlock:
		ShowFloatingText(TextAt, TEXT("BLOQUEO PERFECTO"), FLinearColor(1.f, 0.85f, 0.2f), 2.f);
		AddMomentum((Abilities.config().momentumPerPerfectBlock));
		StartHitstop(0.05f * HitstopScale, From);
		break;
	case forge::DefenseResult::Parried:
		ShowFloatingText(TextAt, TEXT("PARRY"), FLinearColor(0.3f, 1.f, 1.f), 2.4f);
		if (IForgeCombatant* Attacker = Cast<IForgeCombatant>(From))
		{
			Attacker->ReceiveParry(Out.enemyBreakImpact, -Away);
		}
		StartHitstop(0.08f * HitstopScale, From);
		ShakeStrength = FMath::Max(ShakeStrength, 0.35f * CameraShakeScale);
		ParryPoseLeft = FMath::Min(ParryPoseLeft, 0.1f);  // Desviado: libre para contraatacar
		bParryLanded = true;
		CounterTarget = From;
		StagePerfect(forge::parryStaging(DramaRules));
		AddMomentum((Abilities.config().momentumPerParry));
		if (Out.fromStance && bStanceAutoCounter && MoveState == EForgeMoveState::Stance)
		{
			// Postura de flujo: contraataca sola contra quien la golpeó.
			const forge::AttackAction Strike = StanceCounter;
			const forge::AbilityDef* Ability = StanceAbility;
			EndStance();
			SetActorRotation((From->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
			UAnimSequence* CounterLook = AbilityExtraAnim(Ability, TEXT("_contra"));
			StartAttack(Strike, CounterLook ? CounterLook : CounterAnimFor(), Ability);
		}
		break;
	case forge::DefenseResult::Dodged:
		ShowFloatingText(TextAt, TEXT("Esquiva"), FLinearColor(0.6f, 1.f, 0.6f), 1.4f);
		break;
	case forge::DefenseResult::PerfectDodge:
		ShowFloatingText(TextAt, TEXT("ESQUIVA PERFECTA"), FLinearColor(0.3f, 1.f, 0.3f), 2.f);
		CounterTarget = From;
		StagePerfect(forge::dodgeStaging(DramaRules));
		AddMomentum((Abilities.config().momentumPerPerfectDodge));
		break;
	case forge::DefenseResult::Missed:
		break;
	}

	if (bChanneling && (Out.guardBroken || Out.staggered))
	{
		// Inamovible mientras mantiene la Ráfaga: ni tambaleo ni guardia rota.
		ShowFloatingText(TextAt + FVector(0.f, 0.f, 45.f), TEXT("Inamovible"), FLinearColor(1.f, 0.8f, 0.4f), 1.2f);
	}
	else if (Out.guardBroken)
	{
		ShowFloatingText(TextAt + FVector(0.f, 0.f, 45.f), TEXT("GUARDIA ROTA"), FLinearColor(1.f, 0.45f, 0.1f), 2.f);
		StartStagger(GuardBreakSeconds, Away);
	}
	else if (Out.staggered)
	{
		ShowFloatingText(TextAt + FVector(0.f, 0.f, 45.f), TEXT("Tambaleo"), FLinearColor(1.f, 0.6f, 0.3f), 1.4f);
		StartStagger(StaggerSeconds, Away);
	}
	if (Taken > 0.0)
	{
		InterruptHands();  // Un golpe corta el cambio de conjunto (3.4) y la poción
		ShakeStrength = FMath::Max(ShakeStrength, FMath::Clamp(static_cast<float>(Attack.impact) / 100.f, 0.15f, 0.6f) * CameraShakeScale);
	}

	if (Out.result != forge::DefenseResult::Missed)
	{
		forge::MetricEvent& Event = Metrics.add(SessionTime(), "defensa");
		Event.tags.push_back({"resultado", forge::defenseResultName(Out.result)});
		if (const IForgeCombatant* Attacker = Cast<IForgeCombatant>(From))
		{
			Event.tags.push_back({"atacante", TCHAR_TO_UTF8(*Attacker->GetCombatantName())});
			if (!Attacker->GetAttackLabel().IsEmpty())
			{
				Event.tags.push_back({"tecnica", TCHAR_TO_UTF8(*Attacker->GetAttackLabel())});
			}
		}
		Event.tags.push_back({"ataque", Attack.unblockable ? "imparable" : "normal"});
		Event.values.push_back({"dano", Attack.damage});
		Event.values.push_back({"recibido", Taken});
		Event.values.push_back({"armadura", Out.hit.byArmour});
		Event.values.push_back({"bloqueado", Out.hit.byBlock});
		Event.values.push_back({"estamina", Out.hit.staminaCost});
		Event.values.push_back({"tambaleo", Out.staggered ? 1.0 : 0.0});
		Event.values.push_back({"guardia_rota", Out.guardBroken ? 1.0 : 0.0});
	}

	ApplyAwards(Out.xp, forge::defenseResultName(Out.result));

	if (Health <= 0.0)
	{
		Die();
	}
}

void AForgeCharacter::ApplyAwards(const forge::XpAwards& Awards, const char* Origin)
{
	const int VitalityBefore = ProgressionModel.level(forge::Skill::Vitality);
	for (const forge::XpAward& Award : Awards)
	{
		const forge::GrantResult Result = ProgressionModel.grant(Award.skill, Award.amount, Award.source);
		forge::MetricEvent& Event = Metrics.add(SessionTime(), "xp");
		Event.tags.push_back({"disciplina", forge::skillName(Award.skill)});
		Event.tags.push_back({"origen", Origin});
		Event.values.push_back({"xp", Result.xpGranted});
		Event.values.push_back({"nivel", static_cast<double>(Result.levelAfter)});
	}
	// Subir Vitalidad cura del todo, también en pleno combate (1.5.4).
	if (ProgressionModel.level(forge::Skill::Vitality) != VitalityBefore)
	{
		Health = GetMaxHealth();
	}
}

void AForgeCharacter::ShowFloatingText(const FVector& Location, const FString& Text, const FLinearColor& Color, float Scale)
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AForgeHUD* Hud = Cast<AForgeHUD>(PC->GetHUD()))
		{
			Hud->AddFloatingText(Location, Text, Color, Scale);
		}
	}
}

// ---------------------------------------------------------------- Panel de pruebas

void AForgeCharacter::ForgeMunecos(int32 Atacan)
{
	for (TActorIterator<ATargetDummy> It(GetWorld()); It; ++It)
	{
		It->bAttacks = Atacan != 0;
	}
}

void AForgeCharacter::ForgePatron(const FString& Patron)
{
	for (TActorIterator<ATargetDummy> It(GetWorld()); It; ++It)
	{
		It->AttackPattern = Patron.ToUpper();
	}
}

void AForgeCharacter::PlayHitReact(const FVector& FromAttacker)
{
	// Solo si no está golpeando ni esquivando: la reacción no debe cortar una acción del jugador.
	if (HitReactAnims.Num() == 0 || MoveState == EForgeMoveState::Attacking || MoveState == EForgeMoveState::Dodging)
	{
		return;
	}
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (!AnimInstance)
	{
		return;
	}
	// Orden: delante, detrás, izquierda, derecha (con menos de 4 se usa la primera).
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale((FromAttacker - GetActorLocation()).GetSafeNormal2D());
	int32 Pick = 0;
	if (HitReactAnims.Num() >= 4)
	{
		Pick = FMath::Abs(Local.X) >= FMath::Abs(Local.Y) ? (Local.X >= 0.f ? 0 : 1) : (Local.Y < 0.f ? 2 : 3);
	}
	AnimInstance->PlaySlotAnimationAsDynamicMontage(HitReactAnims[Pick], TEXT("DefaultSlot"), 0.05f, 0.15f, 1.f);
}

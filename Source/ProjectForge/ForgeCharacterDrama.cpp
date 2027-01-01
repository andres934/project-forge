// Puesta en escena de los golpes con guanteletes (Paola, 24 dic: combate con la sensación de un anime): pausa, cámara lenta, cámara,
// fotograma de impacto, siluetas del latigazo y remate. Cuánto y cuándo lo decide el núcleo (forge/Drama.h); aquí se aplica.
// «ForgeAnime 0» devuelve el combate de antes para comparar.
#include "ForgeCharacter.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "ForgeCombatant.h"
#include "ForgeFeel.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
constexpr int32 GhostCount = 8;
constexpr float WarmUpSeconds = 0.3f;
const FLinearColor GhostColor(0.10f, 0.72f, 1.f);
const FLinearColor GhostGold(1.f, 0.66f, 0.14f);
const FLinearColor GhostWind(0.45f, 1.f, 0.72f);
} // namespace

void AForgeCharacter::SetupDrama()
{
	for (const FSoftObjectPath& Path : AnimeComboAnimPaths)
	{
		if (UAnimSequence* Anim = Cast<UAnimSequence>(Path.TryLoad()))
		{
			AnimeComboAnims.Add(Anim);
		}
	}
	if (AnimeComboAnims.Num() != AnimeComboAnimPaths.Num())
	{
		AnimeComboAnims.Reset();  // A medias, mejor el combo de siempre entero
		UE_LOG(LogTemp, Warning, TEXT("[Combate] Faltan las animaciones del combo anime: ejecuta Tools/Editor/create_fist_anims.py"));
	}
	RefreshComboStyle();
	if (UMaterialInterface* Frame = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Local/Combate/M_FotogramaImpacto.M_FotogramaImpacto"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		// Unos instantes encendido sin verse al empezar: si no, el primer remate daría un tirón al prepararlo.
		FramePaint = UMaterialInstanceDynamic::Create(Frame, this);
		FramePaint->SetScalarParameterValue(TEXT("Fuerza"), 0.f);
		FollowCamera->PostProcessSettings.AddBlendable(FramePaint.Get(), 1.f);
		FrameLeft = WarmUpSeconds;
		FrameTotal = 0.f;
	}
	if (UMaterialInterface* Gray = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Local/Combate/M_MundoSinColor.M_MundoSinColor"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		GrayPaint = UMaterialInstanceDynamic::Create(Gray, this);
		GrayPaint->SetScalarParameterValue(TEXT("Fuerza"), 0.f);
		FollowCamera->PostProcessSettings.AddBlendable(GrayPaint.Get(), 1.f);
		GrayWarmUp = WarmUpSeconds;
	}
	if (!FramePaint)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Combate] Falta M_FotogramaImpacto: ejecuta Tools/Editor/create_combat_fx.py"));
	}
}

void AForgeCharacter::StagePerfect(const forge::Staging& Stage)
{
	if (!bAnimeCombat || DramaSlowMotion <= 0.f)
	{
		return;
	}
	SlowStage = Stage;
	SlowStart = GetWorld()->GetRealTimeSeconds();
	bSlowing = bDodgeSlow = true;
	DramaCamera.play(SlowStage.camera);
	if (!GrayPaint || DramaGray <= 0.f)
	{
		return;
	}
	// El jugador se distingue por su profundidad propia: solo la escribe él, y solo este rato.
	TInlineComponentArray<UPrimitiveComponent*> Parts(this);
	for (UPrimitiveComponent* Part : Parts)
	{
		if (Part->IsVisible() && !Part->bRenderCustomDepth && !Ghosts.ContainsByPredicate([Part](const FGhost& G) { return G.Body == Part; }))
		{
			Part->SetRenderCustomDepth(true);
			GrayParts.Add(Part);
		}
	}
	FollowCamera->PostProcessSettings.AddBlendable(GrayPaint.Get(), 1.f);
}

void AForgeCharacter::UpdateDodgeGray(double WorldSpeed)
{
	if (HitstopEndRealTime <= 0.0)
	{
		CustomTimeDilation = static_cast<float>(forge::dodgeOwnSpeed(WorldSpeed, DramaRules));
	}
	if (GrayPaint)
	{
		GrayPaint->SetScalarParameterValue(TEXT("Fuerza"), static_cast<float>(forge::dodgeGray(WorldSpeed, DramaRules)) * FMath::Clamp(DramaGray, 0.f, 1.f));
	}
}

void AForgeCharacter::EndDodgeSlow()
{
	if (!bDodgeSlow)
	{
		return;
	}
	bDodgeSlow = false;
	if (HitstopEndRealTime <= 0.0)
	{
		CustomTimeDilation = 1.f;
	}
	for (const TWeakObjectPtr<UPrimitiveComponent>& Part : GrayParts)
	{
		if (Part.IsValid())
		{
			Part->SetRenderCustomDepth(false);
		}
	}
	GrayParts.Reset();
	if (GrayPaint)
	{
		GrayPaint->SetScalarParameterValue(TEXT("Fuerza"), 0.f);
		FollowCamera->PostProcessSettings.RemoveBlendable(GrayPaint.Get());
	}
}

bool AForgeCharacter::StartAnswer()
{
	const bool bDodge = Defense.counterFromDodge();
	const double Range = forge::answerAction(bDodge).gapClose;
	const AActor* Near = FindGapCloseTarget(Range);
	bool bRise = bDodge;
	if (Near && bDodge)
	{
		// A un lobo o una larva el gancho les pasa por encima: tras el esquive también entra el directo, desde igual de lejos.
		float Radius = 0.f, HalfHeight = 0.f;
		Near->GetSimpleCollisionCylinder(Radius, HalfHeight);
		bRise = 2.f * HalfHeight >= LowReachTop;
	}
	UAnimSequence* Anim = UsesDrama() ? NamedAnim(bRise ? TEXT("contra_esquive") : TEXT("contra_parry")) : nullptr;
	if (!Anim)
	{
		return false;
	}
	forge::AttackAction Answer = forge::answerAction(bRise);
	Answer.gapClose = Range;
	const IForgeCombatant* Target = Cast<IForgeCombatant>(Near);
	if (!bDodge && (!Target || Target->GetBreak().vulnerable()))
	{
		return false;  // Si el parry lo ha roto, toca el remate; si no hay nadie a mano (un proyectil), el combo
	}
	bChainingHit = true;  // Sale de la pose en que haya quedado la defensa, sin pasar por la guardia
	AnswerFrom = GetActorQuat();
	StartAttack(Answer, Anim);
	if (AttackTarget.IsValid())
	{
		SetActorRotation(AnswerFrom);  // Gira mientras está agazapado (ChaseTarget), no de golpe
	}
	Chase = EChase::Answer;
	ChaseAirRoom = static_cast<float>(DramaRules.airDash);
	CurrentLungeSpeed = 0.f;
	GetCharacterMovement()->Velocity = FVector::ZeroVector;
	SetDashBraking(true);
	SlidePoints.Reset();
	Defense.holdCounter(CurrentAttack.windup + 0.2);
	StagePerfect(forge::counterHold(CurrentAttack.windup, DramaRules));
	return true;
}

bool AForgeCharacter::UsesDrama() const
{
	return bAnimeCombat && FeelsFists();
}

void AForgeCharacter::StartComboHit()
{
	if (AttackPress == EAttackPress::Queued)
	{
		AttackPress = bAttackHeld ? EAttackPress::Started : EAttackPress::None;  // Le toca al clic que esperaba
	}
	const int32 Step = Combo.step();
	const forge::AttackAction& Light = Combo.nextLight();
	UAnimSequence* Final = UsesDrama() ? NamedAnim(TEXT("remate_combo")) : nullptr;
	if (Final)
	{
		const AActor* Target = FaceAttackTarget();
		const IForgeCombatant* Broken = Cast<IForgeCombatant>(Target);
		const forge::AttackAction Finisher = forge::finisherAction(Light, DramaRules);
		// Tiene que seguir roto cuando llegue el puño y estar al alcance de un paso; si no, el golpe normal.
		const double Arrives = Finisher.windup * AttackTimeScale + 0.1;
		if (Broken && Broken->GetBreak().vulnerableLeft() > Arrives &&
			DistanceTo2D(Target) <= StopDistanceFor(Finisher.reach, Target) + LungeSpeed * Finisher.windup * AttackTimeScale)
		{
			StartAttack(Finisher, Final);
			bFinisherStrike = true;
			Chase = EChase::Cross;
			SetDashBraking(true);  // Si no, el frenado de andar deja corto el cruce y el puño no llega al que recula
			DramaCamera.play(forge::windupCamera(true, CurrentAttack.windup));
			AuraPulse = 0.8f;
			AuraTint = GhostGold;
			return;
		}
	}
	StartAttack(Light, ComboAnimFor(Step));
	if (UsesDrama() && Light.impact >= DramaRules.accentImpact)
	{
		DramaCamera.play(forge::windupCamera(false, CurrentAttack.windup));
	}
}

void AForgeCharacter::ChaseTarget(float DeltaSeconds)
{
	// Recién roto, el enemigo recula casi un metro mientras el golpe se carga: con el avance fijado al empezar, el puño daba al aire.
	const AActor* Target = AttackTarget.Get();
	const float Left = static_cast<float>(CurrentAttack.windup) - AttackElapsed;
	if (Chase == EChase::None || Left <= 0.f || (!Target && Chase == EChase::Follow))
	{
		return;
	}
	const FVector To = Target ? (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	const float Room = Target ? static_cast<float>(DistanceTo2D(Target)) - AttackStopDistance : ChaseAirRoom;
	const double Away = Target ? Target->GetVelocity() | To : 0.0;
	if (Chase == EChase::Answer)
	{
		const bool bLeaving = 1.f - Left / FMath::Max(0.01f, static_cast<float>(CurrentAttack.windup)) >= DramaRules.counterLeaveFrom;
		if (bLeaving && !bLeftForDash)
		{
			bLeftForDash = true;
			AForgeFeel::Fx(this, "ras_salida", FeelFeet() + FVector(0.f, 0.f, 4.f));
			AForgeFeel::Sound(this, "deslizar", GetActorLocation(), 1.f, 1.15f);
		}
		if (bLeaving)
		{
			FeelWind();
		}
	}
	CurrentLungeSpeed = static_cast<float>(Chase == EChase::Answer ? forge::counterApproach(Left, CurrentAttack.windup, Room, Away, DeltaSeconds, DramaRules)
		: Chase == EChase::Follow ? forge::chaseSpeed(Left, Room, Away, DeltaSeconds, DramaRules)
		: forge::finisherApproach(Left, CurrentAttack.windup, Room, Away, DeltaSeconds, DramaRules, CurrentAttack.backstep));
	if (!Target && CurrentLungeSpeed > 0.f)
	{
		ChaseAirRoom -= CurrentLungeSpeed * DeltaSeconds;
	}
	// Que el límite de velocidad al andar no frene el avance; UpdateSpeed lo restaura al acabar.
	GetCharacterMovement()->MaxWalkSpeed = FMath::Max(GetCharacterMovement()->MaxWalkSpeed, FMath::Abs(CurrentLungeSpeed));
	FQuat Facing = To.ToOrientationQuat();
	if (Chase == EChase::Answer && Target)
	{
		const float Crouched = FMath::Max(0.01f, static_cast<float>(CurrentAttack.windup * DramaRules.counterLeaveFrom));
		Facing = FQuat::Slerp(AnswerFrom, Facing, FMath::SmoothStep(0.f, 1.f, AttackElapsed / Crouched));
	}
	SetActorRotation(Facing);
}

void AForgeCharacter::RefreshComboStyle()
{
	if (ActiveFamily == forge::WeaponFamily::Gauntlets)
	{
		// Sin sus animaciones (falta create_fist_anims.py) no hay combo Relámpago que valga: el de antes, entero.
		const bool bLightning = bAnimeCombat && AnimeComboAnims.Num() > 0;
		Moveset.combo = bLightning ? forge::movesetOf(ActiveFamily).combo : forge::needleCombo();
	}
	Combo.setMoveset(&Moveset);
}

bool AForgeCharacter::StageImpact(AActor* Victim, const forge::AttackAction& Hit, const forge::HitOutcome& Outcome, const FVector& Direction, bool bFromProjectile)
{
	if (!UsesDrama() || bFromProjectile)
	{
		return false;
	}
	forge::BeatInput In;
	In.finisher = Outcome.finisher;
	In.brokeGuard = Outcome.brokeGuard;
	In.counter = Outcome.counter;
	In.impact = Hit.impact / FMath::Max(0.1, ActiveWeapon.impact);
	In.hits = Hit.hits;
	In.channel = bChanneling;
	IForgeCombatant* Target = Cast<IForgeCombatant>(Victim);
	In.killed = Target && !Target->IsAlive();
	// Cierres: el remate de la Ráfaga, el último golpe de la definitiva y el cargado al máximo.
	In.closing = (CurrentAbility && !bChanneling && Hit.id == CurrentAbility->channel.finisher.id) ||
		(CurrentAbility && CurrentAbility->kind == forge::AbilityKind::Ultimate && HitsDone >= FMath::Max(1, Hit.hits)) ||
		(!CurrentAbility && Hit.id == Moveset.charged.id && FeelChargeDone >= 1.f);
	In.crowd = Target && !Target->IsNotable() && HasCrowd(Victim);
	const forge::Beat Beat = forge::beatOf(In, DramaRules);
	const forge::Staging Stage = forge::stagingFor(In, DramaRules);

	// Sale despedido, vivo o muerto. No si el golpe ya empuja por su cuenta ni si detrás viene el puño al suelo, que lo necesita cerca.
	if (Target && Stage.throwSpeed > 0.0 && Hit.knockback <= 0.0 && Hit.launch <= 0.0 && !bGroundFinisherPending)
	{
		Target->ApplyKnock(Direction.GetSafeNormal2D() * Stage.throwSpeed + FVector(0.0, 0.0, Stage.throwLift), Outcome.finisher);
	}

	// El contraataque aparta al enemigo sin sacarlo del alcance del combo: el directo empuja y el gancho levanta.
	if (Target && Beat == forge::Beat::Counter && forge::isAnswer(Hit.id))
	{
		const bool bRise = Hit.id == "uppercut_contraataque";
		Target->ApplyKnock(Direction.GetSafeNormal2D() * DramaRules.counterThrow * (bRise ? 0.35 : 1.0) + FVector(0.0, 0.0, bRise ? DramaRules.counterLift : 0.0));
	}

	// Varios alcanzados a la vez: una sola puesta en escena, la del más importante.
	const bool bLesser = DramaFrame == GFrameCounter && Beat <= DramaBeat;
	if (!bLesser)
	{
		DramaFrame = GFrameCounter;
		DramaBeat = Beat;
		DramaCamera.play(Stage.camera);
		if (Stage.slowSeconds > 0.0 && DramaSlowMotion > 0.f)
		{
			EndDodgeSlow();  // Romper o rematar mandan sobre lo que quede del esquive
			SlowStage = Stage;
			SlowStart = GetWorld()->GetRealTimeSeconds();
			bSlowing = true;
		}
		if (Stage.impactFrame > 0.0 && DramaImpactFrame > 0.f)
		{
			ShowImpactFrame(Victim, static_cast<float>(Stage.impactFrame));
		}
	}
	if (Stage.freeze <= 0.0)
	{
		return false;  // Ráfagas: la pausa de la propia acción
	}
	StartHitstop(FMath::Max(static_cast<float>(Stage.freeze), static_cast<float>(Hit.hitstop)) * HitstopScale, Victim, true);
	return true;
}

bool AForgeCharacter::HasCrowd(const AActor* Victim) const
{
	TArray<AActor*> Tagged;
	UGameplayStatics::GetAllActorsWithTag(GetWorld(), TEXT("Fijable"), Tagged);
	return Tagged.ContainsByPredicate([this, Victim](const AActor* Other)
	{
		const IForgeCombatant* Foe = Cast<IForgeCombatant>(Other);
		return Foe && Other != Victim && Foe->IsAlive() && Foe->IsFighting() &&
			FVector::DistSquared(Other->GetActorLocation(), GetActorLocation()) < FMath::Square(static_cast<double>(CrowdRange));
	});
}

// ---------------------------------------------------------------- Fotograma de impacto

void AForgeCharacter::ShowImpactFrame(AActor* Victim, float Seconds)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!FramePaint || !PC || !Victim)
	{
		return;
	}
	HideImpactFrame();
	// Las siluetas salen de la profundidad propia: solo la escriben los dos que se enfrentan, y solo este instante.
	for (AActor* Actor : {static_cast<AActor*>(this), Victim})
	{
		TInlineComponentArray<UPrimitiveComponent*> Parts(Actor);
		for (UPrimitiveComponent* Part : Parts)
		{
			if (Part->IsVisible() && !Part->bRenderCustomDepth && !Ghosts.ContainsByPredicate([Part](const FGhost& G) { return G.Body == Part; }))
			{
				Part->SetRenderCustomDepth(true);
				FrameParts.Add(Part);
			}
		}
	}
	int32 Width = 0, Height = 0;
	PC->GetViewportSize(Width, Height);
	FVector2D At(Width * 0.5, Height * 0.5);
	PC->ProjectWorldLocationToScreen(FMath::Lerp(GetActorLocation(), Victim->GetActorLocation(), 0.75) + FVector(0.0, 0.0, 30.0), At);
	FramePaint->SetVectorParameterValue(TEXT("Centro"), FLinearColor(static_cast<float>(At.X / FMath::Max(1, Width)), static_cast<float>(At.Y / FMath::Max(1, Height)), 0.f));
	FramePaint->SetScalarParameterValue(TEXT("Fuerza"), FMath::Clamp(DramaImpactFrame, 0.f, 1.f));
	FramePaint->SetScalarParameterValue(TEXT("Fase"), 0.f);
	FollowCamera->PostProcessSettings.AddBlendable(FramePaint.Get(), 1.f);
	FrameLeft = FrameTotal = Seconds;
}

void AForgeCharacter::HideImpactFrame()
{
	for (const TWeakObjectPtr<UPrimitiveComponent>& Part : FrameParts)
	{
		if (Part.IsValid())
		{
			Part->SetRenderCustomDepth(false);
		}
	}
	FrameParts.Reset();
	if (FramePaint)
	{
		FollowCamera->PostProcessSettings.RemoveBlendable(FramePaint.Get());
	}
	FrameLeft = 0.f;
}

// ---------------------------------------------------------------- Siluetas

void AForgeCharacter::LeaveGhost(float Life, float Strength, const FLinearColor& Color)
{
	const AForgeFeel* Feel = AForgeFeel::Get(this);
	USkeletalMeshComponent* Body = GetMesh();
	if (!Feel || !Feel->HasVisuals() || !Feel->GetAuraMaterial() || !Body->GetSkeletalMeshAsset() || DramaGhosts <= 0.f)
	{
		return;
	}
	if (Ghosts.Num() < GhostCount)
	{
		FGhost New;
		New.Body = NewObject<UPoseableMeshComponent>(this);
		New.Body->SetupAttachment(GetRootComponent());
		New.Body->SetUsingAbsoluteLocation(true);
		New.Body->SetUsingAbsoluteRotation(true);
		New.Body->SetUsingAbsoluteScale(true);
		New.Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		New.Body->SetCanEverAffectNavigation(false);
		New.Body->SetCastShadow(false);
		New.Body->SetReceivesDecals(false);
		New.Body->SetSkinnedAssetAndUpdate(Body->GetSkeletalMeshAsset());
		New.Body->RegisterComponent();
		New.Paint = UMaterialInstanceDynamic::Create(Feel->GetAuraMaterial(), this);
		New.Paint->SetScalarParameterValue(TEXT("Borde"), 0.7f);
		for (int32 i = 0; i < New.Body->GetNumMaterials(); ++i)
		{
			New.Body->SetMaterial(i, New.Paint);
		}
		GhostBodies.Add(New.Body);
		GhostPaints.Add(New.Paint);
		Ghosts.Add(New);
		NextGhost = Ghosts.Num() - 1;
	}
	else
	{
		NextGhost = (NextGhost + 1) % Ghosts.Num();
	}
	FGhost& Ghost = Ghosts[NextGhost];
	Ghost.Left = Ghost.Life = FMath::Max(0.02f, Life);
	Ghost.Strength = Strength * DramaGhosts;
	Ghost.Body->SetWorldTransform(Body->GetComponentTransform());
	Ghost.Body->CopyPoseFromSkeletalComponent(Body);
	// Sin esto, el primer fotograma enseña la pose de la última vez que se usó, y el desenfoque la estira desde allí.
	Ghost.Body->RefreshBoneTransforms();
	Ghost.Body->ClearMotionVector();
	Ghost.Body->SetVisibility(true);
	Ghost.Paint->SetVectorParameterValue(TEXT("Color"), Color * 1.4f);
	Ghost.Paint->SetScalarParameterValue(TEXT("Fuerza"), Ghost.Strength);
}

void AForgeCharacter::UpdateGhosts(float RealDelta)
{
	for (FGhost& Ghost : Ghosts)
	{
		if (Ghost.Left <= 0.f)
		{
			continue;
		}
		Ghost.Left -= RealDelta;
		const float Share = FMath::Max(0.f, Ghost.Left / Ghost.Life);
		Ghost.Paint->SetScalarParameterValue(TEXT("Fuerza"), Ghost.Strength * Share);
		if (Share <= 0.f)
		{
			Ghost.Body->SetVisibility(false);
		}
	}
	GhostTimer -= RealDelta;
	if (!UsesDrama() || IsDead() || GhostTimer > 0.f || CustomTimeDilation < 0.5f)
	{
		return;
	}
	if (bSliding && MoveState == EForgeMoveState::Dodging)
	{
		return;  // A ras de suelo deja aire, no siluetas
	}
	if (MoveState == EForgeMoveState::Dodging)
	{
		GhostTimer = 0.045f;
		LeaveGhost(0.20f, 0.35f, GhostColor);
	}
	else if (MoveState == EForgeMoveState::Attacking && !bChanneling && HitsDone == 0)
	{
		// Solo en el latigazo: los últimos fotogramas antes del impacto, cuando el cuerpo cruza de la carga al golpe.
		const float Before = static_cast<float>(CurrentAttack.windup) - AttackElapsed;
		const bool bAccent = bFinisherStrike || CurrentAttack.impact / FMath::Max(0.1, ActiveWeapon.impact) >= DramaRules.accentImpact;
		if (Before <= (bAccent ? 0.055f : 0.03f))
		{
			GhostTimer = 0.014f;
			LeaveGhost(bFinisherStrike ? 0.40f : (bAccent ? 0.22f : 0.12f), bAccent ? 0.5f : 0.3f, forge::isAnswer(CurrentAttack.id) ? GhostWind : bFinisherStrike || forge::isLightning(CurrentAttack.id) ? GhostGold : GhostColor);
		}
	}
}

// ---------------------------------------------------------------- Cada fotograma

void AForgeCharacter::UpdateDrama()
{
	const float RealDelta = FMath::Min(static_cast<float>(GetWorld()->DeltaRealTimeSeconds), 0.1f);
	DramaCamera.tick(RealDelta);
	if (bSlowing)
	{
		const double Since = GetWorld()->GetRealTimeSeconds() - SlowStart;
		const double Speed = forge::worldSpeed(SlowStage, Since);
		const float World = FMath::Lerp(1.f, static_cast<float>(Speed), FMath::Clamp(DramaSlowMotion, 0.f, 1.f));
		UGameplayStatics::SetGlobalTimeDilation(this, World);
		if (bDodgeSlow)
		{
			UpdateDodgeGray(World);
		}
		if (Since >= SlowStage.slowSeconds)
		{
			StopSlowMotion();
		}
	}
	if (GrayWarmUp > 0.f)
	{
		GrayWarmUp -= RealDelta;
		if (GrayWarmUp <= 0.f && !bDodgeSlow)
		{
			FollowCamera->PostProcessSettings.RemoveBlendable(GrayPaint.Get());
		}
	}
	if (FrameLeft > 0.f)
	{
		FrameLeft -= RealDelta;
		if (FrameLeft <= 0.f)
		{
			HideImpactFrame();
		}
		else if (FrameTotal > 0.f)
		{
			// Dos dibujos: claro con las siluetas oscuras y, al revés, oscuro con las siluetas claras.
			FramePaint->SetScalarParameterValue(TEXT("Fase"), FrameLeft < FrameTotal * 0.55f ? 1.f : 0.f);
		}
	}
	UpdateGhosts(RealDelta);

	// El silencio antes del último golpe: la escena se apaga un poco, la luz acude al puño y, al salir, todo vuelve de golpe.
	const float Left = static_cast<float>(CurrentAttack.windup) - AttackElapsed;
	const float Dash = static_cast<float>(CurrentAttack.windup * (1.0 - DramaRules.finisherDashFrom));
	const bool bSilence = UsesDrama() && MoveState == EForgeMoveState::Attacking && CurrentAttack.backstep > 0.0 && Left > 0.f;
	DimLevel = FMath::FInterpTo(DimLevel, bSilence ? 1.f : 0.f, RealDelta, bSilence ? 9.f : 22.f);
	const float Gain = 1.f - DimLevel * FMath::Clamp(DramaDim, 0.f, 0.9f);
	FollowCamera->PostProcessSettings.bOverride_ColorGain = DimLevel > 0.01f;
	FollowCamera->PostProcessSettings.ColorGain = FVector4(Gain, Gain, Gain, 1.f);
	if (!bSilence)
	{
		return;
	}
	if (Left > Dash)
	{
		ChargeSparkTimer -= RealDelta;
		if (ChargeSparkTimer <= 0.f)
		{
			ChargeSparkTimer = 0.03f;
			AuraPulse = FMath::Max(AuraPulse, 0.55f);
			AuraTint = GhostGold;
			AForgeFeel::Fx(this, "rayo_carga", FeelBone(TEXT("hand_r")));
		}
	}
	else if (!bLeftForDash)
	{
		bLeftForDash = true;
		AForgeFeel::Fx(this, "rayo_salida", FeelFeet() + FVector(0.f, 0.f, 4.f));
		AForgeFeel::Sound(this, "embestida", GetActorLocation(), 0.8f, 1.15f);
	}
}

void AForgeCharacter::StopSlowMotion()
{
	EndDodgeSlow();
	if (bSlowing)
	{
		bSlowing = false;
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}
}

void AForgeCharacter::ForgeAnime(int32 Activo)
{
	bAnimeCombat = Activo != 0;
	RefreshComboStyle();
	if (!bAnimeCombat)
	{
		StopSlowMotion();
		HideImpactFrame();
		DramaCamera.reset();
	}
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Cyan, bAnimeCombat ? TEXT("Combate anime: combo Relámpago") : TEXT("Combate de antes: Aguja de brújula"));
	}
}

void AForgeCharacter::ForgeRomper()
{
	// Pruebas: deja roto al enemigo que tienes delante, para ver el remate sin tener que llenar la barra.
	AActor* Target = FaceAttackTarget();
	if (IForgeCombatant* Combatant = Cast<IForgeCombatant>(Target))
	{
		Combatant->ReceiveParry(1000.0, GetActorForwardVector());
	}
}

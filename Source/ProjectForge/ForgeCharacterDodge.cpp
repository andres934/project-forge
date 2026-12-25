// Esquive a ras de suelo (Paola, 25 dic): el cuerpo se desliza por debajo del golpe, con cualquier arma y equipo.
// El recorrido lo decide el núcleo (forge/Dodge.h): recto sin enemigo fijado y, con uno fijado, rodeándolo, cruzándolo o alejándose
// sin dejar de mirarlo. Distancia, duración e invulnerabilidad siguen siendo las de cada clase de peso (StartDodge).
#include "ForgeCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "ForgeCombatant.h"
#include "ForgeFeel.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
const FLinearColor WindColor(0.45f, 1.f, 0.72f);
const TCHAR* const WindBones[] = {TEXT("head"), TEXT("hand_l"), TEXT("hand_r"), TEXT("spine_03"), TEXT("foot_l")};
constexpr float WindWidths[] = {8.f, 6.f, 5.f, 11.f, 6.f};
constexpr float MarkEvery = 32.f;   // cm entre briznas o nubes de polvo
constexpr float FurrowHalf = 24.f;  // cm del centro a cada orilla del surco
constexpr float FurrowLift = 14.f;  // cm sobre el suelo: más abajo la hierba lo corta a trozos
constexpr float KeyLeeway = 35.f;   // Grados entre la cámara y el enemigo fijado que se le perdonan a la tecla
} // namespace

void AForgeCharacter::StartSlide(const FVector& Direction, float Distance, float Duration)
{
	forge::DodgeConfig Rules;
	Rules.orbitMax = SlideOrbitDegrees;
	const double Yaw = FMath::DegreesToRadians(GetActorRotation().Yaw);
	if (const AActor* Target = LockedTarget.Get())
	{
		// Distancias al cuerpo, no al centro: un jefe o un animal largo ocupan más.
		const IForgeCombatant* Combatant = Cast<IForgeCombatant>(Target);
		const float Bulk = Combatant ? Combatant->GetBulk(GetActorLocation()) : 0.f;
		float Radius = 0.f, HalfHeight = 0.f;
		Target->GetSimpleCollisionCylinder(Radius, HalfHeight);
		Rules.nearEnd = SlideNearEnd + Bulk;
		const FVector To = Target->GetActorLocation() - GetActorLocation();
		// La cámara no está justo detrás: sin esto, «izquierda» sale algo hacia atrás, acaba lejos y el golpe no llega.
		FVector Asked = Direction;
		const double Skew = FRotator::NormalizeAxis(To.Rotation().Yaw - GetControlRotation().Yaw);
		if (!GetLastMovementInputVector().IsNearlyZero() && FMath::Abs(Skew) <= KeyLeeway)
		{
			Asked = Direction.RotateAngleAxis(Skew, FVector::UpVector);
		}
		const double Bodies = GetCapsuleComponent()->GetScaledCapsuleRadius() + FMath::Max(Radius, 32.f + Bulk);
		// Yendo recto hacia él se cruza por el lado hacia el que ya mira la cámara; empatados, por la derecha.
		const double Hint = FVector::DotProduct(To, GetControlRotation().RotateVector(FVector::RightVector)) > 1.0 ? -1.0 : 1.0;
		SlidePath = forge::DodgePath::locked({Asked.X, Asked.Y}, Distance, {To.X, To.Y}, Bodies, Hint, Rules);
	}
	else
	{
		if (!bDodgeKeepsFacing)
		{
			SetActorRotation(Direction.Rotation());
		}
		SlidePath = forge::DodgePath::straight({Direction.X, Direction.Y}, Distance, bDodgeKeepsFacing ? Yaw : FMath::DegreesToRadians(Direction.Rotation().Yaw), Rules);
	}
	bSliding = bSlideBraking = true;
	SlideElapsed = 0.f;
	SlideDuration = FMath::Max(0.05f, Duration);
	SlideMarkLeft = 0.f;
	SlideFrom = FeelFeet();
	SlidePoints.Reset();
	SetDashBraking(true);  // Si no, el frenado de andar se come parte del recorrido
	GetCharacterMovement()->bOrientRotationToMovement = false;

	SlideMontage.Reset();
	UAnimSequence* Anim = SlideAnims[static_cast<int32>(SlidePath.side())];
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		// El tramo de recorrido dura lo que el esquive; la frenada va detrás y se corta en cuanto se hace otra cosa.
		const float Rate = FMath::Clamp(SlideTravelSeconds / SlideDuration, 0.3f, 3.f);
		SlideMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, TEXT("DefaultSlot"), 0.03f, 0.12f, Rate);
	}
	AForgeFeel::Fx(this, "ras_salida", SlideFrom + FVector(0.f, 0.f, 4.f));
	AForgeFeel::Sound(this, "deslizar", GetActorLocation());
}

bool AForgeCharacter::IsSlidePose(FVector& OutFloorNormal) const
{
	const UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!SlideMontage.IsValid() || !AnimInstance || !AnimInstance->Montage_IsActive(SlideMontage.Get()) || !Movement->IsMovingOnGround() ||
		!Movement->CurrentFloor.IsWalkableFloor())
	{
		return false;
	}
	// La inclinación del suelo que ocupa el cuerpo tumbado, no solo la de debajo de la cápsula: así, en un quiebro o al llegar al
	// pie de una roca, no sigue tumbado con la cuesta que ya deja atrás y no mete la pierna en lo que tiene delante.
	const FVector Under = Movement->CurrentFloor.HitResult.ImpactNormal;
	const FVector Feet = FeelFeet();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeSlideFloor), false, this);
	auto Height = [&](const FVector& Out)
	{
		const double Same = -(Under.X * Out.X + Under.Y * Out.Y) / Under.Z;  // Si no se ve suelo (un borde), sigue la misma cuesta
		const FVector At = Feet + Out;
		FHitResult Hit;
		const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.0, 0.0, 2.0 * SlideFloorReach), At - FVector(0.0, 0.0, 2.0 * SlideFloorReach),
			ECC_Visibility, Params) && !Hit.bStartPenetrating;
		return FMath::Clamp(bHit ? Hit.ImpactPoint.Z - Feet.Z : Same, -static_cast<double>(SlideFloorReach), static_cast<double>(SlideFloorReach));
	};
	const FVector Ahead = GetActorForwardVector().GetSafeNormal2D() * SlideFloorReach;
	const FVector Side(-Ahead.Y, Ahead.X, 0.0);
	const FVector AlongAhead = 2.0 * Ahead + FVector(0.0, 0.0, Height(Ahead) - Height(-Ahead));
	const FVector AlongSide = 2.0 * Side + FVector(0.0, 0.0, Height(Side) - Height(-Side));
	OutFloorNormal = FVector::CrossProduct(AlongAhead, AlongSide).GetSafeNormal();
	return true;
}

void AForgeCharacter::UpdateSlide(float DeltaSeconds)
{
	const float From = FMath::Min(1.f, SlideElapsed / SlideDuration);
	SlideElapsed += DeltaSeconds;
	const float To = FMath::Min(1.f, SlideElapsed / SlideDuration);
	FeelSlide();
	if (From >= 1.f)
	{
		bSliding = bSlideBraking = false;
		SetDashBraking(false);
		GetCharacterMovement()->bOrientRotationToMovement = !LockedTarget.IsValid();
		MoveState = StaminaModel.exhausted() ? EForgeMoveState::Exhausted : EForgeMoveState::Walking;
		GetCharacterMovement()->Velocity = DodgeVelocity.GetClampedToMaxSize(RunSpeed);
		UpdateSpeed();
		AForgeFeel::Fx(this, "ras_freno", FeelFeet() + FVector(0.f, 0.f, 6.f), DodgeVelocity.GetSafeNormal2D());
		ComboMontage = SlideMontage;  // Se levanta frenando, salvo que se haga otra cosa
		UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
		if (AnimInstance && SlideMontage.IsValid())
		{
			AnimInstance->Montage_SetPlayRate(SlideMontage.Get(), 1.f);  // Un esquive lento no alarga la frenada
		}
		if (bQueuedLight)
		{
			bQueuedLight = false;
			LightAttack();
		}
		return;
	}
	const forge::Flat A = SlidePath.at(From), B = SlidePath.at(To);
	DodgeVelocity = FVector(B.x - A.x, B.y - A.y, 0.0) / FMath::Max(DeltaSeconds, 1.e-4f);
	GetCharacterMovement()->Velocity = FVector(DodgeVelocity.X, DodgeVelocity.Y, GetCharacterMovement()->Velocity.Z);
	SetActorRotation(FRotator(0.0, FMath::RadiansToDegrees(SlidePath.facing(To)), 0.0));
}

void AForgeCharacter::FeelSlide()
{
	const AForgeFeel* Feel = AForgeFeel::Get(this);
	if (!Feel || !Feel->HasVisuals())
	{
		return;
	}
	// Aire que se queda atrás desde la cabeza, las manos, el pecho y el pie.
	const bool bFirst = SlidePoints.Num() != UE_ARRAY_COUNT(WindBones);
	SlidePoints.SetNumZeroed(UE_ARRAY_COUNT(WindBones));
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(WindBones)); ++i)
	{
		const FVector At = FeelBone(WindBones[i]);
		if (!bFirst && FVector::DistSquared(At, SlidePoints[i]) < FMath::Square(400.0))
		{
			AForgeFeel::Trail(this, SlidePoints[i], At, WindWidths[i], 0.26f, i % 2 ? FLinearColor::White : WindColor, 0.7f);
		}
		SlidePoints[i] = At;
	}

	// Surco: dos orillas de aire a ras de suelo y lo que levanta entre ellas.
	const FVector Feet = FeelFeet();
	const FVector Moved = Feet - SlideFrom;
	const float Length = static_cast<float>(Moved.Size2D());
	if (Length < 1.f || Length > 400.f || !GetCharacterMovement()->IsMovingOnGround())
	{
		SlideFrom = Feet;
		return;
	}
	const FVector Along = Moved.GetSafeNormal2D();
	const FVector Side(-Along.Y, Along.X, 0.0);
	for (const float Sign : {-1.f, 1.f})
	{
		const FVector Off = Side * FurrowHalf * Sign + FVector(0.f, 0.f, FurrowLift);
		AForgeFeel::Trail(this, SlideFrom + Off, Feet + Off, 9.f, 0.5f, WindColor, 0.45f);
	}
	FVector Point;
	forge::Surface Surface = forge::Surface::Grass;
	const bool bGrass = Feel->FloorUnder(Feet + FVector(0.f, 0.f, 45.f), this, Point, Surface) && Surface == forge::Surface::Grass;
	float Next = SlideMarkLeft;
	for (; Next < Length; Next += MarkEvery)
	{
		AForgeFeel::Fx(this, bGrass ? "ras_hierba" : "ras_polvo", FMath::Lerp(SlideFrom, Feet, Next / Length) + FVector(0.f, 0.f, 5.f), -Along);
	}
	SlideMarkLeft = Next - Length;
	SlideFrom = Feet;
}

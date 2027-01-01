#include "ForgeCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "ForgeCombatant.h"
#include "ForgeFeel.h"
#include "TargetDummy.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputCoreTypes.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
const FName LockOnTag(TEXT("Fijable"));
}

AForgeCharacter::AForgeCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 720.f, 0.f);
	Move->JumpZVelocity = JumpVelocity;
	Move->AirControl = 0.35f;
	Move->MaxWalkSpeed = RunSpeed;
	Move->BrakingDecelerationWalking = 2000.f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = CameraDistance;
	CameraBoom->SocketOffset = FVector(0.f, 40.f, 60.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Cilindro gris mientras no haya maniquí.
	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(RootComponent);
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(Cylinder.Object);
		PlaceholderBody->SetRelativeScale3D(FVector(0.8f, 0.8f, 1.9f));
	}

	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));

	// Espada gris provisional (hito 6): hoja y guarda de cubo; se coloca en la mano al empezar.
	SwordPivot = CreateDefaultSubobject<USceneComponent>(TEXT("SwordPivot"));
	SwordPivot->SetupAttachment(GetMesh());
	SwordBladeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SwordBlade"));
	SwordBladeMesh->SetupAttachment(SwordPivot);
	SwordGuardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SwordGuard"));
	SwordGuardMesh->SetupAttachment(SwordPivot);
	SwordGripMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SwordGrip"));
	SwordGripMesh->SetupAttachment(SwordPivot);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	// Pico o hacha gris mientras se recolecta (hito 9): mango y cabeza de cubo, ocultos el resto del tiempo.
	ToolPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ToolPivot"));
	ToolPivot->SetupAttachment(GetMesh());
	ToolHandleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ToolHandle"));
	ToolHandleMesh->SetupAttachment(ToolPivot);
	ToolHeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ToolHead"));
	ToolHeadMesh->SetupAttachment(ToolPivot);
	for (UStaticMeshComponent* Part : {SwordBladeMesh.Get(), SwordGuardMesh.Get(), SwordGripMesh.Get(), ToolHandleMesh.Get(), ToolHeadMesh.Get()})
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(true);
		if (Cube.Succeeded())
		{
			Part->SetStaticMesh(Cube.Object);
		}
	}
	// Material con parámetro «Color»: el del cubo no lo tiene y la herramienta saldría siempre gris.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ToolMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (ToolMaterial.Succeeded())
	{
		ToolHandleMesh->SetMaterial(0, ToolMaterial.Object);
		ToolHeadMesh->SetMaterial(0, ToolMaterial.Object);
	}
	ToolPivot->SetVisibility(false, true);
	ToolHandleMesh->SetVisibility(false);
	ToolHeadMesh->SetVisibility(false);
}

void AForgeCharacter::BeginPlay()
{
	Super::BeginPlay();

	CameraBoom->TargetArmLength = CameraDistance;
	GetCharacterMovement()->JumpZVelocity = JumpVelocity;

	if (USkeletalMesh* LoadedMesh = Cast<USkeletalMesh>(MeshPath.TryLoad()))
	{
		GetMesh()->SetSkeletalMesh(LoadedMesh);
		UClass* Anim = ForgeAnimClassPath.IsValid() ? ForgeAnimClassPath.TryLoadClass<UAnimInstance>() : nullptr;
		if (!Anim)
		{
			Anim = AnimClassPath.TryLoadClass<UAnimInstance>();
		}
		if (Anim)
		{
			GetMesh()->SetAnimInstanceClass(Anim);
		}
		PlaceholderBody->SetVisibility(false);
	}

	SetupTrade();
	ResetEquipment();
	Rng = forge::Random(FPlatformTime::Cycles64());  // Cada sesión tira distinto: rarezas, botín y críticos
	UpdateSpeed();

	// Punto seguro: donde empieza la partida (entrada del pueblo). Muerte y bolsa (2.6).
	SafePoint = GetActorLocation();
	SafeRotation = GetActorRotation();
	forge::DeathConfig DeathSettings;
	DeathSettings.bagLifetime = BagLifetimeHours * 3600.0;
	DeathSettings.dungeonAttempts = DungeonAttempts;
	Expedition = forge::Expedition(DeathSettings);
	SetupDungeon();

	// Partida (hito 7): autoguardado continuo; al empezar se carga la ranura (XP, habilidades, salida y posición).
	forge::AutosaveConfig AutosaveSettings;
	AutosaveSettings.intervalSeconds = AutosaveIntervalSeconds;
	AutosaveSettings.minEventGapSeconds = AutosaveMinGapSeconds;
	Autosave = forge::AutosaveScheduler(AutosaveSettings);
	if (bLoadSaveOnStart)
	{
		bLoadedSave = LoadGame();
	}
	EnsureDungeonSeed();

	BaseSocketOffset = CameraBoom->SocketOffset;
	BaseFov = FollowCamera->FieldOfView;
	for (const FSoftObjectPath& Path : ComboAnimPaths)
	{
		ComboAnims.Add(Cast<UAnimSequence>(Path.TryLoad()));
	}
	SetupDrama();
	ChargedAnim = Cast<UAnimSequence>(ChargedAnimPath.TryLoad());
	ChargePoseAnim = Cast<UAnimSequence>(ChargePoseAnimPath.TryLoad());
	CounterAnim = Cast<UAnimSequence>(CounterAnimPath.TryLoad());
	for (const FSoftObjectPath& Path : DodgeAnimPaths)
	{
		DodgeAnims.Add(Cast<UAnimSequence>(Path.TryLoad()));
	}
	for (const FSoftObjectPath& Path : SlideAnimPaths)
	{
		if (UAnimSequence* Anim = Cast<UAnimSequence>(Path.TryLoad()))
		{
			SlideAnims.Add(Anim);
		}
	}
	for (const FSoftObjectPath& Path : HitReactAnimPaths)
	{
		if (UAnimSequence* Anim = Cast<UAnimSequence>(Path.TryLoad()))
		{
			HitReactAnims.Add(Anim);
		}
	}
	SessionStartRealTime = GetWorld()->GetRealTimeSeconds();
	Metrics.setSessionInfo("hito14", forge::profileName(ProgressionModel.config().profile));

	forge::DefenseConfig DefenseSettings;
	DefenseSettings.perfectBlockWindow = PerfectBlockWindow;
	DefenseSettings.perfectBlockRetapLockout = PerfectBlockRetapLockout;
	DefenseSettings.parryWindow = ParryWindow;
	DefenseSettings.parryFailRecovery = ParryFailRecovery;
	DefenseSettings.parryBreakImpact = ParryBreakImpact;
	DefenseSettings.perfectDodgeWindow = PerfectDodgeWindow;
	DefenseSettings.guardBreakSeconds = GuardBreakSeconds;
	DefenseSettings.staggerSeconds = StaggerSeconds;
	DefenseSettings.playerStability = PlayerStability;
	DefenseSettings.counterWindow = CounterWindow;
	Defense = forge::DefenseState(DefenseSettings);

	// Armas, habilidades y espada en la mano (hito 6).
	SetupWeapons();
	StaminaModel = forge::Stamina(GetMaxStamina(), GetStaminaRegen());
	Health = GetMaxHealth();
	SyncWatchedLevels();
	bSaveReady = true;
}

void AForgeCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	// Al salir del juego se guarda siempre (14.4).
	SaveGame(forge::SaveTrigger::Quit);
	// Cada sesión de prueba deja sus métricas en Saved/Metricas sin tener que pedirlo.
	if (Metrics.events().size() > 0)
	{
		ExportMetrics();
	}
	StopSlowMotion();
	Super::EndPlay(Reason);
}

double AForgeCharacter::GetMaxHealth() const
{
	return GetStatDetail(forge::PropertyType::Health).value();
}

forge::WeightClass AForgeCharacter::GetWeightClass() const
{
	return forge::weightClass(TestEquipmentWeight + EquipStats.armourWeight + ActiveWeapon.weight, AttributeSettings);
}

FString AForgeCharacter::GetMoveStateName() const
{
	switch (MoveState)
	{
	case EForgeMoveState::Walking: return TEXT("Corriendo");
	case EForgeMoveState::Sprinting: return TEXT("Sprint");
	case EForgeMoveState::Dodging: return TEXT("Esquivando");
	case EForgeMoveState::Climbing: return TEXT("Escalando");
	case EForgeMoveState::Exhausted: return TEXT("Agotado: solo caminar");
	case EForgeMoveState::Attacking: return TEXT("Atacando");
	case EForgeMoveState::Blocking: return TEXT("Bloqueando");
	case EForgeMoveState::Parrying: return Defense.parryRecoveryLeft() > 0 ? TEXT("Parry fallido: recuperando") : TEXT("Parry");
	case EForgeMoveState::Staggered: return Defense.guardBrokenLeft() > 0 ? TEXT("GUARDIA ROTA") : TEXT("Tambaleo");
	case EForgeMoveState::Stance: return TEXT("Postura");
	case EForgeMoveState::Gathering: return TEXT("Recolectando");
	case EForgeMoveState::Crafting: return TEXT("Fabricando");
	case EForgeMoveState::Dead: return TEXT("Caido");
	}
	return TEXT("?");
}

// ---------------------------------------------------------------- Entrada

void AForgeCharacter::BuildInput()
{
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};

	MoveAction = MakeAction(TEXT("IA_Mover"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(TEXT("IA_Mirar"), EInputActionValueType::Axis2D);
	JumpAction = MakeAction(TEXT("IA_Saltar"), EInputActionValueType::Boolean);
	ShiftAction = MakeAction(TEXT("IA_EsquivaSprint"), EInputActionValueType::Boolean);
	LockOnAction = MakeAction(TEXT("IA_Fijar"), EInputActionValueType::Boolean);
	SwitchTargetAction = MakeAction(TEXT("IA_CambiarObjetivo"), EInputActionValueType::Axis1D);
	AttackInputAction = MakeAction(TEXT("IA_Atacar"), EInputActionValueType::Boolean);
	PanelAction = MakeAction(TEXT("IA_PanelPruebas"), EInputActionValueType::Boolean);
	BlockAction = MakeAction(TEXT("IA_Bloquear"), EInputActionValueType::Boolean);
	ParryAction = MakeAction(TEXT("IA_Parry"), EInputActionValueType::Boolean);
	InteractAction = MakeAction(TEXT("IA_Interactuar"), EInputActionValueType::Boolean);
	ExitAction = MakeAction(TEXT("IA_SalirMazmorra"), EInputActionValueType::Boolean);

	SlotActions.Reset();
	for (int32 i = 0; i < forge::kMaxSlots; ++i)
	{
		SlotActions.Add(MakeAction(*FString::Printf(TEXT("IA_AccesoDirecto%d"), i + 1), EInputActionValueType::Boolean));
	}
	UltimateAction = MakeAction(TEXT("IA_Definitiva"), EInputActionValueType::Boolean);
	SwapAction = MakeAction(TEXT("IA_CambiarArma"), EInputActionValueType::Boolean);
	QuickItemAction = MakeAction(TEXT("IA_ConsumibleRapido"), EInputActionValueType::Boolean);
	SkillMenuAction = MakeAction(TEXT("IA_MenuHabilidades"), EInputActionValueType::Boolean);
	InventoryMenuAction = MakeAction(TEXT("IA_MenuInventario"), EInputActionValueType::Boolean);

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Juego"));

	// WASD → eje 2D: W = +Y, S = -Y, D = +X, A = -X.
	auto MapMove = [this](const FKey& Key, bool bSwizzle, bool bNegate)
	{
		FEnhancedActionKeyMapping& Mapping = MappingContext->MapKey(MoveAction, Key);
		if (bSwizzle)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
		}
		if (bNegate)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(this));
		}
	};
	MapMove(EKeys::W, true, false);
	MapMove(EKeys::S, true, true);
	MapMove(EKeys::D, false, false);
	MapMove(EKeys::A, false, true);

	MappingContext->MapKey(LookAction, EKeys::Mouse2D);
	MappingContext->MapKey(JumpAction, EKeys::SpaceBar);
	MappingContext->MapKey(ShiftAction, EKeys::LeftShift);
	MappingContext->MapKey(LockOnAction, EKeys::MiddleMouseButton);
	MappingContext->MapKey(SwitchTargetAction, EKeys::MouseWheelAxis);
	MappingContext->MapKey(AttackInputAction, EKeys::LeftMouseButton);
	MappingContext->MapKey(PanelAction, EKeys::F10);
	MappingContext->MapKey(BlockAction, EKeys::RightMouseButton);
	MappingContext->MapKey(ParryAction, EKeys::F);
	MappingContext->MapKey(InteractAction, EKeys::E);
	MappingContext->MapKey(ExitAction, EKeys::G);
	// Accesos directos 1–8 (habilidades y objetos de recuperación) y R; X cambia de conjunto o de arma; Z bebe una
	// poción; K abre las habilidades.
	const FKey SlotKeys[forge::kMaxSlots] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight};
	for (int32 i = 0; i < forge::kMaxSlots; ++i)
	{
		MappingContext->MapKey(SlotActions[i], SlotKeys[i]);
	}
	MappingContext->MapKey(UltimateAction, EKeys::R);
	MappingContext->MapKey(SwapAction, EKeys::X);
	MappingContext->MapKey(QuickItemAction, EKeys::Z);
	MappingContext->MapKey(SkillMenuAction, EKeys::K);
	// Tab abre el menú lateral (el fijado de objetivo queda en la rueda del ratón).
	MappingContext->MapKey(InventoryMenuAction, EKeys::Tab);
}

void AForgeCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	BuildInput();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
				ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MappingContext, 0);
		}
	}

	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AForgeCharacter::Move);
		Input->BindAction(MoveAction, ETriggerEvent::Completed, this, &AForgeCharacter::Move);
		Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AForgeCharacter::Look);
		Input->BindAction(JumpAction, ETriggerEvent::Started, this, &AForgeCharacter::JumpPressed);
		Input->BindAction(ShiftAction, ETriggerEvent::Started, this, &AForgeCharacter::ShiftPressed);
		Input->BindAction(ShiftAction, ETriggerEvent::Completed, this, &AForgeCharacter::ShiftReleased);
		Input->BindAction(LockOnAction, ETriggerEvent::Started, this, &AForgeCharacter::ToggleLockOn);
		Input->BindAction(SwitchTargetAction, ETriggerEvent::Triggered, this, &AForgeCharacter::SwitchTarget);
		Input->BindAction(AttackInputAction, ETriggerEvent::Started, this, &AForgeCharacter::AttackPressed);
		Input->BindAction(AttackInputAction, ETriggerEvent::Completed, this, &AForgeCharacter::AttackReleased);
		Input->BindAction(PanelAction, ETriggerEvent::Started, this, &AForgeCharacter::TogglePanel);
		Input->BindAction(BlockAction, ETriggerEvent::Started, this, &AForgeCharacter::BlockPressed);
		Input->BindAction(BlockAction, ETriggerEvent::Completed, this, &AForgeCharacter::BlockReleased);
		Input->BindAction(ParryAction, ETriggerEvent::Started, this, &AForgeCharacter::ParryPressed);
		Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AForgeCharacter::InteractPressed);
		Input->BindAction(ExitAction, ETriggerEvent::Started, this, &AForgeCharacter::ExitPressed);
		Input->BindAction(ExitAction, ETriggerEvent::Completed, this, &AForgeCharacter::ExitReleased);
		for (int32 i = 0; i < SlotActions.Num(); ++i)
		{
			Input->BindAction(SlotActions[i], ETriggerEvent::Started, this, &AForgeCharacter::SlotPressed, i);
			// Soltar la ranura acaba las habilidades de mantener (Ráfaga).
			Input->BindAction(SlotActions[i], ETriggerEvent::Completed, this, &AForgeCharacter::SlotReleased, i);
		}
		Input->BindAction(UltimateAction, ETriggerEvent::Started, this, &AForgeCharacter::UltimatePressed);
		Input->BindAction(SwapAction, ETriggerEvent::Started, this, &AForgeCharacter::SwapPressed);
		Input->BindAction(QuickItemAction, ETriggerEvent::Started, this, &AForgeCharacter::QuickItemPressed);
		Input->BindAction(SkillMenuAction, ETriggerEvent::Started, this, &AForgeCharacter::SkillMenuPressed);
		Input->BindAction(InventoryMenuAction, ETriggerEvent::Started, this, &AForgeCharacter::InventoryMenuPressed);
	}
}

void AForgeCharacter::Move(const FInputActionValue& Value)
{
	MoveInput = Value.Get<FVector2D>();
	if (MoveState == EForgeMoveState::Climbing || MoveState == EForgeMoveState::Dodging ||
		MoveState == EForgeMoveState::Attacking || MoveState == EForgeMoveState::Parrying ||
		MoveState == EForgeMoveState::Staggered || MoveState == EForgeMoveState::Stance ||
		MoveState == EForgeMoveState::Gathering || MoveState == EForgeMoveState::Crafting || MoveState == EForgeMoveState::Dead || !Controller)
	{
		return;
	}
	const FRotator Yaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	AddMovementInput(Forward, MoveInput.Y);
	AddMovementInput(Right, MoveInput.X);
}

void AForgeCharacter::Look(const FInputActionValue& Value)
{
	if (IsMenuOpen())
	{
		return;  // Con el menú abierto el ratón maneja la interfaz
	}
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	if (!LockedTarget.IsValid())
	{
		AddControllerPitchInput(-Axis.Y);
	}
}

void AForgeCharacter::JumpPressed()
{
	InterruptGather();
	if (MoveState == EForgeMoveState::Climbing)
	{
		// Impulso escalando: gasta estamina y sube un tramo.
		if (StaminaModel.trySpend(ClimbJumpStaminaCost))
		{
			LaunchCharacter(FVector(0.f, 0.f, ClimbJumpVelocity), false, true);
		}
		return;
	}
	if (MoveState == EForgeMoveState::Dodging || MoveState == EForgeMoveState::Attacking ||
		MoveState == EForgeMoveState::Blocking || MoveState == EForgeMoveState::Parrying ||
		MoveState == EForgeMoveState::Staggered || MoveState == EForgeMoveState::Stance || MoveState == EForgeMoveState::Dead)
	{
		return;
	}
	// Saltar hacia una pared empinada hace que el personaje se agarre donde la toca (6.2).
	ClimbGrabTimeLeft = ClimbGrabWindow;
	if (GetCharacterMovement()->IsMovingOnGround())
	{
		Jump();
		AForgeFeel::Sound(this, "salto", FeelFeet());
	}
}

// Shift: un toque esquiva y mantenerlo hace sprint (teclas provisionales, 2.4).
void AForgeCharacter::ShiftPressed()
{
	bShiftHeld = true;
	ShiftHeldTime = 0.f;
}

void AForgeCharacter::ShiftReleased()
{
	if (bShiftHeld && !bSprinting && ShiftHeldTime < SprintHoldThreshold && !IsDead())
	{
		if (MoveState == EForgeMoveState::Climbing)
		{
			StopClimb(false);  // Soltarse de la pared
		}
		else
		{
			StartDodge();
		}
	}
	bShiftHeld = false;
	bSprinting = false;
	UpdateSpeed();
}

// ---------------------------------------------------------------- Tick

void AForgeCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateDrama();

	// Muerte, bolsa y puntos seguros (hito 5). Caído, solo corre el tiempo hasta reaparecer.
	UpdateDeathAndOuting(DeltaSeconds);
	UpdateAutosave(DeltaSeconds);
	if (IsDead())
	{
		UpdateComboPose();
		UpdateHitstop();
		UpdateCameraShake(DeltaSeconds);
		UpdateDeathPose(DeltaSeconds);
		UpdateFeel(DeltaSeconds);
		return;
	}

	if (bShiftHeld)
	{
		ShiftHeldTime += DeltaSeconds;
	}
	InvulnerableTime = FMath::Max(0.f, InvulnerableTime - DeltaSeconds);

	ClimbGrabTimeLeft = FMath::Max(0.f, ClimbGrabTimeLeft - DeltaSeconds);
	if (ClimbGrabTimeLeft > 0.f && GetCharacterMovement()->IsFalling() && MoveState != EForgeMoveState::Climbing)
	{
		TryStartClimb();
	}
	FHitResult Probe;
	bClimbableAhead = MoveState != EForgeMoveState::Climbing && FindClimbSurface(Probe);

	UpdateHitstop();
	UpdateCameraShake(DeltaSeconds);
	UpdateDefense(DeltaSeconds);
	UpdateAbilities(DeltaSeconds);
	UpdateEquipment(DeltaSeconds);
	UpdateTrade(DeltaSeconds);
	Combo.tick(DeltaSeconds);
	if (bAttackHeld)
	{
		AttackHeldTime += DeltaSeconds;
		UpdateAttackPress();
	}

	if (MoveState != EForgeMoveState::Attacking && GetAnimRootMotionTranslationScale() != 1.f)
	{
		SetAnimRootMotionTranslationScale(1.f);  // Golpe interrumpido (esquiva, tambaleo...): movimiento normal
	}
	switch (MoveState)
	{
	case EForgeMoveState::Dodging: UpdateDodge(DeltaSeconds); break;
	case EForgeMoveState::Climbing: UpdateClimb(DeltaSeconds); break;
	case EForgeMoveState::Attacking: UpdateAttack(DeltaSeconds); break;
	case EForgeMoveState::Gathering: UpdateGather(DeltaSeconds); break;
	case EForgeMoveState::Crafting: UpdateCraft(DeltaSeconds); break;
	case EForgeMoveState::Blocking:
	case EForgeMoveState::Parrying:
	case EForgeMoveState::Staggered:
	case EForgeMoveState::Stance:
		UpdateSpeed();
		break;
	default:
		UpdateSprint(DeltaSeconds);
		UpdateSpeed();
		break;
	}

	StaminaModel.tick(DeltaSeconds, Defense.blocking());  // Bloqueando se recupera más despacio
	if (MoveState == EForgeMoveState::Exhausted && !StaminaModel.exhausted())
	{
		MoveState = EForgeMoveState::Walking;
		UpdateSpeed();
	}

	UpdateComboPose();
	if (bSlideBraking && MoveState != EForgeMoveState::Dodging)
	{
		// Acabado o interrumpido (tambaleo, muerte): vuelve el frenado de andar.
		bSliding = bSlideBraking = false;
		if (MoveState != EForgeMoveState::Attacking)
		{
			SetDashBraking(false);
		}
	}
	UpdateLockOn(DeltaSeconds);
	UpdateExhaustionBreathing(DeltaSeconds);
	UpdateFeel(DeltaSeconds);
	GrantStaminaExperience();
}

void AForgeCharacter::UpdateExhaustionBreathing(float DeltaSeconds)
{
	// Provisional hasta tener animación de cansancio (hito 15): el cuerpo se encorva un poco
	// y sube y baja en jadeos cortos mientras dura el agotamiento.
	const bool bTired = MoveState == EForgeMoveState::Exhausted;
	BreathBlend = FMath::FInterpTo(BreathBlend, bTired ? 1.f : 0.f, DeltaSeconds, 4.f);
	BreathPhase += DeltaSeconds * BreathRate * 2.f * PI;
	const float Pant = FMath::Max(0.f, FMath::Sin(BreathPhase));  // Golpes de aire cortos
	const float Lift = BreathBlend * BreathDepth * Pant;
	const float Hunch = BreathBlend * (BreathHunchDegrees + 2.f * Pant);
	// El movimiento de Unreal deja la cápsula unos 2 cm por encima del suelo; el cuerpo baja esos centímetros y pisa.
	const FFindFloorResult& Floor = GetCharacterMovement()->CurrentFloor;
	const float Gap = GetCharacterMovement()->IsMovingOnGround() && Floor.IsWalkableFloor() ? FMath::Clamp(Floor.GetDistanceToFloor(), 0.f, 3.f) : 0.f;
	FloorGap = FMath::FInterpTo(FloorGap, Gap, DeltaSeconds, 15.f);
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f - FloorGap + Lift));
	// Con yaw -90 la malla mira al +X del actor; un Roll positivo inclina la cabeza hacia delante
	// (comprobado en el editor: Roll -10 la echaba hacia atrás).
	TurnOffset = FMath::Abs(TurnOffset) < 0.5f ? 0.f : TurnOffset * FMath::Exp(-DeltaSeconds * StrikeTurnRate);
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f + TurnOffset, Hunch));
}

void AForgeCharacter::UpdateSpeed()
{
	float Speed = RunSpeed;
	if (MoveState == EForgeMoveState::Exhausted)
	{
		Speed = WalkSpeed;
	}
	else if (MoveState == EForgeMoveState::Sprinting)
	{
		Speed = SprintSpeed;
	}
	else if (MoveState == EForgeMoveState::Blocking)
	{
		Speed = BlockWalkSpeed;
	}
	if (bAttackHeld && AttackHeldTime >= Moveset.charge.minHold)
	{
		Speed = WalkSpeed;  // Cargando el golpe: se camina despacio
	}
	if (DrinkLeft > 0.f)
	{
		Speed = WalkSpeed;  // Bebiendo o comiendo también
	}
	GetCharacterMovement()->MaxWalkSpeed = Speed;
}

void AForgeCharacter::UpdateSprint(float DeltaSeconds)
{
	const bool bMoving = GetVelocity().Size2D() > 50.f && GetCharacterMovement()->IsMovingOnGround();
	const bool bWantsSprint = bShiftHeld && ShiftHeldTime >= SprintHoldThreshold && bMoving && DrinkLeft <= 0.f;

	if (bWantsSprint && MoveState != EForgeMoveState::Exhausted)
	{
		bSprinting = true;
		if (StaminaModel.drain(SprintStaminaPerSecond, DeltaSeconds))
		{
			if (MoveState != EForgeMoveState::Sprinting)
			{
				MoveState = EForgeMoveState::Sprinting;
				UpdateSpeed();
			}
			return;
		}
	}

	const EForgeMoveState Wanted = StaminaModel.exhausted() ? EForgeMoveState::Exhausted : EForgeMoveState::Walking;
	if (MoveState != Wanted)
	{
		MoveState = Wanted;
		UpdateSpeed();
	}
}

// ---------------------------------------------------------------- Esquiva

void AForgeCharacter::StartDodge()
{
	if (MoveState == EForgeMoveState::Exhausted || MoveState == EForgeMoveState::Parrying ||
		MoveState == EForgeMoveState::Staggered || MoveState == EForgeMoveState::Dodging ||
		!StaminaModel.trySpend(DodgeStaminaCost))
	{
		return;
	}
	// La esquiva cancela cualquier golpe en curso, la recolección y la postura de una habilidad (2.1).
	InterruptGather();
	if (MoveState == EForgeMoveState::Attacking)
	{
		CancelAttack();
	}
	if (MoveState == EForgeMoveState::Stance)
	{
		EndStance();
	}
	{
		forge::MetricEvent& Event = Metrics.add(SessionTime(), "esquiva");
		Event.values.push_back({"estamina", StaminaModel.current()});
	}

	// Dirección: la del movimiento pedido o, sin entrada, hacia atrás.
	FVector Direction = GetLastMovementInputVector().GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		Direction = -GetActorForwardVector();
	}

	float Distance = DashDistance;
	float Duration = DashDuration;
	float Invulnerability = DashInvulnerability;
	switch (GetWeightClass())
	{
	case forge::WeightClass::Light: break;
	case forge::WeightClass::Medium:
		Distance = RollDistance;
		Duration = RollDuration;
		Invulnerability = RollInvulnerability;
		break;
	case forge::WeightClass::Heavy:
		Distance = HopDistance;
		Duration = HopDuration;
		Invulnerability = HopInvulnerability;
		break;
	}

	bQueuedLight = false;
	DodgeVelocity = Direction * (Distance / FMath::Max(0.05f, Duration));
	DodgeTimeLeft = Duration;
	InvulnerableTime = Invulnerability;
	MoveState = EForgeMoveState::Dodging;
	Defense.startDodge(Invulnerability > 0.f, GetWeightClass());
	if (UsesSlide())
	{
		StartSlide(Direction, Distance, Duration);
		return;
	}
	FeelDash(Direction, false);
	// Sin fijar objetivo también se mantiene la guardia: la animación dice hacia dónde sale.
	const bool bKeepFacing = bDodgeKeepsFacing || LockedTarget.IsValid();
	GetCharacterMovement()->bOrientRotationToMovement = !bKeepFacing;
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(Direction);
	int32 DirIndex = 0;  // Delante
	if (bKeepFacing)
	{
		if (FMath::Abs(Local.X) >= FMath::Abs(Local.Y))
		{
			DirIndex = Local.X >= 0.f ? 0 : 1;
		}
		else
		{
			DirIndex = Local.Y < 0.f ? 2 : 3;
		}
	}
	if (DodgeAnims.IsValidIndex(DirIndex) && DodgeAnims[DirIndex])
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			// La animación dura lo que la esquiva; el desplazamiento lo pone el código, no la animación.
			UAnimSequence* Anim = DodgeAnims[DirIndex];
			const float Rate = FMath::Clamp(Anim->GetPlayLength() / FMath::Max(0.05f, Duration), 0.5f, 3.f);
			SetAnimRootMotionTranslationScale(0.f);
			AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, TEXT("DefaultSlot"), 0.04f, 0.12f, Rate);
		}
	}
	if (!bKeepFacing)
	{
		SetActorRotation(Direction.Rotation());
	}
}

void AForgeCharacter::UpdateDodge(float DeltaSeconds)
{
	if (bSliding)
	{
		UpdateSlide(DeltaSeconds);
		return;
	}
	DodgeTimeLeft -= DeltaSeconds;
	if (DodgeTimeLeft <= 0.f)
	{
		SetAnimRootMotionTranslationScale(1.f);
		GetCharacterMovement()->bOrientRotationToMovement = !LockedTarget.IsValid();
		MoveState = StaminaModel.exhausted() ? EForgeMoveState::Exhausted : EForgeMoveState::Walking;
		if (bDashStrikePending)
		{
			// Fin del acercamiento (contraataque o habilidad): el golpe sale al llegar.
			bDashStrikePending = false;
			SetDashBraking(false);
			GetCharacterMovement()->Velocity = FVector::ZeroVector;
			StartAttack(PendingDashStrike, PendingDashAnim.Get(), PendingDashAbility);
			return;
		}
		GetCharacterMovement()->Velocity = DodgeVelocity * 0.3f;
		UpdateSpeed();
		return;
	}
	const FVector Velocity(DodgeVelocity.X, DodgeVelocity.Y, GetCharacterMovement()->Velocity.Z);
	// Solo la velocidad: el componente de movimiento ya desplaza al personaje.
	GetCharacterMovement()->Velocity = Velocity;
}

// ---------------------------------------------------------------- Escalada

bool AForgeCharacter::FindClimbSurface(FHitResult& OutHit) const
{
	// Única puerta de la escalada: sin ella ni se agarra a la pared ni sale el aviso del HUD.
	if (!bClimbEnabled || (Expedition.inDungeon() && !bClimbInDungeon))
	{
		return false;
	}
	const FVector Start = GetActorLocation();
	const FVector Forward = MoveState == EForgeMoveState::Climbing ? -ClimbNormal : GetActorForwardVector();
	const FVector End = Start + Forward * (GetCapsuleComponent()->GetScaledCapsuleRadius() + ClimbDetectDistance);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeClimb), false, this);
	if (!GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params))
	{
		return false;
	}
	// Solo superficies empinadas: las suaves se recorren andando.
	// Inclinación de la superficie: 0 = suelo plano, 90 = pared vertical.
	const float Steepness = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(OutHit.ImpactNormal.Z, -1.f, 1.f)));
	return Steepness >= MinClimbSurfaceAngle;
}

void AForgeCharacter::TryStartClimb()
{
	if (MoveState == EForgeMoveState::Climbing || MoveState == EForgeMoveState::Dodging || !StaminaModel.canAct())
	{
		return;
	}
	FHitResult Wall;
	if (FindClimbSurface(Wall))
	{
		StartClimb(Wall);
	}
}

void AForgeCharacter::StartClimb(const FHitResult& Wall)
{
	MoveState = EForgeMoveState::Climbing;
	ClimbGrabTimeLeft = 0.f;
	ClimbNormal = Wall.ImpactNormal;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->SetMovementMode(MOVE_Flying);
	Move->bOrientRotationToMovement = false;
	Move->StopMovementImmediately();
	SetActorRotation((-ClimbNormal).GetSafeNormal2D().Rotation());
}

void AForgeCharacter::UpdateClimb(float DeltaSeconds)
{
	FHitResult Wall;
	if (!FindClimbSurface(Wall))
	{
		// Sin pared delante: si se estaba subiendo, es la cima y se trepa al borde.
		StopClimb(MoveInput.Y > 0.1f);
		return;
	}
	ClimbNormal = Wall.ImpactNormal;

	if (!StaminaModel.drain(ClimbStaminaPerSecond, DeltaSeconds))
	{
		StopClimb(false);  // Sin estamina se cae (6.2)
		return;
	}

	// Ejes de la pared: arriba a lo largo de la superficie y lateral.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, ClimbNormal).GetSafeNormal();
	const FVector Up = FVector::CrossProduct(ClimbNormal, Right).GetSafeNormal();
	const FVector Desired = (Up * MoveInput.Y - Right * MoveInput.X) * ClimbSpeed;

	// Pegarse a la pared a una distancia fija.
	const float WantedGap = GetCapsuleComponent()->GetScaledCapsuleRadius() + 5.f;
	const float Gap = (GetActorLocation() - Wall.ImpactPoint) | ClimbNormal;
	const FVector Stick = -ClimbNormal * (Gap - WantedGap) * 10.f;

	GetCharacterMovement()->Velocity = Desired + Stick;
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), (-ClimbNormal).GetSafeNormal2D().Rotation(), DeltaSeconds, 10.f));

	// Bajando hasta tocar suelo, se suelta solo.
	if (MoveInput.Y < -0.1f)
	{
		FHitResult Ground;
		const FVector Start = GetActorLocation();
		const FVector End = Start - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 10.f);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeClimbGround), false, this);
		if (GetWorld()->LineTraceSingleByChannel(Ground, Start, End, ECC_Visibility, Params) && Ground.ImpactNormal.Z > 0.7f)
		{
			StopClimb(false);
		}
	}
}

void AForgeCharacter::StopClimb(bool bMantle)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->SetMovementMode(MOVE_Falling);
	Move->bOrientRotationToMovement = !LockedTarget.IsValid();
	MoveState = StaminaModel.exhausted() ? EForgeMoveState::Exhausted : EForgeMoveState::Walking;
	if (bMantle)
	{
		LaunchCharacter(FVector(0.f, 0.f, 420.f) + GetActorForwardVector() * 250.f, true, true);
	}
	UpdateSpeed();
}

void AForgeCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	// Cuanto más rápido cae, más polvo y más golpe (un salto normal llega a unos 5 m/s).
	const float Fall = FMath::Clamp(-static_cast<float>(GetCharacterMovement()->Velocity.Z) / 520.f, 0.f, 2.f);
	if (Fall > 0.35f)
	{
		AForgeFeel::Fx(this, "aterrizaje", FeelFeet() + FVector(0.f, 0.f, 3.f), FVector::UpVector, 0.55f + 0.4f * Fall);
		AForgeFeel::Sound(this, "aterrizaje", FeelFeet(), 0.5f + 0.4f * Fall);
		KickCamera(FVector::DownVector, 3.f * Fall);
	}
	if (MoveState == EForgeMoveState::Climbing)
	{
		StopClimb(false);
	}
}

// ---------------------------------------------------------------- Fijado de objetivo

TArray<AActor*> AForgeCharacter::GatherLockTargets() const
{
	TArray<AActor*> Tagged;
	UGameplayStatics::GetAllActorsWithTag(GetWorld(), LockOnTag, Tagged);
	TArray<AActor*> Result;
	const FVector Eye = FollowCamera->GetComponentLocation();
	const FVector View = FollowCamera->GetForwardVector();
	for (AActor* Actor : Tagged)
	{
		if (!IsValidTarget(Actor))
		{
			continue;
		}
		const FVector ToTarget = Actor->GetActorLocation() - GetActorLocation();
		if (ToTarget.Size() > LockOnRange)
		{
			continue;
		}
		if (((Actor->GetActorLocation() - Eye).GetSafeNormal() | View) < 0.3f)
		{
			continue;  // Fuera de la vista
		}
		Result.Add(Actor);
	}
	// De más centrado en pantalla a menos.
	Result.Sort([Eye, View](const AActor& A, const AActor& B)
	{
		return ((A.GetActorLocation() - Eye).GetSafeNormal() | View) > ((B.GetActorLocation() - Eye).GetSafeNormal() | View);
	});
	return Result;
}

void AForgeCharacter::ToggleLockOn()
{
	if (LockedTarget.IsValid())
	{
		LockedTarget.Reset();
	}
	else
	{
		const TArray<AActor*> Targets = GatherLockTargets();
		if (Targets.Num() > 0)
		{
			LockedTarget = Targets[0];
		}
	}
	const bool bLocked = LockedTarget.IsValid();
	GetCharacterMovement()->bOrientRotationToMovement = !bLocked && MoveState != EForgeMoveState::Climbing;
}

void AForgeCharacter::SwitchTarget(const FInputActionValue& Value)
{
	if (!LockedTarget.IsValid())
	{
		return;
	}
	const float Direction = Value.Get<float>();
	if (FMath::IsNearlyZero(Direction))
	{
		return;
	}
	// El siguiente objetivo a la derecha (rueda arriba) o a la izquierda (rueda abajo) del actual.
	const FVector Right = FollowCamera->GetRightVector();
	const float Current = (LockedTarget->GetActorLocation() - GetActorLocation()).GetSafeNormal() | Right;
	AActor* Best = nullptr;
	float BestDelta = TNumericLimits<float>::Max();
	for (AActor* Candidate : GatherLockTargets())
	{
		if (Candidate == LockedTarget.Get())
		{
			continue;
		}
		const float Side = (Candidate->GetActorLocation() - GetActorLocation()).GetSafeNormal() | Right;
		const float Delta = (Side - Current) * (Direction > 0.f ? 1.f : -1.f);
		if (Delta > 0.f && Delta < BestDelta)
		{
			BestDelta = Delta;
			Best = Candidate;
		}
	}
	if (Best)
	{
		LockedTarget = Best;
	}
}

void AForgeCharacter::UpdateLockOn(float DeltaSeconds)
{
	if (!LockedTarget.IsValid())
	{
		return;
	}
	if (!IsValidTarget(LockedTarget.Get()) || FVector::Dist(LockedTarget->GetActorLocation(), GetActorLocation()) > LockOnBreakRange)
	{
		ToggleLockOn();
		return;
	}
	if (!Controller)
	{
		return;
	}
	// La cámara mira al objetivo un poco por encima del suelo; el personaje lo encara.
	const FVector Aim = LockedTarget->GetActorLocation() - FVector(0.f, 0.f, 60.f);
	const FRotator Wanted = (Aim - FollowCamera->GetComponentLocation()).Rotation();
	const FRotator Current = Controller->GetControlRotation();
	Controller->SetControlRotation(FMath::RInterpTo(Current, FRotator(FMath::Clamp(Wanted.Pitch, -35.f, 10.f), Wanted.Yaw, 0.f), DeltaSeconds, LockOnTurnSpeed));

	if (MoveState != EForgeMoveState::Climbing && MoveState != EForgeMoveState::Dodging)
	{
		const FRotator Face = (LockedTarget->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation();
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Face, DeltaSeconds, LockOnTurnSpeed));
	}
}

// ---------------------------------------------------------------- Progresión

void AForgeCharacter::GrantStaminaExperience()
{
	// La Resistencia sube con toda la estamina gastada (1.2.2), con el núcleo de reglas.
	const double Spent = StaminaModel.takeSpent();
	const int Cycles = StaminaModel.takeCompletedCycles();
	if (Spent <= 0.0 && Cycles == 0)
	{
		return;
	}
	const int Before = ProgressionModel.level(forge::Skill::Endurance);
	forge::applyAwards(ProgressionModel, forge::xpForStamina(ProgressionModel, {Spent, Cycles > 0}, ExperienceSettings));
	if (ProgressionModel.level(forge::Skill::Endurance) != Before)
	{
		StaminaModel.setLimits(GetMaxStamina(), GetStaminaRegen());
	}
}

#include "ForgeFeel.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ForgeGameMode.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundWave.h"

namespace
{
constexpr int32 DataFloats = 6;     // Color, opacidad, casilla y deshecho (create_combat_fx.py)
constexpr int32 PoolStep = 64;      // Las instancias se piden de 64 en 64
constexpr int32 LightCount = 3;
constexpr float FlashSeconds = 0.11f;

forge::FxVec ToFx(const FVector& V)
{
	return {V.X, V.Y, V.Z};
}

FVector FromFx(const forge::FxVec& V)
{
	return FVector(V.x, V.y, V.z);
}

template <typename T>
T* LoadLocal(const TCHAR* Name, const TCHAR* Folder = TEXT(""))
{
	return LoadObject<T>(nullptr, *FString::Printf(TEXT("/Game/Local/Combate/%s%s.%s"), Folder, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}
} // namespace

AForgeFeel::AForgeFeel()
{
	PrimaryActorTick.bCanEverTick = true;
	// Después de que se muevan personaje y cámara: los efectos se dibujan mirando a la cámara de este fotograma.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	RootComponent = Root;
}

AForgeFeel* AForgeFeel::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const AForgeGameMode* Mode = World ? World->GetAuthGameMode<AForgeGameMode>() : nullptr;
	return Mode ? Mode->GetFeel() : nullptr;
}

void AForgeFeel::BeginPlay()
{
	Super::BeginPlay();
	Tiers.mediumImpact = MediumImpact;
	Tiers.heavyImpact = HeavyImpact;
	System = forge::FxSystem(FPlatformTime::Cycles64(), FMath::Clamp(MaxParticles, 50, 4000));
	Picker = forge::SoundPicker(FPlatformTime::Cycles64());

	UMaterialInterface* LightMaterial = LoadLocal<UMaterialInterface>(TEXT("M_EfectoLuz"));
	UMaterialInterface* MatterMaterial = LoadLocal<UMaterialInterface>(TEXT("M_EfectoMateria"));
	if (LightMaterial && MatterMaterial)
	{
		MatterQuads = MakeQuads(MatterMaterial, 0);
		LightQuads = MakeQuads(LightMaterial, 1);  // La luz, por encima del polvo
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[Combate] Faltan los materiales de efectos: ejecuta Tools/Editor/create_combat_fx.py"));
	}
	AuraMaterial = LoadLocal<UMaterialInterface>(TEXT("M_Aura"));
	Vignette = LoadLocal<UTexture2D>(TEXT("T_Vineta"));

	for (int32 i = 0; i < LightCount; ++i)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(Root);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetCastShadows(false);
		Light->SetIntensityUnits(ELightUnits::Unitless);
		Light->SetIndirectLightingIntensity(0.f);
		Light->SetVolumetricScatteringIntensity(0.f);
		Light->SetIntensity(0.f);
		Light->SetVisibility(false);
		Light->RegisterComponent();
		Lights.Add(Light);
		Fades.AddDefaulted();
	}
	LoadSounds();
	FindPaintedGround();
}

UInstancedStaticMeshComponent* AForgeFeel::MakeQuads(UMaterialInterface* Material, int32 SortPriority)
{
	UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
	Mesh->SetupAttachment(Root);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	Mesh->SetMaterial(0, Material);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	Mesh->SetReceivesDecals(false);
	Mesh->bAffectDistanceFieldLighting = false;
	Mesh->bAffectDynamicIndirectLighting = false;
	Mesh->TranslucencySortPriority = SortPriority;
	Mesh->SetNumCustomDataFloats(DataFloats);
	Mesh->RegisterComponent();
	return Mesh;
}

// ---------------------------------------------------------------- Efectos

void AForgeFeel::Fx(const UObject* Context, const std::string& Id, const FVector& At, const FVector& Axis, float Scale)
{
	if (AForgeFeel* Feel = Get(Context))
	{
		Feel->Spawn(Id, At, Axis, Scale);
	}
}

void AForgeFeel::Spawn(const std::string& Id, const FVector& At, const FVector& Axis, float Scale)
{
	const forge::FxRecipe* Recipe = Id.empty() ? nullptr : forge::findFx(Id);
	if (!Recipe || !HasVisuals() || bFrozen)
	{
		return;
	}
	forge::FxSpawn Where;
	Where.at = ToFx(At);
	Where.axis = ToFx(Axis.IsNearlyZero() ? FVector::UpVector : Axis.GetSafeNormal());
	Where.scale = Scale * EffectScale;
	FVector Floor;
	forge::Surface Surface = forge::Surface::Grass;
	if (FloorUnder(At + FVector(0.0, 0.0, 30.0), nullptr, Floor, Surface))
	{
		Where.floor = Floor.Z + 1.0;
	}
	System.spawn(*Recipe, Where);
	LightUp(Recipe->light, At, Scale);
}

void AForgeFeel::LightUp(const forge::FxLight& Light, const FVector& At, float Scale)
{
	if (Light.strength <= 0.0 || LightStrength <= 0.f || Lights.Num() == 0)
	{
		return;
	}
	// La luz libre o, si no hay, la que menos le queda.
	int32 Best = 0;
	for (int32 i = 1; i < Lights.Num(); ++i)
	{
		if (Fades[i].Age / Fades[i].Life > Fades[Best].Age / Fades[Best].Life)
		{
			Best = i;
		}
	}
	UPointLightComponent* Lamp = Lights[Best];
	Lamp->SetWorldLocation(At);
	Lamp->SetLightColor(FLinearColor(Light.color.r, Light.color.g, Light.color.b));
	Lamp->SetAttenuationRadius(static_cast<float>(Light.radius) * Scale);
	Lamp->SetVisibility(true);
	Fades[Best] = {static_cast<float>(Light.strength) * LightStrength * 5000.f, FMath::Max(0.03f, static_cast<float>(Light.life)), 0.f};
	Lamp->SetIntensity(Fades[Best].Strength);
}

void AForgeFeel::Lightning(const UObject* Context, const FVector& At, const FVector& Axis, float Reach)
{
	AForgeFeel* Feel = Get(Context);
	if (Feel && Feel->HasVisuals() && !Feel->bFrozen)
	{
		forge::strikeLightning(Feel->System, ToFx(At), ToFx(Axis.GetSafeNormal()), Reach * Feel->EffectScale);
	}
}

void AForgeFeel::Trail(const UObject* Context, const FVector& From, const FVector& To, float Width, float Life, const FLinearColor& Color, float Bright)
{
	AForgeFeel* Feel = Get(Context);
	if (Feel && Feel->HasVisuals() && Feel->TrailStrength > 0.f && !Feel->bFrozen)
	{
		Feel->System.segment(ToFx(From), ToFx(To), Width, Life, {Color.R, Color.G, Color.B}, Bright * Feel->TrailStrength);
	}
}

void AForgeFeel::Flash(const UObject* Context, AActor* Victim, float Strength, const FLinearColor& Color)
{
	AForgeFeel* Feel = Get(Context);
	if (!Feel || !Victim || !Feel->AuraMaterial || !Feel->bVisuals || Strength * Feel->FlashStrength <= 0.f)
	{
		return;
	}
	for (FFlash& Old : Feel->Flashes)
	{
		if (Old.Victim == Victim)
		{
			Old.Age = 0.f;  // Ya brilla: se reaviva
			Old.Strength = FMath::Max(Old.Strength, Strength * Feel->FlashStrength);
			return;
		}
	}
	UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Feel->AuraMaterial, Feel);
	Paint->SetVectorParameterValue(TEXT("Color"), Color * 1.6f);
	Paint->SetScalarParameterValue(TEXT("Borde"), 0.25f);
	Feel->FlashPaints.Add(Paint);
	FFlash& New = Feel->Flashes.AddDefaulted_GetRef();
	New.Victim = Victim;
	New.Paint = Paint;
	New.Strength = Strength * Feel->FlashStrength;
	Paint->SetScalarParameterValue(TEXT("Fuerza"), New.Strength);
	TArray<UMeshComponent*> Meshes;
	Victim->GetComponents(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		if (Mesh->IsVisible())
		{
			Mesh->SetOverlayMaterial(Paint);
			New.Meshes.Add(Mesh);
		}
	}
}

void AForgeFeel::EndFlash(FFlash& Item)
{
	for (const TWeakObjectPtr<UMeshComponent>& Mesh : Item.Meshes)
	{
		if (Mesh.IsValid())
		{
			Mesh->SetOverlayMaterial(nullptr);
		}
	}
	FlashPaints.Remove(Item.Paint.Get());
}

void AForgeFeel::Freeze(const std::string& Id, const FVector& At, const FVector& Axis, float Time)
{
	bFrozen = false;
	System.clear();
	Spawn(Id, At, Axis, 1.f);
	for (float Done = 0.f; Done < Time; Done += 1.f / 240.f)
	{
		System.tick(1.0 / 240.0);
	}
	bFrozen = Time > 0.f;
}

void AForgeFeel::SetVisuals(bool bOn)
{
	bVisuals = bOn;
	bFrozen = false;
	System.clear();
}

void AForgeFeel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dilation = UGameplayStatics::GetGlobalTimeDilation(this);
	if (Dilation > 0.01f && Dilation < 1.f)
	{
		DeltaSeconds *= FMath::Lerp(Dilation, 1.f, FMath::Clamp(SlowMotionEscape, 0.f, 1.f)) / Dilation;
	}
	if (!bFrozen)
	{
		System.tick(FMath::Min(DeltaSeconds, 0.05f));
	}
	Draw(DeltaSeconds);

	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		FLightFade& Fade = Fades[i];
		if (Fade.Age >= Fade.Life)
		{
			continue;
		}
		Fade.Age += DeltaSeconds;
		const float Left = FMath::Max(0.f, 1.f - Fade.Age / Fade.Life);
		Lights[i]->SetIntensity(Fade.Strength * Left * Left);
		if (Left <= 0.f)
		{
			Lights[i]->SetVisibility(false);
		}
	}
	for (int32 i = Flashes.Num() - 1; i >= 0; --i)
	{
		FFlash& Item = Flashes[i];
		Item.Age += DeltaSeconds;
		const float Left = 1.f - Item.Age / FlashSeconds;
		if (Left <= 0.f || !Item.Victim.IsValid())
		{
			EndFlash(Item);
			Flashes.RemoveAt(i);
		}
		else if (UMaterialInstanceDynamic* Paint = Item.Paint.Get())
		{
			Paint->SetScalarParameterValue(TEXT("Fuerza"), Item.Strength * Left);
		}
	}
}

void AForgeFeel::Draw(float DeltaSeconds)
{
	if (!LightQuads || !MatterQuads)
	{
		return;
	}
	Quads.clear();
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (Camera && bVisuals)
	{
		System.layout(ToFx(Camera->GetCameraLocation()), Quads);  // Primero los de sumar y después los de tapar
	}
	int32 Adding = 0;
	while (Adding < static_cast<int32>(Quads.size()) && Quads[Adding].blend == forge::FxBlend::Add)
	{
		++Adding;
	}
	Fill(LightQuads, Quads.data(), Adding, LastLight);
	Fill(MatterQuads, Quads.data() + Adding, static_cast<int32>(Quads.size()) - Adding, LastMatter);
}

void AForgeFeel::Fill(UInstancedStaticMeshComponent* Mesh, const forge::FxQuad* Source, int32 Count, int32& LastCount)
{
	if (Count == 0 && LastCount == 0)
	{
		return;  // Nada que dibujar ni que esconder
	}
	const FTransform Hidden(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
	if (Count > Mesh->GetInstanceCount())
	{
		TArray<FTransform> More;
		More.Init(Hidden, FMath::DivideAndRoundUp(Count, PoolStep) * PoolStep - Mesh->GetInstanceCount());
		Mesh->AddInstances(More, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/true);
	}
	// Solo se tocan las que se ven ahora y las que se veían en el fotograma anterior.
	const int32 Touched = FMath::Max(Count, LastCount);
	Moves.Reset(Touched);
	const float Shine = Mesh == LightQuads ? Brightness : 1.f;
	for (int32 i = 0; i < Touched; ++i)
	{
		if (i >= Count)
		{
			Moves.Add(Hidden);
			continue;
		}
		// El plano del motor mide 100 cm, con la U de la textura a lo largo de X y la V a lo largo de Y.
		const forge::FxQuad& Q = Source[i];
		const FVector Right = FromFx(Q.right), Up = FromFx(Q.up);
		const double Width = Right.Size(), Height = Up.Size();
		const FVector X = Width > 1e-4 ? Right / Width : FVector::ForwardVector;
		const FVector Y = Height > 1e-4 ? Up / Height : FVector::RightVector;
		Moves.Emplace(FRotationMatrix::MakeFromXY(X, Y).ToQuat(), FromFx(Q.center), FVector(Width / 50.0, Height / 50.0, 1.0));
		const float Data[DataFloats] = {static_cast<float>(Q.color.r) * Shine, static_cast<float>(Q.color.g) * Shine, static_cast<float>(Q.color.b) * Shine,
			static_cast<float>(Q.opacity), static_cast<float>(Q.cell), static_cast<float>(Q.erosion)};
		Mesh->SetCustomData(i, MakeArrayView(Data, DataFloats), /*bMarkRenderStateDirty=*/false);
	}
	Mesh->BatchUpdateInstancesTransforms(0, Moves, /*bWorldSpace=*/true, /*bMarkRenderStateDirty=*/true, /*bTeleport=*/true);
	LastCount = Count;
}

// ---------------------------------------------------------------- Sonido

void AForgeFeel::LoadSounds()
{
	int32 Missing = 0;
	for (const forge::SoundCue& Cue : forge::soundCatalog())
	{
		const FString Id = UTF8_TO_TCHAR(Cue.id.c_str());
		TArray<int32>& Variants = Waves.Add(Id);
		for (int32 n = 1; n <= Cue.variants; ++n)
		{
			if (USoundWave* Wave = LoadLocal<USoundWave>(*FString::Printf(TEXT("S_%s_%d"), *Id, n), TEXT("Sonidos/")))
			{
				Variants.Add(LoadedWaves.Add(Wave));
			}
			else
			{
				++Missing;
			}
		}
		USoundAttenuation* Falloff = NewObject<USoundAttenuation>(this);
		Falloff->Attenuation.bAttenuate = true;
		Falloff->Attenuation.bSpatialize = true;
		Falloff->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		Falloff->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		Falloff->Attenuation.AttenuationShapeExtents = FVector(Cue.nearRadius, 0.0, 0.0);
		Falloff->Attenuation.FalloffDistance = static_cast<float>(FMath::Max(100.0, Cue.farRadius - Cue.nearRadius));
		Attenuations.Add(Id, Falloff);
		USoundConcurrency* Voices = NewObject<USoundConcurrency>(this);
		Voices->Concurrency.MaxCount = FMath::Max(1, Cue.voices);
		Voices->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopOldest;
		Concurrencies.Add(Id, Voices);
	}
	if (Missing > 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Combate] Faltan %d sonidos: ejecuta Tools/Editor/create_combat_fx.py"), Missing);
	}
}

int32 AForgeFeel::CountSounds() const
{
	return LoadedWaves.Num();
}

UAudioComponent* AForgeFeel::Sound(const UObject* Context, const std::string& Id, const FVector& At, float Volume, float Pitch)
{
	AForgeFeel* Feel = Get(Context);
	return Feel ? Feel->Play(Id, At, Volume, Pitch) : nullptr;
}

UAudioComponent* AForgeFeel::Voice(const AActor* Speaker, const forge::SoundPlay& Line)
{
	AForgeFeel* Feel = Get(Speaker);
	return Feel ? Feel->Play(Line.id, Speaker->GetActorLocation(), static_cast<float>(Line.volume) * Feel->VoiceVolume, static_cast<float>(Line.pitch), Speaker->GetRootComponent()) : nullptr;
}

UAudioComponent* AForgeFeel::Play(const std::string& Id, const FVector& At, float Volume, float Pitch, USceneComponent* Carrier)
{
	const forge::SoundCue* Cue = Id.empty() ? nullptr : forge::findSound(Id);
	if (!Cue || SoundVolume * Volume <= 0.f)
	{
		return nullptr;
	}
	const FString Name = UTF8_TO_TCHAR(Id.c_str());
	const TArray<int32>* Variants = Waves.Find(Name);
	if (!Variants || Variants->Num() == 0)
	{
		return nullptr;
	}
	const forge::SoundPicker::Pick Pick = Picker.pick(*Cue);
	USoundWave* Wave = LoadedWaves[(*Variants)[FMath::Clamp(Pick.variant - 1, 0, Variants->Num() - 1)]];
	const float Loud = static_cast<float>(Cue->volume * Pick.volume) * Volume * SoundVolume;
	const float Tone = static_cast<float>(Pick.pitch) * Pitch;
	if (Carrier)
	{
		return UGameplayStatics::SpawnSoundAttached(Wave, Carrier, NAME_None, At, FRotator::ZeroRotator, EAttachLocation::KeepWorldPosition,
			/*bStopWhenAttachedToDestroyed=*/false, Loud, Tone, 0.f, Attenuations[Name], Concurrencies[Name], /*bAutoDestroy=*/true);
	}
	return UGameplayStatics::SpawnSoundAtLocation(this, Wave, At, FRotator::ZeroRotator, Loud, Tone, 0.f,
		Attenuations[Name], Concurrencies[Name], /*bAutoDestroy=*/true);
}

// ---------------------------------------------------------------- Suelo y pasos

bool AForgeFeel::FloorUnder(const FVector& Above, const AActor* Ignored, FVector& OutPoint, forge::Surface& OutSurface) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeFloor), false);
	if (Ignored)
	{
		Params.AddIgnoredActor(Ignored);
	}
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Above, Above - FVector(0.0, 0.0, 420.0), ECC_Visibility, Params))
	{
		return false;
	}
	OutPoint = Hit.ImpactPoint;
	FString Names;
	if (const UPrimitiveComponent* Ground = Hit.GetComponent())
	{
		if (Ground->GetNumMaterials() > 0 && Ground->GetMaterial(0))
		{
			// Los materiales dinámicos se llaman por su padre (la mazmorra pinta su piedra así).
			const UMaterialInterface* Material = Ground->GetMaterial(0);
			const UMaterialInstance* Instance = Cast<UMaterialInstance>(Material);
			Names = Material->GetName() + TEXT(" ") + (Instance && Instance->Parent ? Instance->Parent->GetName() : FString());
		}
		const UStaticMeshComponent* Static = Cast<UStaticMeshComponent>(Ground);
		if (Static && Static->GetStaticMesh())
		{
			Names += TEXT(" ") + Static->GetStaticMesh()->GetName();
		}
	}
	OutSurface = forge::surfaceFromName(TCHAR_TO_UTF8(*Names));
	if (OutSurface == forge::Surface::Grass || OutSurface == forge::Surface::Dirt)
	{
		for (const FPaintedGround& Paint : PaintedGround)
		{
			if (!Paint.Mesh.IsValid())
			{
				continue;
			}
			const FTransform& Where = Paint.Where;
			if (FMath::Abs(Where.GetLocation().Z - OutPoint.Z) > 20.0)
			{
				continue;
			}
			const FVector From = (Where.InverseTransformPosition(OutPoint) - Paint.Local.GetCenter()) / Paint.Local.GetExtent().ComponentMax(FVector(1.0));
			if (Paint.bRound ? From.SizeSquared2D() <= 1.0 : FMath::Max(FMath::Abs(From.X), FMath::Abs(From.Y)) <= 1.0)
			{
				OutSurface = Paint.Surface;
				break;
			}
		}
	}
	return true;
}

void AForgeFeel::FindPaintedGround()
{
	TArray<FPaintedGround> Slabs;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			const bool bSolid = It->GetActorEnableCollision() && Mesh->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
			if (bSolid || !Mesh->GetStaticMesh() || !Mesh->GetMaterial(0))
			{
				continue;
			}
			if (const UInstancedStaticMeshComponent* Group = Cast<UInstancedStaticMeshComponent>(Mesh))
			{
				const FString Name = Mesh->GetStaticMesh()->GetName();
				if (!StoneFloorMeshes.ContainsByPredicate([&Name](const FString& Part) { return !Part.IsEmpty() && Name.Contains(Part); }))
				{
					continue;
				}
				for (int32 i = 0; i < Group->GetInstanceCount(); ++i)
				{
					FTransform Where;
					if (Group->GetInstanceTransform(i, Where, /*bWorldSpace=*/true))
					{
						Slabs.Add({Mesh, Where, Mesh->GetStaticMesh()->GetBoundingBox(), false, forge::Surface::Stone});
					}
				}
				continue;
			}
			const FVector Half = Mesh->Bounds.BoxExtent;
			if (Half.Z > 10.0 || FMath::Min(Half.X, Half.Y) < 100.0)
			{
				continue;  // Solo suelos: anchos y planos
			}
			const forge::Surface Surface = forge::surfaceFromName(TCHAR_TO_UTF8(*Mesh->GetMaterial(0)->GetName()));
			if (Surface != forge::Surface::Grass)
			{
				PaintedGround.Add({Mesh, Mesh->GetComponentTransform(), Mesh->GetStaticMesh()->GetBoundingBox(), Mesh->GetStaticMesh()->GetName().Contains(TEXT("Cylinder")), Surface});
			}
		}
	}
	// De menor a mayor: si uno pisa a otro (el empedrado de la plaza sobre la tierra del pueblo), manda el pequeño
	PaintedGround.Sort([](const FPaintedGround& A, const FPaintedGround& B)
	{
		const FVector One = A.Local.GetSize() * A.Where.GetScale3D(), Two = B.Local.GetSize() * B.Where.GetScale3D();
		return FMath::Abs(One.X * One.Y) < FMath::Abs(Two.X * Two.Y);
	});
	UE_LOG(LogTemp, Log, TEXT("[Forge] Suelos para las pisadas: %d losas de piedra y %d pintados"), Slabs.Num(), PaintedGround.Num());
	PaintedGround.Insert(Slabs, 0);
}

void AForgeFeel::Step(const FVector& Above, const AActor* Walker, float Volume, float Size, forge::FootKind Foot)
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera || FVector::DistSquared(Camera->GetCameraLocation(), Above) > FMath::Square(2200.0))
	{
		return;  // Nadie lo oye ni lo ve
	}
	FVector Point;
	forge::Surface Surface = forge::Surface::Grass;
	if (!FloorUnder(Above, Walker, Point, Surface))
	{
		return;
	}
	const forge::FootSound Own = forge::footSound(Foot, Surface);
	Sound(this, Own.sound, Point, Volume * StepVolume * static_cast<float>(Own.volume), static_cast<float>(Own.pitch));
	if (Own.ground > 0.0)
	{
		Sound(this, forge::stepSound(Surface), Point, Volume * StepVolume * static_cast<float>(Own.ground), 1.f / FMath::Pow(FMath::Max(0.3f, Size), 0.3f));
		Spawn(forge::stepEffect(Surface), Point + FVector(0.0, 0.0, 3.0), FVector::UpVector, Size);
	}
}

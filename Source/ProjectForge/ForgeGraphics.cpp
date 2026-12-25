#include "ForgeGraphics.h"

#include "ForgeGameMode.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/ConfigCacheIni.h"
#include "Scalability.h"

using forge::GraphicsElement;

namespace
{
const TCHAR* SettingsSection = TEXT("ProjectForge.Grafica");
const TCHAR* SettingsKey = TEXT("Ajustes");
} // namespace

AForgeGraphics::AForgeGraphics()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;  // Los ajustes se tocan con el juego en pausa
}

AForgeGraphics* AForgeGraphics::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const AForgeGameMode* Mode = World ? World->GetAuthGameMode<AForgeGameMode>() : nullptr;
	return Mode ? Mode->GetGraphics() : nullptr;
}

void AForgeGraphics::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		Fog = It->GetComponent();
		break;
	}
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		Sun = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		break;
	}
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		Sky = It->GetLightComponent();
		break;
	}
	if (Fog.IsValid())
	{
		FogBefore.Density = Fog->FogDensity;
		FogBefore.Start = Fog->StartDistance;
		FogBefore.MaxOpacity = Fog->FogMaxOpacity;
		FogBefore.bVolumetric = Fog->bEnableVolumetricFog;
	}
	FogBefore.SunScatter = Sun.IsValid() ? Sun->VolumetricScatteringIntensity : 1.f;
	FogBefore.SkyScatter = Sky.IsValid() ? Sky->VolumetricScatteringIntensity : 1.f;

	Params = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Local/Grafica/MPC_Grafica.MPC_Grafica"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UE_CLOG(!Params, LogTemp, Warning, TEXT("[Grafica] Falta MPC_Grafica: ejecuta Tools/Editor/create_graphics_assets.py"));

	// Manda sobre el volumen del mapa solo en los valores que marca como propios.
	Image = World->SpawnActor<APostProcessVolume>();
	Image->bUnbound = true;
	Image->Priority = 10.f;

	const Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
	LevelsBefore = {Levels.ViewDistanceQuality, Levels.AntiAliasingQuality, Levels.ShadowQuality, Levels.GlobalIlluminationQuality, Levels.ReflectionQuality,
		Levels.PostProcessQuality, Levels.TextureQuality, Levels.EffectsQuality, Levels.FoliageQuality, Levels.ShadingQuality};

	FString Saved;
	GConfig->GetString(SettingsSection, SettingsKey, Saved, GGameUserSettingsIni);
	Choice = forge::GraphicsChoice::fromText(TCHAR_TO_UTF8(*Saved), GetConfig());
	bInDungeon = IsHeroInDungeon();
	Apply();
}

void AForgeGraphics::EndPlay(const EEndPlayReason::Type Reason)
{
	RestoreEngine();  // En el editor, la vista debe quedar como estaba antes de jugar
	Super::EndPlay(Reason);
}

void AForgeGraphics::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = FPlatformTime::Seconds();
	if (LastTime > 0.0)
	{
		const float Real = static_cast<float>(Now - LastTime);
		SmoothedSeconds = SmoothedSeconds > 0.f ? FMath::Lerp(SmoothedSeconds, Real, 0.05f) : Real;
	}
	LastTime = Now;
	if (Now >= NextCheck)
	{
		NextCheck = Now + 0.2;
		if (IsHeroInDungeon() != bInDungeon)
		{
			bInDungeon = !bInDungeon;
			Apply();
		}
	}
}

bool AForgeGraphics::IsHeroInDungeon() const
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	return Hero && Hero->GetActorLocation().Z < DungeonBelow;
}

void AForgeGraphics::SetChoice(const forge::GraphicsChoice& Wanted, bool bSave)
{
	Choice = Wanted;
	Apply();
	if (bSave)
	{
		GConfig->SetString(SettingsSection, SettingsKey, UTF8_TO_TCHAR(Choice.toText().c_str()), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void AForgeGraphics::SetOriginal(bool bOn)
{
	bOriginal = bOn;
	Apply();
}

void AForgeGraphics::Apply()
{
	if (bOriginal)
	{
		RestoreEngine();
	}
	else
	{
		ApplyEngine(Has(GraphicsElement::BouncedLight), Has(GraphicsElement::SoftShadows));
	}
	ApplyImage();
	ApplyFog();
	ApplyMaterials();
}

void AForgeGraphics::SetCVar(const TCHAR* Name, int32 Value)
{
	IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name);
	if (!Var)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Grafica] El motor no tiene %s"), Name);
		return;
	}
	if (!CVarsBefore.Contains(Name))
	{
		CVarsBefore.Add(Name, Var->GetString());
	}
	if (Var->GetInt() != Value)
	{
		Var->Set(Value, ECVF_SetByCode);
	}
}

void AForgeGraphics::ApplyEngine(bool bBounce, bool bSoftShadows)
{
	// Detalle general del motor (distancia, texturas, efectos): acompaña a la última calidad elegida.
	const int32 Detail = Choice.base() == forge::GraphicsLevel::Low ? 1 : Choice.base() == forge::GraphicsLevel::Medium ? 2 : 3;
	Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();  // La escala de resolución se deja como esté
	const Scalability::FQualityLevels Before = Levels;
	Levels.ViewDistanceQuality = Levels.AntiAliasingQuality = Levels.ReflectionQuality = Detail;
	Levels.PostProcessQuality = Levels.TextureQuality = Levels.EffectsQuality = Levels.FoliageQuality = Levels.ShadingQuality = Detail;
	Levels.ShadowQuality = FMath::Max(Detail, 2);  // Por debajo, los personajes pierden la sombra y parecen flotar
	Levels.GlobalIlluminationQuality = 2;  // El nivel que Epic calcula para 60 FPS; el 3 es para 30
	if (!(Levels == Before))
	{
		Scalability::SetQualityLevels(Levels);
	}
	SetCVar(TEXT("r.Streaming.PoolSize"), 1500);  // MB de texturas. Con la de Media no cabía la zona y salía un aviso rojo
	SetCVar(TEXT("r.Shadow.Virtual.Enable"), bSoftShadows ? 1 : 0);

	FPostProcessSettings& S = Image->Settings;
	S.bOverride_DynamicGlobalIlluminationMethod = true;
	S.DynamicGlobalIlluminationMethod = bBounce ? EDynamicGlobalIlluminationMethod::Lumen : EDynamicGlobalIlluminationMethod::None;
	S.bOverride_ReflectionMethod = true;  // Los de pantalla: aquí casi nada refleja y los de Lumen cuestan bastante más
	S.ReflectionMethod = EReflectionMethod::ScreenSpace;
}

void AForgeGraphics::RestoreEngine()
{
	for (const TPair<FString, FString>& Before : CVarsBefore)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(*Before.Key))
		{
			Var->Set(*Before.Value, ECVF_SetByCode);
		}
	}
	if (LevelsBefore.Num() == 10)
	{
		Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
		Levels.ViewDistanceQuality = LevelsBefore[0];
		Levels.AntiAliasingQuality = LevelsBefore[1];
		Levels.ShadowQuality = LevelsBefore[2];
		Levels.GlobalIlluminationQuality = LevelsBefore[3];
		Levels.ReflectionQuality = LevelsBefore[4];
		Levels.PostProcessQuality = LevelsBefore[5];
		Levels.TextureQuality = LevelsBefore[6];
		Levels.EffectsQuality = LevelsBefore[7];
		Levels.FoliageQuality = LevelsBefore[8];
		Levels.ShadingQuality = LevelsBefore[9];
		Scalability::SetQualityLevels(Levels);
	}
}

void AForgeGraphics::ApplyImage()
{
	if (!Image)
	{
		return;
	}
	Image->bEnabled = !bOriginal;
	FPostProcessSettings& S = Image->Settings;
	S.bOverride_AmbientOcclusionIntensity = S.bOverride_AmbientOcclusionRadius = true;
	S.AmbientOcclusionIntensity = Has(GraphicsElement::Occlusion) ? OcclusionStrength : 0.f;
	S.AmbientOcclusionRadius = OcclusionRadius;
	S.bOverride_IndirectLightingIntensity = true;
	S.IndirectLightingIntensity = bInDungeon ? DungeonBounce : 1.f;
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = Has(GraphicsElement::Bloom) ? BloomStrength : 0.f;

	// Tono: el ACES de serie del motor, con un ajuste para la superficie y otro para la mazmorra. Apagado, sin curva.
	const bool bTone = Has(GraphicsElement::FilmicTone);
	S.bOverride_ToneCurveAmount = true;
	S.ToneCurveAmount = bTone ? 1.f : 0.f;
	S.bOverride_ColorSaturation = S.bOverride_ColorContrast = S.bOverride_FilmToe = bTone;
	S.bOverride_ColorGainShadows = S.bOverride_ColorGainHighlights = bTone;
	if (bInDungeon)
	{
		S.ColorSaturation = FVector4(1.f, 1.f, 1.f, 0.88f);
		S.ColorContrast = FVector4(1.f, 1.f, 1.f, 1.02f);
		S.ColorGainShadows = FVector4(1.f, 1.f, 1.f, 1.06f);
		S.ColorGainHighlights = FVector4(1.02f, 1.f, 0.98f, 1.f);
		S.FilmToe = 0.50f;
	}
	else
	{
		S.ColorSaturation = FVector4(1.f, 1.f, 1.f, 1.01f);
		S.ColorContrast = FVector4(1.f, 1.f, 1.f, 0.98f);
		S.ColorGainShadows = FVector4(1.f, 1.f, 1.04f, 1.06f);
		S.ColorGainHighlights = FVector4(1.05f, 1.f, 0.94f, 1.02f);
		S.FilmToe = 0.46f;
	}
}

void AForgeGraphics::ApplyFog()
{
	if (!Fog.IsValid())
	{
		return;
	}
	// Solo en la mazmorra: la volumétrica no admite empezar a cierta distancia y fuera lavaría la pelea de cerca.
	const bool bOn = bInDungeon && Has(GraphicsElement::VolumetricFog);
	Fog->SetVolumetricFog(bOn || FogBefore.bVolumetric);
	Fog->SetFogDensity(bOn ? DungeonFogDensity : FogBefore.Density);
	Fog->SetStartDistance(bOn ? 0.f : FogBefore.Start);
	if (bOn)
	{
		Fog->SetVolumetricFogDistance(DungeonFogDistance);
		Fog->SetVolumetricFogScatteringDistribution(0.35f);
		Fog->SetVolumetricFogAlbedo(FColor(226, 224, 230));
	}
	// Bajo tierra, ni el sol ni el cielo tiñen la niebla: solo las luces de las salas.
	if (Sun.IsValid())
	{
		// Bajo tierra el sol no pinta nada: apagarlo ahorra sus sombras y evita que se cuele por las juntas.
		Sun->SetVisibility(bOriginal || !bInDungeon);
		Sun->SetVolumetricScatteringIntensity(bOn ? 0.f : FogBefore.SunScatter);
	}
	if (Sky.IsValid())
	{
		Sky->SetVolumetricScatteringIntensity(bOn ? 0.f : FogBefore.SkyScatter);
	}
}

void AForgeGraphics::ApplyMaterials()
{
	UMaterialParameterCollectionInstance* Set = Params ? GetWorld()->GetParameterCollectionInstance(Params) : nullptr;
	if (!Set)
	{
		return;
	}
	auto Put = [Set](const TCHAR* Name, float Value) { Set->SetScalarParameterValue(Name, Value); };
	Put(TEXT("Pinceladas"), Has(GraphicsElement::Noise) ? 1.f : 0.f);
	Put(TEXT("Relieve"), Has(GraphicsElement::Relief) ? 1.f : 0.f);
	Put(TEXT("Rugosidad"), Has(GraphicsElement::Roughness) ? 1.f : 0.f);
	Put(TEXT("PasoDeLuz"), Has(GraphicsElement::Translucency) ? 1.f : 0.f);
	Put(TEXT("Decorado"), Has(GraphicsElement::Bloom) ? DecorGlow : 1.f);
	Put(TEXT("RellenoSombra"), Has(GraphicsElement::BouncedLight) ? ShadeFillWithBounce : 1.f);
	Put(TEXT("Contorno"), !Has(GraphicsElement::RimLight) ? 0.f : bInDungeon ? RimStrengthDungeon : RimStrength);
	// De dónde viene la luz del contorno: del sol, o de lo alto y violeta en la mazmorra.
	const FVector ToSun = Sun.IsValid() ? -Sun->GetForwardVector() : FVector::UpVector;
	const FVector From = bInDungeon ? FVector::UpVector : ToSun;
	Set->SetVectorParameterValue(TEXT("ContornoDesde"), FLinearColor(static_cast<float>(From.X), static_cast<float>(From.Y), static_cast<float>(From.Z), 0.f));
	Set->SetVectorParameterValue(TEXT("ContornoColor"), bInDungeon ? FLinearColor(0.62f, 0.52f, 1.f) : FLinearColor(1.f, 0.80f, 0.55f));
}

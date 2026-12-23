#include "ForgeSoundSpot.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "ForgeFeel.h"
#include "Kismet/GameplayStatics.h"

#include "forge/Feel.h"

AForgeSoundSpot::AForgeSoundSpot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
}

void AForgeSoundSpot::BeginPlay()
{
	Super::BeginPlay();
	const forge::SoundCue* Cue = forge::findSound(TCHAR_TO_UTF8(*SoundId));
	if (!Cue)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Forge] Sonido de ambiente desconocido: %s"), *SoundId);
		SetActorTickEnabled(false);
		return;
	}
	Hearing = static_cast<float>(Cue->farRadius);
	Wait = FirstDelay;
	Clock.Emplace(GetTypeHash(GetName()), MinGap, MaxGap);
}

void AForgeSoundSpot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Wait > 0.f)
	{
		Wait -= DeltaSeconds;
		return;
	}
	if (!Clock || !Clock->update(DeltaSeconds))
	{
		return;
	}
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (Camera && FVector::DistSquared(Camera->GetCameraLocation(), GetActorLocation()) < FMath::Square(Hearing))
	{
		++TimesPlayed;
		AForgeFeel::Sound(this, TCHAR_TO_UTF8(*SoundId), GetActorLocation(), Volume * AmbienceVolume);
	}
}

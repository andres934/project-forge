// Animación de los vecinos: mezcla dos secuencias sueltas (la de antes y la de ahora) sin necesitar un Blueprint. El
// tiempo lo lleva el vecino, para que el sonido del martillo caiga en su golpe aunque no se le esté viendo.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"

#include "ForgeVillagerAnim.generated.h"

class UAnimSequence;

UCLASS(Transient)
class PROJECTFORGE_API UForgeVillagerAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	// Cambia de animación con un fundido. Si ya es la actual, no hace nada.
	void Play(UAnimSequence* Sequence, float StartTime, float BlendSeconds);
	void SetTime(float Seconds) { Time = Seconds; }
	void Advance(float Seconds);  // La actual sigue en bucle, y el fundido avanza

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Current;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Previous;
	float Time = 0.f;
	float PreviousTime = 0.f;
	float Blend = 1.f;  // 0 = la de antes, 1 = la de ahora

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	float BlendLength = 0.25f;
};

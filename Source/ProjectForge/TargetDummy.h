// Muñeco de pruebas fijable (hito 2). En el hito 3 recibirá golpes y en el 4 atacará con avisos.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "TargetDummy.generated.h"

class UStaticMeshComponent;

UCLASS()
class PROJECTFORGE_API ATargetDummy : public AActor
{
	GENERATED_BODY()

public:
	ATargetDummy();

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;
};
